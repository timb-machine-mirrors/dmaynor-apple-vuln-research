#!/usr/bin/env python3
"""Characterize ftype 0x0A handler — it returns {'_sv': '715.2'} on 32KB probe.

Test matrix:
  - Empty body
  - Small body (16B)
  - Exact 16 KiB
  - Just-over 16 KiB (16385)
  - 32 KiB
  - 1 MiB
  - 16 MiB - 1
  - Empty OPACK
  - OPACK {}, {req:"ver"}, {req:"sysinfo"}, {req:"capabilities"}
Also, content-sensitivity test: same size, different bodies, same reply?
"""
from __future__ import annotations

import os
import socket
import struct
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from opack import enc as opack_enc  # noqa: E402


def u24(v: int) -> bytes:
    return bytes([(v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF])


def sendf(ft: int, body: bytes, hold: float = 0.4) -> bytes:
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.settimeout(3.0)
    s.connect(("127.0.0.1", 49152))
    s.recv(4)  # greet
    hdr = bytes([ft]) + u24(len(body))
    s.sendall(hdr + body)
    time.sleep(hold)
    try:
        reply = s.recv(0x10000)
    except socket.timeout:
        reply = b""
    s.close()
    return reply


def show(tag: str, reply: bytes) -> None:
    if not reply:
        print(f"  {tag:40s} -> NO REPLY")
        return
    if len(reply) < 4:
        print(f"  {tag:40s} -> short reply {reply.hex()}")
        return
    ft = reply[0]
    blen = (reply[1] << 16) | (reply[2] << 8) | reply[3]
    body = reply[4:4 + blen]
    extra = f"ft=0x{ft:02x} blen={blen}"
    print(f"  {tag:40s} -> {len(reply):4d}B  {extra}  body={body.hex()[:80]}")


def main() -> None:
    ft = 0x0A
    print(f"[ft=0x{ft:02x}] size cap characterization")
    for size in (0, 1, 16, 64, 256, 4096, 16383, 16384, 16385, 32768,
                 65536, 1024 * 1024):
        # Use zero-filled body of the size; rapportd parses or ignores
        body = b"A" * size
        reply = sendf(ft, body, hold=0.5)
        show(f"size={size}", reply)

    print(f"\n[ft=0x{ft:02x}] content sensitivity")
    probes = [
        ("empty", b""),
        ("zero-1", b"\x00"),
        ("opack-empty-dict", opack_enc({})),
        ("opack-req-ver", opack_enc({"_req": "ver"})),
        ("opack-req-sysinfo", opack_enc({"_req": "_systemInfo"})),
        ("opack-sv", opack_enc({"_sv": "0.0"})),
        ("opack-sv-probe", opack_enc({"_sv": "1"})),
        ("opack-req-ident", opack_enc({"_req": "_pairIdentity"})),
        ("opack-caps", opack_enc({"_req": "_capabilities"})),
        ("opack-getvar", opack_enc({"_req": "_getProp", "_key": "version"})),
        ("random-128", os.urandom(128)),
    ]
    for name, body in probes:
        reply = sendf(ft, body, hold=0.5)
        show(name, reply)

    print(f"\n[ft=0x{ft:02x}] oversize content (same OPACK-empty at large sizes)")
    for pad in (16 * 1024, 1 * 1024 * 1024, 16 * 1024 * 1024 - 100):
        body = opack_enc({"_req": "ver"}) + b"P" * pad
        reply = sendf(ft, body, hold=0.8)
        show(f"req-ver + pad={pad}", reply)

    print(f"\n[compare] neighboring ftypes 0x09..0x0C with small valid OPACK")
    for ft2 in (0x09, 0x0A, 0x0B, 0x0C, 0x11, 0x12):
        body = opack_enc({"_req": "ver"})
        reply = sendf(ft2, body, hold=0.5)
        show(f"ft=0x{ft2:02x} req=ver", reply)


if __name__ == "__main__":
    main()
