#!/usr/bin/env python3
"""large_receive_probe — characterize LargeReceivePairVerify path.

From Phase 5.1 iteration 2 we know:
  * Frame type 0x05 with u24 length > ~16 KB is rejected at
    receivePairVerifyHeader with RPAutoBugCapture type 5.
  * The general "Large Frame" path handled 16 MiB of ftype 0x10 cleanly.
  * Binary has string "LargeReceivePairVerify" grouped with "LargeSend",
    "LargeReceive", "Stale-Client", "Assertion" — looks like an enum.

This tool explores four hypotheses for how LargeReceivePairVerify gets
reached:
  (A) A different frame-type byte near 0x05 (e.g. 0x08, 0x09, 0x0A)
      routes into the large path.
  (B) A multi-byte frame-type (e.g. 0x05 with a flag in the high byte)
      signals "large".
  (C) A different length-encoding: [u8 type = 0xFF?][u8][u64 length BE]
      = "Large Frame" wire format.
  (D) Repeated HAP TLV8 FragmentData/FragmentLast (types 0x0c/0x0d)
      accumulate a >16 KB cert chain across multiple ≤16 KB frames.

SAFETY: 127.0.0.1 only. Fires M1-shaped PairVerify bodies. rapportd
restarts cleanly on crash via KeepAlive.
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


def tlv(t: int, v: bytes) -> bytes:
    """HAP TLV8. Chunks value across 255-byte fragments."""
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


def valid_m1_tlv8(pk: bytes, appflags: bytes = b"\x01",
                  extras: bytes = b"") -> bytes:
    return tlv(0x06, b"\x01") + tlv(0x03, pk) + tlv(0x19, appflags) + extras


def u24(v: int) -> bytes:
    return bytes([(v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF])


def connect(port: int = 49152, timeout: float = 3.0) -> socket.socket:
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.settimeout(timeout)
    s.connect(("127.0.0.1", port))
    s.recv(4)  # eat greeting
    return s


def send_and_recv(frame: bytes, hold: float = 0.6) -> bytes:
    s = connect()
    s.sendall(frame)
    time.sleep(hold)
    try:
        return s.recv(0x10000)
    except socket.timeout:
        return b""
    finally:
        s.close()


def hypothesis_A_nearby_ftypes(pk: bytes) -> None:
    """Try ftypes 0x00..0x1F with an oversize OPACK/TLV8 PairVerify body."""
    print("[A] Sweep ftypes 0x00-0x1F with 32 KB PairVerify body")
    body = opack_enc({"_pd": valid_m1_tlv8(pk),
                      "_pad": b"A" * (32 * 1024)})
    for ft in range(0x00, 0x20):
        try:
            s = connect(timeout=2.0)
            hdr = bytes([ft]) + u24(len(body))
            s.sendall(hdr + body)
            time.sleep(0.25)
            try:
                reply = s.recv(65535)
            except socket.timeout:
                reply = b""
            s.close()
            tag = f"reply={len(reply)}B" if reply else "none"
            if reply:
                tag += f" first16={reply[:16].hex()}"
            print(f"  ft=0x{ft:02x} body={len(body)}  -> {tag}")
        except Exception as e:
            print(f"  ft=0x{ft:02x} ERROR {e}")


def hypothesis_A_single(ft: int, body_size: int, pk: bytes) -> None:
    body = opack_enc({"_pd": valid_m1_tlv8(pk),
                      "_pad": b"B" * max(0, body_size - 256)})
    hdr = bytes([ft]) + u24(len(body))
    reply = send_and_recv(hdr + body, hold=1.0)
    print(f"  ft=0x{ft:02x} size={len(body)} -> reply={len(reply)}B "
          f"{reply[:16].hex() if reply else ''}")


def hypothesis_C_large_frame(pk: bytes, length: int) -> None:
    """Try plausible Large Frame formats:
       * 12-byte header  [u8 type][u24 len=0xFFFFFF][u64 LargeLen BE]
         (the original u24 length saturates; peer then sends u64)
       * 10-byte header  [u8 type][u8 reserved][u64 LargeLen BE]
    """
    body = opack_enc({"_pd": valid_m1_tlv8(pk),
                      "_pad": b"C" * max(0, length - 256)})
    print(f"[C] large-frame style, body={len(body)}")

    # Variant C1 — u24=0xFFFFFF saturation, then u64 len
    frame = bytes([0x05]) + u24(0xFFFFFF) + struct.pack(">Q", len(body)) + body
    reply = send_and_recv(frame)
    print(f"  C1 sat+u64: reply={len(reply)}B {reply[:16].hex() if reply else ''}")

    # Variant C2 — leading 0xFF type, then u64
    frame = bytes([0xFF, 0x05]) + struct.pack(">Q", len(body)) + body
    reply = send_and_recv(frame)
    print(f"  C2 0xFF prefix: reply={len(reply)}B {reply[:16].hex() if reply else ''}")

    # Variant C3 — ftype 0x05 but u24 declared as exactly len (to see 16K cap hit log)
    frame = bytes([0x05]) + u24(len(body)) + body
    reply = send_and_recv(frame)
    print(f"  C3 raw: reply={len(reply)}B {reply[:16].hex() if reply else ''}")


def hypothesis_D_fragmented(pk: bytes, chunks: int = 256) -> None:
    """Send multiple valid M1 frames each <16 KB to test if PairVerifyServer
    accumulates cert state across them."""
    # HAP TLV8 Certificate = type 0x09. Try streaming a big cert across
    # multiple 0x05 frames. PairVerifyServer's TLV8 parser may accumulate
    # across frames (HAP spec allows fragmentation by repeating same type).
    print(f"[D] fragmented certs, chunks={chunks} x 4KB each")
    cert_chunk = b"D" * 0x0FFF  # 4 KiB − 1 payload per TLV
    s = connect(timeout=10.0)
    for i in range(chunks):
        body = opack_enc({"_pd": tlv(0x06, b"\x01") +
                          tlv(0x03, pk) +
                          tlv(0x09, cert_chunk) +
                          tlv(0x19, b"\x01")})
        hdr = bytes([0x05]) + u24(len(body))
        s.sendall(hdr + body)
        if i % 16 == 0:
            time.sleep(0.02)
    time.sleep(1.5)
    try:
        reply = s.recv(0x10000)
    except socket.timeout:
        reply = b""
    s.close()
    print(f"  streamed {chunks} chunks, reply={len(reply)}B "
          f"first={reply[:32].hex() if reply else ''}")


def main() -> None:
    pk = os.urandom(32)
    mode = sys.argv[1] if len(sys.argv) > 1 else "A"

    if mode == "A":
        hypothesis_A_nearby_ftypes(pk)
    elif mode == "A1":
        ft = int(sys.argv[2], 0)
        size = int(sys.argv[3])
        hypothesis_A_single(ft, size, pk)
    elif mode == "C":
        length = int(sys.argv[2]) if len(sys.argv) > 2 else 32 * 1024
        hypothesis_C_large_frame(pk, length)
    elif mode == "D":
        chunks = int(sys.argv[2]) if len(sys.argv) > 2 else 256
        hypothesis_D_fragmented(pk, chunks)
    else:
        print(f"unknown mode {mode}")


if __name__ == "__main__":
    main()
