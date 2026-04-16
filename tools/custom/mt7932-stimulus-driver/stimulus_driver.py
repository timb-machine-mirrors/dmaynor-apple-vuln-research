#!/usr/bin/env python3
"""
stimulus_driver.py — labeled WiFi-activity stimuli for MT7932 log correlation.

Runs alongside mt7932-dmesg-tap. Every cycle, executes one read-only WiFi
stimulus (wdutil info, DNS burst, small HTTP fetch, etc.) and emits
timestamped begin/end JSON markers so post-hoc analysis can correlate
firmware CMD_IDs / driver events with the activity that provoked them.

Design constraints:
  * READ-ONLY: never toggle radio power, never change network / channel /
    mode, never disassociate. A broken capture on overnight run is worse
    than thin data.
  * Rotation + jitter: cycle through all stimuli (random order per cycle)
    with a configurable quiet window between each, so each stimulus gets
    a cleanly observable fallout period.
  * Machine-readable log: JSONL with begin+end records per stimulus, plus
    an explicit "idle" marker to anchor baseline windows.

Usage:
    python3 stimulus_driver.py                       # default 5-min cycle
    python3 stimulus_driver.py --interval 120        # 2-min spacing
    python3 stimulus_driver.py --outdir /path/to/dir
    python3 stimulus_driver.py --once                # one full rotation, then exit
"""

from __future__ import annotations

import argparse
import datetime as _dt
import json
import os
import random
import shlex
import signal
import subprocess
import sys
import time
from pathlib import Path

DEFAULT_OUTDIR = Path("/Users/dmaynor/code/apple-vuln-research/artifacts/mt7932-dmesg")
DEFAULT_INTERVAL_S = 300   # 5 minutes between stimulus starts
QUIET_AFTER_S = 30         # window after each stimulus for log fallout


# Stimuli. Every entry is (label, command, timeout_s). Commands run via
# subprocess with `text=True`, errors=replace; exit code is recorded but
# doesn't stop the driver. All are READ-ONLY w.r.t. network state.
STIMULI: list[tuple[str, list[str], float]] = [
    # Heavy state query. Drives link-quality + stats CMD_IDs.
    ("wdutil_info",          ["sudo", "wdutil", "info"],                                        5.0),
    # Lightweight DHCP / DNS state query.
    ("networksetup_getinfo", ["networksetup", "-getinfo", "Wi-Fi"],                             3.0),
    # SSID query — cheapest possible.
    ("networksetup_getnet",  ["networksetup", "-getairportnetwork", "en0"],                     3.0),
    # Data-path stimulus: short ping burst to the local gateway.
    ("ping_gateway",         ["ping", "-c", "20", "-i", "0.2", "10.10.10.1"],                  15.0),
    # DNS stimulus: 10 queries through the default resolver.
    ("dns_burst",            ["sh", "-c", "for i in $(seq 1 10); do dig +short apple.com @10.10.10.1 >/dev/null; done"],  10.0),
    # TCP throughput stimulus (small).
    ("http_get_small",       ["curl", "-sS", "-o", "/dev/null", "-w", "%{size_download} bytes in %{time_total}s\\n",
                              "https://www.apple.com/favicon.ico"],                              10.0),
    # TCP throughput stimulus (larger — should provoke rate adaptation).
    ("http_get_medium",      ["curl", "-sS", "-o", "/dev/null", "-w", "%{size_download} bytes in %{time_total}s\\n",
                              "https://www.apple.com/"],                                         15.0),
    # Explicit idle baseline marker: emits a marker but executes nothing.
    # Used so the analyzer can validate "nothing happened during idle" as
    # a control.
    ("idle_baseline",        [],                                                                 0.0),
]


def iso_now() -> str:
    return _dt.datetime.now(_dt.UTC).isoformat()


class StimulusDriver:
    def __init__(self, outdir: Path, interval_s: int, once: bool) -> None:
        self.outdir = outdir
        self.interval_s = interval_s
        self.once = once
        self.start = _dt.datetime.now(_dt.UTC)
        ts = self.start.strftime("%Y%m%d-%H%M%S")
        self.log_path = outdir / f"stimulus-{ts}.jsonl"
        outdir.mkdir(parents=True, exist_ok=True)
        self.log_f = open(self.log_path, "w", buffering=1)
        self.stopping = False

    def write_marker(self, rec: dict) -> None:
        self.log_f.write(json.dumps(rec) + "\n")
        # Also mirror to stdout for live tmux visibility.
        phase = rec.get("phase", "?")
        label = rec.get("label", "?")
        extra = ""
        if phase == "end":
            extra = f" exit={rec.get('exit')} dur={rec.get('duration_s'):.3f}s"
        print(f"[{rec['ts']}] {phase:>5s} {label}{extra}", flush=True)

    def run_stimulus(self, label: str, cmd: list[str], timeout_s: float) -> None:
        begin = {"ts": iso_now(), "phase": "begin", "label": label,
                 "cmd": " ".join(shlex.quote(x) for x in cmd) if cmd else "(no-op)"}
        self.write_marker(begin)

        if not cmd:  # idle_baseline
            end = {"ts": iso_now(), "phase": "end", "label": label,
                   "exit": 0, "duration_s": 0.0, "stdout_tail": "", "stderr_tail": ""}
            self.write_marker(end)
            return

        t0 = time.monotonic()
        try:
            proc = subprocess.run(
                cmd, capture_output=True, text=True, errors="replace",
                timeout=timeout_s,
            )
            exit_code = proc.returncode
            out_tail = (proc.stdout or "").strip().splitlines()[-3:]
            err_tail = (proc.stderr or "").strip().splitlines()[-3:]
        except subprocess.TimeoutExpired:
            exit_code = -9
            out_tail = []
            err_tail = [f"timeout after {timeout_s}s"]
        except FileNotFoundError as e:
            exit_code = -2
            out_tail = []
            err_tail = [f"FileNotFoundError: {e}"]
        except Exception as e:
            exit_code = -1
            out_tail = []
            err_tail = [f"exception: {e!r}"]
        dur = time.monotonic() - t0

        end = {
            "ts": iso_now(), "phase": "end", "label": label,
            "exit": exit_code, "duration_s": dur,
            "stdout_tail": "\n".join(out_tail)[:500],
            "stderr_tail": "\n".join(err_tail)[:500],
        }
        self.write_marker(end)

    def rotation_order(self) -> list[tuple[str, list[str], float]]:
        # Random order each cycle so time-of-night doesn't bias correlations.
        rot = STIMULI.copy()
        random.shuffle(rot)
        return rot

    def run(self) -> int:
        self.write_marker({
            "ts": iso_now(), "phase": "session_start",
            "interval_s": self.interval_s,
            "stimuli": [s[0] for s in STIMULI],
            "log_path": str(self.log_path),
        })
        print(f"stimulus driver started, log: {self.log_path}", flush=True)
        print(f"  interval: {self.interval_s}s between stimulus starts", flush=True)
        print(f"  stimuli: {[s[0] for s in STIMULI]}\n", flush=True)

        while not self.stopping:
            for label, cmd, timeout in self.rotation_order():
                if self.stopping:
                    break
                self.run_stimulus(label, cmd, timeout)

                # Quiet window for log fallout + remainder of interval.
                self._interruptible_sleep(QUIET_AFTER_S)
                if self.stopping:
                    break

                remaining = self.interval_s - QUIET_AFTER_S
                if remaining > 0:
                    self._interruptible_sleep(remaining)

            if self.once:
                break

        self.write_marker({"ts": iso_now(), "phase": "session_end"})
        self.log_f.close()
        print("stimulus driver stopped", flush=True)
        return 0

    def _interruptible_sleep(self, seconds: float) -> None:
        end = time.monotonic() + seconds
        while not self.stopping and time.monotonic() < end:
            time.sleep(min(1.0, end - time.monotonic()))

    def request_stop(self) -> None:
        self.stopping = True


def main() -> int:
    ap = argparse.ArgumentParser(description="WiFi stimulus driver for MT7932 log correlation")
    ap.add_argument("--outdir", type=Path, default=DEFAULT_OUTDIR)
    ap.add_argument("--interval", type=int, default=DEFAULT_INTERVAL_S,
                    help="seconds between stimulus starts (default: 300)")
    ap.add_argument("--once", action="store_true",
                    help="run one full rotation through all stimuli, then exit")
    args = ap.parse_args()

    driver = StimulusDriver(outdir=args.outdir, interval_s=args.interval, once=args.once)
    signal.signal(signal.SIGINT,  lambda *_: driver.request_stop())
    signal.signal(signal.SIGTERM, lambda *_: driver.request_stop())
    return driver.run()


if __name__ == "__main__":
    sys.exit(main())
