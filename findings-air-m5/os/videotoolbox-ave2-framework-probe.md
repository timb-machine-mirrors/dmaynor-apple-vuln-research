# Air M5: VideoToolbox-Mediated AVE2 & IOSurface Attack Surface Analysis

**Date:** 2026-03-13
**Severity:** MEDIUM — HW encoder session monopolization (DoS), HW decoder accessible via framework despite IOKit block, 1020 IOKit connections, IOSurface cross-process accessible
**Target:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Tools:** vt_ave2_probe.m, vt_iosurface_inject.m, vt_resource_exhaust.m
**Builds on:** Phase 12.1 (video-codec-attack-surface.md)

## Summary

Framework-mediated probing of the AVE2 video encoder reveals:

1. **AVE2 session state is per-connection** — a second IOKit connection returns kIOReturnUnsupported even while VideoToolbox has an active encoding session
2. **32 concurrent HW encoder sessions** from unprivileged — shared H264/HEVC pool, can deny encoding to system (FaceTime, screen recording)
3. **1,020 concurrent IOKit connections** to AppleAVE2Driver — kernel resource consumption
4. **HW video decoder (AppleAVD) accessible via VTDecompressionSession** despite direct IOServiceOpen being blocked — framework-mediated access bypasses IOKit gate
5. **IOSurface globally lookupable by ID** — encoder pixel buffers are cross-process accessible
6. **8.6GB IOSurface virtual memory** allocatable from unprivileged (lazy-backed, 256 × 4K surfaces)
7. **0 crashes across all tests** — AVE2/AVD/IOSurface are well-hardened against our probes

## Finding 1: HW Encoder Session Monopolization (MEDIUM)

### Description
An unprivileged process can create 32 hardware encoder sessions, exhausting the global hardware encoder pool. Further session creation fails with -12903 (kVTVideoEncoderNotAvailableNowErr).

### Proof
```
H264: 32 concurrent HW sessions
HEVC: 32 concurrent HW sessions
Mixed: 32 H264 + 0 HEVC = 32 total HW sessions
```

The 32-session limit is a **global shared pool** between H264 and HEVC. If one process holds all 32, no other process (FaceTime, screen recording, video export) can create HW-accelerated encoders.

### Impact
- **Video encoding DoS**: System-wide denial of hardware video encoding
- **SW fallback exists**: Apps fall back to software encoding (slower, higher CPU, battery drain)
- **Not persistent**: Sessions release on process exit
- **CVSS ~4.0**: Local DoS, no privilege escalation, mitigated by SW fallback

### Comparison with Neo
Expected identical behavior — same AppleAVE2 kext (905.29.1).

## Finding 2: HW Decoder Accessible via Framework (LOW-MEDIUM)

### Description
AppleAVD (video decoder) blocks all IOServiceOpen calls directly, but VTDecompressionSession successfully creates a **hardware-accelerated decoder** from unprivileged.

```
IOServiceOpen to AppleAVD: kr=0xe00002c7 (blocked on all types)
VTDecompressionSessionCreate: status=0, HW accelerated=YES
```

### Significance
- The decoder attack surface is reachable through VideoToolbox even though direct IOKit access is blocked
- Attack surface includes H264/HEVC/AV1 bitstream parsing in the AVD coprocessor firmware
- Malformed video files could reach the decoder via this path
- The AVD kext (908, 737KB) has full firmware (61KB) and depends on kpi.private and FairPlayIOKit

### Security Model
VideoToolbox mediates access and validates bitstream before forwarding to the hardware decoder. The framework provides the "entitlement gate" that direct IOServiceOpen would normally provide. This is by design but widens the attack surface compared to what Phase 12.1 suggested.

## Finding 3: IOKit Connection Exhaustion

### Description
A single unprivileged process can open **1,020 concurrent IOKit connections** to AppleAVE2Driver before hitting the limit (kIOReturnBadArgument at connection 1021).

```
Opened 1020 concurrent AVE2 IOKit connections
```

### Impact
Each connection consumes kernel memory for the UserClient instance. Combined with the 200+ connections already documented in Phase 12.1 (no limit was hit then with fewer attempts), this confirms the connection limit is ~1020 per process.

## Finding 4: IOSurface Cross-Process Access

### Description
IOSurface-backed pixel buffers used by the encoder are globally lookupable by ID. A co-resident process can call `IOSurfaceLookup(id)` to access another process's video frames.

```
IOSurface ID: 26
IOSurface alloc size: 3114784
IOSurface globally lookupable (cross-process accessible)
```

### Constraints
- **fork() COW**: After fork(), child writes are copy-on-write — NOT visible to parent
- **ID enumeration blocked**: Scanning IDs 1-100 found 0 surfaces from other processes, suggesting macOS 26 may restrict IOSurfaceLookup or surfaces are released quickly
- **Race during encoding**: 145K-194K writes to IOSurface during active DMA encoding — **0 crashes, 0 errors**. Encoder handles torn/racing data gracefully.

### Implications
- Cross-process IOSurface access requires knowing the surface ID (unpredictable)
- The race resilience suggests the DMA engine either snapshots or tolerates torn reads
- Not a practical attack vector without an ID leak

## Finding 5: AVE2 Per-Connection State Isolation

### Description
All 10 AVE2 selectors (1-10) return `kIOReturnUnsupported` (0xe00002c2) on a second IOKit connection, even while VideoToolbox holds an active encoding session on a different connection. Session state is strictly per-connection.

This is a **positive security finding** — there is no confused deputy or shared state between IOKit connections. Each connection must establish its own session through the proper VideoToolbox initialization sequence.

### Error Code Clarification
- Phase 12.1 reported "BadArg" (0xe00002bc) — this was from struct-only probes
- Current probe confirms: scalar calls return **kIOReturnUnsupported** (0xe00002c2), struct calls also return kIOReturnUnsupported
- Sel 0 returns kIOReturnNotReadable (0xe00002c7) — not dispatched
- Sels 11-15 return kIOReturnNotReadable — beyond dispatch table

## Finding 6: IOSurface Lazy Allocation

### Description
256 4K IOSurfaces (8,640 MB virtual) allocated with only 3 MB actual memory consumption. IOSurfaces are **lazy-backed** — pages are not committed until written.

```
System: total=24576 MB, free=11692 MB
256 surfaces: allocated=8437 MB virtual, free delta=3 MB physical
```

### Impact
Virtual memory exhaustion is limited by the system's virtual address space, not physical RAM. Dirtying all pages would consume ~8.6GB of physical RAM, but the allocation itself is essentially free.

## Finding 7: Extreme Resolution Handling

| Resolution | Create | Encode | Notes |
|-----------|--------|--------|-------|
| 16x16 | OK (HW) | OK | Minimum that works |
| 1x1 | OK (HW) | -12912 | Below minimum encoding size |
| 3x3 | OK (HW) | OK | Odd dimensions work |
| 1920x1 | OK (HW) | -12912 | Too narrow for encoder |
| 1x1080 | OK (HW) | -12912 | Too narrow for encoder |
| 4096x2160 | OK (HW) | OK | 4K DCI works |
| 8192x4320 | OK | OK | 8K works (may use SW fallback) |
| 15360x8640 | OK | -10279 | 16K creates but encode fails (199MB IOSurface) |

Error -12912 = kVTParameterErr. Error -10279 likely = exceeded encoder limits.

The encoder properly validates dimensions and rejects pathological inputs without crashing.

## AppleSPUProfileDriver: Dead End

All 12 selectors (0-11) return `kIOReturnUnsupported` (0xe00002c2) regardless of:
- Input format (scalar, struct, mixed method)
- Input size (4 bytes to 1024 bytes)
- Data patterns (zeros, incrementing, 0xFF)

The Phase 12.1 observation that sels 3/8/9 returned different errors (0xe00002e2) may have been a transient state condition. Current results show completely uniform Unsupported across all selectors.

Notification port type 0 returns 0xe00002e2 (kIOReturnNotOpen) — different from selectors but still rejected.

**Verdict**: AppleSPUProfileDriver is not exploitable from this access pattern.

## Overall Security Assessment

**AVE2/AVD video codec stack is well-hardened:**
- Per-connection state isolation prevents confused deputy
- Framework mediation provides proper access control for decoder
- Race conditions during DMA handled gracefully (0 crashes)
- Extreme resolutions rejected without crashes
- Connection limits exist (1020 for IOKit, 32 for HW sessions)

**Remaining attack vectors:**
1. ~~**Malformed video bitstream → AVD decoder**~~: **TESTED** — 700+ malformed NAL units, 0 crashes. Framework validates before HW.
2. **HW encoder session DoS**: 32 sessions monopolize hardware encoding system-wide.
3. **IOSurface ID prediction**: If an attacker can predict or learn surface IDs, cross-process video frame reading/writing is possible.
4. **Container-level fuzzing**: Crafted MP4/MOV files parsed by AVFoundation → VideoToolbox could bypass framework validation (untested).

## Finding 8: AVD Hardware Decoder Bitstream Fuzzing — 0 Crashes (Phase 13.3)

### Test Campaigns

| Campaign | Vectors | Sessions | Decoded | Errors | Crashes |
|----------|---------|----------|---------|--------|---------|
| SPS mutations | 112 | 56 created, 56 rejected | 18 | 18 | 0 |
| PPS mutations | 60 | 48 created | 25 | 25 | 0 |
| IDR slice mutations | 327 | 1 (reused) | 327 | 327 | 0 |
| Extreme dimensions | 4 | 1 created, 3 rejected | 1 | 1 | 0 |
| NAL unit types (all 32 × 4 ref_idc + forbidden) | 129 | 1 | 129 | 129 | 0 |
| Rapid create/destroy | 200 | 98 created | — | — | 0 |
| Concurrent sessions | 64 | 64 created | 64 | 64 | 0 |
| **Total** | **~900** | **269** | **564** | **564** | **0** |

### Key Observations
- **Framework validates SPS at session creation** — 50% of mutated SPS rejected before decoder instantiation
- **PPS validation more lenient** — 80% of mutated PPS accepted at session creation
- **All decoded frames error** — expected, since our minimal IDR doesn't have valid macroblock data
- **64 concurrent decoder sessions** — no limit hit (encoder limit is 32, decoder appears unlimited or higher)
- **Rapid session churn: no resource leaks** — 200 rapid create/destroy cycles, no degradation

### Verdict
VideoToolbox acts as an effective parser firewall. The framework validates H264 parameter sets and NAL structure before forwarding to the AppleAVD hardware decoder. Direct NAL injection through VTDecompressionSession is not a viable attack vector.

**Container-level fuzzing** (crafted MP4/MOV with embedded malformed NAL units) would bypass the direct NAL validation and may exercise different code paths in AVFoundation's container parser → VideoToolbox → AVD pipeline. This is the more realistic attack vector but requires more sophisticated tooling.

## Tools
- `vt_ave2_probe.m` — VideoToolbox session creation + IOKit probing with active session
- `vt_iosurface_inject.m` — Cross-process IOSurface access, race during encoding, session exhaustion, format edge cases
- `vt_resource_exhaust.m` — Connection limits, codec session limits, memory pressure, decoder access
- `avd_decoder_fuzz.m` — H264 bitstream fuzzer targeting AppleAVD via VTDecompressionSession
