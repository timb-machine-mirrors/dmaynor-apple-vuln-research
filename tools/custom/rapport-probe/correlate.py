#!/usr/bin/env python3
"""Correlate probe markers with rapportd log errors."""
import re, time

markers = []
with open("/tmp/scan_high_markers.txt") as f:
    for line in f:
        line = line.strip()
        if line.startswith("ftype,"):
            parts = line.split(",")
            ft = int(parts[1], 0)
            ts = float(parts[2])
            markers.append((ts, ft))

def log_ts(s):
    m = re.match(r"(\d{4}-\d{2}-\d{2}) (\d{2}):(\d{2}):(\d{2})\.(\d+)", s)
    if not m:
        return None
    date = m.group(1); hh = int(m.group(2)); mn = int(m.group(3)); ss = int(m.group(4))
    us = int(m.group(5).ljust(6, "0")[:6])
    t = time.mktime(time.strptime(f"{date} {hh:02d}:{mn:02d}:{ss:02d}", "%Y-%m-%d %H:%M:%S"))
    return t + us / 1e6

with open("/tmp/scan_high_rapportd.log") as f:
    for line in f:
        if any(s in line for s in ["Bad Pair", "PairSetup server receive", "PairVerify server receive",
                                    "Ignoring unhandled", "Large Frame: Received", "kTypeErr", "kFormatErr", "kSizeErr"]):
            t = log_ts(line)
            if t is None:
                continue
            # Find the most recent probe with ts <= t (within 2s)
            best_ft, best_delta = None, 10.0
            for ts, ft in markers:
                delta = t - ts
                if 0 <= delta <= 2.5 and delta < best_delta:
                    best_delta = delta; best_ft = ft
            ftstr = f"0x{best_ft:02x}" if best_ft is not None else "?"
            print(f"[probe={ftstr} dt={best_delta:.3f}s] {line.strip()[-150:]}")
