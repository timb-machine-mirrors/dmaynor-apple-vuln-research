# Video Codec Attack Surface (AVE2/AVD/JPEG) — A18 Pro (t8140)

## Phase 7.6 — Enumeration of video encoder/decoder IOKit surface, MMIO, DMA, historical context

## Summary

The A18 Pro has three hardware media processing blocks: AVE2 (video encoder), AVD (video
decoder), and JPEG (hardware JPEG encoder). AVD reuses the same `avd,t8103` IP block from
M1 — same silicon for 4 chip generations. **AVD is not openable** (ExclusiveAccess gate on
all types). **AVE2 is not registered** (powers up on-demand). **AppleJPEGDriver opens
successfully for all types 0-7** from unprivileged but all selectors return NotPrivileged.
The video codecs remain high-value targets via their VideoToolbox userspace API surface
rather than direct IOKit UserClient access.

## Hardware Configuration

### AVE2 (Video Encoder)

| Property | Value |
|----------|-------|
| Device tree name | `ave` |
| Compatible | `ave2` |
| SoC ID | `t8140` |
| Kext | AppleAVE2 (905.29.1), 872 KB |
| Firmware | pre-loaded (in boot chain) |
| DART | dart-ave (ID 16) |
| DART bypass SID | **SID 12** (with DAPF) |
| DART mappers | mapper-ave (SID 0) |
| Interrupts | 5 |

**MMIO Regions (5 regions, ~28.4 MB total):**

| Region | Address | Size |
|--------|---------|------|
| 0 | 0x75100000 | 4.4 MB |
| 1 | 0x75800000 | 8.0 MB |
| 2 | 0x75050000 | 16 KB |
| 3 | 0xF0708000 | 16 KB (shared DART control) |
| 4 | 0x74000000 | 16.0 MB |

### AVD (Video Decoder)

| Property | Value |
|----------|-------|
| Device tree name | `avd` |
| Compatible | **`avd,t8103`** (M1-era IP!) |
| AVD version | 4 |
| ADS present | Yes (Apple Decode Services) |
| Kext | AppleAVD (908), 753 KB |
| DART | dart-avd (ID 17) |
| DART bypass SID | None |
| DART DAPF | **None** |
| DART mappers | mapper-avd (SID 0), mapper-avd-piodma (SID 1), mapper-avd-adsbuf (SID 2) |
| Interrupts | 2 |
| Decode rate | 28,096 samples/sec |
| H.264 level | 4.2 |
| ignore-secondary | yes |

**MMIO Regions (2 regions, ~20.0 MB total):**

| Region | Address | Size |
|--------|---------|------|
| 0 | 0x170000000 | 20.0 MB |
| 1 | 0xF8078000 | 16 KB (shared DART control) |

### JPEG (Hardware JPEG Encoder)

| Property | Value |
|----------|-------|
| Kext | AppleJPEGDriver.kext |
| Device tree nodes | dart-jpeg0-h17p, dart-jpeg1-h17p (2 instances) |
| DART | dart-jpeg0 (ID 14), dart-jpeg1 (ID 15) |
| DART bypass SID | None |
| DART DAPF | None |
| DART mappers | 1 each (SID 0) |

## Unprivileged Access Testing

### AppleAVD — ExclusiveAccess Locked

```
IOServiceOpen(AppleAVD, type=0..15) → 0xe00002c7 (ExclusiveAccess) for ALL types
```

AVD uses exclusive access mode — only one client at a time. No child UserClient nodes
present in IOService tree, suggesting the kext itself holds the exclusive lock or it's
a design-time single-client restriction. The kext has no visible IOUserClientClass property.

**Normal access path:** Applications use `VTDecompressionSession` (VideoToolbox framework) →
which talks to `mediaserverd`/`videodecoderservice` → which opens the AVD UserClient with
proper entitlements. The framework API is the attack surface, not direct IOKit.

### AppleAVE2 — Not Registered

```
IOServiceGetMatchingServices(AppleAVE2) → 0 instances
```

AVE2 powers up on demand only when video encoding is requested. The kext is loaded
(0xd4c6c bytes at 0xfffffe000721f180) but has no matched IOService node. It would register
when the `ave` arm-io device is powered on via encoding request through `VTCompressionSession`.

### AppleJPEGDriver — Opens But Method-Gated

```
IOServiceOpen(AppleJPEGDriver, type=0..7) → SUCCESS for ALL types
All 128 selectors × 8 types → NotPrivileged (0xe00002c2)
No memory mapping available (types 0-3)
```

**Notable:** AppleJPEGDriver accepts connection opens from unprivileged processes for 8
different client types but gates every individual selector with privilege checks. This is
an unusual pattern — typically the open itself would fail. The open path allocates kernel
resources (IOUserClient object, workloop attachment, etc.) without checking privileges.

**Potential issue:** Resource exhaustion via mass open — each successful IOServiceOpen creates
kernel-side state. An unprivileged process could open thousands of AppleJPEGDriver connections
across 8 types, consuming kernel memory without triggering jetsam (kernel allocations).

## DART Assignment Summary

| Codec | DART | Bypass SID | DAPF | Risk |
|-------|------|-----------|------|------|
| AVE2 | dart-ave (ID 16) | SID 12 | YES (inst-1) | Medium — bypass mitigated by DAPF |
| AVD | dart-avd (ID 17) | None | **None** | **Notable** — no bypass but no DAPF secondary |
| JPEG0 | dart-jpeg0 (ID 14) | None | None | Low — simple IP, no bypass |
| JPEG1 | dart-jpeg1 (ID 15) | None | None | Low — simple IP, no bypass |

**AVD security concern:** AVD processes untrusted video content (network streams, files,
WebRTC) but has no DAPF secondary protection. A DART page table corruption bug in the AVD
path would have no hardware backstop. Combined with the `avd,t8103` IP reuse (4 generations
of the same silicon = well-studied but also well-attacked), this is a notable gap.

## Historical CVE Context

The video codec subsystem is one of the most targeted Apple attack surfaces:

### Directly Relevant

| CVE | Year | Target | Type | Researcher |
|-----|------|--------|------|------------|
| CVE-2022-32917 | 2022 | AppleAVD | Arbitrary kernel r/w | Anonymous (used in-the-wild) |
| CVE-2024-1580 | 2024 | CoreMedia/WebRTC | Video parsing overflow | Clément Lecigne (Google TAG) |
| CVE-2023-32434 | 2023 | Kernel (via media) | Integer overflow | Kaspersky (Triangulation) |
| CVE-2023-38606 | 2023 | Unknown HW register | Memory-mapped I/O write | Kaspersky (Triangulation) |

### Indirectly Relevant

| CVE | Year | Target | Notes |
|-----|------|--------|-------|
| CVE-2021-30883 | 2021 | IOMobileFrameBuffer | IOKit UAF, display pipeline |
| Multiple | 2019-2023 | ImageIO | Video/image parsing in userspace |
| CVE-2020-9907 | 2020 | AppleAVD | Kernel code execution |

### A18 Pro Relevance

1. **Same AVD IP (avd,t8103):** AVD version 4 has been in production since M1. Any historical
   AVD vulnerability pattern (buffer management, DMA mapping, interrupt handling) likely applies
   to the A18 Pro with identical or similar code paths.

2. **AVE2 firmware pre-loaded:** The encoder firmware is loaded in the boot chain before the
   kernel starts. Firmware bugs would persist across kernel updates — only full system updates
   change the firmware.

3. **No DAPF on AVD:** Unlike AVE2 (which has DAPF), AVD has no secondary DMA protection.
   A DART manipulation bug in AVD leads directly to physical memory access.

4. **Triangulation precedent:** CVE-2023-38606 used an unknown hardware register write. The
   video codec MMIO regions (~48 MB combined for AVE2+AVD) provide large register surfaces
   if a kernel bug grants MMIO access.

## Attack Surface Assessment

### Primary Path: VideoToolbox Framework API

The realistic attack path is through userspace frameworks, not direct IOKit:

```
Untrusted video content (network/file/WebRTC)
    │
    ├── VTDecompressionSession (VideoToolbox)
    │   └── videodecoderservice / mediaserverd
    │       └── AppleAVD kext (kernel)
    │           └── AVD hardware (20MB MMIO, 3 DART mappers, no DAPF)
    │
    └── VTCompressionSession (VideoToolbox)
        └── videocoderservice / mediaserverd
            └── AppleAVE2 kext (kernel, powers up on demand)
                └── AVE2 hardware (28MB MMIO, bypass SID 12, DAPF)
```

### Secondary Path: JPEG Hardware

```
Image processing (CoreGraphics, ImageIO)
    │
    └── AppleJPEGDriver (kernel)
        ├── Opens unprivileged (types 0-7) — resource exhaustion vector
        └── All selectors NotPrivileged — no direct method access
```

### Access Summary

| Component | Direct IOKit | Framework API | Untrusted Input |
|-----------|-------------|---------------|-----------------|
| AVD | BLOCKED (ExclusiveAccess) | VTDecompressionSession | YES (network video) |
| AVE2 | BLOCKED (not registered) | VTCompressionSession | Partial (local content) |
| JPEG | OPEN (but methods gated) | CGImageSource/ImageIO | YES (network images) |

## Security Analysis

### Strengths

1. **AVD exclusive access mode** — prevents unauthorized direct IOKit access
2. **AVE2 on-demand** — reduces persistent attack surface when not encoding
3. **JPEG method-level gating** — privilege checks on every selector
4. **AVE2 has DAPF** — secondary hardware protection for encoder DMA

### Weaknesses

1. **AVD has no DAPF** — processes untrusted network content with no secondary DMA protection
2. **Same AVD IP since M1** — well-known attack target, 4 generations of same silicon
3. **JPEG opens unprivileged** — resource exhaustion via mass IOServiceOpen
4. **48 MB MMIO surface** — large hardware register space (historically targeted)
5. **AVE2 pre-loaded firmware** — firmware bugs survive kernel updates
6. **AVD ignore-secondary** — may skip secondary error checking (needs RE)

## Commands Used

```bash
# Device tree enumeration
ioreg -p IODeviceTree -n ave -r
ioreg -p IODeviceTree -n avd -r

# IOService matching
ioreg -p IOService -c AppleAVD -r
ioreg -p IOService -c AppleAVE2 -r  # (0 results - on-demand)

# Kext inventory
kextstat | grep -iE 'ave|avd|video|codec'

# UserClient probing
IOServiceOpen(AppleAVD, type=0..15) → ExclusiveAccess
IOServiceOpen(AppleJPEGDriver, type=0..7) → SUCCESS (methods NotPriv)

# DART assignments
ioreg -p IODeviceTree -n dart-ave -r
ioreg -p IODeviceTree -n dart-avd -r
```

## Files

- This finding: `findings/hw/video-codec-attack-surface.md`
- Probe tools: `/tmp/codec_probe.c`, `/tmp/avd_probe.c`, `/tmp/jpeg_deep_probe.c`
- Related: `findings/hw/dart-bypass-sid-analysis.md` (Phase 7.5, corrected DART data)
- Related: `findings/hw/dart-iommu/dma-protections.md` (Phase 3.2)
