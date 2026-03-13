# AVD DRM Selector Reachability Analysis — setCryptSession (sel 6) & Debug Methods

## Summary

**setCryptSession (sel 6) IS reachable from an unprivileged process** through the FairPlay DRM decode path, but only indirectly via crafted encrypted media content. The `corruptSIODecryptDataBuffer` and `setupTestAppDecryption` debug methods are kernel-internal methods (not UserClient selectors) and are NOT directly callable from userspace -- they are reachable only as internal code paths triggered during DRM-encrypted decode operations.

## DRM Architecture: How Encrypted Decode Reaches the Kernel

```
Unprivileged App
    | VTDecompressionSessionCreate + DecodeFrame with encrypted CMSampleBuffer
    | (CMSampleBuffer has kCMSampleAttachmentKey_CryptorInitializationVector +
    |  kCMSampleAttachmentKey_CryptorSubsampleAuxiliaryData +
    |  FigSampleBufferGetDecryptor returns a FigCPECryptor object)
    v
VTDecoderXPCService (XPC, sandboxed)
    | loads AppleVideoDecoder.bundle plugin
    v
AppleVideoDecoder.bundle
    | 1. FigSampleBufferGetDecryptor() -> gets FigCPECryptor from CMSampleBuffer
    | 2. FigCPECryptorGetNativeSession() -> gets FairPlayIOKit kernel session handle
    | 3. IOConnectCallStructMethod(sel=6, cryptSessionHandle) -> setCryptSession on AppleAVD
    | 4. AppleAVDSetParameter(kAppleAVDSetCryptScheme, encryptionScheme)
    | 5. AppleAVDSetParameter(kAppleAVDSetCryptRef, cryptRef)
    | 6. populateDecryptionRegisters() -> sets up HW decrypt registers
    | 7. IOConnectCallStructMethod(sel=2) -> submitDecodeCMD with encrypted bitstream
    v
AppleAVD.kext (kernel)
    | setCryptSession() establishes DRM context
    | createAndSubmitDecodeCMD() decodes with in-kernel decryption
    | Calls into: GetSliceDataForDecryptor, retrieveSampleBufferForSIODecrypt,
    |             updateDecryptionParams, populateDecryptionRegisters
    v
AVD Hardware + FairPlayIOKit.kext (DRM key management)
```

## Key Findings

### 1. setCryptSession (sel 6) Reachability

**Reachable: YES, indirectly from unprivileged process.**

The path requires:
- A CMSampleBuffer with DRM cryptor attachments attached
- VTDecoderXPCService forwards the encrypted sample to AppleVideoDecoder.bundle
- The bundle calls `FigCPECryptorGetNativeSession()` on the attached decryptor
- This returns a FairPlayIOKit kernel session reference
- The bundle then calls sel 6 (`setCryptSession`) on the AppleAVDUserClient to bind the DRM session to the decoder

**However**, creating a valid FigCPECryptor requires interaction with FairPlayIOKit, which requires either:
- The `com.apple.private.FairPlayIOKitUserClient.access` entitlement, OR
- Sandbox rules allowing `iokit-open` of `com_apple_driver_FairPlayIOKitUserClient`

Currently only these processes hold FairPlayIOKitUserClient connections:
- `adid` (PID 803) - CoreADI identity service (`/System/Library/PrivateFrameworks/CoreADI.framework/adid`)
- `fairplayd` (PID 922) - FairPlay daemon (`/System/Library/PrivateFrameworks/CoreFP.framework/Versions/A/fairplayd`)

### 2. FairPlayIOKitUserClient Access Control

**Entitlement-gated:**
- `com.apple.private.FairPlayIOKitUserClient.access` (required for fairplayd)
- `AvpFairPlayUserClient.access` (for AvpFairPlayDriver)

**Sandbox-gated (iokit-open rule for `com_apple_driver_FairPlayIOKitUserClient`):**
- `com.apple.STExtractionService.sb` (StreamingExtractor)
- `com.apple.identityservicesd.sb` (iMessage/FaceTime identity)
- `com.apple.lskdd.sb` (unknown daemon)

**Not accessible from:** default app sandbox, VTDecoderXPCService sandbox (no FairPlay IOKit rule found).

### 3. The DRM Decode Path via Encrypted Media Files

An unprivileged app CAN trigger DRM-related kernel code paths by playing FairPlay-encrypted media content (e.g., iTunes DRM content). The flow:
1. App opens a FairPlay-protected media file via AVFoundation/AVPlayer
2. CoreMedia pipeline creates FigCPECryptors via `FigCPEFairPlayCryptorGetClassID`
3. The cryptor is attached to CMSampleBuffers via `FigSampleBufferSetDecryptor`
4. VTDecoderXPCService receives samples with decryptors already attached
5. AppleVideoDecoder.bundle processes the DRM decode

**Critical insight**: The FairPlay cryptor object is created by system frameworks (CoreMedia/AVFoundation) when playing DRM content -- the app does not need to create it directly. The cryptor is serialized across XPC boundaries via `FigXPCMessageCopyCMSampleBufferWithLastCryptor`.

### 4. Public DRM APIs Available to Unprivileged Apps

These CoreMedia symbols are **public API** and can be used to construct DRM-like sample buffers:
- `kCMSampleAttachmentKey_CryptorSubsampleAuxiliaryData` (public since macOS 12.0/iOS 15.0)
- `kCMSampleAttachmentKey_CryptorInitializationVector` (exported, not in public headers)
- `kCMFormatDescriptionExtension_ProtectedContentOriginalFormat` (public since macOS 11.0/iOS 14.0)

An unprivileged app can create CMSampleBuffers with these attachments set, but **without a valid FigCPECryptor**, the decode path will fail at `FigCPECryptorGetNativeSession()` or `FigCPECryptorCreateProcessedBlockBufferAndSubsampleAuxiliaryData()`.

### 5. corruptSIODecryptDataBuffer Reachability

**NOT directly reachable from userspace.** This is an internal kernel method within AppleAVD.kext, not a UserClient selector. Based on strings analysis:

- Referenced as `retrieveSampleBufferForSIODecrypt` in the bundle (userspace side)
- The "SIO" refers to a decryption method type (`isSIODecryption()` vs `isADSDecryption()`)
- `corruptSIODecryptDataBuffer(unsigned int, unsigned int, unsigned int)` is called internally during error handling or testing in the DRM decode path
- It can only be triggered if:
  1. A valid DRM session is established (sel 6 setCryptSession succeeded)
  2. An SIO-type decryption frame is submitted (sel 2 submitDecodeCMD)
  3. Some error or test condition activates the corruption path

### 6. setupTestAppDecryption Reachability

**NOT directly callable.** Internal kernel method. Evidence from strings:
- `"AppleAVD: %s sending error %d to test app main"` -- suggests test harness integration
- `"/private/var/folders/test/"` -- test output path reference
- `"AppleAVD: INFO: %s internal build, useCompression %d"` -- build-type conditional
- Likely activated by a kernel boot argument or internal flag, not accessible from production

### 7. Encryption Scheme Handling in AppleVideoDecoder

The bundle handles multiple encryption schemes per codec:
- **AVC**: `encryptionScheme %d` + `tryAllFrames`/`usageMode` parameters
- **HEVC**: same pattern with `tryAllFrames`/`usageMode`
- **Fghrn** (AV1): `encryptionScheme %d` + `tryAllFrames`
- **Lghrn**: `encryptionScheme %d` + `tryAllFrames`
- Error strings: `"encryption mode 'eavc' is no longer supported"`, `"transcryption attempted with incompatible scheme %d"`

Key kernel parameter flow:
- `kAppleAVDSetCryptScheme` -- sets the encryption scheme type
- `kAppleAVDSetCryptRef` -- sets the FairPlay session reference
- `AppleAVDCheckTranscryptionSupport` -- checks if transcryption is available

### 8. FairPlay Daemon Architecture

**fairplayd** runs as `_fpsd` user and provides:
- Mach services: `com.apple.fairplayd`, `com.apple.fpsd`, `com.apple.fpsd.sim`, `com.apple.fairplayd.xpc`, `com.apple.unfreed` (HostSpecialPort 17), `com.apple.arcade.fpsd` (HostSpecialPort 31)
- Binary: `/System/Library/PrivateFrameworks/CoreFP.framework/Versions/A/fairplayd`
- Entitlements: `com.apple.private.FairPlayIOKitUserClient.access`, `AvpFairPlayUserClient.access`, `com.apple.keystore.fairplay`

**fairplaydeviceidentityd** provides device-level FairPlay identity:
- Entitlements: `com.apple.keystore.fairplay`, `com.apple.keystore.sik.access`, `com.apple.security.attestation.access`

### 9. FairPlayIOKit Kernel Architecture

Two kexts involved:
- **FairPlayIOKit.kext** (v72.14.0) -- main FairPlay IOKit driver, `IOUserClientClass = com_apple_driver_FairPlayIOKitUserClient`, matches on `IOResources`
- **AvpFairPlayDriver.kext** -- AVP-specific FairPlay driver (gated by `AvpFairPlayUserClient.access` entitlement)

Both loaded at boot (`IOMatchedAtBoot = Yes`). FairPlayIOKit has 2 active UserClient instances (adid and fairplayd).

## Attack Surface Assessment

### Viable Attack Vector: Crafted Encrypted Media File

An unprivileged app can trigger the DRM kernel decode path by:
1. Creating a media file with `kCMFormatDescriptionExtension_ProtectedContentOriginalFormat` set
2. Adding `kCMSampleAttachmentKey_CryptorSubsampleAuxiliaryData` to sample buffers
3. Feeding these through VTDecompressionSession

**Likely outcomes:**
- Without a valid cryptor: `FigSampleBufferGetDecryptor()` returns NULL, DRM path skipped (normal decode)
- With malformed cryptor attachments: error handling in `GetSliceDataForDecryptor`, `populateDecryptionRegisters` -- potential for unexpected behavior
- With valid cryptor (requires DRM content): full DRM kernel path including potential access to `corruptSIODecryptDataBuffer` error paths

### Key Barriers to Exploitation

1. **ExclusiveAccess on AppleAVDUserClient** -- cannot call sel 6 directly
2. **FairPlayIOKitUserClient entitlement gate** -- cannot create FairPlay kernel sessions directly
3. **FigCPECryptor validation** -- CoreMedia validates cryptor objects before forwarding
4. **VTDecoderXPCService sandbox** -- no FairPlayIOKit access rule found

### Potential Weak Points

1. **Malformed CryptorSubsampleAuxiliaryData** -- the attachment is just CFData; if the kernel trusts its format, malformed data could corrupt decryption register setup
2. **Race conditions in setCryptSession** -- concurrent DRM sessions on the same decoder
3. **Transcryption path** (`AppleAVDCheckTranscryptionSupport`) -- less-tested code path
4. **Pre/post DRM dump paths** -- `"AVD h264 dump: could not open post DRM file %s"` -- if the dump path is somehow activatable, it writes to filesystem from kernel context
5. **Error cascade from decryptError** -- `"framenum %d decryptError %x"` errors propagate through multiple codec decoders

## Artifacts

- Existing: `/Users/dmaynor/code/apple-vuln-research/artifacts/avd-exploitation/avd-dispatch-table.json`
- This analysis: `/Users/dmaynor/code/apple-vuln-research/findings/hw/avd-drm-reachability-analysis.md`

## Recommended Next Steps

1. **Fuzz CryptorSubsampleAuxiliaryData format** -- create CMSampleBuffers with malformed subsample auxiliary data and protected format descriptions, feed through VTDecompressionSession
2. **Test encrypted media file parsing** -- create a minimal FairPlay-like encrypted H.264 file to see how far through the DRM path it reaches before failing
3. **Investigate FigXPCMessageCopyCMSampleBufferWithLastCryptor** -- this serialization/deserialization boundary may have type confusion opportunities
4. **Check if VTDecoderXPCService inherits fairplayd Mach port** -- if VTDecoderXPCService can talk to fairplayd, the DRM path is more reachable than the sandbox suggests
5. **Analyze kAppleAVDSetCryptScheme parameter validation** -- what happens with invalid scheme values?
