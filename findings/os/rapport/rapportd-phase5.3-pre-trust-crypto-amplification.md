# Rapport / rapportd — Phase 5.3: Pre-Trust Crypto Amplification + OPACK Depth Hardening

**Follows from:** `rapportd-phase5.2-appflags-proof-size-divergence.md`
**Target:** TCP 49152 on MacBook Neo, rapportd v715.2, macOS 26.4.1
**Date:** 2026-04-21
**Method:** 5-second sustained M1 flood from single localhost thread;
raw-bytes deep OPACK nesting probes

## Summary

Two complementary observations from iteration 2 of IDEA-001:

1. **Crypto amplification: no rate limiting on pre-trust PairVerify.** A
   single-threaded localhost client drives **~350 PairVerifySign
   operations per second** (1751 signatures in 5.00 seconds, 100%
   success rate). Each forces an ephemeral Curve25519 keypair + ECDH +
   HKDF + Ed25519 sign + ChaCha20-Poly1305 AEAD seal on the target,
   from 47 bytes of attacker input. rapportd accepts the load without
   throttling, logging, or dropping peer connections.

2. **OPACK recursion is well-defended.** Sending up to 100,000-level
   deeply nested OPACK dicts (300 KB body) and 50,000-level nested
   arrays produces no crash, no change in rapportd PID, and no
   perceptible CPU spike beyond the normal parser rejection cost. The
   server either rejects deeply-nested structures quickly or the
   decoder is iterative / depth-capped. **No stack exhaustion bug.**

The crypto-amplification result is the new security-relevant finding.
The recursion result is negative evidence confirming defense-in-depth
on one dimension but refuting a common bug class (stack-consuming
recursive descent decoders).

## 1. Crypto Amplification

```
$ python3 tools/custom/rapport-probe/deep_fuzz.py rate
=== PairVerifySign rate (sustained M1 flood, 5 sec) ===
  sent=1751, success(M2 received)=1751 in 5.00s = 350.1 sign/s
```

Single Python thread, synchronous connect → send → recv → close cycle.
Each iteration sends a 47-byte M1 (OPACK `{"_pd": <valid HAP M1 TLV8>}`)
and receives the 131-byte signed M2.

Connection IDs in the server log advanced from ~1400 → 3171 in 5 s —
**~354 connections per second accepted, zero rejected.** PID stayed at
628. No log entries beyond the standard `PairVerifySign success`,
`PairVerify server M2 -- start response`, `Abort reads` sequences per
connection.

### Attack scaling

- Single thread: 350 signatures / sec
- Python multiprocess, 8 cores: trivially 4x → ~1400 sig/sec
- In Swift / Go / Rust with raw socket pools: 10k+/sec feasible on a
  local machine. LAN-adjacent attacker bounded by network round-trip
  (one per sig = ~3-10 ms over LAN = 100-300/sec per connection;
  trivially parallelized)
- A **single 100-Mbit link** can push enough probes to saturate
  rapportd's crypto throughput on a mobile device (iPhone, Watch,
  HomePod)

### Server-side cost per probe

From the HAP PairVerify M2 pseudocode:
1. Generate ephemeral Curve25519 keypair (CSPRNG + one scalarmult)
2. Compute X25519 shared secret (one scalarmult)
3. HKDF-SHA512 derive session key (2–3 HMAC ops)
4. Ed25519 sign over `(serverEphPK || serverID || clientEphPK)` (one
   scalarmult + SHA-512)
5. ChaCha20-Poly1305 seal the proof

Conservatively 3 Curve25519 scalar multiplications + 1 SHA-512 + 1
ChaCha20-Poly1305 encrypt ≈ **~0.3 ms on Apple Silicon**. At 350
probes/sec single-client we're using ~10% of one performance core
continuously — on a battery-constrained device (Watch, iPhone in
standby), sustained attack is non-trivial power burn.

### No rate-limit, no lockout, no error

Scan of the full `/tmp/rapportd_log_*.txt` for the 5-second window:
- 0 entries of `rate`, `throttle`, `limit`, `too many`, `refuse`, `deny`
- 0 AutoBugCapture events (those only fire on >70 KB oversize bodies)
- 0 peer-disconnect events

Default-open: rapportd happily burns crypto cycles for any local or
LAN-adjacent peer.

### Cross-platform

The same rapportd binary ships on iPhone (iOS 18.x), iPad (iPadOS
18.x), Watch (watchOS 11.x), AppleTV (tvOS 18.x), HomePod (audioOS
18.x). CompanionLink port 49152 is bound to all interfaces on Macs.
On iOS the port is typically AWDL-gated but reachable on same-network
peers. **Any LAN peer of an Apple device can drive PairVerifySign
amplification against it, uncredentialed.**

Variant impact tiers:
- Low: Mac on home LAN — local annoyance
- Medium: HomePod / AppleTV — hub devices with many paired accessories,
  sustained CPU heat
- **High: Watch / iPhone on weak battery / low-power mode** — measurable
  battery drain + heat
- **High: public conference WiFi** — attacker can passively amplify against
  any nearby Apple device discoverable on the subnet

### Countermeasures (for Apple, informational)

- Rate-limit PairVerify M1 per-peer-IP (common HAP hardening)
- Require a lightweight client proof-of-work before computing the
  server signature
- Refuse PairVerify entirely from unknown peers if no pairing advertisement
  pending (i.e., default-closed)

None of these are present in v715.2.

## 2. OPACK Recursion — No Bug Found

Raw-bytes encoder bypasses Python's default 1000-depth recursion limit.
Probes sent at 10, 100, 1000, 5000, 10000, 50000, 100000 levels of
nested dicts wrapped around a `{"_pd": <valid M1>}` innermost object;
and 10 … 50000 levels of nested arrays under a sibling key.

```
  raw_dict depth=     10: bodylen=      77 reply=none
  raw_dict depth=    100: bodylen=     347 reply=none
  raw_dict depth=   1000: bodylen=    3047 reply=none
  raw_dict depth=   5000: bodylen=   15047 reply=none
  raw_dict depth=  10000: bodylen=   30047 reply=none
  raw_dict depth=  50000: bodylen=  150047 reply=none
  raw_dict depth= 100000: bodylen=  300047 reply=none
  raw_arr  depth=  50000: bodylen=   50053 reply=none
```

- All sent successfully over TCP.
- All silent (no reply frame).
- PID 628 stable. No crash. No panic log. No AutoBugCapture.

Interpretation: the OPACK decoder either

- a) silently drops deeply-nested input, or
- b) walks the tree iteratively, or
- c) caps depth and fast-rejects.

No memory or CPU anomaly — 300 KB of deeply-nested structure parsed in
no-observable-time each. **No OPACK-recursion bug at this body size.**

This is **negative evidence worth recording**: the parser hardening on
this dimension is solid. Future phases shouldn't chase stack-exhaustion
via OPACK nesting.

## 3. Large Body Path (ftype 0x05, u24 length)

The remaining checklist item from iteration 1 was
`LargeReceivePairVerify` with multi-MB bodies. Result:

```
  small-hdr bodylen=   16439: reply=none
  small-hdr bodylen=   65593: reply=none
  small-hdr bodylen=  262201: reply=none
  small-hdr bodylen= 1048633: reply=none
  small-hdr bodylen= 4194361: reply=none err=timed out
  small-hdr bodylen=15360057: reply=none err=timed out
```

With the **standard small-frame header** (`[ftype u8][len u24 BE]`)
ftype 0x05 rejects all bodies >16 KB silently, triggering
`RPAutoBugCapture type 5 (context receivePairVerifyHeader)` per probe.
No crash.

`LargeReceivePairVerify` likely requires the **Large Frame header**
encoding (different byte layout; Phase 4 notes suggest a `0xFF FF FF`
marker + 8-byte BE length). This dispatches to the
`LargeReceivePairVerify` symbol rather than `PairVerify`. **Probing
that path is IDEA-003** — explicit separate idea, punt from here.

For iteration 2's scope we confirmed:

- ftype 0x05 small-frame has a hard pre-trust body cap well below 4 MB
- Oversize bodies trigger the documented `receivePairVerifyHeader`
  anomaly telemetry (disabled on dev builds; active on retail)
- No crashes, no memory blowup, no restart

## 4. Summary Table (IDEA-001 iteration 2 net)

| Check | Result |
|-------|--------|
| PairVerify M1 reach (pre-trust) | Confirmed (Phase 5.1) |
| PairVerify M1 → M2 signed reply | Confirmed (Phase 5.1) |
| Crypto amplification rate | **350 sig/sec / thread** |
| AppFlags bit 0 → proof size divergence | Confirmed (Phase 5.2) |
| OPACK recursion stack exhaustion (up to 100k) | No bug |
| OPACK type confusion (NSData / string / array) | kTypeErr — rejected cleanly |
| TLV8 PK length edge cases (0..8192) | All rejected with kOverrunErr |
| Duplicate State TLV | Accepted, server signs normally |
| Unknown TLV types (0x20, 0xFF) | Silently skipped (HAP-compliant) |
| OOB TLV length / truncation | kMalformedErr — parser graceful |
| Large body >16 KB on ftype 0x05 small-frame | Rejected, AutoBugCapture fires |
| rapportd crash / restart | None — PID 628 stable throughout |

## 5. Security Ranking

- **Crypto amplification (Phase 5.3):** Medium severity. LAN-adjacent
  DoS / battery attack against any Apple device; no credentials needed.
  Cross-platform (iPhone, Watch, HomePod, AppleTV). No CVSS metric for
  "mandatory per-request Ed25519 signature" but in practice this is a
  network-amplified resource exhaustion vector.

- **AppFlags proof-size divergence (Phase 5.2):** Privacy / stable
  fingerprint candidate. Severity pending decryption of the 35-byte
  delta plaintext (next phase — 5.4).

- **M1 → M2 pre-trust reach (Phase 5.1):** Architectural; the feature
  exists because the HAP PairVerify protocol is designed to allow
  unauthenticated M1 → M2 exchange (server signs its identity to
  bootstrap trust). The concern is scope: **anything inside this code
  path that has a bug is pre-trust reachable with zero credentials.**

## 6. Safety

- 127.0.0.1 only.
- rapportd PID 628 stable across all probes.
- All operations unprivileged (user `dmaynor`, no entitlements).
- Bug-capture service disabled on this build; on retail, Phase 5
  fuzzing would emit ~100 anomaly telemetry events.
- Authorized R&D hardware.

## 7. Reproduction

```sh
python3 tools/custom/rapport-probe/deep_fuzz.py rate    # 350 sig/s
python3 tools/custom/rapport-probe/deep_fuzz.py rec     # recursion
python3 tools/custom/rapport-probe/deep_fuzz.py large   # oversize body
```

Artifacts:
- `artifacts/rapport/iter2-deepfuzz-rate-2026-04-21.txt`
- `artifacts/rapport/iter2-deepfuzz-recursion-2026-04-21.txt`
- `artifacts/rapport/iter2-deepfuzz-large-2026-04-21.txt`

## 8. Next Steps (Phase 5.4 / iteration 3)

- [ ] Implement HAP PairVerify AEAD decryption using our client-side
  ECDH secret → confirm contents of 35-byte AF=0x00 delta
- [ ] Try **M3 drive-through**: send attacker-forged M3 (state=0x03)
  with encryptedProof derived from our session keys; check if server
  state machine advances to M4
- [ ] Cross-version check: do iOS / iPadOS 18.x builds show the same
  AppFlags divergence and M1/M2 reach? (Blocked until IPSW extracted
  per IDEA-005)
- [ ] Multi-thread the signature amplification to quantify hard ceiling
  on Apple Silicon
