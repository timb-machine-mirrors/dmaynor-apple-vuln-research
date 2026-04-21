#!/usr/bin/env python3
"""Narrow-scan frame types 0x00..0xFF one at a time with M1-body, logging each."""
import os, socket, struct, subprocess, sys, time

def tlv(t, v):
    return bytes([t, len(v)]) + v

body = tlv(0x06, b"\x01") + tlv(0x03, os.urandom(32)) + tlv(0x19, b"\x01")
print(f"body len={len(body)}")

start_epoch = time.time()

# Clear by sleep, then fire each type with a unique delay marker
results = {}
for ft in range(0, 0x100):
    marker_before = time.time()
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        s.settimeout(2.0)
        s.connect(("127.0.0.1", 49152))
        s.recv(4)
        n = len(body)
        header = bytes([ft, (n>>16)&0xff, (n>>8)&0xff, n&0xff])
        s.sendall(header + body)
        time.sleep(0.18)
        try:
            reply = s.recv(4096)
        except:
            reply = None
        s.close()
        results[ft] = (marker_before, reply)
    except Exception as e:
        results[ft] = (marker_before, f"ERR:{e}")
    time.sleep(0.08)

dur = time.time() - start_epoch
print(f"[narrow] fired 256 probes over {dur:.1f}s")
time.sleep(1.5)

out = subprocess.check_output(
    ["/usr/bin/log", "show",
     "--last", f"{int(dur+30)}s",
     "--predicate", 'process == "rapportd"',
     "--info", "--debug", "--style", "compact"],
    text=True, errors="replace",
)

# Find interesting lines and attribute to nearest-frame-type by timestamp
import re
lines = out.splitlines()
for line in lines:
    if any(s in line for s in ["PairVerify", "PairStart", "TLV ", "Public Key",
                                "Ignoring unhandled", "parse", "Parse", "PairSession",
                                "Receive failed", "Server error", "kTypeErr",
                                "kSizeErr", "kFormatErr", "kValueErr"]):
        # Extract timestamp (HH:MM:SS.fff)
        m = re.match(r"(\d{4}-\d{2}-\d{2}) (\d{2}):(\d{2}):(\d{2})\.(\d+)", line)
        if m:
            h, mn, s2, us = int(m.group(2)), int(m.group(3)), int(m.group(4)), m.group(5)
            # compute epoch approx
            t_line = time.mktime(time.strptime(f"{m.group(1)} {h:02d}:{mn:02d}:{s2:02d}", "%Y-%m-%d %H:%M:%S")) + float("0."+us)
            # find nearest frame type
            best_ft, best_delta = None, 1e9
            for ft, (tb, _) in results.items():
                d = t_line - tb
                if 0.0 <= d <= 0.5 and d < best_delta:
                    best_delta = d; best_ft = ft
            print(f"  [ftype=0x{best_ft:02x if best_ft is not None else 0:02x}] {line[-140:]}")
