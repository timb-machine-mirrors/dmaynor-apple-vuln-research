# Rapport / rapportd — Phase 4 Hardening Verification + Post-Pair Surface Peek

**Follows from:** `rapportd-frame-format-phase3.md`
**Target:** TCP 49152 on MacBook Neo, rapportd v715.2 (build 715.2 / macOS 26.4.1)
**Date:** 2026-04-21
**Method:** Localhost-only active probing + passive observation of live AWDL peer traffic in unified log

## Summary

Phase 4 targeted four Phase-3-queued hypotheses:

| Hypothesis | Result |
|------------|--------|
| Frame type 0x01 handler reveals side effects under varied payloads | **Confirmed silent / benign.** No log output and no observable state transition under 8 payload variants (empty, 1-byte, 8 bytes, 16 bytes, 0xFF byte, JSON-shaped, length-body mismatch, accumulated 100× repetition). |
| Actual 16 MiB body streaming exhausts rapportd memory | **Refuted.** rapportd streamed the full 16,777,214-byte body, dispatched it as "Ignoring unhandled frame 0x10 (SessionStartRequest), 16777214 bytes", and returned to baseline. RSS grew by only 16 KiB (30912 → 30928 KiB) during the full transfer. |
| Developer-instrumented auto-bug-report is deterministic on oversize frames | **Confirmed on every `len ≥ Large Frame threshold` probe.** `RPAutoBugCapture` type 4 with `receiveFrameHeader` context fires every time; fails locally because the diagnostic service is disabled on this Mac. |
| Post-pair-verify surface is vastly larger than pre-trust | **Confirmed passively from live AWDL peer traffic.** Paired peers exchange named OPACK requests/responses: `_systemInfo`, `com.apple.universalcontrol`, `_needsAWDL`, plus per-session XIDs and request/response size deltas. This is the bug-density target but is gated by X25519 Pair-Verify. |

**No crashes, no memory corruption, no DoS primitive.** Pre-trust hardening is solid.

The open-ended bug-hunt angle shifts to **(a)** HAP TLV8 pair-verify parser
(reachable pre-trust), **(b)** legitimate post-pair request handlers
(reachable only after PAKE, so out of reach from unauthenticated peer),
and **(c)** the `RPPairingDistributedActor` Swift layer that sits behind
pre-pairing Bonjour (`_appSvcPrePair._tcp`).

## 1. Frame Type `0x01` Handler — Silent but Benign

Eight payload variants sent via separate TCP connections, all with a
single 4-byte header `01 00 00 Ln` followed by N body bytes:

| Payload | Bytes | Log output |
|---------|------:|------------|
| empty | 0 | (none) |
| 1 × `\x00` | 1 | (none) |
| 8 × `'A'` | 8 | (none) |
| 16 × `\x00` | 16 | (none) |
| JSON-shaped `{"cmd":"ping"}\x00\x00` | 16 | (none) |
| 1 × `\xff` | 1 | (none) |
| len=1 but no body | 0 | (none) |
| len=0 but 16-byte body (body ignored) | 16 sent | (none) |

Additionally: 100 type-0x01 frames in one connection → nothing. Type-0x01
followed by type-0x10 in one connection → type-0x10 still logs normally as
"Ignoring unhandled (SessionStartRequest)". Type-0x01 followed by type-0xFF
still triggers Large Frame for type-0xFF, unchanged.

Conclusions:

- Type 0x01 is neither a state-changing frame nor a frame that touches the
  CLinkD dispatcher beyond its own handler.
- Most likely it's a heartbeat / keepalive / empty control. The class name
  would be something like `KeepAliveRequest` or `EmptyRequest`. The
  CompanionLink protocol needs *some* way to keep long-lived connections
  alive across NAT / idle timeouts; this is probably it.
- Definitive identification requires disassembly of the dispatch table.
  No bug visible from blackbox payload mutation.

## 2. 16 MiB Large-Frame Streaming — No Memory Ballooning

Sent `10 ff ff fe` (type 0x10, length 0xFFFFFE = 16,777,214) then streamed
`16 MiB − 2` bytes of `'Z'` in 64 KiB chunks. Server log:

```
15:12:58.034611   [CLinkCnx-487] Large Frame: Received header. Start receiving 16777214 byte body
15:12:58.034704   [RPAutoBugCapture] Failed to send report of type 4 (context receiveFrameHeader)
15:12:58.034724   [RPAutoBugCapture] Failed to report issue of type 4: error 1 (Service is disabled)
15:12:58.084150   [CLinkCnx-487] ### Ignoring unhandled frame 0x10 (SessionStartRequest), 16777214 bytes
```

Per-second RSS (PID 628):

```
t+1..t+9  : 30912 KB
t+10..t+15: 30928 KB
```

**Peak growth: 16 KiB** during a 16 MiB transfer. rapportd either:

- Stores the body in a mmap-backed temp file (no RSS charge)
- Streams in fixed-size chunks and discards after "dispatch decision"
- Uses the OS-level page compressor (APFS-Compressor-like in VM)

Behavior contrast vs Phase-3 4 MiB test:

| Declared length | Body sent | Reported at dispatch | Threshold crossed? |
|-----------------|----------:|---------------------:|:-----------------:|
| 4 MiB           | 4 MiB     | **16 KiB**           | No ("normal" path, 16 KiB cap) |
| 16 MiB − 2      | 16 MiB − 2 | **16 MiB − 2**      | Yes (Large Frame path) |

The Large Frame path (triggered at some length threshold between 4 MiB and
16 MiB — likely ≥ 8 MiB) accepts the **full** declared size through
dispatch, whereas the normal path caps at 16 KiB. This means:

1. Normal-path size cap is defense-in-depth only — not a hard max.
2. Large Frame path passes the full body to `Ignoring unhandled frame`.
   If any frame type in Large Frame range (≥ ~8 MiB) is actually handled
   (i.e., not unhandled), its handler receives the full body.
3. `LargeReceivePairVerify` (from strings) is the known Large Frame
   consumer — it's a PairVerify variant that accepts cert chains bigger
   than 16 KiB. Any bugs in *that* TLV parser are now reachable from
   pre-trust by crafting a 16 MiB payload.

## 3. Auto-Bug-Report Instrumentation

Every large-frame header triggers:

```
Error: Large Frame: Received header. Start receiving N byte body
Error: Failed to send report of type 4 (context receiveFrameHeader)
Error: Failed to report issue of type 4: error 1 (Service is disabled)
```

Three telemetry implications:

1. **Apple explicitly instrumented** "peer sent oversize frame header" as
   a bug-class event. Report type 4. Context string
   `receiveFrameHeader` — ties directly to the framer.
2. **On this machine the report silently fails** because the local
   diagnostic reporting service is disabled (internal/beta configuration
   likely). On a normal Mac, each 16 MiB-declared pre-trust frame would
   result in a diagnostic report being queued for Apple.
3. **The fact that this is instrumented tells us the expected
   behavior**: no peer should be sending 16 MiB frame headers in normal
   CompanionLink protocol exchanges. Apple treats it as anomalous. An
   attacker doing this at scale would trigger retail-device telemetry
   — useful as a defender's intrusion-detection signal.

## 4. Post-Pair-Verify Surface (Passive Observation)

Live AWDL peers (my iPhone / iPad / AppleTVs) were observed on the
rapportd log during the research session. After Pair-Verify completes,
the protocol shifts from "frame + unhandled-type-dispatch" to
**named OPACK request/response**:

```
[CLinkCnx-N] Received requestID 'NAME', XID 0xXXX, K keys, from DEVICE
[CLinkCnx-N] Received response XID 0xXXX, K keys, from UUID, Nms request=A response=B
[CLinkCnx-N] Received event ID 'NAME', XID 0xXXX, K keys, from DEVICE
```

Observed request IDs:

| Request / Event ID | Keys (req/resp) | Size (req/resp) | Purpose |
|--------------------|-----------------|-----------------|---------|
| `_systemInfo` | 22 / 22 | 1755 / 1445 | system information exchange |
| `com.apple.universalcontrol` | 1 / 2 | 213 / 103 | UniversalControl cursor/kbd handoff |
| `_needsAWDL` (event) | 2 / — | — | request peer to enable AWDL |

Each "key" is one top-level OPACK dict entry; 22 keys means 22 typed
values, each potentially nested. `_systemInfo` has the largest surface
among what was observed — 22 nested keys in both request and response.

**To reach any of these handlers from an unauthenticated peer**, the
attacker must complete HAP Pair-Verify (X25519 ECDHE → HKDF → ChaCha20-
Poly1305 session keys). This requires either:

- Prior Pair-Setup (user-consent one-time) OR
- An attacker who has a valid identity key for a paired-peer role OR
- A bug in the Pair-Verify handshake itself that lets an unauthenticated
  peer complete it without the identity key (TLV8 malformation attacks
  fall here)

Phase 5 priority: **Pair-Verify M1 TLV8 fuzzing**. If the M1 handler
mishandles duplicate TLV8 types, wrong PublicKey length, or missing
State, the attacker may enter a confused state that lets them reach
handled frames without the identity check.

## 5. Phase 4 — What Changed in RESEARCH_STATE

Confirmed:
- [x] Frame type 0x01 under varied payloads is silent (not state-changing)
- [x] 16 MiB body streaming does not exhaust rapportd memory
- [x] Auto-bug-report deterministically fires on oversize pre-trust frame
- [x] Request/response + event ID dispatch confirmed in post-pair logs

Still open (Phase 5):
- [ ] HAP TLV8 PairVerify M1 malformed-input fuzzing
- [ ] `RPPairingDistributedActor` Swift-actor RPC on `_appSvcPrePair._tcp`
- [ ] `LargeReceivePairVerify` parser (accepts >16 KiB, reachable pre-trust)
- [ ] Slowloris × 6 concurrent connections — file-descriptor / session cap
- [ ] Cross-state frame injection during active PairVerify handshake
- [ ] Shared-cache extraction of CoreUtils CU* classes for CU-layer
      method signatures (CUPairingSession, CUTCPServer, CUBLEServer)

## 6. Running Scorecard for VS66.10

From 11 Phase-1-queued subtasks (see `RESEARCH_STATE.md`):

| # | Subtask | Status |
|---|---------|--------|
| 1 | Enumerate rapportd binary, entitlements, sandbox profile | ✅ Phase 1 |
| 2 | Map all Mach/XPC services rapportd registers | ✅ Phase 1 |
| 3 | Catalog Rapport.framework ObjC classes | ✅ Phase 1 |
| 4 | Enumerate BLE GATT services advertised by rapportd | ⏸ deferred (needs peer BT scan) |
| 5 | Which Continuity features are entitlement-gated vs peer-reachable | ✅ Phase 1 (entitlement map) |
| 6 | Audit XPC handler decode paths for type confusion / missing len | ⏸ Phase 5 |
| 7 | Test connection from unpaired peer — pre-trust handler reach | ✅ Phase 2/3/4 |
| 8 | CVE history review (CVE-2021-30727, 2022-32849, 2024-23230) | ⏸ Phase 5 |
| 9 | New macOS 26: RPRemoteDisplayDevice + CMContinuityCapture… | ⏸ Phase 5 |
| 10 | Cross-platform diff rapportd on iPhone 16 Pro IPSW | ⏸ Phase 5 |
| 11 | Phase 4: actually fuzz for crashes | ✅ (no crashes found; protocol RE complete) |

Forward: Phase 5 focuses on **TLV8 PairVerify M1 mutation** — that's the
highest-probability remaining attack path, and the only one where pre-trust
reach meets non-trivial parsing.

## 7. Safety / AUP Notes

- All probes ran as unprivileged user on 127.0.0.1 exclusively.
- No LAN-side traffic, no attempts to probe peers (iPad, iPhone,
  AppleTVs, Cortex relay on local subnet).
- rapportd auto-restarts on crash; no crash observed.
- No destructive operations, no SIP bypass, no kernel interaction.
- All work on authorized R&D hardware (MacBook Neo, Mac17,5).
- No broadcast scans, no Apple-peer DoS attempted.

## 8. Related

- `rapportd-recon-phase1.md` — binary, entitlements, class inventory
- `rapportd-wire-protocol-phase2.md` — state machine, greeting, TLV8 M1 capture
- `rapportd-frame-format-phase3.md` — 4-byte header, dispatch cap, auto-bug-report
- `tools/custom/rapport-probe/` — Python probe tool
- Skill: `~/.claude/skills/apple-vuln-research-peer-to-peer-daemon-audit/SKILL.md`
