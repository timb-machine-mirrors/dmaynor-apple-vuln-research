#!/usr/bin/env python3
"""
pairverify_fuzz — OPACK-wrapped HAP TLV8 PairVerify M1 fuzzer for rapportd.

Built on the discovery that rapportd's pre-trust PairVerify receive path
decodes the frame body as OPACK, not raw TLV8. The PairVerify request
object is an OPACK dict containing the TLV8 blob (typically under the
'_pd' or 'data' or '_x' key, depending on CUPairingSession version).

Strategy:
  - Construct OPACK dict variants wrapping a valid HAP TLV8 M1 blob
  - Fuzz both the OPACK layer (types, keys) AND the inner TLV8
  - Send to frame type ???? (TBD from scan_write.py findings)
  - Watch rapportd log for parse errors, type errors, crashes

SAFETY: 127.0.0.1 only.
"""
from __future__ import annotations
import os
import socket
import subprocess
import sys
import time
import uuid

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from opack import enc as opack_enc


# ---------- TLV8 (HAP) ----------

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


def valid_m1_tlv8(pk: bytes | None = None, app_flags: int = 0x01) -> bytes:
    pk = pk or os.urandom(32)
    return tlv(0x06, b"\x01") + tlv(0x03, pk) + tlv(0x19, bytes([app_flags]))


# ---------- Body builders ----------

def body_plain_tlv8() -> bytes:
    """Raw TLV8 (the baseline that decoded as NSDate)."""
    return valid_m1_tlv8()


def body_opack_dict(key: str = "_pd", extra: dict | None = None) -> bytes:
    """OPACK dict with HAP TLV8 under configurable key."""
    d = {key: valid_m1_tlv8()}
    if extra:
        d.update(extra)
    return opack_enc(d)


def body_opack_variants() -> list[tuple[str, bytes]]:
    out: list[tuple[str, bytes]] = []
    out.append(("pd_key", body_opack_dict("_pd")))
    out.append(("data_key", body_opack_dict("data")))
    out.append(("tlv_key", body_opack_dict("tlv")))
    out.append(("x_key", body_opack_dict("_x")))
    out.append(("pv_key", body_opack_dict("_pv")))
    out.append(("i_with_pd", opack_enc({"_i": "_pair-verify", "_pd": valid_m1_tlv8()})))
    out.append(("session_id",
                opack_enc({"_sessionID": uuid.uuid4(), "_pd": valid_m1_tlv8()})))
    out.append(("empty_dict", opack_enc({})))
    out.append(("non_dict_tlv8_as_data", opack_enc(valid_m1_tlv8())))
    out.append(("deeply_nested",
                opack_enc({"a": {"b": {"c": {"_pd": valid_m1_tlv8()}}}})))
    # OPACK type-confusion: put TLV8 as a string not data
    out.append(("tlv_as_string",
                opack_enc({"_pd": valid_m1_tlv8().decode("latin-1")})))
    # Very large OPACK dict
    big_d = {f"k{i}": i for i in range(100)}
    big_d["_pd"] = valid_m1_tlv8()
    out.append(("hundred_keys", opack_enc(big_d)))
    # Oversized single string value
    out.append(("giant_string",
                opack_enc({"_pd": valid_m1_tlv8(), "junk": "A" * 70000})))
    # Negative integer values
    out.append(("neg_int",
                opack_enc({"_pd": valid_m1_tlv8(), "n": -1})))
    # Deeply nested arrays
    arr = 0
    for _ in range(20):
        arr = [arr]
    out.append(("nested_arrays",
                opack_enc({"_pd": valid_m1_tlv8(), "deep": arr})))
    return out


def body_tlv8_mutations() -> list[tuple[str, bytes]]:
    """TLV8 mutations wrapped in the baseline OPACK dict."""
    pk32 = os.urandom(32)
    out: list[tuple[str, bytes]] = []

    def wrap(tlv_blob: bytes) -> bytes:
        return opack_enc({"_pd": tlv_blob})

    out.append(("baseline_valid", wrap(valid_m1_tlv8(pk32))))
    out.append(("state_M2", wrap(tlv(0x06, b"\x02") + tlv(0x03, pk32) + tlv(0x19, b"\x01"))))
    out.append(("state_M4", wrap(tlv(0x06, b"\x04") + tlv(0x03, pk32) + tlv(0x19, b"\x01"))))
    out.append(("state_0xff", wrap(tlv(0x06, b"\xff") + tlv(0x03, pk32) + tlv(0x19, b"\x01"))))
    out.append(("state_0", wrap(tlv(0x06, b"\x00") + tlv(0x03, pk32) + tlv(0x19, b"\x01"))))
    out.append(("state_empty", wrap(tlv(0x06, b"") + tlv(0x03, pk32) + tlv(0x19, b"\x01"))))
    out.append(("state_oversize", wrap(tlv(0x06, b"\x01" * 5) + tlv(0x03, pk32) + tlv(0x19, b"\x01"))))
    out.append(("dup_state_same", wrap(tlv(0x06, b"\x01") + tlv(0x06, b"\x01") + tlv(0x03, pk32) + tlv(0x19, b"\x01"))))
    out.append(("dup_state_conflict", wrap(tlv(0x06, b"\x01") + tlv(0x06, b"\x04") + tlv(0x03, pk32) + tlv(0x19, b"\x01"))))
    for n in [0, 1, 16, 31, 33, 48, 64, 128, 255, 256, 512, 1024, 8192]:
        out.append((f"pk_len_{n}", wrap(tlv(0x06, b"\x01") + tlv(0x03, os.urandom(n)) + tlv(0x19, b"\x01"))))
    out.append(("pk_zero", wrap(tlv(0x06, b"\x01") + tlv(0x03, b"\x00" * 32) + tlv(0x19, b"\x01"))))
    out.append(("pk_one", wrap(tlv(0x06, b"\x01") + tlv(0x03, b"\x01" + b"\x00" * 31) + tlv(0x19, b"\x01"))))
    # Fragmented PK: 256 bytes across 2 fragments
    frag = bytes([0x03, 0xFF]) + b"A" * 0xFF + bytes([0x03, 0x01]) + b"B"
    out.append(("pk_frag_256", wrap(tlv(0x06, b"\x01") + frag + tlv(0x19, b"\x01"))))
    # Missing
    out.append(("missing_state", wrap(tlv(0x03, pk32) + tlv(0x19, b"\x01"))))
    out.append(("missing_pk", wrap(tlv(0x06, b"\x01") + tlv(0x19, b"\x01"))))
    out.append(("only_state", wrap(tlv(0x06, b"\x01"))))
    out.append(("empty_tlv", wrap(b"")))
    for f in [0x00, 0x02, 0x03, 0x7F, 0x80, 0xFF]:
        out.append((f"appflags_{f:02x}",
                    wrap(tlv(0x06, b"\x01") + tlv(0x03, pk32) + tlv(0x19, bytes([f])))))
    out.append(("appflags_4B",
                wrap(tlv(0x06, b"\x01") + tlv(0x03, pk32) + tlv(0x19, b"\xff\xff\xff\xff"))))
    out.append(("unknown_tlv_0x20",
                wrap(tlv(0x06, b"\x01") + tlv(0x20, b"junk") + tlv(0x03, pk32) + tlv(0x19, b"\x01"))))
    out.append(("unknown_tlv_0xff",
                wrap(tlv(0x06, b"\x01") + tlv(0xFF, b"") + tlv(0x03, pk32) + tlv(0x19, b"\x01"))))
    # OOB length
    oob = tlv(0x06, b"\x01") + tlv(0x03, pk32) + bytes([0x19, 0xFF]) + b"\x01\x02\x03\x04"
    out.append(("oob_appflags_len", wrap(oob)))
    out.append(("reorder_pk_first",
                wrap(tlv(0x03, pk32) + tlv(0x06, b"\x01") + tlv(0x19, b"\x01"))))
    out.append(("truncated_last",
                wrap(tlv(0x06, b"\x01") + tlv(0x03, pk32) + bytes([0x19, 0x01]))))
    return out


# ---------- Wire ----------

def frame(ftype: int, body: bytes) -> bytes:
    n = len(body)
    return bytes([ftype & 0xFF, (n >> 16) & 0xFF, (n >> 8) & 0xFF, n & 0xFF]) + body


def send_body(ftype: int, body: bytes, hold: float = 0.3) -> tuple[bytes, bytes]:
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.settimeout(2.0)
    s.connect(("127.0.0.1", 49152))
    greet = s.recv(4)
    s.sendall(frame(ftype, body))
    time.sleep(hold)
    try:
        reply = s.recv(4096)
    except socket.timeout:
        reply = b""
    s.close()
    return greet, reply


def rapportd_pid() -> int:
    try:
        return int(subprocess.check_output(["pgrep", "-x", "rapportd"], text=True).strip().split()[0])
    except Exception:
        return -1


def log_since(seconds: int) -> str:
    return subprocess.check_output(
        ["/usr/bin/log", "show",
         "--last", f"{seconds}s",
         "--predicate", 'process == "rapportd"',
         "--info", "--debug", "--style", "compact"],
        text=True, errors="replace",
    )


def run_set(ftype: int, items: list[tuple[str, bytes]], tag: str, pause: float = 0.15):
    pid_before = rapportd_pid()
    print(f"[{tag}] rapportd pid={pid_before}, ftype=0x{ftype:02x}, {len(items)} cases")
    t0 = time.time()
    markers = []
    for i, (name, body) in enumerate(items):
        tb = time.time()
        try:
            greet, reply = send_body(ftype, body, hold=0.3)
            status = f"reply={reply.hex()[:60] if reply else 'none'}"
        except Exception as e:
            status = f"ERROR={e}"
        print(f"  [{i:3d}] {name:30s} body={len(body):5d}B {status}")
        markers.append((tb, name))
        time.sleep(pause)
    dur = time.time() - t0
    print(f"[{tag}] {len(items)} cases in {dur:.1f}s")
    time.sleep(1.5)
    pid_after = rapportd_pid()
    if pid_after != pid_before:
        print(f"\n*** PID CHANGED {pid_before} -> {pid_after}: CRASH! ***")
    # Save full log
    out = log_since(int(dur + 30))
    out_path = f"/tmp/rapportd_log_{tag}.txt"
    with open(out_path, "w") as f:
        f.write(out)
    # Save markers
    with open(f"/tmp/markers_{tag}.txt", "w") as f:
        for tb, nm in markers:
            f.write(f"{tb:.6f},{nm}\n")
    print(f"[{tag}] log => {out_path}, markers => /tmp/markers_{tag}.txt")

    # Print interesting log lines
    interesting_patterns = [
        "PairVerify", "kTypeErr", "kSizeErr", "kFormatErr",
        "Ignoring unhandled", "Server error", "Receive failed",
        "parse", "Parse", "Bad ", "unexpected", "abort",
    ]
    for line in out.splitlines()[-2000:]:  # tail
        if any(s in line for s in interesting_patterns):
            print("  ", line[-160:])


def main():
    if len(sys.argv) < 2:
        print("usage: pairverify_fuzz.py {opack|tlv8|both} [ftype]")
        sys.exit(1)
    mode = sys.argv[1]
    ftype = int(sys.argv[2], 0) if len(sys.argv) > 2 else 0x01
    if mode in ("opack", "both"):
        run_set(ftype, body_opack_variants(), "opack")
    if mode in ("tlv8", "both"):
        run_set(ftype, body_tlv8_mutations(), "tlv8")


if __name__ == "__main__":
    main()
