#!/usr/bin/env python3
"""
rapport_probe — active recon tool for the rapportd CompanionLink TCP
listener on port 49152. Demonstrates:
  - Empty-connection greeting capture (server sends 01 00 00 00 on accept)
  - 3-byte frame header enumeration (type u8 | length u16 BE | payload)
  - Frame-type → name mapping (harvested from rapportd log stream)

Usage:
    python3 rapport_probe.py greet           # dump greeting bytes
    python3 rapport_probe.py enum [port]     # fire frame types 0x00..0xFF,
                                             # read rapportd log for names
    python3 rapport_probe.py send TYPE LEN   # send single frame, wait, show log

DO NOT run against peers that aren't yours. 127.0.0.1 only.
"""
from __future__ import annotations
import socket
import struct
import subprocess
import sys
import time
from pathlib import Path


def connect_localhost(port: int = 49152, timeout: float = 5.0) -> socket.socket:
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.settimeout(timeout)
    s.connect(("127.0.0.1", port))
    return s


def greet(port: int = 49152) -> bytes:
    s = connect_localhost(port)
    data = s.recv(16)
    s.close()
    return data


def send_single_frame(ftype: int, flen: int = 0, payload: bytes = b"",
                      port: int = 49152, hold_secs: float = 3.0) -> None:
    s = connect_localhost(port)
    g = s.recv(4)
    print(f"[greet] {g.hex()}")
    # 3-byte header: type u8 | length u16 BE, then payload
    header = bytes([ftype & 0xFF]) + struct.pack(">H", flen & 0xFFFF)
    s.sendall(header + payload[:flen])
    print(f"[send ] type=0x{ftype:02x} len={flen} payload={len(payload[:flen])}B")
    time.sleep(hold_secs)
    try:
        reply = s.recv(4096)
        if reply:
            print(f"[recv ] {reply.hex()[:160]} ({len(reply)}B)")
    except socket.timeout:
        print("[recv ] none")
    s.close()


def enum_frame_types(port: int = 49152, start: int = 0, end: int = 0x100,
                     hold_secs: float = 3.0) -> dict[int, str]:
    """
    Fire frames for each byte 0x00..0xFF (one per connection), then query the
    rapportd log for `Ignoring unhandled frame 0xXX (NAME)` and map.
    """
    t0 = time.time()
    for ftype in range(start, end):
        try:
            s = connect_localhost(port, timeout=2.0)
            s.recv(4)                       # eat greeting
            s.sendall(bytes([ftype, 0x00, 0x00]))
            time.sleep(0.15)                # let framer dispatch
            s.close()
        except Exception as e:
            print(f"type 0x{ftype:02x}: {e}", file=sys.stderr)
        time.sleep(0.05)
    dur = time.time() - t0
    print(f"[enum ] fired {end - start} probes in {dur:.1f}s — scraping log")
    time.sleep(1.0)
    # Pull recent rapportd log and extract frame-type → name
    out = subprocess.check_output(
        [
            "/usr/bin/log", "show",
            "--last", f"{int(dur + 30)}s",
            "--predicate", 'process == "rapportd"',
            "--info", "--style", "compact",
        ],
        text=True,
    )
    mapping: dict[int, str] = {}
    import re
    pat = re.compile(r"unhandled frame 0x([0-9a-f]{2}) \(([^)]+)\)")
    for m in pat.finditer(out):
        ft = int(m.group(1), 16)
        name = m.group(2)
        mapping[ft] = name
    return mapping


def main() -> None:
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)
    cmd = sys.argv[1]
    if cmd == "greet":
        print(greet().hex())
    elif cmd == "enum":
        port = int(sys.argv[2]) if len(sys.argv) > 2 else 49152
        mapping = enum_frame_types(port=port)
        for ft, name in sorted(mapping.items()):
            print(f"0x{ft:02x}\t{name}")
    elif cmd == "send":
        ftype = int(sys.argv[2], 0)
        flen = int(sys.argv[3], 0) if len(sys.argv) > 3 else 0
        send_single_frame(ftype, flen)
    else:
        print(__doc__)
        sys.exit(2)


if __name__ == "__main__":
    main()
