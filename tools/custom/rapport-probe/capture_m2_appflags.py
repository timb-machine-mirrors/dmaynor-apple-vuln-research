#!/usr/bin/env python3
"""Compare PairVerify M2 responses across AppFlags values.

Iteration 2 observed that setting AppFlags=0x00 / 0x02 / 0x80 produces a
larger M2 proof (120 bytes ciphertext vs 85 bytes default). This probe
captures both responses and dumps their TLV8 structure for comparison.

SAFETY: 127.0.0.1 only.
"""
from __future__ import annotations
import os
import socket
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from opack import enc as opack_enc
from capture_m2 import opack_dict_decode, decode_tlv8, HAP_PAIR_TYPE


def tlv(t: int, v: bytes) -> bytes:
    return bytes([t, len(v)]) + v


def make_m1(app_flags: int) -> bytes:
    pk = os.urandom(32)
    blob = tlv(0x06, b"\x01") + tlv(0x03, pk) + tlv(0x19, bytes([app_flags]))
    body = opack_enc({"_pd": blob})
    return bytes([0x05, 0, 0, len(body)]) + body, pk


def send_get_reply(frame: bytes) -> bytes:
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.settimeout(2.0)
    s.connect(("127.0.0.1", 49152))
    s.recv(4)
    s.sendall(frame)
    time.sleep(0.4)
    try:
        r = s.recv(65535)
    except socket.timeout:
        r = b""
    s.close()
    return r


def decode_reply(reply: bytes, label: str):
    print(f"\n=== {label} === ({len(reply)}B total)")
    body_len = (reply[1] << 16) | (reply[2] << 8) | reply[3]
    body = reply[4:4 + body_len]
    d, _ = opack_dict_decode(body)
    tlv8 = bytes(d["_pd"])
    print(f"  _pd TLV8: {len(tlv8)} bytes: {tlv8.hex()}")
    items = decode_tlv8(tlv8)
    for t, v in items:
        name = HAP_PAIR_TYPE.get(t, f"type_{t:02x}")
        tag = ""
        if t == 0x05:
            # last 16 bytes = Poly1305 tag
            ct = v[:-16]
            tag = f" (ciphertext={len(ct)}B + 16B Poly1305 tag)"
        if len(v) <= 32:
            print(f"    [{t:02x}] {name:12s} len={len(v):4d}: {v.hex()}{tag}")
        else:
            print(f"    [{t:02x}] {name:12s} len={len(v):4d}: {v[:16].hex()}...{v[-8:].hex()}{tag}")


def main():
    for af in [0x01, 0x00, 0x02, 0x80, 0x03, 0xFF, 0x7F]:
        frame, pk = make_m1(af)
        reply = send_get_reply(frame)
        if reply:
            decode_reply(reply, f"AppFlags=0x{af:02x}")
        else:
            print(f"\n=== AppFlags=0x{af:02x} === NO REPLY")
        time.sleep(0.15)


if __name__ == "__main__":
    main()
