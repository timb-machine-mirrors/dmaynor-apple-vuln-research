# rapportd Phase 7 — IDEA-003 goal refuted: LargeReceivePairVerify is a telemetry label, not a parser path

**Follows from:** IDEA-003 thesis in `research-ideas.md` (Phase 5.1 iteration 2
tentative observation: "`LargeReceive` path needs the 8-byte-length Large
Frame encoding — deferred to IDEA-003").
**Date:** 2026-04-21
**Target:** MacBook Neo, rapportd v715.2, TCP 49152, PID 628 throughout

## Summary

IDEA-003 assumed `LargeReceivePairVerify` was a reachable parser path
capable of accepting >16 KiB PairVerify bodies (cert chains). That
assumption is wrong. `LargeReceivePairVerify` is the name of
**RPAutoBugCapture issue type 5** — a developer-instrumented telemetry
category for "peer sent oversize PairVerify frame." It is a label for
bug reports, not a wire-format mode.

Iteration 2 evidence:

- **String enum confirmed:** A 6-entry enum lives at file offset
  `0x1a64bb` in rapportd (and a second copy at `0x3bb41f`):

  ```
  index  string
    0    Unknown
    1    Assertion
    2    Stale-Client
    3    LargeSend
    4    LargeReceive
    5    LargeReceivePairVerify
  ```

  This enum is the `issueType` parameter in
  `-[RPAutoBugCapture reportIssueOfType:issueContext:processName:…]`.
  Log evidence over two research sessions confirms the mapping:

  | type | context string | observed frame class |
  |-----:|----------------|----------------------|
  | 4 | `receiveFrameHeader` | CompanionLink top-level frame length ≥ ~4-8 MiB |
  | 5 | `receivePairVerifyHeader` | PairVerify body length > 16384 bytes |

- **PairVerify acceptance cap is exactly 16384 bytes (2^14, = 16 KiB):**

  ```
  size=16384  reply=YES (135B M2)
  size=16385  reply=NO
  size=16384  reply=YES
  size=16385  reply=NO   (reverified, deterministic)
  ```

- **Every frame with len > 16384 triggers RPAutoBugCapture type 5**
  (`context receivePairVerifyHeader`). The auto-bug-capture is rate-
  limited to ~1/5s. Sample log:

  ```
  [com.apple.rapport:RPAutoBugCapture] Failed to send report of type 5
    (context receivePairVerifyHeader) for process rapportd
  [com.apple.rapport:RPAutoBugCapture] Failed to report issue of type 5
    (context receivePairVerifyHeader) for process rapportd:
    error 1 (Service is disabled)
  ```

  Telemetry fails locally on this research machine (diagnostics
  service disabled). On a retail device it would reach Apple's
  symptom reporter.

- **There is no separate LargeReceive PairVerify path.** The PairVerify
  parser only accepts ≤ 16384-byte bodies. Oversize bodies are silently
  dropped AFTER the top-level frame is fully received (TCP peer
  streams the whole body; rapportd reads it all then discards without
  invoking CUPairingSession).

- **There is no 8-byte-length Large Frame encoding.** The wire format
  is consistently `[u8 ftype][u24 BE length][body]`. The "Large Frame"
  log (at ≥ ~4-8 MiB top-level length) uses the SAME header format —
  it's just a size-based branch inside the receiver that triggers the
  telemetry. The u24 length already allows up to 16 MiB−1.

## Consequence for IDEA-003 goal

Goal as written ("Send a frame that routes into LargeReceivePairVerify
and explore its TLV/certificate-chain parser with malformed input") is
unreachable because the path does not exist. IDEA-003 closes as **DONE
via refutation**.

The iteration 2 deferred observation ("LargeReceive path needs the
8-byte-length Large Frame encoding") was a misread of the binary — the
"8-byte length" speculation was never supported by wire evidence.

## Collateral findings (worth keeping)

These are the useful iteration-2 byproducts that would otherwise be
lost if the finding was tracked only as "refuted":

### 1. ftype 0x0A = PreAuthRequest (unauthenticated, pre-trust)

See sibling file `rapportd-phase7-preauth-frame-discovery.md`. Fully
characterized: content-insensitive, size-insensitive up to 16 MiB,
replies `{"_sv": "715.2"}` for any parseable OPACK body. Version-
fingerprinting primitive on every Apple device on the LAN.

### 2. Newly identified frame types

Confirmed via `Ignoring unhandled frame 0xNN (NAME)` log format:

- `0x09 = P_OPACK` (Plain OPACK — unhandled in SPairWait)
- `0x0A = PreAuthRequest` (handled pre-trust, replies 0x0B)
- `0x0B = PreAuthResponse` (response-only)
- `0x11 = SessionStartResponse`
- `0x12 = SessionData`

### 3. Exact PairVerify cap discovered

The 16384-byte cap is relevant for defensive IDS/IPS rules:

- **Signature: ftype 0x05 with u24 length > 16384 from an unpaired peer
  is anomalous in the CompanionLink protocol.** Every legitimate
  PairVerify M1/M2 body is well under 1 KiB. Any peer sending a larger
  body is almost certainly probing the parser.

### 4. Telemetry rate-limit is ~1 report per 5 seconds

RPAutoBugCapture batches retry attempts to 1/5s. Attackers aware of
this could choose to stay inside the rate-limited window to avoid
polluting telemetry.

### 5. RPAutoBugCapture issue-type enum discovered

```
0 = Unknown
1 = Assertion
2 = Stale-Client
3 = LargeSend
4 = LargeReceive
5 = LargeReceivePairVerify
```

Other rapportd bug-capture triggers to watch for in the field:
- type 3 (LargeSend): rapportd itself sends oversize frame to peer.
  Could be a local-process bug or a compromised daemon exfiltrating
  data.
- type 2 (Stale-Client): unclear trigger; possibly a peer that holds
  an outdated pairing identity. Investigate separately.

## Tools created (iteration 2 total)

- `tools/custom/rapport-probe/large_receive_probe.py` — 4-hypothesis
  LargeReceive probe (A ftype sweep / B multi-byte type / C u64 length
  / D TLV8 fragmentation).
- `tools/custom/rapport-probe/ftype_0a_probe.py` — ftype 0x0A
  PreAuthRequest characterization.
- `tools/custom/rapport-probe/pairverify_cap_probe.py` — binary search
  of the PairVerify body-length cap.

## rapportd stability

PID 628 stable throughout all probing (~100 probes over iteration 2).
No crashes, no panics, no state corruption.

## Status change

IDEA-003 → `Status: DONE`, `Outcome: thesis refuted — LargeReceivePairVerify
is RPAutoBugCapture issueType 5 string, not a parser path. PairVerify
body cap is exactly 16384 bytes; oversize bodies fire type-5 telemetry
on retail devices, ≈1 report / 5s`.
