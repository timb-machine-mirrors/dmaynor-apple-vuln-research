#!/usr/bin/env python3
"""Minimal OPACK encoder — enough to build PairVerify wrapper dicts.

OPACK (Apple's Optimized PACKage) is a binary typed serialization.
This module implements the encoder subset needed to wrap HAP TLV8 into
a PairVerify request object, inferred from public RE work
(q3k HomeKit, bazad CompanionLink, Openhaps).

Type bytes (partial, for encoder):
  0x01 = True
  0x02 = False
  0x03 = nil/null
  0x06 = NSDate (double seconds since 2001-01-01)
  0x07 = UUID (16 bytes)
  0x08..0x2F = small packed int (value = byte - 0x08, i.e. 0x08=0, 0x2F=39)
  0x30 = int8 (1 byte BE)
  0x31 = int16 (2 bytes BE)
  0x32 = int32 (4 bytes BE)
  0x33 = int64 (8 bytes BE)
  0x35 = float32
  0x36 = double
  0x40..0x60 = string, length = (byte - 0x40), utf8 follows
  0x61 = string, 1-byte len, utf8
  0x62 = string, 2-byte LE len, utf8
  0x63 = string, 4-byte LE len, utf8
  0x70..0x90 = data, length = (byte - 0x70)
  0x91 = data, 1-byte len
  0x92 = data, 2-byte LE len
  0x93 = data, 4-byte LE len
  0xD0..0xDE = dict of known size (0..14 entries, pairs follow)
  0xDF = dict with terminator (0x03)
  0xE0..0xEE = array of known size
  0xEF = array with terminator

NOTE: exact constants vary by OPACK version. These are from macOS 12+
CoreUtils OPACK. If the decoder on macOS 26 disagrees, adjust and retry.
"""
from __future__ import annotations
import struct
import uuid


def enc(v) -> bytes:
    if v is True:
        return b"\x01"
    if v is False:
        return b"\x02"
    if v is None:
        return b"\x03"
    if isinstance(v, uuid.UUID):
        return b"\x05" + v.bytes
    if isinstance(v, int):
        if 0 <= v <= 39:
            return bytes([0x08 + v])
        if -128 <= v <= 127:
            return b"\x30" + struct.pack(">b", v)
        if -32768 <= v <= 32767:
            return b"\x31" + struct.pack(">h", v)
        if -2**31 <= v <= 2**31 - 1:
            return b"\x32" + struct.pack(">i", v)
        return b"\x33" + struct.pack(">q", v)
    if isinstance(v, float):
        return b"\x36" + struct.pack(">d", v)
    if isinstance(v, str):
        b = v.encode("utf-8")
        n = len(b)
        if n <= 0x20:
            return bytes([0x40 + n]) + b
        if n <= 0xFF:
            return bytes([0x61, n]) + b
        if n <= 0xFFFF:
            return b"\x62" + struct.pack("<H", n) + b
        return b"\x63" + struct.pack("<I", n) + b
    if isinstance(v, (bytes, bytearray)):
        n = len(v)
        if n <= 0x20:
            return bytes([0x70 + n]) + bytes(v)
        if n <= 0xFF:
            return b"\x91" + bytes([n]) + bytes(v)
        if n <= 0xFFFF:
            return b"\x92" + struct.pack("<H", n) + bytes(v)
        return b"\x93" + struct.pack("<I", n) + bytes(v)
    if isinstance(v, dict):
        if len(v) <= 0x0E:
            head = bytes([0xE0 + len(v)])
            body = b"".join(enc(k) + enc(val) for k, val in v.items())
            return head + body
        body = b"".join(enc(k) + enc(val) for k, val in v.items())
        return b"\xEF" + body + b"\x03"
    if isinstance(v, list):
        if len(v) <= 0x0E:
            head = bytes([0xD0 + len(v)])
            body = b"".join(enc(x) for x in v)
            return head + body
        body = b"".join(enc(x) for x in v)
        return b"\xDF" + body + b"\x03"
    raise TypeError(f"cannot OPACK-encode {type(v).__name__}")


if __name__ == "__main__":
    # smoke test
    print("empty dict:", enc({}).hex())
    print("{'a':1}:", enc({"a": 1}).hex())
    print("{'_i':'_pair','_x':b'tlv'}:", enc({"_i": "_pair", "_x": b"tlv"}).hex())
