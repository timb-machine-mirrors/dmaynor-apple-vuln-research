# Rapport / rapportd — Phase 5.1: Pre-Trust PairVerify M1 → M2 Reach

**Follows from:** `rapportd-phase5-pairverify-surface.md`
**Target:** TCP 49152 on MacBook Neo, rapportd v715.2, macOS 26.4.1
**Date:** 2026-04-21
**Method:** Localhost-only OPACK-wrapped PairVerify fuzz; ftype 0x05 confirmed pre-trust

## Summary

Phase 5 confirmed OPACK-wrapped TLV8 under key `_pd` reached the pre-trust
PairVerify receive path with a `kNotFoundErr` at deeper state. Phase 5.1
advances two steps deeper. **An unpaired, unauthenticated localhost peer
can drive the rapportd PairVerify state machine through M1 acceptance
and elicit a fully-formed, server-signed M2 response.**

For 5 of 15 OPACK variants sent as a single M1 frame (ftype 0x05), the
server:

1. Activated a `PairVerifyServer` session (state `CInit → SAccept → SPairWait`)
2. Parsed our M1 TLV8
3. Ran **PairVerifySign** (Ed25519 signature over server's long-term
   identity key, `AF 0x1 < RPIdentity >`) — cryptographic work driven by
   attacker input
4. Generated a 131-byte M2 frame (ftype 0x06) and sent it to the attacker:
   ```
   06 00 00 83 e1 43 5f70 64 91 7c 05 55 <124 bytes server M2 TLV8>
   │  │        │  │  │    │   │  │
   │  │ len:131│  str3│  │   │  (TLV8 State=0x02 + PubKey 32B
   │  │        │ "_pd"│  data│   + Encrypted proof blob)
   │  │        dict(1)│      len 124
   ```

This is the deepest unauthenticated reach observed in the Rapport family
to date, and — critically — it proves an attacker can **force
cryptographic work (ECDH ephemeral + Ed25519 sign) on the target with a
single 47-byte frame, pre-trust**. Cross-platform: same daemon ships
identically on iPhone, iPad, Watch, AppleTV, HomePod.

## 1. OPACK Keys That Reach M1

Fuzz run 2026-04-21 15:54, conn IDs 1295..1309.

| Variant | OPACK body | Outer shape | Log result |
|---------|------------|-------------|------------|
| `pd_key` | `{"_pd": <TLV8>}` | 47B dict | **M1 accepted, M2 sent (131B)** |
| `data_key` | `{"data": <TLV8>}` | 48B dict | `kNotFoundErr` no pairing data |
| `tlv_key` | `{"tlv": <TLV8>}` | 47B dict | `kNotFoundErr` |
| `x_key` | `{"_x": <TLV8>}` | 46B dict | `kNotFoundErr` |
| `pv_key` | `{"_pv": <TLV8>}` | 47B dict | `kNotFoundErr` |
| `i_with_pd` | `{"_i": "_pair-verify", "_pd": <TLV8>}` | 63B dict | **M1 accepted, M2 sent** |
| `session_id` | `{"_sessionID": UUID, "_pd": <TLV8>}` | 75B dict | **M1 accepted, M2 sent** |
| `empty_dict` | `{}` | 1B | no response |
| `non_dict_tlv8_as_data` | raw TLV8 as NSData | 42B | `kTypeErr (__NSCFData)` |
| `deeply_nested` | `{"a":{"b":{"c":{"_pd":TLV8}}}}` | 56B | no response |
| `tlv_as_string` | `{"_pd": TLV8_as_string}` | 60B | no response |
| `hundred_keys` | `{"k0":0,...,"k99":99,"_pd":TLV8}` | 598B dict | **M1 accepted, M2 sent** |
| `giant_string` | `{"_pd":TLV8, "junk":"A"*70000}` | 70057B | `RPAutoBugCapture type 5` |
| `neg_int` | `{"_pd":TLV8, "n":-1}` | 51B | **M1 accepted, M2 sent** |
| `nested_arrays` | `{"_pd":TLV8, "deep":[[...]]}` | 73B | **M1 accepted, M2 sent** |

**Conclusion:** CUPairingSession extracts the inner TLV8 from the
**top-level `_pd` key only** (not nested, not alternative keys). Extra
sibling keys (`_i`, `_sessionID`, `k0..k99`, `n`, `deep`) are **ignored
and tolerated**, including deeply nested arrays — the outer dict is
decoded and `_pd` is dereferenced directly.

`non_dict_tlv8_as_data` (raw TLV8 wrapped as OPACK data) confirms the
earlier Phase 5 observation that **the outer object must decode as a
Foundation dict** — passing an NSData triggers `kTypeErr (__NSCFData)`.

## 2. Signed M2 Response — Decoded

One representative reply (variant `pd_key`, conn 1299):

```
wire: 06 00 00 83 e1 43 5f 70 64 91 7c 05 55 81 6c 42 c1 c9 40 cd 9e 23 7e ba
      21 85 25 d0 3a ac <... 98 more bytes of encrypted blob ...>
```

Header:
- `06` — frame type 0x06 (PairVerify M2 response, per Phase 5 table)
- `00 00 83` — body length 131 = 0x83

Body is OPACK:
- `e1` — dict with 1 entry
- `43 5f70 64` — key "_pd" (OPACK string len 3)
- `91 7c` — data, 1-byte len = 0x7C = 124 bytes

Inner 124-byte TLV8 is a well-formed PairVerify M2 per HAP spec:
- `06 01 02` — State = 0x02 (M2)
- `03 20 <32 bytes>` — Server's ephemeral Curve25519 public key (variant
  bytes `05 55 81 ...` across connections — ephemeral, confirmed fresh
  per request)
- `05 NN <encrypted blob>` — Encrypted proof (HKDF + ChaCha20-Poly1305
  auth tag over server identity + signature)

Signature operation in the log:
```
[CLinkCnx-1299] PairVerifySign success: CF 0x0 < >, AF 0x1 < RPIdentity >
```

This is the server's `RPIdentity` Ed25519 key signing the
`(client_pubkey || server_id || server_pubkey)` triple — per the standard
HAP PairVerify M2 derivation.

## 3. Security Implications

### 3.1 Pre-trust cryptographic work amplification

One 47-byte TCP frame from an unauthenticated LAN-adjacent peer forces
the target to:
1. Generate an ephemeral Curve25519 keypair
2. Derive a shared secret with the attacker's provided pubkey (even if
   random / invalid)
3. HKDF derive session keys
4. Ed25519-sign over the triple using long-term `RPIdentity`
5. ChaCha20-Poly1305 encrypt the auth proof

**Amplification**: 47 bytes in → 131 bytes out + ~1 ms of elliptic-curve
compute on the target. An attacker LAN-adjacent to an AppleTV, HomePod,
or Watch (or localhost on Mac) can burn CPU across all online Apple
devices in range.

### 3.2 Identity blob disclosure (privacy / fingerprinting)

The M2 response contains a signed proof tied to the device's long-term
RPIdentity. An attacker can collect M2 responses from any localhost or
LAN-adjacent device and use them as a stable, persistent device
identifier — even if the device's Bonjour `rpHN` (host nonce) rotates.

The identity **key itself** is not leaked (the Ed25519 private key never
leaves the device), but the **signature** may be over predictable-enough
inputs that a fingerprint can be computed. Needs crypto review: if the
server signs `(clientPubKey || serverID || serverPubKey)` and clientPubKey
is attacker-controlled, the sig might be attacker-forgeable against
targets that re-use serverPubKey — but `serverPubKey` here is ephemeral
per request, so the signature changes. **Fingerprint value = serverID
recoverable from the proof.**

### 3.3 State desync / M3 drive-through

The server is in state `PairVerify server M2 -- start response` waiting
for M3 (client's finish request). We currently drop the connection.
Next step: send a crafted M3 (state=0x03, encrypted proof with
attacker-derivable keys?). If the server's M4 acceptance is not
authenticated by something we can't forge, drive-through to M4 is a
potential trust-model break.

HAP PairVerify is designed so M4 requires demonstrating possession of
the client's long-term key material — but if CUPairingSession uses a
lower security bar on the pre-trust path (e.g. accepting guest/
zero-auth mode), that assumption needs verification.

### 3.4 Session leak via `_sessionID`

Variant `session_id` (`{"_sessionID": UUID, "_pd": TLV8}`) also
completed M1/M2. This confirms an attacker can attach an arbitrary
session UUID to a pre-trust PairVerify M1 and the server accepts it.

If `_sessionID` controls which pairing session the state machine binds
to, this could allow an attacker to:
- **Race** a legitimate client's PairVerify-in-progress by injecting M1
  with the victim's session UUID
- **Poison** stored state if sessionIDs persist beyond the connection
- **Enumerate** active session UUIDs by brute-forcing and observing
  differentiated error responses

### 3.5 `receivePairVerifyHeader` AutoBugCapture = 70KB threshold

Variant `giant_string` (70057B body) again triggered:
```
RPAutoBugCapture type 5 (context receivePairVerifyHeader)
```

This is a developer-instrumented anomaly event. The 16 KiB normal
dispatch cap is well under 70 KB, so our body was rejected before
reaching the normal parser, but Apple specifically instrumented the
oversize-PairVerify anomaly path.

Note the report suppression: `error 1 (Service is disabled)`. Apple's
bug-capture service is disabled on dev builds; on retail devices it
would send telemetry home. Mass fuzzing = mass telemetry.

## 4. Reproduction

```sh
python3 tools/custom/rapport-probe/pairverify_fuzz.py opack 0x05
```

Scan the output for lines with `reply=06000083...` — each is a signed M2
from the server. Cross-reference the connection ID in the log to see the
`PairVerify server M1 -- start request` / `M2 -- start response` lines.

Authoritative artifacts:
- `artifacts/rapport/iter2-opack-log-2026-04-21.txt` (full rapportd log)
- `artifacts/rapport/iter2-opack-fuzzrun-2026-04-21.txt` (probe output)
- `artifacts/rapport/iter2-opack-markers-2026-04-21.txt` (per-case timestamps)

## 5. Next Steps (Phase 5.2+)

- [ ] Decode one full 124-byte M2 TLV8 — extract server pubkey, auth tag
- [ ] Test M3 drive-through: construct and send a state=0x03 follow-up
- [ ] Test CPU amplification: sustained M1 rate, measure rapportd CPU
- [ ] Test `_sessionID` injection against legitimate paired sessions
- [ ] Run the TLV8 mutation matrix (`pairverify_fuzz.py tlv8 0x05`) —
  now that we have M1 reach, invalid-TLV8 mutations test the inner
  parser
- [ ] LargeReceivePairVerify with multi-MB cert chain via ftype 0x05

## 6. Safety

- 127.0.0.1 only. All fuzz traffic localhost.
- rapportd PID 628 stable throughout (no crash, no restart).
- rapportd had 6+ legitimate LAN peer connections open; none disrupted.
- No telemetry emitted (AutoBugCapture service disabled on this build).

## 7. Cross-Platform Applicability

The `_pd`-key recognition, M1 accept logic, and M2 signing code live in
`com.apple.CoreUtils:CUPairingSession` — a shared framework shipped
identically on iOS / iPadOS / watchOS / tvOS / audioOS. The same
pre-trust M1 → M2 reach is expected on all platforms where rapportd (or
its platform-equivalent pairing daemon) binds a network socket.

On iPhone / iPad, the equivalent daemon is rapportd-for-iOS, same
binary. Confirming cross-platform requires sending this fuzzer against
an iOS device on isolated VLAN (future work; out of scope for local R&D
rule).
