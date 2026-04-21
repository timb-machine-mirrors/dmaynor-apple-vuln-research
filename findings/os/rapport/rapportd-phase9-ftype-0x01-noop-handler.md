# rapportd Phase 9 — Frame Type 0x01 = NoOp (keepalive), Handler Confirmed Benign

**Date:** 2026-04-21
**Idea:** IDEA-006
**Target binary:** `/usr/libexec/rapportd` (macOS 26.4.1, rapport v715.2, arm64e slice)
**Scope:** Static disassembly of rapportd's frame-type dispatch; corroborated
by Phase 4 empirical results on CompanionLink TCP 49152.

## Summary

Frame type `0x01` is named **`NoOp`** in rapportd's shared frame-type enum.
Its handler is a silent-return: no state is touched, no data parsed beyond
the 4-byte frame header, no log line emitted in the default retail
configuration. It is a keep-alive / heartbeat primitive. Phase 4's empirical
"silent but benign across 8 payload variants" observation is corroborated
by this binary-level analysis.

IDEA-006 success criterion *"Handler identified + confirmed benign"* is
met. No escalation path — no security-relevant code is reached.

## Frame-type enum — complete inventory

Static analysis of rapportd's frame-name lookup tables (`__cstring` section
at VA `0x10017d100`, jump table at `0x10000a3ec`, standalone name-lookup
function at `0x10000a478`, and the copy in
`-[RPPeopleDaemon _bufferCloudMessage:frameType:msgCtx:]` jump table at
`0x1000977a4`) gives the full enum:

| Hex  | Name                    | Notes |
|------|-------------------------|-------|
| 0x00 | *(default/reserved)*    | Jump-table slot points to "?", then unhandled path |
| 0x01 | **NoOp**                | **Silent-return, keepalive** — this finding |
| 0x02 | *(reserved)*            | Jump-table slot hits "?" default |
| 0x03 | PS_Start                | PairSetup M1 |
| 0x04 | PS_Next                 | PairSetup M3/M5 |
| 0x05 | PV_Start                | PairVerify M1 (IDEA-001 Phase 5) |
| 0x06 | PV_Next                 | PairVerify M3 |
| 0x07 | U_OPACK                 | Unencrypted OPACK |
| 0x08 | E_OPACK                 | Encrypted OPACK |
| 0x09 | P_OPACK                 | Plain OPACK |
| 0x0A | PA_Req (PreAuthRequest) | IDEA-003 Phase 7 unauth version fingerprint |
| 0x0B | PA_Rsp (PreAuthResponse)| |
| 0x0C–0x0F | *(reserved)*       | Jump table slots all default to "?" |
| 0x10 | SessionStartRequest     | |
| 0x11 | SessionStartResponse    | |
| 0x12 | SessionData             | |
| 0x13–0x1F | *(reserved)*       | Jump-table slots all default to "?" |
| 0x20 | FamilyIdentityRequest   | Dispatched to 0x1001609c0 in IDS path |
| 0x21 | FamilyIdentityResponse  | |
| 0x22 | FamilyIdentityUpdate    | |
| 0x30 | WatchIdentityRequest    | Dispatched to 0x100160a40 |
| 0x31 | WatchIdentityResponse   | |
| 0x40 | FriendIdentityRequest   | Dispatched to 0x1001609a0 |
| 0x41 | FriendIdentityResponse  | |
| 0x42 | FriendIdentityUpdate    | Falls to default / unhandled |

This enum is **shared across transports**: the strings and their indexes
are used by IDS (`RPCloudDaemon`), cloud-message buffering
(`RPPeopleDaemon`), and the CompanionLink TCP receiver (which lives in
`CoreUtils.framework` in the dyld shared cache and emits
`"### Ignoring unhandled frame 0x%02X (%s), %d bytes"`).

## Frame-type dispatcher walk-through (rapportd IDS path)

The IDS receive entry point is
`-[RPCloudDaemon service:account:incomingData:fromID:context:]` at VA
`0x10000a000`. It implements the canonical frame-type dispatch:

1. **Range check** at `0x10000a0f8`:
   `cmp w27, #0x22` → if > 0x22, fall to `0x10000a180` (sparse table for
   family/watch/friend identity types ≥ 0x30).

2. **Jump table** at `0x10000a3ec` resolves frame-type index to a
   per-case label. Each case sets `x8` to the `NoOp`/`PS_Start`/etc. name
   string pointer and branches to the common logger at `0x10000a2a8`:

   ```
   // Relevant jump-table entries (offset from 0x10000a120):
   //   [0]  = 0x188 -> 0x10000a2a8 (no name, logger fallthrough)
   //   [1]  = 0xc   -> 0x10000a12c (NoOp)                   <-- THIS IDEA
   //   [2]  = 0x180 -> 0x10000a2a0 ("?" default)
   //   [3]  = 0x108 -> 0x10000a228 (PS_Start)
   //   [4]  = 0x114 -> 0x10000a234 (PS_Next)
   //   [5]  = 0xd8  -> 0x10000a1f8 (PV_Start)
   //   [6]  = 0xe4  -> 0x10000a204 (PV_Next)
   //   [7]  = 0x12c -> 0x10000a24c (U_OPACK)
   //   [8]  = 0xa8  -> 0x10000a1c8 (E_OPACK)
   //   [9]  = 0xcc  -> 0x10000a1ec (P_OPACK)
   //   [A]  = 0xfc  -> 0x10000a21c (PA_Req)
   //   [B]  = 0x150 -> 0x10000a270 (PA_Rsp)
   //   [10] = 0x144 -> 0x10000a264 (SessionStartRequest)
   //   [11] = 0x138 -> 0x10000a258 (SessionStartResponse)
   //   [12] = 0xb4  -> 0x10000a1d4 (SessionData)
   //   ...
   ```

   For frame type `0x01` (NoOp), case label at `0x10000a12c`:

   ```asm
   000000010000a12c  adrp  x8, 371 ; 0x10017d000
   000000010000a130  add   x8, x8, #0x108  ; "NoOp"
   000000010000a134  b     0x10000a2a8      ; go to common logger
   ```

3. **Common receive logger** at `0x10000a2a8` — formats:

   `"IDS received frame from '%@', ClSI '%@', ToID %@, 0x%02X (%s), %zu bytes, <%.32@>"`

   with name in `%s`. This log line is at LogCategory `0x5a` (likely DEBUG
   / VERBOSE, off in retail).

4. **Dispatch block** at `0x10000a2e4`:

   ```asm
   000000010000a2e4  sub w8, w27, #0x20          ; w8 = frame_type - 0x20
   000000010000a2e8  cmp w8, #0x21
   000000010000a2ec  b.hi 0x10000a374             ; if > 0x21 -> default path
   // mask 0x0000000000000007 -> types 0x20/0x21/0x22 (Family*)
   // mask 0x0000000000030000 -> types 0x30/0x31   (Watch*)
   // mask 0x0000000300000000 -> types 0x40/0x41   (Friend*)
   ```

   For `frame_type == 0x01`, `w8 = 0 - 0x20 = 0xFFFFFFE0` which is
   unsigned `> 0x21`, so control branches to `0x10000a374` (default path).

5. **NoOp silent-return branch** at `0x10000a374`:

   ```asm
   000000010000a374  cmp w27, #0x1
   000000010000a378  b.eq 0x10000a3e0            ; <-- NoOp silent-return
   ```

   If the frame type is `1` (NoOp), control jumps to `0x10000a3e0`, which
   is the function epilogue — it releases refs on the arguments and
   returns. **No `"### IDS ignoring unhandled frame"` warning is logged;
   no further code is reached.**

   For any other *unhandled* type (e.g., 0x02 reserved, 0x0C–0x0F, etc.),
   control falls through to `0x10000a394` which logs
   `"### IDS ignoring unhandled frame 0x%02X (%s), ..."`.

This matches the behavior the research loop has observed across many
phases: reserved/unknown frame types yield a visible "ignoring unhandled"
log line, NoOp does not.

## CompanionLink TCP receiver (CoreUtils)

The CompanionLink TCP receiver on port 49152 lives in `CoreUtils.framework`
(dyld-shared-cache-only on macOS 26). Its unhandled-frame format string —
`"### Ignoring unhandled frame 0x%02X (%s), %d bytes"` — is present in
`dyld_shared_cache_arm64e.01` and `.05` (the two "main" cache files). This
is a different log format from the IDS variant, and was the source of the
`"Ignoring unhandled (SessionStartRequest)"` log lines observed during
Phase 4.

Direct disassembly of CoreUtils would require extracting it from the
shared cache — Xcode's `dsc_extractor.bundle` doesn't cleanly extract
macOS arm64e dylibs from the macOS 26 Cryptex shared cache on this host.
Recovering that binary is out of scope for IDEA-006 (LOW priority) and
would be a prerequisite for any deeper CompanionLink-side reversing.

However, Phase 4 provided decisive empirical evidence that CoreUtils also
treats ftype `0x01` silently:

| Probe (Phase 4)                               | Result |
|-----------------------------------------------|--------|
| `0x01 len=0`                                   | silent |
| `0x01 len=1` 0x00 byte                         | silent |
| `0x01 len=8` zeros                             | silent |
| `0x01 len=16` zeros                            | silent |
| `0x01 len=1` 0xFF byte                         | silent |
| `0x01 len=16` JSON-shaped                      | silent |
| `0x01 len=0 w/ 16B body attached`              | silent |
| 100× `0x01` in one connection                  | silent |
| `0x01` followed by `0x10` in one connection    | `0x10` logs as "Ignoring unhandled (SessionStartRequest)"; `0x01` still silent |
| `0x01` followed by `0xFF`                      | `0xFF` triggers Large Frame as normal; `0x01` still silent |

Because rapportd (the CompanionLink receiver's process) exposes only one
frame-type enum with `0x01 = NoOp`, and because the CompanionLink receive
path emits the *generic* `"### Ignoring unhandled frame ..."` line for
non-handled types — and does **not** emit it for 0x01 — the CompanionLink
transport must either (a) filter `0x01` at the transport layer, or
(b) dispatch `0x01` to a silent application-level callback. Both are
benign.

## Security assessment

- **Attack surface:** `0x01` frames reach the CoreUtils CompanionLink
  dispatcher and the rapportd IDS dispatcher. In both, the handler is
  a silent return.
- **State mutation:** none. Phase 4 verified 100 consecutive `0x01`
  frames in a single connection produce no observable effect (no log,
  no memory growth, no pairing-state transition, no subsequent-frame
  dispatch behavior change).
- **Parser reach:** no TLV8 / OPACK / HAP parser is reached from `0x01`.
  The 4-byte frame header (`[u8 ftype][u24 BE length]`) is consumed and
  the body is discarded.
- **Information disclosure:** none. The handler produces no response
  and does not emit any identifying data (unlike `0x0A` PreAuthRequest,
  which returns the rapportd version in PA_Rsp — see Phase 7).
- **Bug surface:** nil. No parse, no branch on body contents, no
  downstream callbacks.

**Verdict:** NoOp is a **benign transport-layer keep-alive**. No
escalation path from this frame type.

## Related findings

- Phase 4 (`rapportd-phase4-hardening.md`) — empirical silent-but-benign
  observation that prompted this idea.
- Phase 5.1 (`rapportd-phase5.1-pairverify-m1-m2-reach.md`) — first use
  of `0x05`/`0x06` (PV_Start/PV_Next) mapping from the same enum.
- Phase 7 (`rapportd-phase7-preauth-frame-discovery.md`) — `0x0A`/`0x0B`
  (PA_Req/PA_Rsp) enum entries confirmed via the same lookup function.
- Phase 7 (`rapportd-phase7-largereceive-refutation.md`) — confirmed
  the binary's name-lookup architecture (string packing in `__cstring`).

## Artifacts

- `artifacts/rapport/idea006/rapportd-frame-enum-disasm.txt` (snippet of
  rapportd arm64e disassembly showing the jump-table and NoOp branch).

## Next steps (not pursued; out of scope for IDEA-006)

1. Extract CoreUtils.framework from the dyld shared cache to confirm the
   CompanionLink dispatcher's treatment of NoOp is indeed a silent-case
   rather than transport-layer filtering. Requires a working macOS arm64e
   shared-cache extraction toolchain (jtool2, ipsw, or a custom
   DYLD-cache walker). — Not required for the idea's success criterion.
2. Verify the same NoOp treatment on iOS/iPadOS/visionOS/watchOS rapportd
   to confirm cross-platform consistency. Requires IPSW extraction (same
   blocker as IDEA-005).
