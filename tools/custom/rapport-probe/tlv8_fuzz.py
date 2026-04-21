#!/usr/bin/env python3
"""
tlv8_fuzz — HAP TLV8 PairVerify M1 fuzzer for rapportd on 127.0.0.1:49152.

Builds CompanionLink frames (4-byte header: type u8 | len u24 BE) wrapping
HAP TLV8 PairVerify M1 bodies and mutates TLV8 parser paths.

HAP TLV8 encoding:
    [type u8][length u8][value ...]
    If length == 0xFF, a type==same-type follow-on TLV concatenates the value.

Relevant TLV types for Pair-Verify M1:
    0x03 = PublicKey    (32 bytes for X25519)
    0x05 = EncryptedData (not used in M1)
    0x06 = State        (0x01 for M1, 0x02 M2, 0x03 M3, 0x04 M4)
    0x19 = AppFlags     (0x01 observed)

Frame-type envelope: unknown for the pre-trust PairVerify path on the main
CompanionLink 49152 listener. We enumerate frame types with a
well-formed TLV8 M1 payload to find which byte routes to the TLV8 parser
(visible via 'TLV type 0x06 / 0x03' log decoding, or state transition).

SAFETY: 127.0.0.1 only.
"""
from __future__ import annotations
import argparse
import os
import socket
import struct
import subprocess
import sys
import time
from dataclasses import dataclass, field
from typing import Callable


# ---------- TLV8 builders ----------

TLV_METHOD     = 0x00
TLV_IDENTIFIER = 0x01
TLV_SALT       = 0x02
TLV_PUBLIC_KEY = 0x03
TLV_PROOF      = 0x04
TLV_ENCRYPTED  = 0x05
TLV_STATE      = 0x06
TLV_ERROR      = 0x07
TLV_RETRY      = 0x08
TLV_CERT       = 0x09
TLV_SIG        = 0x0A
TLV_PERM       = 0x0B
TLV_FRAGDATA   = 0x0C
TLV_FRAGLAST   = 0x0D
TLV_SEPARATOR  = 0xFF
TLV_APPFLAGS   = 0x19


def tlv(t: int, v: bytes) -> bytes:
    """Encode one TLV item, fragmenting across 0xFF-byte runs per HAP spec."""
    out = bytearray()
    i = 0
    while i < len(v) or (i == 0 and len(v) == 0):
        chunk = v[i:i + 0xFF]
        out.append(t & 0xFF)
        out.append(len(chunk))
        out.extend(chunk)
        i += len(chunk)
        if len(chunk) == 0:
            break
        if len(chunk) < 0xFF:
            break
    return bytes(out)


def valid_m1(pubkey: bytes | None = None, app_flags: int = 0x01) -> bytes:
    """Well-formed M1: State=1 + PublicKey(32B) + AppFlags=1."""
    if pubkey is None:
        pubkey = os.urandom(32)
    assert len(pubkey) == 32, f"pubkey must be 32 bytes (got {len(pubkey)})"
    return tlv(TLV_STATE, b"\x01") + tlv(TLV_PUBLIC_KEY, pubkey) + tlv(TLV_APPFLAGS, bytes([app_flags]))


# ---------- mutation catalogue ----------

@dataclass
class Mutation:
    name: str
    body: bytes
    notes: str = ""


def mutations() -> list[Mutation]:
    muts: list[Mutation] = []
    # --- baseline ---
    muts.append(Mutation("valid_m1", valid_m1(), "well-formed M1 baseline"))

    # --- State (0x06) tamper ---
    muts.append(Mutation("state_M2", tlv(TLV_STATE, b"\x02") + tlv(TLV_PUBLIC_KEY, os.urandom(32)) + tlv(TLV_APPFLAGS, b"\x01"), "State=2 (expect M1)"))
    muts.append(Mutation("state_M3", tlv(TLV_STATE, b"\x03") + tlv(TLV_PUBLIC_KEY, os.urandom(32)) + tlv(TLV_APPFLAGS, b"\x01"), "State=3 (expect M1)"))
    muts.append(Mutation("state_0xff", tlv(TLV_STATE, b"\xff") + tlv(TLV_PUBLIC_KEY, os.urandom(32)) + tlv(TLV_APPFLAGS, b"\x01"), "State=0xff"))
    muts.append(Mutation("state_0", tlv(TLV_STATE, b"\x00") + tlv(TLV_PUBLIC_KEY, os.urandom(32)) + tlv(TLV_APPFLAGS, b"\x01"), "State=0"))
    muts.append(Mutation("state_empty", tlv(TLV_STATE, b"") + tlv(TLV_PUBLIC_KEY, os.urandom(32)) + tlv(TLV_APPFLAGS, b"\x01"), "State with empty value"))
    muts.append(Mutation("state_oversize", tlv(TLV_STATE, b"\x01\x02\x03\x04\x05") + tlv(TLV_PUBLIC_KEY, os.urandom(32)) + tlv(TLV_APPFLAGS, b"\x01"), "State with 5-byte value"))

    # --- Duplicate State (HAP says last-wins; we stress this) ---
    muts.append(Mutation("dup_state_same",
                         tlv(TLV_STATE, b"\x01") + tlv(TLV_STATE, b"\x01") +
                         tlv(TLV_PUBLIC_KEY, os.urandom(32)) + tlv(TLV_APPFLAGS, b"\x01"),
                         "Two identical State=1 TLVs"))
    muts.append(Mutation("dup_state_conflict",
                         tlv(TLV_STATE, b"\x01") + tlv(TLV_STATE, b"\x04") +
                         tlv(TLV_PUBLIC_KEY, os.urandom(32)) + tlv(TLV_APPFLAGS, b"\x01"),
                         "State=1 then State=4; which wins?"))

    # --- PublicKey (0x03) length tamper ---
    for n in [0, 1, 16, 31, 33, 48, 64, 128, 255, 256, 512, 1024, 8192]:
        muts.append(Mutation(f"pk_len_{n}",
                             tlv(TLV_STATE, b"\x01") + tlv(TLV_PUBLIC_KEY, os.urandom(n)) + tlv(TLV_APPFLAGS, b"\x01"),
                             f"PublicKey length = {n} (X25519 requires 32)"))

    # --- PublicKey all-zero / point-at-infinity ---
    muts.append(Mutation("pk_zero",
                         tlv(TLV_STATE, b"\x01") + tlv(TLV_PUBLIC_KEY, b"\x00" * 32) + tlv(TLV_APPFLAGS, b"\x01"),
                         "X25519 all-zero pubkey (should be rejected as low-order)"))
    muts.append(Mutation("pk_one",
                         tlv(TLV_STATE, b"\x01") + tlv(TLV_PUBLIC_KEY, b"\x01" + b"\x00" * 31) + tlv(TLV_APPFLAGS, b"\x01"),
                         "X25519 u=1 pubkey (low-order)"))

    # --- Fragmented PublicKey via length=0xff concat (exercise reassembly) ---
    frag1 = bytes([TLV_PUBLIC_KEY, 0xFF]) + b"A" * 0xFF           # 255-byte fragment
    frag2 = bytes([TLV_PUBLIC_KEY, 0x01]) + b"B"                  # +1 byte -> total 256
    muts.append(Mutation("pk_frag_256",
                         tlv(TLV_STATE, b"\x01") + frag1 + frag2 + tlv(TLV_APPFLAGS, b"\x01"),
                         "PublicKey assembled from fragments to 256 bytes (expect 32)"))
    # Enormous fragment count -> 4096-byte concatenated PublicKey
    big = b""
    for _ in range(16):
        big += bytes([TLV_PUBLIC_KEY, 0xFF]) + b"\x41" * 0xFF
    muts.append(Mutation("pk_frag_4080",
                         tlv(TLV_STATE, b"\x01") + big + tlv(TLV_PUBLIC_KEY, b"\x42") + tlv(TLV_APPFLAGS, b"\x01"),
                         "PublicKey assembled from 16 full + 1 partial fragments (4096 bytes)"))

    # --- Missing required TLV ---
    muts.append(Mutation("missing_state",
                         tlv(TLV_PUBLIC_KEY, os.urandom(32)) + tlv(TLV_APPFLAGS, b"\x01"),
                         "No State TLV"))
    muts.append(Mutation("missing_pubkey",
                         tlv(TLV_STATE, b"\x01") + tlv(TLV_APPFLAGS, b"\x01"),
                         "No PublicKey TLV"))
    muts.append(Mutation("only_state",
                         tlv(TLV_STATE, b"\x01"),
                         "Only State=1 in body"))
    muts.append(Mutation("empty",
                         b"",
                         "Empty body"))

    # --- AppFlags bit patterns ---
    for flags in [0x00, 0x02, 0x03, 0x7F, 0x80, 0xFF]:
        muts.append(Mutation(f"appflags_{flags:02x}",
                             tlv(TLV_STATE, b"\x01") + tlv(TLV_PUBLIC_KEY, os.urandom(32)) + tlv(TLV_APPFLAGS, bytes([flags])),
                             f"AppFlags = 0x{flags:02x}"))

    # --- Multi-byte AppFlags value ---
    muts.append(Mutation("appflags_4B",
                         tlv(TLV_STATE, b"\x01") + tlv(TLV_PUBLIC_KEY, os.urandom(32)) + tlv(TLV_APPFLAGS, b"\xff\xff\xff\xff"),
                         "AppFlags with 4-byte value (expect 1)"))

    # --- Unknown TLV types (should be skipped; test skip logic) ---
    muts.append(Mutation("unknown_tlv_0x20",
                         tlv(TLV_STATE, b"\x01") + tlv(0x20, b"junk") + tlv(TLV_PUBLIC_KEY, os.urandom(32)) + tlv(TLV_APPFLAGS, b"\x01"),
                         "Unknown TLV 0x20 between State and PubKey"))
    muts.append(Mutation("unknown_tlv_0xff",
                         tlv(TLV_STATE, b"\x01") + tlv(0xFF, b"") + tlv(TLV_PUBLIC_KEY, os.urandom(32)) + tlv(TLV_APPFLAGS, b"\x01"),
                         "Separator TLV 0xFF (defined in spec)"))
    muts.append(Mutation("unknown_tlv_0x7f",
                         tlv(TLV_STATE, b"\x01") + tlv(0x7F, b"\xde\xad") + tlv(TLV_PUBLIC_KEY, os.urandom(32)) + tlv(TLV_APPFLAGS, b"\x01"),
                         "Unknown TLV 0x7F"))

    # --- TLV length greater than remaining body (OOB read bait) ---
    # Craft a body where the last TLV claims length 200 but only 4 bytes follow.
    oob = tlv(TLV_STATE, b"\x01") + tlv(TLV_PUBLIC_KEY, os.urandom(32)) + bytes([TLV_APPFLAGS, 0xFF]) + b"\x01\x02\x03\x04"
    muts.append(Mutation("oob_len", oob, "Last TLV declares 255-byte length with only 4 bytes present"))

    # --- Reordered TLVs (PubKey before State) ---
    muts.append(Mutation("reorder_pk_first",
                         tlv(TLV_PUBLIC_KEY, os.urandom(32)) + tlv(TLV_STATE, b"\x01") + tlv(TLV_APPFLAGS, b"\x01"),
                         "PubKey before State"))

    # --- Truncated final TLV ---
    muts.append(Mutation("truncated_appflags",
                         tlv(TLV_STATE, b"\x01") + tlv(TLV_PUBLIC_KEY, os.urandom(32)) + bytes([TLV_APPFLAGS, 0x01]),
                         "AppFlags declares len=1 but no value byte"))

    return muts


# ---------- wire I/O ----------

def frame(ftype: int, body: bytes) -> bytes:
    n = len(body)
    return bytes([ftype & 0xFF, (n >> 16) & 0xFF, (n >> 8) & 0xFF, n & 0xFF]) + body


def send_frame(ftype: int, body: bytes, port: int = 49152, hold: float = 0.4) -> tuple[bytes, bytes | None]:
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.settimeout(2.0)
    s.connect(("127.0.0.1", port))
    greet = s.recv(4)
    s.sendall(frame(ftype, body))
    time.sleep(hold)
    try:
        reply = s.recv(4096)
    except socket.timeout:
        reply = None
    s.close()
    return greet, reply


def rapportd_pid() -> int:
    try:
        return int(subprocess.check_output(["pgrep", "-x", "rapportd"], text=True).strip().split()[0])
    except Exception:
        return -1


def rapportd_rss_kb(pid: int) -> int:
    try:
        out = subprocess.check_output(["ps", "-o", "rss=", "-p", str(pid)], text=True).strip()
        return int(out)
    except Exception:
        return -1


def log_since(seconds: int = 30) -> str:
    return subprocess.check_output(
        ["/usr/bin/log", "show",
         "--last", f"{seconds}s",
         "--predicate", 'process == "rapportd"',
         "--info", "--debug", "--style", "compact"],
        text=True, errors="replace",
    )


# ---------- Phase 5 modes ----------

def mode_find_frame_type(args):
    """Enumerate frame type 0x00..0xFF with a well-formed M1 body, check logs for TLV8 decode."""
    body = valid_m1()
    print(f"[find ] scanning frame types 0x00..0xFF with 35-byte M1 body ({len(body)} bytes body)")
    pid_before = rapportd_pid()
    print(f"[find ] rapportd pid={pid_before}")
    t0 = time.time()
    for ft in range(0x00, 0x100):
        try:
            s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            s.settimeout(2.0)
            s.connect(("127.0.0.1", 49152))
            s.recv(4)
            s.sendall(frame(ft, body))
            time.sleep(0.12)
            s.close()
        except Exception as e:
            print(f"    0x{ft:02x}: {e}", file=sys.stderr)
        time.sleep(0.05)
    dur = time.time() - t0
    print(f"[find ] fired 256 probes in {dur:.1f}s — scraping log")
    time.sleep(1.5)
    out = log_since(int(dur + 30))
    # Look for TLV decode traces (e.g. "TLV type 0x06", "PairVerify", "M1", "Public Key")
    for line in out.splitlines():
        low = line.lower()
        if any(s in line for s in [" 0x06 (", " 0x03 (", "Public Key", "PairVerify", "PairStart",
                                   "pair-verify", "TLV "]) or "PairSession" in line:
            print("  " + line)
    pid_after = rapportd_pid()
    print(f"[find ] rapportd pid={pid_after} (baseline {pid_before})")


def mode_fuzz_frame(args):
    """Fuzz TLV8 M1 mutations against a chosen frame type."""
    muts = mutations()
    pid_before = rapportd_pid()
    rss_before = rapportd_rss_kb(pid_before)
    print(f"[fuzz ] rapportd pid={pid_before} rss={rss_before} KB")
    print(f"[fuzz ] {len(muts)} mutations against frame type 0x{args.ftype:02x}")
    t0 = time.time()
    for i, m in enumerate(muts):
        try:
            greet, reply = send_frame(args.ftype, m.body, hold=args.hold)
            rply = reply.hex() if reply else "none"
            print(f"  [{i:3d}] {m.name:32s} body={len(m.body):4d}B reply={rply[:40]}  ({m.notes})")
        except Exception as e:
            print(f"  [{i:3d}] {m.name:32s} ERROR: {e}  ({m.notes})")
        time.sleep(args.pause)
    dur = time.time() - t0
    print(f"[fuzz ] fired {len(muts)} mutations in {dur:.1f}s — scraping log")
    time.sleep(1.5)
    pid_after = rapportd_pid()
    rss_after = rapportd_rss_kb(pid_after)
    print(f"[fuzz ] rapportd pid={pid_after} (baseline {pid_before}) rss={rss_after} KB (Δ={rss_after - rss_before})")
    if pid_after != pid_before:
        print("\n*** PID CHANGED — rapportd restarted! Likely crash ***\n")
    # Print just the PairVerify/TLV-relevant log lines
    out = log_since(int(dur + 30))
    for line in out.splitlines():
        if any(s in line for s in ["PairVerify", "PairStart", "TLV ", "Public Key",
                                    "Ignoring unhandled", "Server error", "parse", "Parse"]):
            print("  " + line)


def mode_send_one(args):
    """Send a single named mutation."""
    muts = {m.name: m for m in mutations()}
    if args.name not in muts:
        print(f"[send1] unknown mutation '{args.name}'. Available:")
        for k in sorted(muts):
            print(f"  {k}")
        sys.exit(2)
    m = muts[args.name]
    pid_before = rapportd_pid()
    print(f"[send1] rapportd pid={pid_before}")
    print(f"[send1] frame type=0x{args.ftype:02x}, body={len(m.body)}B, mutation='{m.name}'")
    print(f"[send1] body hex: {m.body.hex()[:160]}")
    greet, reply = send_frame(args.ftype, m.body, hold=1.0)
    print(f"[send1] greet={greet.hex()} reply={reply.hex() if reply else 'none'}")
    time.sleep(0.5)
    pid_after = rapportd_pid()
    if pid_after != pid_before:
        print(f"*** PID CHANGED {pid_before} -> {pid_after}: CRASH SUSPECTED ***")
    out = log_since(10)
    for line in out.splitlines():
        if any(s in line for s in ["PairVerify", "PairStart", "TLV ", "Public Key",
                                    "Ignoring unhandled", "Server error", "parse", "Parse",
                                    "CLinkCnx"]):
            print("  " + line)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    sp = ap.add_subparsers(dest="mode", required=True)

    ap_find = sp.add_parser("find-ftype", help="Sweep all 256 frame types with well-formed M1 body")
    ap_find.set_defaults(func=mode_find_frame_type)

    ap_fuzz = sp.add_parser("fuzz", help="Run mutation matrix against a specific frame type")
    ap_fuzz.add_argument("--ftype", type=lambda s: int(s, 0), default=0x01,
                         help="frame type byte (default 0x01)")
    ap_fuzz.add_argument("--pause", type=float, default=0.15)
    ap_fuzz.add_argument("--hold", type=float, default=0.3)
    ap_fuzz.set_defaults(func=mode_fuzz_frame)

    ap_s = sp.add_parser("send1", help="Send a single named mutation")
    ap_s.add_argument("name")
    ap_s.add_argument("--ftype", type=lambda s: int(s, 0), default=0x01)
    ap_s.set_defaults(func=mode_send_one)

    ap_list = sp.add_parser("list", help="List mutation catalogue")
    def _list(args):
        for i, m in enumerate(mutations()):
            print(f"  [{i:3d}] {m.name:32s} body={len(m.body):4d}B  ({m.notes})")
    ap_list.set_defaults(func=_list)

    args = ap.parse_args()
    args.func(args)


if __name__ == "__main__":
    main()
