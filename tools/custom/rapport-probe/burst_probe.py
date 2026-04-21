#!/usr/bin/env python3
"""Fire N rapid-fire probes to test if PairSetup/PairVerify dispatch is
frame-type dependent or burst/timing dependent."""
import os, socket, subprocess, sys, time

body = bytes([0x06, 0x01, 0x01, 0x03, 0x20]) + os.urandom(32) + bytes([0x19, 0x01, 0x01])
assert len(body) == 40

def send(ftype: int):
    t = time.time()
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        s.settimeout(1.0)
        s.connect(("127.0.0.1", 49152))
        s.recv(4)
        n = len(body)
        hdr = bytes([ftype, (n>>16)&0xff, (n>>8)&0xff, n&0xff])
        s.sendall(hdr + body)
        time.sleep(0.08)
        s.close()
    except Exception as e:
        pass
    return t

ftype = int(sys.argv[1], 0) if len(sys.argv) > 1 else 0xFF
count = int(sys.argv[2]) if len(sys.argv) > 2 else 10

t0 = time.time()
for i in range(count):
    send(ftype)
    time.sleep(0.02)
dur = time.time() - t0
print(f"[burst] fired {count}x frame type 0x{ftype:02x} in {dur:.2f}s")

time.sleep(1.5)
out = subprocess.check_output(
    ["/usr/bin/log", "show",
     "--last", f"{int(dur + 20)}s",
     "--predicate", 'process == "rapportd"',
     "--info", "--debug", "--style", "compact"],
    text=True, errors="replace",
)
for line in out.splitlines():
    if any(s in line for s in ["PairSetup", "PairVerify", "kTypeErr", "Ignoring unhandled",
                                "Bad Pair"]):
        print("  ", line[-160:])
