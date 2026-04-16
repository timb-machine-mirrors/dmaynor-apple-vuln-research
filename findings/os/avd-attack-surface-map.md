# AppleAVD Attack Surface Map

**Date:** 2026-04-15
**Driver:** com.apple.driver.AppleAVD (hardware video decoder)
**Binary:** 1.4MB arm64e kext, 60+ exported UserClient methods

## Connection Types

All 5 types (0-4) open from unprivileged. All accept 8 notification port types.

## Selector Table (10 selectors)

| Sel | Method | stIn | stOut | Status |
|-----|--------|------|-------|--------|
| 0 | createDecoder | ~464 | ~200 | **Unsupported** (needs init state) |
| 1 | destroyDecoder | 4 | 4 | BadArg (no decoder to destroy) |
| 2 | submitDecodeCMD | ~2896 | 4 | **Unsupported** (needs decoder) |
| 3 | mapMemory | ~48 | ~176 | **Unsupported** (needs decoder) |
| 4 | unmapMemory | ~184 | 4 | **Unsupported** (needs decoder) |
| 5 | dumpDecoderState | 4 | 4 | **SUCCESS** — returns 0 (no state) |
| 6 | setCryptSession | ~24 | 4 | **Unsupported** (needs decoder) |
| 7 | unknown (getInfo?) | 4 | 4 | **SUCCESS** — returns 0x1A8 (424) |
| 8 | getDeviceType | 16 | 4 | Error (needs state at self+0x208) |
| 9 | setCallback | 0 | 0 | NotAttached (needs notif port first) |

## Gate Condition

`createDecoder` checks `self+0x208 == 1`. This is set during driver `start()` (hardware init).
If this check fails, returns `kIOReturnUnsupported` — blocking all decoder operations.

The driver IS initialized (dumpDecoderState and sel 7 work), but the specific 0x208 flag
may require a different initialization sequence or a prior `setClientID` call.

## Notable Methods (from symbol table)

- `corruptSIODecryptDataBuffer` — **debug method left in production**
- `setupTestAppDecryption` — **test method left in production**
- `setDecryptionParams` / `setDecryption2Params` — DRM key handling
- `decodeFrameFigHelper_DecryptFrame` — decryption operation
- `removeNalTrailingZerosAndEPB` — H.264/HEVC NAL unit processing
- `validateAvcFields` / `validateHevcFields` — codec validation

## Remote Attack Surface

AppleAVD processes video from:
- Safari (WebKit → VideoToolbox → AppleAVD)
- FaceTime video calls
- Any app using AVFoundation/VideoToolbox
- iMessage video previews

A bug in submitDecodeCMD or createDecoder reachable via malformed video = remote exploit.

## Next Steps

- [ ] Find the initialization sequence to set self+0x208 = 1
- [ ] Try `setClientID` before `createDecoder`
- [ ] Fuzz `createDecoder` with valid H.264/HEVC parameter structures
- [ ] Investigate `corruptSIODecryptDataBuffer` (debug method)
- [ ] Investigate `setupTestAppDecryption` (test method)

## Debug Method Analysis (2026-04-15)

### corruptSIODecryptDataBuffer

**Called from:** `processFrameDone+0xFC` (runs after each decoded frame)
**Gate:** `self+0xE30 != 0 OR self+0xE34 != 0` (set during DRM session setup)
**NO debug gate** — `PE_i_can_has_debugger` is NOT imported by this kext.

**What it does:**
1. Checks crypto mode: `self+0xa7fc & 0xFFFFFFFD == 1`
2. Indexes into array at `self+0x3A0` using `param3 % 17 * 8`
3. Loads decrypt buffer pointer, NULLs the slot
4. Bounds-checks `param1 + param2 <= buffer_size`
5. Calls `bzero(buffer + 0x8 + param1, min(param2, 64))`

**Impact:** Zeroes up to 64 bytes within a DRM decryption data buffer.
Parameters come from decoded frame results. If frame parameters are
controllable via malformed video, this enables targeted zeroing of
DRM decrypt state.

### setupTestAppDecryption

**Called from:** `createDecoderHelper_UserParser+0x1D4` (sel 0 path)
**NO debug gate** — directly in the decoder creation flow.

Called with the full `_sAppleAVDCreateDecoderIn` struct and the UserClient pointer.
Sets up test-mode decryption parameters that may bypass production DRM checks.

## Significance

Both methods run in the **normal video decoding path** without any debug
or development-mode checks. A malicious video file processed by Safari
or FaceTime reaches `createDecoder` → `setupTestAppDecryption`, and each
decoded frame triggers `processFrameDone` → `corruptSIODecryptDataBuffer`.

This is a potential **DRM bypass** and/or **memory corruption** vector
reachable from the network via malicious video content.

## Initialization Gate Analysis (2026-04-15)

### self+0x208 Write Locations

| Function | Value Written | Purpose |
|----------|--------------|---------|
| `start()` | 0 (wzr) | Clear on initialization |
| `setCallback()` | **1** | **Opens the gate** |
| `createDecoder()` | 2 (on success) | Mark decoder active |
| `destroyDecoder()` | 0 | Reset after destroy |
| `clientClose()` | 0 | Reset on disconnect |
| `stop()` | value | Cleanup |

### Gate Unlock Path

`setCallback` (sel 9) sets `self+0x208 = 1`, BUT:
- The dispatch table does NOT set `allowAsync` for sel 9
- The handler reads `asyncWakePort` from args, which is only set for async calls
- Without async, port = NULL → handler returns Error
- **Selector 9 is UNREACHABLE from userspace via direct IOKit calls**

The only way to initialize AppleAVD is through **VideoToolbox framework**,
which internally uses a private IOKit interface to call setCallback.

### VideoToolbox Path Testing

Created VTDecompressionSession (H.264 baseline, 64x64), then:
- Submitted 5 malformed H.264 IDR frames (garbage, oversized, zero-length, 64KB, truncated)
- All returned kVTVideoDecoderBadDataErr (-12909) — no crashes
- No new DiagnosticReports generated
- Hardware decoder parameter validation is robust

### Implications

The AppleAVD IOKit interface is **defense-in-depth gated**:
1. Direct IOKit: gate blocks all decoder operations
2. Async-only selector: prevents userspace from opening the gate
3. Framework path: VideoToolbox validates before passing to kernel
4. Hardware decoder: rejects malformed parameters before processing

To reach `corruptSIODecryptDataBuffer`, an attacker needs:
1. A valid video stream that passes VTB validation
2. DRM-encrypted content (sets the E30/E34 flags)
3. Frame decode completion (triggers processFrameDone)
4. Specific decode result parameters that control the corruption

## VTB Port Hijack Attempt (2026-04-15)

VTB creates 51 new mach ports (36 SEND rights). Attempting IOConnectCallMethod
on any VTB-owned port results in **process kill (SIGKILL)** — kernel enforces
IOKit connection ownership validation. Cannot hijack VTB's initialized connection.

## Codec Support + DRM Property Analysis

| Codec | HW Decode | Session |
|-------|-----------|---------|
| H.264 | YES | Creates |
| HEVC | YES (param issues) | Failed (bad params) |
| VP9 | NO | Unsupported |
| AV1 | NO | Unsupported |
| ProRes 4444 | YES | Creates |
| ProRes 422 | YES | Creates |

VTB exposes 39 session properties. DRM properties (`ContentHasFairPlayProtection`,
`OutputDecryptedContent`, `RequireDecryptionContext`) return "not available" —
**FairPlay entitlement gated at framework level**.

Without FairPlay entitlements, cannot trigger:
- `setCryptSession` (sets DRM flags at self+0xE30/0xE34)
- `corruptSIODecryptDataBuffer` (needs DRM flags active)
- `setupTestAppDecryption` (called during DRM decoder creation)

## Summary: AppleAVD Attack Feasibility

| Path | Feasibility | Blocker |
|------|-------------|---------|
| Direct IOKit | BLOCKED | setCallback unreachable (async-only selector) |
| VTB port hijack | BLOCKED | Kernel kills process on foreign port access |
| Malformed H.264 | Handled gracefully | VTB + HW validate parameters |
| DRM debug methods | BLOCKED | FairPlay entitlement required |
| ProRes decode | Possible | Needs investigation (different code path) |
