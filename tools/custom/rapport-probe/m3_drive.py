#!/usr/bin/env python3
"""Phase 5.3b: PairVerify M3 drive-through from unauthenticated peer.

After the attacker completes M1 with a chosen X25519 pair and decrypts M2
(see decrypt_m2.py), they hold the derived HAP session key. Can they drive
the state machine one step further by sending a crafted M3?

M3 (per HAP spec):
  plaintext = TLV8(
    0x01 Identifier = client_pairing_id (UTF-8)
    0x0A Signature  = Ed25519_sign(client_long_term_sk,
                                   client_pk || client_id || server_pk)
  )
  ciphertext = ChaCha20-Poly1305(key=session_key,
                                  nonce="\\x00\\x00\\x00\\x00PV-Msg03",
                                  aad=b"",
                                  msg=plaintext)
  body_tlv = TLV8(0x06 State=3) + TLV8(0x05 EncryptedData=ciphertext)
  frame    = 0x05 || len24 || opack({"_pd": body_tlv})

The attacker does NOT have a valid long-term pairing identity with the
server, so the signature will fail verification. Three questions:

  (a) Does rapportd call the M3 handler at all, or short-circuit before?
  (b) Does the server's signature-verification error response carry any
      new information (known peer list, policy hints, timing)?
  (c) Any new log markers / RPAutoBugCapture types fire on M3?

Additional probes:
  - Empty Identifier TLV
  - Identifier with injected control chars / NUL bytes
  - Identifier = legitimate peer we already saw ('129D64FE-...') if any
  - Oversize ciphertext (truncated / extra bytes past Poly1305)
  - Wrong nonce (PV-Msg02 reused) - does rapportd notice?

SAFETY: 127.0.0.1 only. Single connection per probe, sequential.
"""
from __future__ import annotations
import os
import socket
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from opack import enc as opack_enc
from capture_m2 import opack_dict_decode, decode_tlv8, HAP_PAIR_TYPE

from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric.x25519 import (
    X25519PrivateKey, X25519PublicKey,
)
from cryptography.hazmat.primitives.asymmetric.ed25519 import (
    Ed25519PrivateKey,
)
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.hazmat.primitives.serialization import Encoding, PublicFormat


HAP_SALT = b"Pair-Verify-Encrypt-Salt"
HAP_INFO = b"Pair-Verify-Encrypt-Info"
NONCE_M2 = b"\x00\x00\x00\x00" + b"PV-Msg02"
NONCE_M3 = b"\x00\x00\x00\x00" + b"PV-Msg03"


def tlv(t: int, v: bytes) -> bytes:
    out = bytearray()
    if len(v) == 0:
        return bytes([t, 0])
    i = 0
    while i < len(v):
        chunk = v[i:i + 0xFF]
        out.append(t & 0xFF); out.append(len(chunk)); out.extend(chunk)
        i += len(chunk)
    return bytes(out)


def open_conn(timeout: float = 2.0) -> socket.socket:
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.settimeout(timeout)
    s.connect(("127.0.0.1", 49152))
    s.recv(4)
    return s


def send_frame(s: socket.socket, body: bytes, ftype: int = 0x05) -> bytes:
    frame = bytes([ftype, 0, 0, len(body)]) + body
    s.sendall(frame)
    time.sleep(0.3)
    try:
        return s.recv(65535)
    except socket.timeout:
        return b""


def parse_m2(reply: bytes) -> dict:
    body_len = (reply[1] << 16) | (reply[2] << 8) | reply[3]
    body = reply[4:4 + body_len]
    d, _ = opack_dict_decode(body)
    tlv8 = bytes(d["_pd"])
    items = decode_tlv8(tlv8)
    out = {}
    for t, v in items:
        if t == 0x03: out["server_pk"] = v
        elif t == 0x05: out["proof"] = v
        elif t == 0x06: out["state"] = v
        elif t == 0x07: out["error"] = v
    return out


def derive_key(client_sk: X25519PrivateKey, server_pk_raw: bytes) -> bytes:
    shared = client_sk.exchange(X25519PublicKey.from_public_bytes(server_pk_raw))
    return HKDF(
        algorithm=hashes.SHA512(), length=32, salt=HAP_SALT, info=HAP_INFO,
    ).derive(shared)


def make_m3(
    key: bytes,
    client_id: bytes,
    signature: bytes,
    *,
    nonce: bytes = NONCE_M3,
    state_val: bytes = b"\x03",
    ct_mutator=None,
) -> bytes:
    pt = tlv(0x01, client_id) + tlv(0x0A, signature)
    ct = ChaCha20Poly1305(key).encrypt(nonce, pt, None)
    if ct_mutator:
        ct = ct_mutator(ct)
    inner = tlv(0x06, state_val) + tlv(0x05, ct)
    return opack_enc({"_pd": inner})


def decode_reply(reply: bytes, label: str):
    if not reply:
        print(f"[{label}] no reply (timeout)")
        return
    print(f"[{label}] reply {len(reply)}B: {reply[:64].hex()}…")
    try:
        body_len = (reply[1] << 16) | (reply[2] << 8) | reply[3]
        body = reply[4:4 + body_len]
        d, _ = opack_dict_decode(body)
        tlv8 = bytes(d["_pd"]) if "_pd" in d else b""
        items = decode_tlv8(tlv8)
        for t, v in items:
            name = HAP_PAIR_TYPE.get(t, f"type_{t:02x}")
            if len(v) <= 32:
                print(f"    [{t:02x}] {name:12s} len={len(v):4d}: {v.hex()}")
            else:
                print(f"    [{t:02x}] {name:12s} len={len(v):4d}: {v[:16].hex()}…{v[-4:].hex()}")
    except Exception as e:
        print(f"    decode error: {e!r}")


def probe(label: str, app_flags: int, build_m3):
    client_sk = X25519PrivateKey.generate()
    client_pk = client_sk.public_key().public_bytes(Encoding.Raw, PublicFormat.Raw)
    m1_tlv = tlv(0x06, b"\x01") + tlv(0x03, client_pk) + tlv(0x19, bytes([app_flags]))
    m1_body = opack_enc({"_pd": m1_tlv})

    s = open_conn()
    reply = send_frame(s, m1_body)
    if not reply:
        print(f"[{label}] no M2; aborting")
        s.close()
        return
    m2 = parse_m2(reply)
    if "server_pk" not in m2 or "proof" not in m2:
        print(f"[{label}] malformed M2; aborting")
        s.close()
        return
    key = derive_key(client_sk, m2["server_pk"])

    # Build caller-specified M3 and send on the same connection
    m3_body = build_m3(key, client_pk, m2["server_pk"])
    reply3 = send_frame(s, m3_body)
    decode_reply(reply3, label)
    s.close()


def build_valid_m3_wrong_key(client_id: str):
    """Send structurally valid M3 with Ed25519 signature from a random key."""
    def _b(key, client_pk, server_pk):
        ed = Ed25519PrivateKey.generate()
        msg = client_pk + client_id.encode() + server_pk
        sig = ed.sign(msg)
        return make_m3(key, client_id.encode(), sig)
    return _b


def build_m3_empty_id():
    def _b(key, client_pk, server_pk):
        ed = Ed25519PrivateKey.generate()
        sig = ed.sign(client_pk + b"" + server_pk)
        return make_m3(key, b"", sig)
    return _b


def build_m3_nul_id():
    def _b(key, client_pk, server_pk):
        cid = b"\x00" * 36
        ed = Ed25519PrivateKey.generate()
        sig = ed.sign(client_pk + cid + server_pk)
        return make_m3(key, cid, sig)
    return _b


def build_m3_huge_id(n: int):
    def _b(key, client_pk, server_pk):
        cid = os.urandom(n)
        ed = Ed25519PrivateKey.generate()
        sig = ed.sign(client_pk + cid + server_pk)
        return make_m3(key, cid, sig)
    return _b


def build_m3_wrong_nonce(client_id: str):
    def _b(key, client_pk, server_pk):
        ed = Ed25519PrivateKey.generate()
        sig = ed.sign(client_pk + client_id.encode() + server_pk)
        return make_m3(key, client_id.encode(), sig, nonce=NONCE_M2)
    return _b


def build_m3_wrong_state(state_val: int, client_id: str):
    def _b(key, client_pk, server_pk):
        ed = Ed25519PrivateKey.generate()
        sig = ed.sign(client_pk + client_id.encode() + server_pk)
        return make_m3(key, client_id.encode(), sig, state_val=bytes([state_val]))
    return _b


def build_m3_trunc_ct(client_id: str):
    def _b(key, client_pk, server_pk):
        ed = Ed25519PrivateKey.generate()
        sig = ed.sign(client_pk + client_id.encode() + server_pk)
        return make_m3(key, client_id.encode(), sig,
                       ct_mutator=lambda ct: ct[:-1])
    return _b


def build_m3_extended_ct(client_id: str):
    def _b(key, client_pk, server_pk):
        ed = Ed25519PrivateKey.generate()
        sig = ed.sign(client_pk + client_id.encode() + server_pk)
        return make_m3(key, client_id.encode(), sig,
                       ct_mutator=lambda ct: ct + os.urandom(32))
    return _b


def main():
    probes = [
        ("random-uuid-id",       build_valid_m3_wrong_key("11111111-2222-3333-4444-555555555555")),
        ("empty-id",             build_m3_empty_id()),
        ("36-byte-nul-id",       build_m3_nul_id()),
        ("1kb-id",               build_m3_huge_id(1024)),
        ("8kb-id",               build_m3_huge_id(8192)),
        ("known-peer-id",        build_valid_m3_wrong_key("129D64FE-9F17-48F2-B368-3C36BB3D9730")),
        ("self-id",              build_valid_m3_wrong_key("B98F1013-8C4A-43FD-8AFF-31935E2E026E")),
        ("reused-nonce",         build_m3_wrong_nonce("11111111-2222-3333-4444-555555555555")),
        ("wrong-state-2",        build_m3_wrong_state(2, "11111111-2222-3333-4444-555555555555")),
        ("wrong-state-5",        build_m3_wrong_state(5, "11111111-2222-3333-4444-555555555555")),
        ("trunc-ct",             build_m3_trunc_ct("11111111-2222-3333-4444-555555555555")),
        ("extended-ct",          build_m3_extended_ct("11111111-2222-3333-4444-555555555555")),
    ]
    # Use AppFlags=0x00 so identity disclosure in M2 is active (some
    # code paths may only fire in legacy mode)
    for name, build in probes:
        print(f"\n=== probe: {name} ===")
        try:
            probe(name, app_flags=0x00, build_m3=build)
        except Exception as e:
            print(f"    probe exception: {e!r}")
        time.sleep(0.2)


if __name__ == "__main__":
    main()
