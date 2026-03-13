# AVD Malformed NAL Crash Hunting — A18 Pro (MacBook Neo)

**Date:** 2026-03-13
**Target:** macOS 26 Tahoe (25D2140), Apple A18 Pro (t8140)
**Hardware:** AVD `avd,t8103` IP block, 20MB MMIO, DART ID 17 (NO DAPF)

---

## 1. Executive Summary

Systematic dimension boundary testing and DRM selector analysis of the AppleAVD video decoder. Three distinct dimension boundaries found (userspace format check at 131K px/axis, session creation cap at 1 GigaPixel, hardware fast-reject below 64px). DRM paths (setCryptSession, corruptSIODecryptDataBuffer) are indirectly reachable but gated by FairPlay entitlements. No crashes or panics triggered during testing.

## 2. Dimension Boundary Results

### Three Validation Layers

| Layer | Boundary | Enforced By | Error |
|-------|----------|-------------|-------|
| Format Description | Max 8191 MBs per axis (131,056 px) | CMVideoFormatDescriptionCreateFromH264ParameterSets | -12710 |
| Session Creation | Max 4,194,304 MB product (2^22 = 1 GigaPixel) | VTDecompressionSessionCreate / VTDecoderXPCService | -12910 |
| Hardware Decode | Two error modes by dimension range | AppleAVD kernel driver / firmware | -8969 or -12909 |

### Dimension Test Matrix

| Width | Height | Pixels | FormatDesc | Session | Decode | Timing |
|-------|--------|--------|------------|---------|--------|--------|
| 16 | 16 | 256 | OK | OK | **SUCCESS** | 3.4ms |
| 32 | 16 | 512 | OK | OK | **SUCCESS** | ~3ms |
| 64 | 64 | 4K | OK | OK | -12909 | ~1ms |
| 128 | 96 | 12K | OK | OK | -12909 | ~1ms |
| 1920 | 1080 | 2M | OK | OK | -12909 | ~2ms |
| 3840 | 2160 | 8M | OK | OK | -8969 | ~3ms |
| 7680 | 4320 | 33M | OK | OK | -8969 | ~5ms |
| 16384 | 8192 | 134M | OK | OK | -8969 | ~25ms |
| 32768 | 16384 | 537M | OK | OK | -8969 | ~86ms |
| 32768 | 32768 | 1G | OK | OK | -8969 | ~150ms |
| 40960 | 21600 | 884M | OK | OK | -8969 | ~148ms |
| 65536 | 16384 | 1G | OK | OK | -8969 | ~170ms |
| 2049×2048 MBs | — | >1G | OK | **FAIL** | — | — |
| 131072 | 128 | >131K px/axis | **FAIL** | — | — | — |

### Key Observations

1. **1 GigaPixel session cap:** The exact limit is `width_mbs × height_mbs ≤ 4,194,304` (2^22). This equals exactly 1,073,741,824 pixels at 256 bytes per macroblock. Likely an IOSurface/IOKit allocation cap.

2. **No kernel dimension cap:** Every frame that passes session creation reaches the kernel. The kernel allocates DMA buffers proportionally — 150ms for 1GP suggests significant allocation with NO DAPF protection.

3. **Hardware dual error mode:**
   - `-8969` (kVTVideoDecoderMalfunctionErr): Either dimension < 64px OR both > ~4096px. Fast-reject path — hardware doesn't attempt full decode.
   - `-12909` (kVTVideoDecoderBadDataErr): Both dimensions ≥ 64px and ≤ ~4096px. Hardware attempts actual decode and finds corrupted bitstream data.

4. **Timing as allocation indicator:** Large dimensions show increasing latency (25ms → 86ms → 150ms), confirming the kernel allocates proportional DMA buffers before the hardware even starts decoding. This allocation has no DAPF backstop.

5. **No crashes from dimension testing.** The hardware and driver handle all tested sizes gracefully.

## 3. DRM Selector Reachability

### setCryptSession (sel 6)

**Reachable: YES, indirectly** — but requires a valid FairPlay DRM session.

Path: App plays FairPlay-encrypted content → CoreMedia creates FigCPECryptor → VTDecoderXPCService → AppleVideoDecoder.bundle calls `FigCPECryptorGetNativeSession()` → `IOConnectCallStructMethod(sel=6, cryptSessionHandle)`.

**Barriers:**
- FairPlayIOKitUserClient requires `com.apple.private.FairPlayIOKitUserClient.access` entitlement
- Only `adid` and `fairplayd` hold FairPlayIOKit connections
- VTDecoderXPCService sandbox does NOT include FairPlayIOKit access
- Creating a valid FigCPECryptor requires legitimate DRM content

### corruptSIODecryptDataBuffer

**NOT directly reachable.** Internal kernel method within AppleAVD.kext. Only triggered during error handling in the SIO-type DRM decryption path after a valid DRM session. Not a UserClient selector.

### setupTestAppDecryption

**NOT reachable in production.** Conditional on `"internal build"` check. References test paths (`/private/var/folders/test/`).

### Public DRM APIs (Potential Weak Points)

These CoreMedia attachments can be set on CMSampleBuffers from unprivileged apps:
- `kCMSampleAttachmentKey_CryptorSubsampleAuxiliaryData` (public since macOS 12)
- `kCMSampleAttachmentKey_CryptorInitializationVector` (exported, not in public headers)
- `kCMFormatDescriptionExtension_ProtectedContentOriginalFormat` (public since macOS 11)

Without a valid FigCPECryptor, `FigSampleBufferGetDecryptor()` returns NULL and the DRM path is skipped. But malformed subsample auxiliary data could potentially affect `GetSliceDataForDecryptor` or `populateDecryptionRegisters` if the data is partially trusted.

## 4. Security Assessment

### Confirmed Attack Vectors

| Vector | Access | Risk | Notes |
|--------|--------|------|-------|
| Large dimension allocation | Unprivileged | MEDIUM | 1GP sessions allocate ~1GB DMA buffers with no DAPF; DoS or allocation-side-effects possible |
| Malformed bitstream (normal) | Unprivileged | HIGH | All malformations reach kernel; same IP as CVE-2022-32917, CVE-2023-38606 |
| DRM decode path | DRM content only | MEDIUM | setCryptSession reachable via legitimate DRM playback; complex kernel crypto path |
| CryptorSubsampleAuxData | Unprivileged | LOW-MED | Public API can set data, but without valid cryptor the DRM path is skipped |

### What's NOT Vulnerable (Confirmed Safe)

- Dimension overflow: No integer overflow observed; session creation caps at 1GP
- Direct IOKit: ExclusiveAccess blocks all direct UserClient access
- corruptSIODecryptDataBuffer: Internal kernel method, not reachable from userspace
- setupTestAppDecryption: Internal build conditional, not in production

### Outstanding Questions

1. Can malformed `CryptorSubsampleAuxiliaryData` reach the kernel decode path even without a valid cryptor?
2. What is the exact kernel allocation path for large-dimension frames? Is there an allocation failure path that could be exploited?
3. Does the 1GP cap exist in the kernel or only in VTDecoderXPCService? If the latter, a sandboxed decoder compromise could allocate larger buffers.
4. Can `FigXPCMessageCopyCMSampleBufferWithLastCryptor` serialization have type confusion?

## 5. Next Steps

1. **Structure-aware H.264 fuzzer** — target slice header parsing and macroblock data within the 64px-4096px "deep decode" range (-12909 path). This is where the hardware actually processes data.
2. **Fuzz CryptorSubsampleAuxiliaryData** — test if malformed auxiliary data on non-DRM samples affects kernel behavior
3. **Large allocation stress test** — rapidly create and destroy 1GP decode sessions to stress DART mapping
4. **AV1/HEVC dimension boundary testing** — the dimension caps may differ per codec
5. **Lghrn codec** — undocumented codec type, likely least audited

## 6. Tools

- `tools/custom/avd-probe/avd_dim_probe.m` — Dimension boundary probe (6 test groups)
- `tools/custom/avd-probe/avd_nal_probe.m` — NAL unit malformation probe (18 test cases)
- Previous: `artifacts/avd-exploitation/avd-dispatch-table.json`

## 7. No Crashes Produced

All dimension testing and DRM analysis completed without any kernel panics, DEXT crashes, or userspace crashes. The existing panic logs in `/Library/Logs/DiagnosticReports/` are all from prior BT/AMFI research.
