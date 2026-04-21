# rapportd Phase 7 — Unauthenticated PreAuth frame channel (ftype 0x0A/0x0B)

**Follows from:** `rapportd-phase5.3-identity-disclosure.md` (IDEA-001 DONE)
**Date:** 2026-04-21
**Target:** MacBook Neo, rapportd v715.2, TCP 49152, PID 628 throughout
**Context:** IDEA-003 iteration 2. While probing for the
`LargeReceivePairVerify` path, a nearby-ftype sweep (0x00..0x1F with
oversize body) uncovered an unauthenticated PreAuth request/response
protocol I had not previously characterized. This is a new finding,
parallel to the LargeReceive goal.

## Summary

**ftype 0x0A is a pre-trust unauthenticated `PreAuthRequest` handler.
ftype 0x0B is the corresponding `PreAuthResponse`.** Any local or
LAN-adjacent peer on TCP 49152 can fire a PreAuthRequest with an OPACK
dictionary body and receive a response frame containing
`{"_sv": "715.2"}` — rapportd's protocol version.

The handler has three properties that matter:

1. **Content-insensitive.** OPACK-empty, `{_sv: "0.0"}`, `{_req: "ver"}`,
   `{_req: "_pairIdentity"}` — all produce the same 15-byte
   `PreAuthResponse: {_sv: "715.2"}` reply. The handler only inspects
   that the body is parseable OPACK; it doesn't branch on keys or values.

2. **Size-insensitive once the frame is acceptable OPACK.** Bodies of
   0, 1, 16, 1 KiB and 16 MiB − 100 all produce the **same** response.
   Even when the frame length triggers the Large Frame instrumentation
   path (`Large Frame: Received header. Start receiving 16777126 byte
   body` → `RPAutoBugCapture type 4 (receiveFrameHeader)`), rapportd
   continues to process the PreAuth body and replies. **The auto-bug-
   capture is advisory, not rejective, on this path.**

3. **No pairing required.** The connection stays in state `SPairWait`
   the entire time. No PairVerify, no session key. The PreAuth reply is
   cleartext OPACK, frame-type 0x0B.

## Wire-format details

### Request (client → server), ftype 0x0A:

```
+----+-------------+----------------------------+
| 0A | u24 bodylen | OPACK dict (any)           |
+----+-------------+----------------------------+
```

Empty body (len=0) produces no reply. Non-OPACK garbage produces no
reply. Any parseable OPACK dict produces a reply.

### Response (server → client), ftype 0x0B:

```
0b 00 00 0b e1 43 5f 73 76 45 37 31 35 2e 32
^  ^--u24--^ ^^ ^^ ^^^^^^^^ ^^ ^^^^^^^^^^^^^^^
|  len=11    |  |   "_sv"   |  "715.2"
ftype 0x0B   |  3-char str  5-char str
             |
             OPACK dict with 1 key (0xE1)
```

Decoded OPACK: `{"_sv": "715.2"}` — 15 bytes total on the wire.

## Observed log evidence

```
rapportd[628]: [com.apple.rapport:CLinkCnx] [3770] Received PreAuthRequest: { "_sv" : "1", }
rapportd[628]: [com.apple.rapport:CLinkCnx] [3770] Send PreAuthResponse: { "_sv" : "715.2", }
rapportd[628]: [com.apple.rapport:CLinkCnx] [3777] Large Frame: Received header. Start receiving 16777126 byte body
rapportd[628]: [com.apple.rapport:RPAutoBugCapture] Failed to send report of type 4 (context receiveFrameHeader) …
rapportd[628]: [com.apple.rapport:CLinkCnx] [3777] Send PreAuthResponse: { "_sv" : "715.2", }
```

The 16 MiB "Large Frame" path does NOT short-circuit PreAuth; the
`Send PreAuthResponse` still fires. Identical reply for every size.

## Why this matters

### 1. Unauthenticated version-fingerprinting primitive

A LAN-adjacent attacker (without any pairing, entitlement, or Bonjour
advertisement) can version-fingerprint every rapportd host on reach:

- macOS 26.4.1 → 715.2
- iOS 18.x / iPadOS 18.x → probably ~same version family
- watchOS / tvOS / homePodOS → ditto
- older macOS (14.x, 15.x) → different version string

Without authentication, this maps OS version across the local network
via a single TCP probe. This is not catastrophic on its own, but it
simplifies targeting — every CompanionLink host on the LAN silently
announces its Rapport build number to any peer. Typical pre-attack
reconnaissance.

### 2. Large Frame instrumentation bypass

The auto-bug-capture type 4 `(context receiveFrameHeader)` fires on
every large-frame PreAuth body, but the handler continues to reply.
Design intent on a retail device: diagnostic telemetry will be sent to
Apple for each oversize peer. On this research machine, the diagnostic
service is disabled (`error 1 (Service is disabled)`) and the reports
fail locally.

This creates an interesting asymmetry:
- Apple **intends** for retail devices to report oversize peers.
- But the responding handler **still** processes the frame and replies.
- An attacker can therefore force the daemon to burn CPU decoding an
  oversize OPACK dict and still observe the reply, at the cost of
  triggering telemetry on retail peers.

If an attacker specifically wants to probe versions without triggering
the auto-bug-capture, they can keep body length < the Large Frame
threshold (empirically ≥ 8 MiB based on Phase 4 evidence; the PreAuth
handler itself doesn't cap). Normal-size probes (tens of bytes) trigger
no telemetry at all.

### 3. Amplification / traffic asymmetry

Attacker sends 32 KiB / 1 MiB / 16 MiB OPACK dict — rapportd parses
the entire OPACK payload, then replies with the 15-byte
`PreAuthResponse`. Not a traditional amplification (the reply is
smaller than the request), but the opposite: **large OPACK input
forces large OPACK decode work, small reply**. Suitable for
CPU-exhaustion / "work-asymmetry" DoS when many PreAuthRequests are
streamed in parallel. Not tested here; no SYN flood, no LAN traffic.

## Frame-type map (updated, Phase 7)

New entries confirmed from Phase 7 log evidence:

| Byte | Symbol (from log output) | Reply? | Pre-trust reach |
|-----:|---------------------------|:------:|:---------------:|
| 0x01 | *silent, probably keepalive* | — | ✅ (Phase 3/4) |
| 0x03 / 0x04 | PairSetup M1/M3, M2/M4 | — | ✅ (Phase 5) |
| 0x05 / 0x06 | PairVerify M1/M3, M2/M4 | ✅ via M2 | ✅ (Phase 5) |
| 0x07 | U_OPACK (unencrypted OPACK) | — | ✅ (Phase 5) |
| **0x09** | **P_OPACK (plain OPACK)** | — | ✅ (Phase 7, new) |
| **0x0A** | **PreAuthRequest** | **✅ with 0x0B** | ✅ (Phase 7, new) |
| **0x0B** | **PreAuthResponse** | — (response-only) | — |
| 0x10 | SessionStartRequest | — | unhandled pre-trust |
| **0x11** | **SessionStartResponse** | — | unhandled pre-trust (Phase 7) |
| **0x12** | **SessionData** | — | unhandled pre-trust (Phase 7) |

PairSetup/PairVerify message-direction mapping (0x03 vs 0x04, 0x05 vs
0x06) is inferred from Apple's standard send/receive frame pair
pattern; direct probing would confirm.

## Relationship to LargeReceivePairVerify (IDEA-003 goal)

**Negative result:** PreAuth is not the LargeReceivePairVerify path.
No LargeReceivePairVerify log lines fired, no state transition beyond
SPairWait. The `LargeReceivePairVerify` string in the binary clusters
with `LargeSend` / `LargeReceive` / `Assertion` / `Stale-Client`, all
of which look like **connection-state enum values**, not frame types.

Next step for IDEA-003 (iteration 3): test hypothesis D — HAP TLV8
FragmentData (type 0x0C) streaming across multiple frame-type-0x05
PairVerify M1 frames, which is the classic HAP spec mechanism for
bodies > 16 KiB. PairVerify M3 with very large encrypted cert data is
the most likely real-world consumer.

## Tools created (this iteration)

- `tools/custom/rapport-probe/large_receive_probe.py` — four-hypothesis
  LargeReceive probe (A/B/C/D). Hypothesis A surfaced this finding.
- `tools/custom/rapport-probe/ftype_0a_probe.py` — focused ftype 0x0A
  characterization: size matrix, content sensitivity, neighbor
  comparison.

## rapportd stability

PID 628 throughout iteration 2 (+30 probes). No crashes, no panics,
no state corruption.

## Verification matrix

| Test | Result | Evidence |
|------|--------|----------|
| Empty-OPACK body on ftype 0x0A | reply `{_sv: "715.2"}` | log `Received PreAuthRequest: { }` |
| `{_sv: "0.0"}` body | reply `{_sv: "715.2"}` | log `Received PreAuthRequest: { "_sv" : "0.0" }` |
| 16 MiB − 100 padded body | reply `{_sv: "715.2"}` | log `Large Frame: ... 16777126 byte body` then `Send PreAuthResponse` |
| Non-OPACK random 128B | no reply | connection closed by Abort reads (peer EOF) |
| Empty body (len=0) | no reply | no log entry |
| Ftype 0x09 req-ver | `Ignoring unhandled frame 0x09 (P_OPACK)` | log confirms 0x09 = P_OPACK |
| Ftype 0x11 req-ver | `Ignoring unhandled frame 0x11 (SessionStartResponse)` | log confirms 0x11 |
| Ftype 0x12 req-ver | `Ignoring unhandled frame 0x12 (SessionData)` | log confirms 0x12 |

## Suggested future work

- Mutate OPACK structure inside PreAuthRequest to find decoder bugs
  (deeply-nested dicts, integer-overflow lengths, type confusions).
  The handler is OPACK-permissive — it accepts any parseable OPACK
  and replies — so anything that crashes the OPACK decoder becomes a
  pre-trust DoS on every Apple device on the LAN.
- Characterize P_OPACK (ftype 0x09) — "Plain OPACK" — which currently
  goes through `Ignoring unhandled frame 0x09 (P_OPACK)` at SPairWait,
  but might be handled in a different state.
- Characterize SessionData (ftype 0x12) — name suggests post-pair
  encrypted session traffic, so probably not reachable pre-trust, but
  confirm.
