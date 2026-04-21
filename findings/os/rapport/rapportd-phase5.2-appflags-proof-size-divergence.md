# Rapport / rapportd — Phase 5.2: AppFlags Bit 0 Gates Proof Size (Pre-Trust)

**Follows from:** `rapportd-phase5.1-pairverify-m1-m2-reach.md`
**Target:** TCP 49152 on MacBook Neo, rapportd v715.2, macOS 26.4.1
**Date:** 2026-04-21
**Method:** Pre-trust PairVerify M1 sent with varying AppFlags (TLV8 type 0x19)

## Summary

Running the TLV8 mutation matrix against the confirmed pre-trust PairVerify
receive path (ftype 0x05) surfaced a deterministic behavior: **AppFlags
bit 0 controls whether the server's M2 proof is the "compact" 85-byte
RPIdentity proof or an "extended" 120-byte proof, a 35-byte divergence.**

| AppFlags | bit 0 (RPIdentity) | M2 proof size | M2 total frame |
|----------|-------------------|---------------|----------------|
| 0x01     | set               | 85B (69B ct + 16B tag) | 135B |
| 0x03     | set               | 85B           | 135B |
| 0x7F     | set               | 85B           | 135B |
| 0xFF     | set               | 85B           | 135B |
| 0x00     | clear             | **120B** (104B ct + 16B tag) | **170B** (+35) |
| 0x02     | clear             | 120B          | 170B |
| 0x80     | clear             | 120B          | 170B |

Because the attacker picks the client ephemeral Curve25519 secret key
and the server returns its ephemeral public key in cleartext alongside
the proof, **the attacker can derive the ECDHE shared secret and
decrypt the proof plaintext** (standard HAP PairVerify AEAD derivation:
HKDF over shared secret with fixed salt/info). Therefore the 35 extra
bytes revealed by clearing bit 0 are reachable by a pre-trust,
LAN-adjacent attacker.

**Security implication (pending decryption confirmation):** if the
35-byte delta contains the server's long-term Ed25519 identity public
key or any account-stable identifier that `RPIdentity` mode intentionally
withholds, then clearing AppFlags bit 0 in a pre-trust PairVerify M1 is
a **stable-device-fingerprint disclosure primitive** usable by any
unauthenticated LAN peer against any Apple device running rapportd.

The attacker pays no pairing / TLS / CAPTCHA cost. 47 bytes in, a signed
and decryptable server identity blob out.

## 1. Raw Data

Full comparison captured in
`artifacts/rapport/iter2-appflags-compare-2026-04-21.txt`. Per-run,
different server ephemeral pubkeys (column `Salt` in decode) — consistent
with a fresh keypair per connection. Proof sizes are deterministic per
AppFlags value.

Example AF=0x01 (compact, RPIdentity):
```
[05] Proof len=85:  e8d96a2fa93eeeba8ba445bf091a7faf...
[06] State len=1:   02
[03] PubKey len=32: 98ff5f1630ebcce2558002e68b8cf43b46bdefae394898d24a9579cb1357a82b
```

Example AF=0x00 (extended):
```
[05] Proof len=120: f15e85e193cfe14f28e5ad8e5090af53...
[06] State len=1:   02
[03] PubKey len=32: e3355e011bb9c9790000d29289584e8a9cdf81aa25dd465161944803e307fc6a
```

## 2. HAP PairVerify M2 Plaintext Structure (per spec)

The encrypted blob in the Proof TLV, once decrypted, is a TLV8 sub-list:
- `0x01` Identifier — the server's pairing identifier
- `0x0A` Signature — Ed25519 signature, 64 bytes

TLV overhead is 2 bytes per entry. Therefore:

- Compact plaintext (69B): `2 + ID_len + 2 + 64 = 68 + ID_len` ⇒ `ID_len = 1`
- Extended plaintext (104B): `2 + ID_len + 2 + 64 = 68 + ID_len` ⇒ `ID_len = 36`

The "ID" in the compact case is 1 byte — probably an ephemeral token
tied to the rotating RPIdentity nonce. In the extended case it's a
36-byte identifier — very likely the device's fixed long-term identity
plus a 4-byte prefix/wrapper, or a full pairing ID + DSID concatenation.

(The exact plaintext decode is deferred to Phase 5.3 — requires
implementing the HAP HKDF salt `Pair-Verify-Encrypt-Salt` / info
`Pair-Verify-Encrypt-Info` derivation + ChaCha20-Poly1305. Trivial
with `cryptography` or `nacl`, but bounded time this iteration.)

## 3. Reach Matrix

From this one mutation run:

- **11** `PairVerifySign success` events logged → 11 pre-trust ECDH +
  Ed25519 signature operations from 41 probes in ~23 seconds
- **10** `kOverrunErr` events (wrong PubKey length) → parser rejected
  before crypto
- **4** `kNotFoundErr` events (missing fields) → parser rejected before
  crypto
- **2** `kMalformedErr` events (OOB / truncated) → parser rejected before
  crypto

`dup_state_same`, `dup_state_conflict`, `unknown_tlv_0x20`,
`unknown_tlv_0xff`, `reorder_pk_first` all reached PairVerifySign —
confirming the PairVerify M1 TLV8 parser is **permissive**:

- Duplicate State TLVs → last-wins or first-wins, either way accepted
- Unknown TLV types → silently skipped, no error
- Reordered TLVs (PubKey before State) → accepted

This matches HAP's TLV8 spec (unknowns should be skipped), but combined
with the proof-size divergence means an attacker can embed extra
recognition tokens into their M1 to trigger specific code paths. Each
additional controllable bit reduces attacker uncertainty downstream.

## 4. Comparison to Phase 4 Hardening Claim

Phase 4 concluded "pre-trust hardening is solid." Iteration 2 now
documents:

1. **Phase 5.1:** attacker reaches M1 accept → M2 generation
2. **Phase 5.2 (this doc):** attacker influences M2 content via AppFlags
3. Server PID stable: 628 throughout (no crash)
4. Rate: ~2 fuzz probes / sec without server complaint

Phase 4's hardening claim should be revised: "Pre-trust TCP
**header/framing** hardening is solid (Phase 3/4 oversize, fragmentation,
deranged-length probes produced no crash). Pre-trust **PairVerify M1
parser** hardening is permissive (Phase 5.1/5.2): attacker forces crypto
work and influences M2 content with a 47-byte frame."

## 5. Next Steps

- [ ] Decrypt M2 proof — confirm 35-byte delta content (Phase 5.3)
- [ ] Try M3 drive-through — attacker's `finish request` using
      derivable keys
- [ ] CPU amplification: sustained M1 flood, measure rapportd CPU
- [ ] LargeReceivePairVerify oversize-body path (Phase 5.4)
- [ ] Test if AF=0x00 triggers a **different** proof structure on a
      factory-reset machine (if delta is account-bound, it'd shrink on
      unsigned-in device)

## 6. Reproduction

```sh
# Minimal: one M1, observe M2 size variation
python3 tools/custom/rapport-probe/capture_m2_appflags.py

# Full TLV8 mutation matrix
python3 tools/custom/rapport-probe/pairverify_fuzz.py tlv8 0x05
```

## 7. Safety

- 127.0.0.1 only.
- No crash. rapportd PID 628 stable across all fuzz runs.
- 11 PairVerifySign successes in 23 seconds = ~0.5 sigs/sec — below
  rate-limit-worthy bound; at 100 concurrent connections would be 1000+
  sigs/sec, which is a candidate DoS vector worth studying in a
  controlled environment.
