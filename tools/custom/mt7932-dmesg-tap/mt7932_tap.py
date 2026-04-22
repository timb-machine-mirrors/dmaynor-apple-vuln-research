#!/usr/bin/env python3
"""
mt7932_tap.py — MediaTek MT7932 WiFi firmware log tap for macOS.

Streams dmesg, filters MT7932 (AppleSunriseWLAN/Bluetooth) fw.I/drv.I/drv.E
lines, parses structured events, flags anomalies, and writes:
  * raw-<TS>.log        — unmodified filtered lines
  * parsed-<TS>.jsonl   — one JSON object per parsed line
  * anomalies-<TS>.log  — human-readable anomaly events (stdout mirror)
  * session-stats.json  — rolling summary written every STATS_INTERVAL_SEC

Must be run as root (dmesg is privileged on macOS 26).

Usage:
    sudo python3 mt7932_tap.py [--duration SECONDS] [--outdir PATH]

This tool is a rebuild of an earlier version whose source was lost; behavior
is reproduced from observed parsed/anomaly/stats artifacts so downstream
consumers (parsed JSONL schema, stats fields) remain stable.
"""

from __future__ import annotations

import argparse
import datetime as _dt
import json
import os
import re
import signal
import subprocess
import sys
import time
from collections import defaultdict
from pathlib import Path
from typing import Any

DEFAULT_OUTDIR = Path("/Users/dmaynor/code/apple-vuln-research/artifacts/mt7932-dmesg")
STATS_INTERVAL_SEC = 10.0

# Filters — any of these substrings keeps a dmesg line in the raw stream.
INCLUDE_SUBSTRINGS = (
    "fw.I[",   # MT7932 firmware info lines
    "fw.E[",   # firmware error lines (rare but important)
    "fw.W[",
    "drv.I[",  # MT7932 driver info lines
    "drv.E[",  # driver error lines
    "drv.W[",
    "SkbTracer",
    "SunriseWLAN",
    "SunriseBluetooth",
    "AppleSunrise",
    "KalWLAN",
)

# Firmware CMD_ID dictionary — observed names and best-guess labels. Unknown
# IDs are labelled "UNKNOWN_<hex>" so downstream analysis can pivot on them.
CMD_ID_NAMES: dict[str, str] = {
    "0x7e": "PERF_REPORT",
    "0x81": "PM_CTRL",
    "0x82": "STATS_UPDATE",
    "0x85": "LINK_QUALITY",
    "0x88": "UNKNOWN_88",
    "0xc4": "SCAN_OR_ROAM",
    # Other observed IDs keep "UNKNOWN" to flag RE work.
    "0x79": "UNKNOWN",
    "0x99": "UNKNOWN",
    "0xbb": "UNKNOWN",
    "0xcd": "UNKNOWN",
    "0xf7": "UNKNOWN",
    "0xf9": "UNKNOWN",
}


# ---------------------------------------------------------------------------
# Line parser
# ---------------------------------------------------------------------------

_SRC_RX = re.compile(r"\b(fw|drv)\.([IEWD])\[")

_FW_CMD_RX = re.compile(
    r"CMD_ID:(?P<cmd_id>0x[0-9a-fA-F]+)\s+"
    r"SECBUF:(?P<secbuf>\d+)\s+"
    r"SEQ:(?P<seq>\d+)\s+"
    r"LEN:(?P<len>\d+)\s+"
    r"FID:(?P<fid>\d+)\s+"
    r"ECID:(?P<ecid>0x[0-9a-fA-F]+)\s+"
    r"option:(?P<option>\d+)"
)
_FW_PM_RX = re.compile(
    r"BSS\[(?P<bss>\d+)\]\s+TRANSITION:\s+\[(?P<from>PM_STATE_[A-Z_]+)\]\s+->\s+"
    r"\[(?P<to>PM_STATE_[A-Z_]+)\]"
)
_FW_COEX_RX = re.compile(r"(COEX[:\s].*|\[CORX\].*)")
_FW_SMART_CCA_RX = re.compile(r"SmartCCA.*")
_FW_DSLP_RX = re.compile(r"WAKE UP FROM DSLP \(cnt\s+(?P<cnt>\d+)\)")
_FW_RESET_RX = re.compile(r"_whPwrCtrlDoDmashdlRsetflow reset done")
_FW_FABRIC_RX = re.compile(r"fabric.*coredump", re.IGNORECASE)
_FW_DOUBLE_FREE_RX = re.compile(
    r"(double[\s_-]?(free|release)|Potential risk of double release)", re.IGNORECASE
)

_DRV_TX_CMD_RX = re.compile(
    r"TX CMD:\s+ID\[(?P<cmd_id>0x[0-9a-fA-F]+)\]\s+"
    r"SEQ\[(?P<seq>\d+)\]\s+SET\[(?P<set>\d+)\]\s+LEN\[(?P<len>\d+)\]"
)
_DRV_LQ_RX = re.compile(r"Link Quality:.*Tx\(rate:(?P<tx_rate>\d+)")
_DRV_PERF_RX = re.compile(
    r"Total TP\[(?P<tp>\d+)\] TX\[(?P<tx>[\d\[\],]+)\] RX\[(?P<rx>[\d\[\],]+)\]"
)
_DRV_PER_RX = re.compile(r"PER\((?P<per>[\d ]+)\)")
_DRV_PERF_NAN_RX = re.compile(r"Perf NAN Total")
_DRV_IPV6_RX = re.compile(r"ICMPv6:")
_DRV_SKB_RX_RX = re.compile(r"SkbTracerRx")
_DRV_SKB_TX_RX = re.compile(r"SkbTracer\]")

# Additional parsers matching the original (pre-rebuild) tap behavior.
_DRV_CCA_STATS_RX = re.compile(
    r"updatePerChannelStats:.*?CCA:(?P<cca>\d+)\s+TxCCA:(?P<txcca>\d+)\s+"
    r"OCCA:(?P<occa>\d+)\s+ICCA:(?P<icca>\d+)"
)
_DRV_STATION_STATS_RX = re.compile(
    r"gl_io80211_get_stats_station:.*?CCA\s+(?P<cca>\d+)\s+"
    r"\(S:(?P<s>\d+)\s+O:(?P<o>\d+)\s+I:(?P<i>\d+)\)\s+"
    r"RSSI\s+(?P<rssi0>-?\d+)\s+(?P<rssi1>-?\d+)\s+"
    r"SNR\s+(?P<snr0>-?\d+)\s+(?P<snr1>-?\d+)\s+"
    r"NOISE\s+(?P<noise>-?\d+)\s+"
    r"DWELL_TIME\s+(?P<dwell>\d+)"
)
_DRV_TRAFFIC_COUNTERS_RX = re.compile(
    r"gl_io80211_get_wcl_traffic_counters:.*?"
    r"AC0\s+(?P<ac0_tx>\d+)\s+(?P<ac0_rx>\d+)\s+"
    r"AC1\s+(?P<ac1_tx>\d+)\s+(?P<ac1_rx>\d+)\s+"
    r"AC2\s+(?P<ac2_tx>\d+)\s+(?P<ac2_rx>\d+)\s+"
    r"AC3\s+(?P<ac3_tx>\d+)\s+(?P<ac3_rx>\d+)"
)
_DRV_DNS_INTERCEPT_RX = re.compile(
    r"qmHandleRxDnsPackets:.*?TransID\[(?P<trans_id>0x[0-9a-fA-F]+)\]\s+"
    r"SSN\[(?P<ssn>\d+)\](?:\s+TID\[(?P<tid>\d+)\])?"
)
_FW_KALIVE_SEND_RX = re.compile(
    r"Sending\s+KALIVE\[(?P<kalive_id>\d+)\]:\s+bssidx:(?P<bss_idx>\d+),\s+"
    r"(?P<msduinfo>[0-9a-fA-F]+)"
)
_FW_KALIVE_FREED_RX = re.compile(
    r"kalive\s+frame\[(?P<kalive_id>\d+)\],\s+msduinfo\s+(?P<msduinfo>[0-9a-fA-F]+)\s+"
    r"has been freed,\s+(?P<flag>\d+)"
)
# "Real" errors worth surfacing (vs the routine drv.E "INIT ERROR" stats prints).
_FW_EARLY_ABORT_RX = re.compile(r"\[Early Abort\]")
_REAL_ERROR_KEYWORDS = re.compile(
    r"(Early Abort|PANIC|BUG:|assert\s*\(|NULL.*deref|watchdog|fatal|Traceback|"
    r"stack smash|segv|SIGSEGV|unrecoverable|cannot recover)",
    re.IGNORECASE,
)


def parse_line(line: str, now_iso: str) -> dict[str, Any]:
    """Classify a dmesg line and pull out structured fields."""
    src = None
    level = None
    m = _SRC_RX.search(line)
    if m:
        src, level = m.group(1), m.group(2)

    ev: dict[str, Any] = {
        "ts": now_iso,
        "raw": line.rstrip("\n"),
        "source": src,
        "level": level,
        "type": "unknown",
        "data": {},
    }

    # firmware-side CMD dispatch (preferred: most structure + sequence tracking)
    if src == "fw":
        m = _FW_CMD_RX.search(line)
        if m:
            cmd_id = m.group("cmd_id").lower()
            ev["type"] = "fw_cmd"
            ev["data"] = {
                "cmd_id": cmd_id,
                "cmd_name": CMD_ID_NAMES.get(cmd_id, f"UNKNOWN_{cmd_id}"),
                "secbuf": int(m.group("secbuf")),
                "seq": int(m.group("seq")),
                "len": int(m.group("len")),
                "fid": int(m.group("fid")),
                "ecid": m.group("ecid"),
                "option": int(m.group("option")),
            }
            return ev

        m = _FW_PM_RX.search(line)
        if m:
            ev["type"] = "fw_pm_transition"
            ev["data"] = {
                "bss": int(m.group("bss")),
                "from": m.group("from"),
                "to": m.group("to"),
            }
            return ev

        m = _FW_DSLP_RX.search(line)
        if m:
            ev["type"] = "fw_dslp_wake"
            ev["data"] = {"cnt": int(m.group("cnt"))}
            return ev

        if _FW_DOUBLE_FREE_RX.search(line):
            ev["type"] = "fw_double_free"
            ev["data"] = {"msg": line.strip()}
            return ev

        if _FW_FABRIC_RX.search(line):
            ev["type"] = "fw_fabric_coredump"
            ev["data"] = {"msg": line.strip()}
            return ev

        # Keepalive frame lifecycle — V-053 sits in this path. Match "freed"
        # before "send" so the more specific regex wins.
        m = _FW_KALIVE_FREED_RX.search(line)
        if m:
            ev["type"] = "fw_kalive_free"
            ev["data"] = {
                "kalive_id": int(m.group("kalive_id")),
                "msduinfo": m.group("msduinfo"),
                "flag": int(m.group("flag")),
            }
            return ev
        m = _FW_KALIVE_SEND_RX.search(line)
        if m:
            ev["type"] = "fw_kalive"
            ev["data"] = {
                "kalive_id": int(m.group("kalive_id")),
                "bss_idx": int(m.group("bss_idx")),
                "msduinfo": m.group("msduinfo"),
            }
            return ev

        # "Real" errors — [Early Abort], panics, asserts, etc. Distinguished
        # from the routine drv.E "INIT ERROR" stats-print flood.
        if _REAL_ERROR_KEYWORDS.search(line):
            ev["type"] = "error_real"
            ev["data"] = {"msg": line.strip()}
            return ev

        if _FW_RESET_RX.search(line):
            ev["type"] = "fw_dma_reset"
            return ev

        if _FW_SMART_CCA_RX.search(line):
            ev["type"] = "fw_smartcca"
            return ev

        m = _FW_COEX_RX.search(line)
        if m:
            ev["type"] = "fw_coex"
            ev["data"] = {"groups": [m.group(0).strip()]}
            return ev

        return ev

    # driver-side
    if src == "drv":
        m = _DRV_TX_CMD_RX.search(line)
        if m:
            cmd_id = m.group("cmd_id").lower()
            ev["type"] = "drv_tx_cmd"
            ev["data"] = {
                "cmd_id": cmd_id,
                "cmd_name": CMD_ID_NAMES.get(cmd_id, f"UNKNOWN_{cmd_id}"),
                "seq": int(m.group("seq")),
                "set": int(m.group("set")),
                "len": int(m.group("len")),
            }
            return ev

        if _DRV_PERF_NAN_RX.search(line):
            ev["type"] = "drv_perf_nan"
            return ev

        m = _DRV_PERF_RX.search(line)
        if m:
            ev["type"] = "drv_perf"
            ev["data"] = {"tp": int(m.group("tp"))}
            return ev

        m = _DRV_PER_RX.search(line)
        if m:
            ev["type"] = "drv_per"
            return ev

        m = _DRV_LQ_RX.search(line)
        if m:
            ev["type"] = "drv_link_quality"
            ev["data"] = {"tx_rate": int(m.group("tx_rate"))}
            return ev

        if _DRV_IPV6_RX.search(line):
            ev["type"] = "drv_ipv6"
            return ev

        if _DRV_SKB_RX_RX.search(line):
            ev["type"] = "drv_skb_rx"
            return ev

        if _DRV_SKB_TX_RX.search(line):
            ev["type"] = "drv_skb_tx"
            return ev

        # CCA / station / traffic / DNS-intercept parsers — drv.E lines that
        # look like errors but are routine stats prints. Matched before the
        # real-error filter so they don't get flagged.
        m = _DRV_CCA_STATS_RX.search(line)
        if m:
            ev["type"] = "drv_cca_stats"
            ev["data"] = {
                "cca": int(m.group("cca")),
                "txcca": int(m.group("txcca")),
                "occa": int(m.group("occa")),
                "icca": int(m.group("icca")),
            }
            return ev

        m = _DRV_STATION_STATS_RX.search(line)
        if m:
            ev["type"] = "drv_station_stats"
            ev["data"] = {
                "cca": int(m.group("cca")),
                "cca_s": int(m.group("s")),
                "cca_o": int(m.group("o")),
                "cca_i": int(m.group("i")),
                "rssi": int(m.group("rssi0")),
                "snr": int(m.group("snr0")),
                "noise": int(m.group("noise")),
                "dwell_time": int(m.group("dwell")),
            }
            return ev

        m = _DRV_TRAFFIC_COUNTERS_RX.search(line)
        if m:
            ev["type"] = "drv_traffic_counters"
            ev["data"] = {
                f"ac{n}_{d}": int(m.group(f"ac{n}_{d}"))
                for n in range(4) for d in ("tx", "rx")
            }
            return ev

        m = _DRV_DNS_INTERCEPT_RX.search(line)
        if m:
            ev["type"] = "drv_dns_intercept"
            d = {"trans_id": m.group("trans_id"), "ssn": int(m.group("ssn"))}
            if m.group("tid") is not None:
                d["tid"] = int(m.group("tid"))
            ev["data"] = d
            return ev

        # If the line is drv.E and matches real-error keywords, upgrade.
        if ev["level"] == "E" and _REAL_ERROR_KEYWORDS.search(line):
            ev["type"] = "error_real"
            ev["data"] = {"msg": line.strip()}
            return ev

    return ev


# ---------------------------------------------------------------------------
# Tap driver
# ---------------------------------------------------------------------------

class Tap:
    """Streams filtered dmesg, parses events, detects anomalies."""

    def __init__(self, outdir: Path, duration: float | None) -> None:
        self.outdir = outdir
        self.duration = duration
        self.start_dt = _dt.datetime.now(_dt.timezone.utc)
        ts = self.start_dt.strftime("%Y%m%d-%H%M%S")
        self.raw_path = outdir / f"raw-{ts}.log"
        self.parsed_path = outdir / f"parsed-{ts}.jsonl"
        self.anom_path = outdir / f"anomalies-{ts}.log"
        self.stats_path = outdir / "session-stats.json"

        outdir.mkdir(parents=True, exist_ok=True)
        self.raw_f = open(self.raw_path, "w", buffering=1)
        self.parsed_f = open(self.parsed_path, "w", buffering=1)
        self.anom_f = open(self.anom_path, "w", buffering=1)

        self.total_lines = 0
        self.dslp_wake_count = 0
        self.anomaly_count = 0
        self.last_fw_seq: int | None = None
        self.last_pm_state: str | None = None
        self.event_type_counts: dict[str, int] = defaultdict(int)
        self.cmd_id_frequency: dict[str, int] = defaultdict(int)
        self.cmd_id_names: dict[str, str] = {}

        self._last_stats_write = 0.0

    # -- output helpers ----------------------------------------------------

    def emit_anomaly(self, kind: str, detail: str, context_line: str) -> None:
        self.anomaly_count += 1
        self.event_type_counts["anomalies"] += 1
        stamp = _dt.datetime.now(_dt.timezone.utc).isoformat()
        header = f"[ANOMALY {stamp}] {kind}: {detail}"
        body = f"  {context_line}"
        print(header, flush=True)
        print(body, flush=True)
        self.anom_f.write(header + "\n")
        self.anom_f.write(body + "\n")

    # -- core loop ---------------------------------------------------------

    def ingest(self, line: str) -> None:
        if not any(sub in line for sub in INCLUDE_SUBSTRINGS):
            return

        self.total_lines += 1
        self.raw_f.write(line if line.endswith("\n") else line + "\n")

        now_iso = _dt.datetime.now(_dt.timezone.utc).isoformat()
        ev = parse_line(line, now_iso)
        self.event_type_counts[ev["type"]] += 1
        if ev["level"] == "E":
            self.event_type_counts["error_any"] += 1

        # targeted anomaly detection
        t = ev["type"]
        if t == "fw_cmd":
            seq = ev["data"]["seq"]
            cmd_id = ev["data"]["cmd_id"]
            self.cmd_id_frequency[cmd_id] += 1
            self.cmd_id_names[cmd_id] = ev["data"]["cmd_name"].replace(f"UNKNOWN_{cmd_id}", "UNKNOWN")
            # MT7932 SEQ wraps at 256; flag any jump > 5 as a gap.
            if self.last_fw_seq is not None:
                expected = (self.last_fw_seq + 1) % 256
                gap = (seq - expected) % 256
                if 1 <= gap <= 254 and gap > 5:
                    self.emit_anomaly(
                        "FW CMD sequence gap",
                        f"{self.last_fw_seq} -> {seq} (missed {gap - 1})",
                        line.rstrip(),
                    )
            self.last_fw_seq = seq
        elif t == "fw_pm_transition":
            self.last_pm_state = ev["data"]["to"]
        elif t == "fw_dslp_wake":
            self.dslp_wake_count = ev["data"]["cnt"]
        elif t in ("fw_double_free", "fw_fabric_coredump"):
            # These are firmware self-diagnostics — always interesting.
            self.emit_anomaly(t.upper(), ev["data"].get("msg", ""), line.rstrip())

        if ev["level"] == "E":
            self.emit_anomaly("driver_error" if ev["source"] == "drv" else "fw_error",
                              line.strip(), line.rstrip())

        self.parsed_f.write(json.dumps(ev, default=str) + "\n")

        now = time.time()
        if now - self._last_stats_write >= STATS_INTERVAL_SEC:
            self.write_stats()
            self._last_stats_write = now

    def write_stats(self) -> None:
        duration = (_dt.datetime.now(_dt.timezone.utc) - self.start_dt).total_seconds()
        stats = {
            "start_time": self.start_dt.isoformat(),
            "duration_seconds": round(duration, 1),
            "total_lines": self.total_lines,
            "lines_per_second": round(self.total_lines / duration, 2) if duration > 0 else 0.0,
            "dslp_wake_count": self.dslp_wake_count,
            "anomaly_count": self.anomaly_count,
            "event_type_counts": dict(sorted(self.event_type_counts.items())),
            "cmd_id_frequency": dict(self.cmd_id_frequency),
            "cmd_id_names": {k: CMD_ID_NAMES.get(k, "UNKNOWN") for k in self.cmd_id_frequency},
            "last_pm_state": self.last_pm_state,
            "files": {
                "raw": str(self.raw_path),
                "parsed": str(self.parsed_path),
                "anomalies": str(self.anom_path),
            },
        }
        tmp = self.stats_path.with_suffix(".json.tmp")
        tmp.write_text(json.dumps(stats, indent=2))
        os.replace(tmp, self.stats_path)

    def close(self) -> None:
        self.write_stats()
        self.raw_f.close()
        self.parsed_f.close()
        self.anom_f.close()


def run(outdir: Path, duration: float | None) -> int:
    if os.geteuid() != 0:
        print("error: must run as root (dmesg requires privilege)", file=sys.stderr)
        return 1

    tap = Tap(outdir=outdir, duration=duration)
    print("MT7932 dmesg tap started")
    print(f"  Raw log:     {tap.raw_path}")
    print(f"  Parsed log:  {tap.parsed_path}")
    print(f"  Anomaly log: {tap.anom_path}")
    print(f"  Duration:    {'unlimited' if not duration else f'{duration:.0f}s'}")
    print("  Ctrl+C to stop\n", flush=True)

    stop_at = (time.time() + duration) if duration else None
    stopping = False

    def _stop(_sig, _frame) -> None:
        nonlocal stopping
        stopping = True

    signal.signal(signal.SIGINT, _stop)
    signal.signal(signal.SIGTERM, _stop)

    # macOS `dmesg` has no -w/follow. Poll instead; track last-seen line so we
    # only emit new lines. dmesg buffer is circular, so we match by line.
    last_seen: str | None = None
    first_run = True
    try:
        while not stopping:
            if stop_at and time.time() >= stop_at:
                break
            try:
                out = subprocess.check_output(["dmesg"], text=True, errors="replace")
            except subprocess.CalledProcessError as e:
                time.sleep(0.5)
                continue

            lines = out.splitlines()
            if first_run:
                # On first run, skip to end: don't reprocess the whole buffer.
                if lines:
                    last_seen = lines[-1]
                first_run = False
                time.sleep(0.5)
                continue

            # find last_seen; everything after is new
            new_lines: list[str]
            if last_seen and last_seen in lines:
                idx = len(lines) - 1 - lines[::-1].index(last_seen)
                new_lines = lines[idx + 1:]
            else:
                # buffer rotated past our marker; take the tail defensively
                new_lines = lines[-512:] if lines else []

            for ln in new_lines:
                tap.ingest(ln)
            if lines:
                last_seen = lines[-1]

            time.sleep(0.5)
    finally:
        tap.close()

    print(f"\nStopped. {tap.total_lines} lines captured, {tap.anomaly_count} anomalies.")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="MT7932 dmesg tap")
    ap.add_argument("--outdir", type=Path, default=DEFAULT_OUTDIR)
    ap.add_argument("--duration", type=float, default=None,
                    help="stop after N seconds (default: run forever)")
    args = ap.parse_args()
    return run(args.outdir, args.duration)


if __name__ == "__main__":
    sys.exit(main())
