#!/usr/bin/env python3
"""Scan frame types 0x00..0xFF with a TLV8-shaped body; write marker per probe."""
import os, socket, subprocess, sys, time

def tlv(t, v):
    return bytes([t, len(v)]) + v

body = tlv(0x06, b"\x01") + tlv(0x03, os.urandom(32)) + tlv(0x19, b"\x01")

def probe(ft, body):
    t0 = time.time()
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        s.settimeout(0.8)
        s.connect(("127.0.0.1", 49152))
        s.recv(4)
        n = len(body)
        hdr = bytes([ft, (n>>16)&0xff, (n>>8)&0xff, n&0xff])
        s.sendall(hdr + body)
        time.sleep(0.10)
        try:
            reply = s.recv(1024)
        except socket.timeout:
            reply = b""
        s.close()
        return t0, reply
    except Exception as e:
        return t0, f"ERR:{e}".encode()

with open("/tmp/scan_markers.txt", "w") as f:
    f.write(f"start,{time.time()}\n")
    f.flush()
    for ft in range(0x100):
        t0, reply = probe(ft, body)
        f.write(f"ftype,0x{ft:02x},{t0:.6f},reply={reply.hex() if reply else 'none'}\n")
        f.flush()
        time.sleep(0.05)
    f.write(f"end,{time.time()}\n")
    f.flush()

print("scan done; markers in /tmp/scan_markers.txt")

# Wait for log to settle, then capture last 80s of rapportd log
time.sleep(1.5)
dur = int(time.time() - t0 + 80)
out = subprocess.check_output(
    ["/usr/bin/log", "show",
     "--last", "90s",
     "--predicate", 'process == "rapportd"',
     "--info", "--debug", "--style", "compact"],
    text=True, errors="replace",
)
with open("/tmp/scan_rapportd_log.txt", "w") as f:
    f.write(out)
print(f"log saved to /tmp/scan_rapportd_log.txt ({len(out)} bytes)")
