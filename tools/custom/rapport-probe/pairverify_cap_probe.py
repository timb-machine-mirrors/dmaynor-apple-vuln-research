#!/usr/bin/env python3
"""Binary-search the PairVerify body-size cap that triggers RPAutoBugCapture
type 5 (context receivePairVerifyHeader).

Sends ftype 0x05 with valid OPACK-wrapped M1 plus padding, observing
replies. A valid M1 returns a 131B M2; an oversize M1 returns nothing and
logs 'Received message of size … > max size (capacity reached)'-style
errors. Finds the exact byte boundary.
"""
from __future__ import annotations

import os
import socket
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from opack import enc as opack_enc  # noqa: E402


def tlv(t: int, v: bytes) -> bytes:
    out = bytearray()
    i = 0
    while i < len(v) or (i == 0 and len(v) == 0):
        chunk = v[i:i + 0xFF]
        out.append(t & 0xFF)
        out.append(len(chunk))
        out.extend(chunk)
        i += len(chunk)
        if len(chunk) == 0 or len(chunk) < 0xFF:
            break
    return bytes(out)


def valid_m1(pk: bytes) -> bytes:
    return tlv(0x06, b"\x01") + tlv(0x03, pk) + tlv(0x19, b"\x01")


def u24(v: int) -> bytes:
    return bytes([(v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF])


def probe(size: int, pk: bytes) -> tuple[bool, int]:
    """Returns (got_reply, reply_len)."""
    # Put valid M1 inside OPACK dict; pad with a second key of any bytes
    tlv8 = valid_m1(pk)
    pad_bytes = b"Q" * max(0, size - 400)
    body = opack_enc({"_pd": tlv8, "_pad": pad_bytes})
    # Trim/extend to exact target size by padding _pad more if under
    while len(body) < size:
        pad_bytes += b"Q"
        body = opack_enc({"_pd": tlv8, "_pad": pad_bytes})
    # If body slightly over size, accept it as-is — we just want to chart
    hdr = bytes([0x05]) + u24(len(body))
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.settimeout(3.0)
    try:
        s.connect(("127.0.0.1", 49152))
        s.recv(4)  # greet
        s.sendall(hdr + body)
        time.sleep(0.5)
        try:
            reply = s.recv(0x10000)
        except socket.timeout:
            reply = b""
        return (bool(reply), len(reply))
    finally:
        s.close()


def main() -> None:
    pk = os.urandom(32)
    # Coarse scan
    print("[coarse] probe sizes")
    prev = None
    for size in (50, 100, 500, 1000, 2000, 4000, 6000, 8000, 10000,
                 12000, 14000, 15000, 15500, 16000, 16200, 16300,
                 16384, 16385, 16400, 16500, 17000, 20000, 32000,
                 64000, 100000):
        got, rl = probe(size, pk)
        print(f"  size={size:7d} reply={'YES' if got else 'NO '} ({rl}B)")
        if prev is not None and prev != got:
            print(f"    -- TRANSITION between previous and {size} --")
        prev = got

    print("\n[sweep] binary-search around observed transition")
    # Binary search 8000-20000
    lo, hi = 8000, 20000
    while hi - lo > 16:
        mid = (lo + hi) // 2
        got, _ = probe(mid, pk)
        print(f"  size={mid:7d} reply={'YES' if got else 'NO '}")
        if got:
            lo = mid
        else:
            hi = mid
    print(f"\nCap between {lo} and {hi} (inclusive/exclusive)")


if __name__ == "__main__":
    main()
