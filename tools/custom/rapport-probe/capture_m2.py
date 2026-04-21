#!/usr/bin/env python3
"""Capture and decode one pre-trust PairVerify M2 response from rapportd.

Sends the minimal OPACK-wrapped M1 (variant `pd_key` from pairverify_fuzz)
and dumps the raw M2 reply with full OPACK + TLV8 decode.

SAFETY: 127.0.0.1 only.
"""
from __future__ import annotations
import os
import socket
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from opack import enc as opack_enc


def tlv(t: int, v: bytes) -> bytes:
    out = bytearray()
    i = 0
    while i < len(v) or (i == 0 and len(v) == 0):
        chunk = v[i:i + 0xFF]
        out.append(t & 0xFF); out.append(len(chunk)); out.extend(chunk)
        i += len(chunk)
        if len(chunk) == 0 or len(chunk) < 0xFF:
            break
    return bytes(out)


def valid_m1_tlv8(pk: bytes) -> bytes:
    return tlv(0x06, b"\x01") + tlv(0x03, pk) + tlv(0x19, b"\x01")


def opack_dict_decode(buf: bytes, off: int = 0, depth: int = 0):
    """Tiny OPACK decoder for M2 unwrapping."""
    t = buf[off]; off += 1
    pad = "  " * depth
    if 0xE0 <= t <= 0xEE:
        n = t - 0xE0
        d = {}
        for _ in range(n):
            k, off = opack_dict_decode(buf, off, depth + 1)
            v, off = opack_dict_decode(buf, off, depth + 1)
            d[k] = v
        return d, off
    if 0x40 <= t <= 0x60:
        n = t - 0x40
        s = buf[off:off + n].decode("utf-8")
        return s, off + n
    if t == 0x61:
        n = buf[off]; off += 1
        return buf[off:off + n].decode("utf-8"), off + n
    if 0x70 <= t <= 0x90:
        n = t - 0x70
        return buf[off:off + n], off + n
    if t == 0x91:
        n = buf[off]; off += 1
        return buf[off:off + n], off + n
    if t == 0x92:
        import struct
        n, = struct.unpack("<H", buf[off:off + 2])
        return buf[off + 2:off + 2 + n], off + 2 + n
    if t == 0x93:
        import struct
        n, = struct.unpack("<I", buf[off:off + 4])
        return buf[off + 4:off + 4 + n], off + 4 + n
    if t == 0x01: return True, off
    if t == 0x02: return False, off
    if t == 0x03: return None, off
    if 0x08 <= t <= 0x2F:
        return t - 0x08, off
    if t == 0x30:
        return buf[off], off + 1
    raise ValueError(f"opack type byte 0x{t:02x} at off={off-1} not handled")


def decode_tlv8(buf: bytes) -> list[tuple[int, bytes]]:
    """Return list of (type, concatenated_value) — HAP fragment aware."""
    items: list[list] = []  # [type, bytearray]
    i = 0
    while i + 2 <= len(buf):
        t = buf[i]; n = buf[i + 1]; i += 2
        if i + n > len(buf):
            raise ValueError(f"TLV len {n} exceeds remaining at off {i}")
        chunk = buf[i:i + n]; i += n
        if items and items[-1][0] == t and items[-1][2] == 0xFF:
            items[-1][1].extend(chunk)
            items[-1][2] = n  # update last chunk len
        else:
            items.append([t, bytearray(chunk), n])
    return [(t, bytes(v)) for t, v, _ in items]


HAP_PAIR_TYPE = {
    0x01: "Method", 0x02: "Identifier", 0x03: "Salt",
    0x04: "PublicKey", 0x05: "Proof", 0x06: "State",
    0x07: "Error", 0x08: "RetryDelay", 0x09: "Certificate",
    0x0A: "Signature", 0x0B: "Permissions", 0x0C: "FragmentData",
    0x0D: "FragmentLast", 0x10: "Separator",
    0x19: "AppFlags",  # Apple extension, maps vary
}


def main():
    pk_client = os.urandom(32)
    body = opack_enc({"_pd": valid_m1_tlv8(pk_client)})
    frame = bytes([0x05, 0, 0, len(body)]) + body
    print(f"Sending M1: len(frame)={len(frame)}, client_pk={pk_client.hex()}")

    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.settimeout(2.0)
    s.connect(("127.0.0.1", 49152))
    greet = s.recv(4)
    print(f"Server greet: {greet.hex()}")
    s.sendall(frame)
    time.sleep(0.4)
    try:
        reply = s.recv(65535)
    except socket.timeout:
        reply = b""
    s.close()

    if not reply:
        print("NO REPLY")
        return

    print(f"\n=== Raw reply ({len(reply)} bytes) ===")
    print(reply.hex())

    # Parse frame header
    ftype = reply[0]
    body_len = (reply[1] << 16) | (reply[2] << 8) | reply[3]
    body = reply[4:4 + body_len]
    print(f"\nftype=0x{ftype:02x}, body_len={body_len}")

    # Decode OPACK
    d, off = opack_dict_decode(body)
    print(f"OPACK dict: keys={list(d.keys())}")
    tlv8_blob = d["_pd"]
    print(f"  _pd: {len(tlv8_blob)} bytes TLV8")
    print(f"  _pd hex: {bytes(tlv8_blob).hex()}")

    # Decode TLV8
    items = decode_tlv8(bytes(tlv8_blob))
    print(f"\n=== M2 TLV8 items ({len(items)}) ===")
    for t, v in items:
        name = HAP_PAIR_TYPE.get(t, f"type_{t:02x}")
        if len(v) <= 32:
            print(f"  [{t:02x}] {name:12s} len={len(v):4d}: {v.hex()}")
        else:
            print(f"  [{t:02x}] {name:12s} len={len(v):4d}: {v[:16].hex()}...{v[-8:].hex()}")


if __name__ == "__main__":
    main()
