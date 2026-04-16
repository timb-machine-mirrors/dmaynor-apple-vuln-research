#!/usr/bin/env python3
"""
analyze_correlation.py — post-hoc correlator for MT7932 stimulus markers.

Reads the stimulus driver's begin/end JSONL markers plus the mt7932-dmesg-tap
parsed.jsonl and, for each stimulus window, counts firmware/driver event
types in [t_begin - BEFORE, t_end + AFTER] vs baseline.

Output: a CMD_ID → {stimulus: rate_multiplier} table. Events with >THRESHOLD
multiplier inside a stimulus window relative to baseline are attributed to
that stimulus.

Usage:
    python3 analyze_correlation.py [--parsed PATH] [--stimulus PATH]
                                    [--before 5] [--after 30]
                                    [--threshold 3.0]
                                    [--out artifacts/mt7932-dmesg/correlation-report.md]

All arguments optional — defaults scan the artifacts dir for the most
recent parsed-*.jsonl and stimulus-*.jsonl.
"""

from __future__ import annotations

import argparse
import datetime as _dt
import json
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from pathlib import Path

DEFAULT_ARTIFACTS = Path("/Users/dmaynor/code/apple-vuln-research/artifacts/mt7932-dmesg")


@dataclass
class StimulusWindow:
    label: str
    t_begin: _dt.datetime
    t_end: _dt.datetime
    cmd: str
    exit_code: int = 0
    duration_s: float = 0.0


def newest(paths: list[Path]) -> Path | None:
    return max(paths, key=lambda p: p.stat().st_mtime) if paths else None


def load_stimulus_windows(path: Path) -> list[StimulusWindow]:
    """Pair begin+end markers from the stimulus JSONL into windows."""
    open_markers: dict[str, dict] = {}
    windows: list[StimulusWindow] = []
    with path.open() as f:
        for line in f:
            try:
                rec = json.loads(line)
            except json.JSONDecodeError:
                continue
            label = rec.get("label")
            phase = rec.get("phase")
            if phase == "begin" and label:
                open_markers[label] = rec
            elif phase == "end" and label and label in open_markers:
                b = open_markers.pop(label)
                windows.append(StimulusWindow(
                    label=label,
                    t_begin=_dt.datetime.fromisoformat(b["ts"]),
                    t_end=_dt.datetime.fromisoformat(rec["ts"]),
                    cmd=b.get("cmd", ""),
                    exit_code=int(rec.get("exit", 0)),
                    duration_s=float(rec.get("duration_s", 0.0)),
                ))
    return windows


def build_baseline_and_windows(
    parsed_path: Path,
    windows: list[StimulusWindow],
    before_s: float,
    after_s: float,
) -> tuple[Counter, dict[str, list[Counter]], float, float]:
    """
    Scan parsed.jsonl once. Bucket events into:
      * baseline (events outside any stimulus window)
      * per-stimulus-window (events inside [t_begin - before, t_end + after])
    Return (baseline_counts, per_label_window_counts, baseline_duration_s, total_parsed_lines).
    """
    window_spans = [
        (w.label,
         w.t_begin - _dt.timedelta(seconds=before_s),
         w.t_end + _dt.timedelta(seconds=after_s))
        for w in windows
    ]
    window_spans.sort(key=lambda x: x[1])

    baseline = Counter()
    per_window: dict[str, list[Counter]] = defaultdict(list)
    per_window_duration: dict[str, float] = defaultdict(float)

    # Pre-create empty counters per window
    for w in windows:
        per_window[w.label].append(Counter())
        per_window_duration[w.label] += (
            (w.t_end - w.t_begin).total_seconds() + before_s + after_s
        )

    # Index: for each window, track a pointer to its index in per_window[label]
    label_ptr: dict[str, int] = defaultdict(int)
    window_lookup: list[tuple[_dt.datetime, _dt.datetime, str, int]] = []
    for w in windows:
        idx = label_ptr[w.label]
        label_ptr[w.label] += 1
        window_lookup.append((
            w.t_begin - _dt.timedelta(seconds=before_s),
            w.t_end + _dt.timedelta(seconds=after_s),
            w.label,
            idx,
        ))
    # Sort by start for active-set walking
    window_lookup.sort(key=lambda x: x[0])

    baseline_duration = 0.0
    last_ts: _dt.datetime | None = None
    first_ts: _dt.datetime | None = None
    total_lines = 0

    with parsed_path.open() as f:
        # Two-finger walk: advance through windows as events arrive
        w_idx = 0
        active: list[tuple[_dt.datetime, _dt.datetime, str, int]] = []

        for line in f:
            try:
                ev = json.loads(line)
            except json.JSONDecodeError:
                continue
            ts_str = ev.get("ts")
            if not ts_str:
                continue
            try:
                ts = _dt.datetime.fromisoformat(ts_str)
            except ValueError:
                continue
            total_lines += 1
            if first_ts is None:
                first_ts = ts
            last_ts = ts

            # Drop expired windows
            active = [a for a in active if a[1] >= ts]
            # Open new windows up to ts
            while w_idx < len(window_lookup) and window_lookup[w_idx][0] <= ts:
                if window_lookup[w_idx][1] >= ts:
                    active.append(window_lookup[w_idx])
                w_idx += 1

            key = classify_event(ev)
            if active:
                for (_, _, label, idx) in active:
                    per_window[label][idx][key] += 1
            else:
                baseline[key] += 1

    total_duration = 0.0
    if first_ts and last_ts:
        total_duration = (last_ts - first_ts).total_seconds()
    # Approximate baseline duration as total minus sum of window durations;
    # overlapping windows may double-count slightly — acceptable for a rate ratio.
    window_total_s = sum(per_window_duration.values())
    baseline_duration = max(1.0, total_duration - window_total_s)

    return baseline, per_window, baseline_duration, total_duration


def classify_event(ev: dict) -> str:
    """Primary classification key for an event — rolled-up type, with CMD_ID
    broken out for fw_cmd/drv_tx_cmd so we attribute per-command."""
    t = ev.get("type", "unknown")
    data = ev.get("data") or {}
    if t in ("fw_cmd", "drv_tx_cmd"):
        cid = data.get("cmd_id", "?")
        return f"{t}:{cid}"
    return t


def format_ratio(per_s_window: float, per_s_baseline: float) -> str:
    if per_s_baseline < 1e-9:
        return "inf" if per_s_window > 0 else "0"
    return f"{per_s_window / per_s_baseline:.2f}x"


def aggregate(per_window: dict[str, list[Counter]]) -> dict[str, Counter]:
    out: dict[str, Counter] = {}
    for label, counters in per_window.items():
        total = Counter()
        for c in counters:
            total.update(c)
        out[label] = total
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description="Correlate MT7932 stimuli with firmware event bursts")
    ap.add_argument("--parsed", type=Path, default=None)
    ap.add_argument("--stimulus", type=Path, default=None)
    ap.add_argument("--before", type=float, default=5.0)
    ap.add_argument("--after", type=float, default=30.0)
    ap.add_argument("--threshold", type=float, default=3.0,
                    help="multiplier above baseline to flag an event as stimulus-caused")
    ap.add_argument("--top", type=int, default=25,
                    help="top N stimulus-caused events to show per stimulus")
    ap.add_argument("--out", type=Path, default=None,
                    help="write markdown report to this path (default: artifacts/mt7932-dmesg/correlation-report-<ts>.md)")
    args = ap.parse_args()

    parsed_path = args.parsed or newest(list(DEFAULT_ARTIFACTS.glob("parsed-*.jsonl")))
    stim_path = args.stimulus or newest(list(DEFAULT_ARTIFACTS.glob("stimulus-*.jsonl")))
    if not parsed_path or not stim_path:
        raise SystemExit(
            f"missing input(s): parsed={parsed_path} stimulus={stim_path}"
        )

    print(f"parsed:    {parsed_path}")
    print(f"stimulus:  {stim_path}")
    print(f"windows:   [t_begin - {args.before}s, t_end + {args.after}s]")

    windows = load_stimulus_windows(stim_path)
    print(f"loaded {len(windows)} stimulus windows across "
          f"{len({w.label for w in windows})} labels")

    baseline, per_window, baseline_s, total_s = build_baseline_and_windows(
        parsed_path, windows, args.before, args.after
    )
    agg = aggregate(per_window)

    # Derive per-label total window duration for rate normalization
    win_s = {label: 0.0 for label in agg}
    for w in windows:
        win_s[w.label] += (w.t_end - w.t_begin).total_seconds() + args.before + args.after

    # Build report
    lines: list[str] = []
    lines.append(f"# MT7932 Stimulus↔Event Correlation Report")
    lines.append("")
    lines.append(f"- **Parsed input:** `{parsed_path.name}`")
    lines.append(f"- **Stimulus input:** `{stim_path.name}`")
    lines.append(f"- **Total capture duration:** {total_s/60:.1f} min")
    lines.append(f"- **Baseline duration (outside windows):** {baseline_s/60:.1f} min")
    lines.append(f"- **Stimulus windows:** {len(windows)} across "
                 f"{len(agg)} labels, window=[t−{args.before}s, t+{args.after}s]")
    lines.append(f"- **Threshold multiplier:** {args.threshold}x over baseline rate")
    lines.append("")

    baseline_total = sum(baseline.values())
    lines.append(f"## Baseline (idle)")
    lines.append("")
    lines.append(f"{baseline_total:,} events over {baseline_s/60:.1f} min "
                 f"= {baseline_total/baseline_s:.1f} ev/s\n")

    for label, counter in sorted(agg.items()):
        total = sum(counter.values())
        win_duration = win_s[label]
        lines.append(f"## {label}")
        lines.append("")
        lines.append(f"{total:,} events over {win_duration/60:.1f} min of "
                     f"window time ({len(per_window[label])} windows) "
                     f"= {total/max(win_duration, 1):.1f} ev/s")
        lines.append("")
        lines.append(f"| Event | count/win | per-s (win) | per-s (base) | ratio | flagged |")
        lines.append(f"|-------|-----------|-------------|--------------|-------|---------|")

        rows = []
        for key, count in counter.most_common():
            per_s_win = count / max(win_duration, 1)
            per_s_base = baseline.get(key, 0) / max(baseline_s, 1)
            if per_s_base < 1e-9:
                ratio = float("inf") if per_s_win > 0 else 0.0
            else:
                ratio = per_s_win / per_s_base
            flagged = "**YES**" if ratio >= args.threshold else ""
            rows.append((ratio, key, count, per_s_win, per_s_base, flagged))

        # Sort: flagged first by ratio, then rest by count
        flagged_rows = sorted([r for r in rows if r[-1]], key=lambda r: -r[0])[:args.top]
        other_rows = sorted([r for r in rows if not r[-1]], key=lambda r: -r[2])[:args.top]
        for ratio, key, count, per_s_win, per_s_base, flagged in (flagged_rows + other_rows):
            ratio_s = "inf" if ratio == float("inf") else f"{ratio:.2f}x"
            lines.append(
                f"| `{key}` | {count} | {per_s_win:.2f} | {per_s_base:.2f} | {ratio_s} | {flagged} |"
            )
        lines.append("")

    out_path = args.out
    if out_path is None:
        ts = _dt.datetime.now(_dt.UTC).strftime("%Y%m%d-%H%M%S")
        out_path = DEFAULT_ARTIFACTS / f"correlation-report-{ts}.md"
    out_path.write_text("\n".join(lines))
    print(f"wrote {out_path} ({len(lines)} lines)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
