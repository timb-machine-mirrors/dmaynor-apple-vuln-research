#!/usr/bin/env python3
"""Focused scan 0x60..0xFF with M1 body. Writes markers incrementally."""
import os, socket, subprocess, sys, time

def tlv(t, v):
    return bytes([t, len(v)]) + v

body = tlv(0x06, b"\x01") + tlv(0x03, os.urandom(32)) + tlv(0x19, b"\x01")

with open("/tmp/scan_high_markers.txt", "w") as f:
    f.write(f"start,{time.time()}\n"); f.flush()
    for ft in range(0x60, 0x100):
        t0 = time.time()
        try:
            s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            s.settimeout(0.5)
            s.connect(("127.0.0.1", 49152))
            s.recv(4)
            n = len(body)
            hdr = bytes([ft, (n>>16)&0xff, (n>>8)&0xff, n&0xff])
            s.sendall(hdr + body)
            time.sleep(0.15)
            try: reply = s.recv(1024)
            except socket.timeout: reply = b""
            s.close()
        except Exception as e:
            reply = f"ERR:{e}".encode()
        f.write(f"ftype,0x{ft:02x},{t0:.6f}\n"); f.flush()
        time.sleep(0.05)
    f.write(f"end,{time.time()}\n"); f.flush()

print("scan done")
time.sleep(2.0)
out = subprocess.check_output(
    ["/usr/bin/log", "show", "--last", "200s",
     "--predicate", 'process == "rapportd"',
     "--info", "--debug", "--style", "compact"],
    text=True, errors="replace",
)
with open("/tmp/scan_high_rapportd.log", "w") as f:
    f.write(out)
print(f"log saved ({len(out)} bytes)")
