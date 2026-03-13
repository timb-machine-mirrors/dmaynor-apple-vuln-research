# Air M5: Video Codec (AVE2/AVD) & DART Attack Surface Analysis

**Date:** 2026-03-13
**Severity:** MEDIUM — AVE2 encoder opens from unprivileged with 11 connection types, 200+ connections, no rate limiting
**Target:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Tools:** video_codec_probe.c, ave2_deep_probe.c
**Priority:** #7 from attack surface mapping (1.6MB combined MMIO, historical CVE targets)

## Summary

1. **AppleAVE2Driver (H264 encoder): OPENS from unprivileged** — ALL types 0-10 succeed, no entitlement gate
2. **AppleAVD (video decoder): BLOCKED** — IOServiceOpen returns 0xe00002c7 on all types
3. **AppleSPUProfileDriver: OPENS from unprivileged** — ALL types 0-10 succeed, 12 dispatched selectors
4. **200+ simultaneous AVE2 connections** — no connection limit enforced
5. **10 AVE2 selectors dispatched (1-10)** — all return BadArg without framework initialization
6. **No memory mapping, no notification ports** — state-gated behind VideoToolbox session setup
7. **29 DART units enumerated, 0 open from unprivileged** — all properly gated
8. **dart-avd and dart-ave have NO bypass SIDs** — proper isolation

## Video Codec Services

### AppleAVE2Driver (H264/HEVC Encoder)

| Property | Value |
|----------|-------|
| IOClass | AppleAVE2Driver |
| Kext | com.apple.driver.AppleAVE2 (905.29.1) |
| Kext Size | 0xd4c6c (872KB) |
| Provider | AppleARMIODevice, matches "ave2" |
| Dependencies | FairPlayIOKit, IOSurface, CoreAnalytics |
| Capabilities | H264 444/422, 1080p60, 4K30, HEVC 4K30/60, MCTF filter |

**IOServiceOpen Results:**

| Type | Result |
|------|--------|
| 0-10 | **ALL OPEN** from unprivileged |
| Selectors 0 | Not dispatched (MIG_BAD_ID) |
| Selectors 1-10 | Dispatched → BadArg (need framework state) |
| Selectors 11-255 | Not dispatched (MIG_BAD_ID) |
| Memory map types 0-15 | All fail silently |
| Notification ports 0-7 | All fail silently |
| Connection limit | **200+ (no limit)** |

**All struct format variations tested on sels 1-10:**
- Sizes 4-4096: all BadArg
- Magic values at offset 0: all BadArg
- Mixed scalar+struct: all BadArg
- Selectors are state-gated — require VideoToolbox VTCompressionSession to initialize encoder state

### AppleAVD (Video Decoder)

| Property | Value |
|----------|-------|
| IOClass | AppleAVD |
| Kext | com.apple.driver.AppleAVD (908) |
| Kext Size | 0xb8389 (737KB) |
| Provider | AppleARMIODevice, matches "avd,t8103" |
| Firmware | 61432 bytes, version 0x990bfe27 |
| Codecs | H264 (profile 66-244, level 80), HEVC (profiles 1-4, level 186), AV1 (profiles 0,2, level 63) |
| Dependencies | FairPlayIOKit, IOSurface, CoreAnalytics, kpi.private |

**IOServiceOpen Results:**

| Type | Result |
|------|--------|
| 0-3 | 0xe00002c7 (blocked) |
| 4-10 | 0xe00002c7 (blocked) |

AVD requires entitlement or framework-level initialization. The additional dependency on `kpi.private` vs AVE2 suggests tighter access control.

### AppleSPUProfileDriver

| Property | Value |
|----------|-------|
| IOClass | AppleSPUProfileDriver |
| UserClient | AppleSPUProfileDriverUserClient |
| Related to | Video encoding profiling/power management |

**IOServiceOpen Results:**

| Type | Result |
|------|--------|
| 0-10 | **ALL OPEN** from unprivileged |
| Selectors 0-11 | Dispatched → BadArg (12 selectors) |
| Selectors 12-255 | Not dispatched |
| Sel 3 (struct) | 0xe00002e2 (NotOpen/InternalError) |
| Sel 8 (struct) | 0xe00002e2 |
| Sel 9 (struct) | 0xe00002e2 |
| Notification port type 0 | 0xe00002e2 |

SPU selectors 3, 8, 9 return different error for struct vs scalar, suggesting they expect struct input but are in wrong state.

## DART Analysis

### All 29 DART Units

| DART | Bypass SIDs | Relaxed RW | Notes |
|------|-------------|------------|-------|
| dart-apcie0 | 16, 18 | No | PCIe, 19 SIDs |
| dart-apciec0 | 253, 255 | **Yes** | PCIe endpoint (Thunderbolt), relaxed protections |
| dart-apciec1 | 253, 255 | **Yes** | PCIe endpoint (Thunderbolt), relaxed protections |
| dart-acio0 | 15 | No | Thunderbolt ACIO, 22 tx+12 rx mappers |
| dart-acio1 | 15 | No | Thunderbolt ACIO |
| dart-isp | 15 | No | ISP, bypass with data |
| dart-ane | 10, 13 | No | Neural Engine, 2 bypass SIDs |
| dart-avd | **None** | No | Video decoder — properly isolated |
| dart-ave | **None** | No | Video encoder — properly isolated |
| dart-dcp | None | No | Display coprocessor |
| dart-dcpext0 | None | No | External display DCP |
| dart-dcpext1 | None | No | External display DCP |
| dart-disp0 | None | No | Display |
| dart-disp0-isoc | None | No | Display isochronous |
| dart-dispext0/1 | None | No | External display |
| dart-dispext0/1-isoc | None | No | External display isoc |
| dart-jpeg | None | No | JPEG, 2 SIDs |
| dart-mtp | None | No | Multi-touch processor |
| dart-pmp | None | No | Power management |
| dart-apr | None | No | Audio processing |
| dart-scaler | None | No | Image scaler |
| dart-scdc | None | No | Scaler DC |
| dart-sep | None | No | Secure Enclave |
| dart-sio | None | No | Serial IO |
| dart-usb0/1 | None | No | USB |
| dart-aop | None | No | Always-on processor |

**Key findings:**
- **dart-apciec0/1 have bypass SIDs 253/255 AND relaxed-rw-protections** — these are Thunderbolt DARTs. A malicious TB device could bypass IOMMU protections.
- **dart-avd and dart-ave have NO bypass SIDs** — video codec DMA is properly isolated
- **dart-ane has bypass SIDs 10 and 13** — ANE DMA has bypass paths
- **dart-isp has bypass SID 15** — ISP DMA has a bypass path
- **All 29 DARTs blocked from userspace** (IOServiceOpen returns failure for all)

## Security Assessment

### AppleAVE2 (MEDIUM)
- **Opens from unprivileged with no entitlement** — this is how VideoToolbox works (framework creates connections)
- **200+ connections with no limit** — potential kernel resource exhaustion
- **10 selectors with handlers** — state-gated behind VTCompressionSession, but the handlers themselves could have bugs if correct struct format is discovered
- **Historical context:** AVE2 has been a target of past Apple security research (Natalie Silvanovich, Ian Beer). The fact that it opens from unprivileged means the attack surface is reachable.
- **Next step:** Use VideoToolbox framework to create legitimate encoding session, then inspect IOKit connection state

### AppleAVD (LOW)
- **Properly blocked** — IOServiceOpen fails for all types
- VideoToolbox VTDecompressionSession likely uses a different access path (framework-mediated)

### DART Configuration (LOW from userspace, HIGH from coprocessor)
- **Thunderbolt DARTs have relaxed protections** — a malicious Thunderbolt device could exploit bypass SIDs 253/255
- **ANE and ISP DARTs have bypass SIDs** — relevant if coprocessor firmware is compromised
- **Video codec DARTs are clean** — no bypass SIDs, proper isolation

### Comparison with Neo
- Identical AVE2/AVD kext versions on both platforms
- Same DART architecture (dart,t8110 compatible)
- Thunderbolt DART relaxed protections present on both
- All findings apply to iPhone 16 Pro (same silicon), though TB4 DARTs are Mac-only

## Tools
- `video_codec_probe.c` — IOKit service enumeration and access testing
- `ave2_deep_probe.c` — Extended selector sweep, struct format probing, connection limits, memory mapping
