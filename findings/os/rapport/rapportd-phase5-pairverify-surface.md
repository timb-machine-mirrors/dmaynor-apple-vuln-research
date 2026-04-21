# Rapport / rapportd — Phase 5 PairVerify/PairSetup Pre-Trust Reachability

**Follows from:** `rapportd-phase4-hardening.md`
**Target:** TCP 49152 on MacBook Neo, rapportd v715.2, macOS 26.4.1
**Date:** 2026-04-21
**Method:** Localhost-only active probing; OPACK-wrapped frame construction

## Summary

Phase 5 establishes a previously-unstated fact: **both PairSetup and
PairVerify are pre-trust reachable on TCP 49152 without any prior
pairing, authentication, or entitlement.** The frame body format is
OPACK (Apple's typed binary serialization), not raw HAP TLV8 as Phase 2
hypothesized. Sending a 40-byte body that happens to start with `0x06`
(interpreted by OPACK as NSDate type marker) produces:

```
### PairSetup server receive failed: kTypeErr (Bad PairSetup request object type __NSDate)
### PairVerify server receive failed: kTypeErr (Bad PairVerify request object type __NSDate)
```

This is the first concrete confirmation that the unpaired-peer attacker
can route traffic into the PairSetup state machine — the same state
machine used for initial user-consent pairing. **If PairSetup accepts
an attacker request without user consent (retail devices do not, gated
by `setPairSetupACL:` / `setPairSetupDisabled:`), that is CVE-grade
unauthorized pairing.** If PairVerify has an OPACK or TLV8 bug, that
is pre-trust kernel-equivalent impact on all Apple devices running this
protocol (iPhone / iPad / Watch / AppleTV / HomePod / Mac).

This phase does NOT yet confirm a usable bug. It confirms:

1. **Pre-trust reach** to PairSetup + PairVerify receive paths
2. **OPACK** wire format for pre-trust Pair\* requests
3. **Reliable fuzzing oracle** — type mismatch errors distinguish
   "body decoded as wrong Foundation class" from "OPACK decode failed
   outright" from "PairVerify TLV8 inner decode failed"

No crashes, memory corruption, or state desync yet.

## 1. Discovery — Wire Format Is OPACK, Not Raw TLV8

Phase 2 captured an *authenticated peer* sending TLV8 bytes and
concluded the Pair-Verify wire format is raw HAP TLV8. Phase 5 refutes
the naive interpretation by sending raw TLV8 to the pre-trust path and
reading back an NSDate type-check error:

```
Client: [ftype][len u24 BE][06 01 01 | 03 20 <32B pubkey> | 19 01 01]
                                  ^^ first byte of body
Server log:
  ### PairVerify server receive failed: kTypeErr
      (Bad PairVerify request object type __NSDate)
```

The server's first action on the body is `OPACK decode` into a
Foundation object. OPACK type byte 0x06 decodes as NSDate (8-byte
double following); our body's next 8 bytes `01 01 03 20 41 41 41 41`
interpreted as IEEE double = 2,261,634.25 seconds since 2001-01-01.
The decoder returned a valid NSDate, which failed the type check in
the PairVerify server ("expected NSDictionary").

**Implication:** the real peer's PairVerify M1 body is an
OPACK-encoded **NSDictionary** whose values include the HAP TLV8 blob
as an NSData. Legitimate key candidates (from `strings` and CUPairingSession
conventions): `_pd`, `_pv`, `data`, `tlv`, `_x`, `_i`.

## 2. Pre-Trust Reach — PairSetup + PairVerify Confirmed

Reproducible from any unprivileged process:

```bash
python3 tools/custom/rapport-probe/tlv8_fuzz.py find-ftype
# → log shows:
#   ### PairSetup   server receive failed (type __NSDate)
#   ### PairSetup   server receive failed (type __NSDate)
#   ### PairVerify  server receive failed (type __NSDate)
#   ### PairVerify  server receive failed (type __NSDate)
```

Four CLinkCnx connections triggered the error in the same 700ms window,
corresponding to the last four probes in the `0x00..0xFF` sweep. The
exact frame-type bytes that route to PairSetup vs PairVerify are
pending confirmation (`tools/custom/rapport-probe/scan_high.py`
in-flight at time of writing). See Section 4 for hypothesis.

**Key fact:** the connection at SPairWait state, sent an unsolicited
first frame of type-X + OPACK body, reached `PairVerify server receive`
in CUPairingSession (from the `com.apple.CoreUtils:CUPairingSession`
subsystem). No intervening authentication check. No entitlement
required (Python running as user `dmaynor`, no entitlements).

### Novelty vs Phase 4

Phase 4 said: "no crashes, no DoS, pre-trust hardening is solid." Phase 5
corrects that: **pre-trust reach is wider than Phase 4 thought.** The
PairSetup/PairVerify state machines — the core trust establishment code
for all Apple peer-to-peer protocols — are reachable from an
unauthenticated peer. Whether they're *exploitable* depends on bugs
inside CUPairingSession, which is the next Phase 5 mutation target.

## 3. OPACK Wire Format Summary

From binary strings (`U_OPACK`, `E_OPACK`, `P_OPACK`, `OPACKNoCopy`,
`OPACK encode failed`) + public RE work on Continuity / HomeKit:

| Type byte | Meaning | Encoded body |
|-----------|---------|--------------|
| 0x01 | true | no payload |
| 0x02 | false | no payload |
| 0x03 | nil / dict terminator | no payload |
| 0x05 | UUID | 16 bytes |
| 0x06 | NSDate | 8-byte double, seconds since 2001-01-01 |
| 0x08..0x2F | small int | value = byte - 0x08 (0..39) |
| 0x30..0x33 | int8/16/32/64 | 1/2/4/8 bytes BE |
| 0x40..0x60 | string | length = byte - 0x40, utf-8 follows |
| 0x61/0x62/0x63 | string w/ 1/2/4-byte len prefix | utf-8 |
| 0x70..0x90 | data | length = byte - 0x70 |
| 0x91/0x92/0x93 | data w/ 1/2/4-byte len prefix | raw bytes |
| 0xD0..0xDE | dict, N entries | N pairs of OPACK values |
| 0xDF | dict w/ terminator | pairs + 0x03 |
| 0xE0..0xEE | array, N entries | N OPACK values |
| 0xEF | array w/ terminator | values + 0x03 |

Encoder implemented in `tools/custom/rapport-probe/opack.py`.

### Type-confusion attack surface

Each OPACK type byte dispatches to a different decoder. Bug classes:

1. **Type confusion — object passed as wrong type**
   (what we already trigger: NSDate passed where NSDictionary expected)
2. **OPACK decoder bounds** — length-prefixed variants (0x61/0x62/0x63,
   0x91/0x92/0x93, 0xDF/0xEF terminators). Does `0x63 [len]` with
   `len > remaining` OOB-read?
3. **Recursive nesting** — dict inside array inside dict...; what's the
   max depth before stack overflow?
4. **Integer type coercion** — when PairVerify expects `state` as int8,
   does it accept int64 / NSNumber? What about negative values?
5. **String → data and vice versa** — does CUPairingSession treat a
   string with TLV8-like bytes as the TLV8 blob?

## 4. Frame-Type Dispatch (CONFIRMED)

Targeted probes at frame types 0x02..0x07 produced conclusive log
attribution via connection IDs 1238..1243 (sweep of 2026-04-21 15:42):

| Byte | Log behavior | Handler |
|-----:|--------------|---------|
| 0x00 | `Ignoring unhandled (Invalid)` | catch-all |
| 0x01 | silent — no log | keepalive (unconfirmed) |
| 0x02 | `Ignoring unhandled frame 0x02 (?)` | placeholder |
| 0x03 | `PairSetup server receive failed` (or `PSGuest completion failed`) | **PairSetup receive — PRE-TRUST** |
| 0x04 | `PairSetup server receive failed` | **PairSetup receive — PRE-TRUST** |
| 0x05 | `PairVerify server receive failed` | **PairVerify receive — PRE-TRUST** |
| 0x06 | `PairVerify server receive failed` | **PairVerify receive — PRE-TRUST** |
| 0x07 | `Ignoring unhandled frame 0x07 (U_OPACK)` | unencrypted OPACK post-pair |
| 0x10 | `Ignoring unhandled (SessionStartRequest)` | post-pair session start |

4 pre-trust dispatcher bytes confirmed: **0x03, 0x04, 0x05, 0x06**.
0x03/0x04 route to PairSetup; 0x05/0x06 route to PairVerify. Each pair
is likely [request, response] halves of the same protocol (M1/M2 vs
M3/M4), given HAP's 4-state PairVerify and 6-state PairSetup.

## 4b. OPACK Key CONFIRMED: `_pd`

After swapping dict vs array tag prefixes (0xE? vs 0xD?) in the OPACK
encoder, sending `{"_pd": <TLV8 M1 blob>}` (40-byte TLV8 under key `_pd`)
produced the following log sequence on connection 1266 for frame type 0x03:

```
[1266] Server state: CInit -> SAccept
[1266] Server state: SAccept -> SPairWait
[1266] ### PairSetup server completion failed: PSGuest, kNotFoundErr
```

The `PSGuest completion failed, kNotFoundErr` is a **DIFFERENT error
than the earlier `kTypeErr (Bad PairSetup request object type __NSDate)`**.
The former means: OPACK decoded OK → extracted TLV8 from `_pd` key →
state machine recognized M1 → **attempted PSGuest completion but no
Guest pairing session is currently active.**

Similarly for 0x05 (PairVerify): our request went past OPACK decode and
into the HAP TLV8 parsing layer. No kTypeErr — the server accepted
our OPACK-wrapped dict shape.

**This is the reachable depth of pre-trust code**: the pairing state
machine sees our M1 bytes and tries to complete pairing. Whether it can
succeed without a pre-existing session depends on whether the guest
mode is enabled (it's not — the error says "not found"), but this is
already the deepest an unauthenticated peer can reach without doing
valid crypto.

## 4c. Developer-Instrumented Anomaly — `receivePairVerifyHeader`

Fuzzing the OPACK layer with a 70 KiB giant string inside the dict
produced a **new** RPAutoBugCapture event:

```
[RPAutoBugCapture] Failed to send report of type 5 (context receivePairVerifyHeader)
[RPAutoBugCapture] Failed to report issue of type 5 (context receivePairVerifyHeader): error 1 (Service is disabled)
```

This is distinct from Phase 3's type 4 with context `receiveFrameHeader`.
Apple has specifically instrumented "peer sent anomalous PairVerify
request" as a bug-class event. Two implications:

1. **Telemetry:** on retail devices, large pre-trust PairVerify requests
   generate diagnostic reports to Apple. Mass fuzzing would light up
   their defender telemetry.
2. **Implicit IOC:** any peer that sends a giant OPACK body to PairVerify
   is doing something Apple considers unexpected — useful defender
   signature.

## 5. Fuzzing Plan (Phase 5 remainder)

Tools now in place:

1. `tools/custom/rapport-probe/opack.py` — OPACK encoder
2. `tools/custom/rapport-probe/pairverify_fuzz.py` — OPACK-wrapped TLV8
   mutation harness (both OPACK-layer and TLV8-layer variants)
3. `tools/custom/rapport-probe/tlv8_fuzz.py` — raw TLV8 matrix

Attack plan:

### 5.1 OPACK-layer mutations (highest priority)

Target: the OPACK decoder itself, in pre-trust code path. Mutations in
`pairverify_fuzz.py::body_opack_variants()`:

- Dict key variants (`_pd`, `data`, `tlv`, `_x`, `_pv`) — find which
  key CUPairingSession extracts the TLV8 from
- Non-dict root (array, string, UUID) — type confusion on PairVerify
- Deeply nested dicts/arrays — stack exhaustion
- Giant length-prefixed string/data — memory pressure + OOB length
- `0x93` data length > remaining bytes — classic OOB read

### 5.2 TLV8-layer mutations (once OPACK wrapping confirmed)

Target: CUPairingSession's HAP PairVerify parser. Mutations in
`pairverify_fuzz.py::body_tlv8_mutations()`:

- State (0x06) duplicate / missing / oversized / out-of-range
- PublicKey (0x03) length != 32, all-zero, low-order, fragmented
  reassembly to 256+ bytes
- AppFlags (0x19) bit pattern enumeration
- Unknown TLV types (0x20, 0x7F, 0xFF) skipped vs error vs parsed
- Reordered TLV8 items (PubKey before State)
- Truncated final TLV (declared len > remaining)

### 5.3 PairSetup-specific

PairSetup is the initial pairing — normally gated by user consent and
PIN. `setPairSetupACL:` + `setPairSetupDisabled:` suggest an ACL that
may reject remote PairSetup requests.

If on this machine `pairSetupACL = disabled`, the PairSetup path will
reject attacker requests early. If `pairSetupACL = allowed`, attacker
could complete PairSetup without user consent — this would be a full
remote-pairing vulnerability. Phase 5.3 will capture the current ACL
state via `getPairSetupACL` (XPC interface enumerated in Phase 1 for
RPPairingDaemon) and test reachability.

### 5.4 LargeReceivePairVerify (>16 KiB bodies)

Per Phase 4, `LargeReceivePairVerify` accepts frames with bodies up
to 16 MiB − 2 (vs 16 KiB for the normal path). Phase 5.4 will send
OPACK-wrapped PairVerify with an oversize inner TLV (e.g. 4 MiB
cert chain) to exercise the `LargeReceivePairVerify` cert parser
from pre-trust.

## 6. Safety

- Localhost-only. `127.0.0.1:49152` exclusively.
- No LAN peers probed.
- rapportd auto-restarts under KeepAlive on crash; no observed restart.
- No SIP bypass, no kernel, no firmware interaction.
- Authorized R&D hardware (MacBook Neo, Mac17,5).

## 7. What's Next

- [ ] Confirm frame-type bytes that route to PairSetup vs PairVerify
  (scan_high.py correlation)
- [ ] Run `pairverify_fuzz.py opack <ftype>` and `pairverify_fuzz.py tlv8 <ftype>`
- [ ] Identify which OPACK dict key CUPairingSession reads for the TLV8
  blob (bisect by running body_opack_variants with different keys)
- [ ] If any variant reaches `PairStart, PairVerifyServer, 0x400004 < System HomeKit >`
  log — we've achieved pre-trust M1 reach without identity. Escalate.
- [ ] Mutation matrix: OPACK recursion depth, TLV8 fragmentation, PK
  length edge cases, pairing-state desync

## 8. Cross-Platform

`rapportd` is identical across Apple platforms. Any pre-trust
OPACK/PairVerify bug found here is applicable to:

- iPhone (iOS 18/19)
- iPad (iPadOS 18/19)
- Apple Watch (watchOS 11/12)
- AppleTV (tvOS 18/19)
- HomePod (audioOS)

Same protocol (CompanionLink v715.2 as of macOS 26.4.1 / iOS 18.x).
Cross-platform impact tier: CRITICAL if we find a bug that's
reachable at the PairSetup/PairVerify receive code paths.