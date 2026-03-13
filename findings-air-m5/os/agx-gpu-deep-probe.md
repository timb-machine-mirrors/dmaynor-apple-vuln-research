# AGX GPU Deep Probe — Air M5 Phase 8.9

## Summary

Deep analysis of the Apple M5 GPU (AGXAcceleratorG17G) attack surface. The GPU is one of the most complex IOKit subsystems with 40 active UserClient instances and a history of critical vulnerabilities (CVE-2023-32434, CVE-2023-38606).

**Key finding:** Direct IOServiceOpen to AGXAcceleratorG17G returns `kIOReturnNotReady` for all connection types (0-3) — the GPU UserClient is gated behind IOAccelerator/Metal framework handshake, not entitlements. However, the Metal framework provides **full GPU access from unprivileged** including compute shader execution, 13.6GB+ buffer allocation, and IOSurface-backed GPU textures.

## Hardware Configuration

| Property | Value |
|----------|-------|
| GPU Class | AGXAcceleratorG17G |
| Device Match | gpu,t8142 |
| Model | Apple M5 |
| GPU Cores | 10 |
| Metal Plugin | AGXG17GDevice / AGXMetalG17G |
| Kext | com.apple.AGXG17G (345.20.4) |
| Kext Size | 94.9 KB (in kernel cache) |
| IOGPUFamily | 129.3.2 (48.2 KB) |
| Firmware | AGXFirmwareKextG17GRTBuddy via RTBuddyService |
| Vendor ID | 0x106b (Apple) |
| Max Parameter Buffer | 1,297 MB |

### Firmware Architecture
- Two `AGXFirmwareKextG17RTBuddy` instances (roles: "GFX" and "GFX1")
- Uses RTBuddyService IPC protocol (same as other coprocessors)
- Firmware kext size: 3,898 bytes (stub — firmware in kernel cache)
- RTBuddy64 base: 16,384 bytes

### Memory Translation
- **No dedicated DART** for GPU — uses UAT (Unified Address Translation)
- `mapper-gfx-asc` (phandle 0x170) is the AGX firmware's internal IOMMU mapper
- 30 total DART devices on M5 (vs 21 on Neo) — none is GPU-specific
- GPU shares unified memory with CPU (no discrete VRAM)

## IOKit Access Model

### Direct IOServiceOpen — BLOCKED

All direct IOServiceOpen attempts return `kIOReturnNotReady` (0xe00002c7):

| Service | Type 0 | Type 1 | Type 2 | Type 3 |
|---------|--------|--------|--------|--------|
| AGXAcceleratorG17G | NotReady | NotReady | NotReady | NotReady |
| IOAccelerator | NotReady | NotReady | — | — |
| AGXFirmwareKextG17RTBuddy | NotReady | NotReady | — | — |
| AGXArmFirmwareMapper | NotReady | NotReady | — | — |

**Important:** This is `NotReady`, not `NotPermitted` or `NotPrivileged`. The GPU requires framework-level initialization (IOAccelerator handshake) before accepting UserClient connections. The 40 existing UserClient instances were all created by system processes (WindowServer, runningboardd, Dock, etc.) through the Metal/IOAccelerator framework path.

### Metal Framework — FULL ACCESS

`MTLCreateSystemDefaultDevice()` succeeds from unprivileged (uid=501). This provides:

| Capability | Status | Details |
|------------|--------|---------|
| Device creation | YES | Full MTLDevice access |
| Command queue | YES | Work submission to GPU |
| Shared buffer alloc | YES | CPU+GPU accessible memory |
| Private buffer alloc | YES | GPU-only memory |
| Compute pipeline | YES | Arbitrary shader compilation + execution |
| Texture creation | YES | Including IOSurface-backed |
| Max single buffer | 13,639 MB | 57% of total RAM |
| Max working set | 18,186 MB | 76% of total RAM |

### UserClient Instance Analysis

40 active `AGXDeviceUserClient` instances (vs 45 on Neo). Created by:
- WindowServer (2 instances) — GPU rendering
- runningboardd (2) — process GPU resource management
- Dock, Finder, Safari, Terminal — each 1 instance
- Various UI services (ControlCenter, NotificationCenter, etc.)
- Background daemons (mediaanalysisd, photolibraryd, naturallanguaged)

**Note:** Metal device creation from our test process did NOT register a visible AGXDeviceUserClient in IORegistry. The Metal framework uses a different internal connection mechanism.

## Security Analysis

### 1. GPU Compute from Unprivileged ✅ CONFIRMED

Any unprivileged process can:
- Compile and execute arbitrary GPU compute shaders
- Dispatch up to 16M+ threads per command buffer
- Access GPU performance counters and utilization stats
- Atomic operations on GPU buffers

This is **by design** (Metal is meant to be accessible to all apps), but has security implications:
- GPU compute can be used for side-channel attacks (cache timing, power analysis)
- GPU scheduling fairness is the only protection against compute DoS
- Shader compilation path is a complex parser (potential for compiler bugs)

### 2. Memory Allocation — Lazy Backed

GPU memory allocation via Metal uses lazy-backed unified memory:
- Can "allocate" 20GB+ on a 24GB system (virtual reservation only)
- Pages are NOT committed until touched
- System VM statistics unchanged during allocation
- GPU memory accounting separate from VM accounting
- `currentAllocatedSize` reports virtual, not physical

**Not a direct memory DoS vector** — same lazy-allocation behavior as malloc. System memory pressure only occurs when pages are actually written.

### 3. IOSurface-Backed GPU Textures ✅ CONFIRMED

Metal can create textures backed by IOSurface objects:
- IOSurface is a cross-process shared memory primitive
- GPU can read/write IOSurface data via Metal textures
- This creates GPU-accessible views of shared memory
- Tested: 1024×1024 RGBA texture from IOSurface (4MB)

**Security implication:** Combined with IOSurface's cross-process sharing (documented in findings-air-m5/os/iosurface-memory-analysis.md), this provides a GPU-accelerated path for cross-process data processing.

### 4. Direct IOKit Selector Probing — NOT POSSIBLE

Because IOServiceOpen returns NotReady, we cannot directly probe AGXDeviceUserClient external method selectors. The selectors are only reachable through the Metal/IOAccelerator framework path, which serializes and validates commands before sending to the kernel.

This is a **positive security property** — the framework acts as a validation layer between userspace and the kernel driver.

## Comparison with Neo (A18 Pro)

| Property | Air (M5) | Neo (A18 Pro) |
|----------|----------|---------------|
| GPU Class | AGXAcceleratorG17G | AGXAcceleratorG17G |
| Match | gpu,t8142 | gpu,t8140 |
| GPU Cores | 10 | 5 |
| Kext | AGXG17G 345.20.4 | AGXG17G (same family) |
| UserClient instances | 40 | 45 |
| IOServiceOpen | NotReady (all types) | Expected same |
| Metal access | Full (unprivileged) | Expected same |
| Max buffer | 13.6 GB (57% of 24GB) | ~4.5 GB (57% of 8GB) |
| DART | UAT (no dedicated) | UAT (no dedicated) |
| Historical CVEs | CVE-2023-32434, CVE-2023-38606 | Same kext family |

**Key differences:**
1. M5 has 2× GPU cores (10 vs 5) — more compute power for GPU-based attacks
2. M5 allows 3× larger allocations due to more RAM (13.6GB vs ~4.5GB)
3. Same kext family (AGXG17G) — bugs in one likely affect both
4. Same IOKit access model (NotReady gating)

## Attack Surface Assessment

### Direct IOKit Attack Surface: LOW
- IOServiceOpen properly gated (NotReady)
- Cannot reach external method selectors directly
- Framework validation layer between user and kernel

### Metal Framework Attack Surface: MEDIUM
- Full compute access (by design)
- IOSurface-backed textures (cross-process GPU memory)
- Shader compiler complexity (Metal Shading Language parser)
- GPU scheduling as side-channel primitive

### Historical Vulnerability Context: HIGH
AGX has been targeted in sophisticated attack chains:
- **CVE-2023-32434** (Operation Triangulation): Integer overflow in IOKit, used with AGX
- **CVE-2023-38606**: Undocumented hardware MMIO register abuse via GPU
- These were kernel-level exploits through the AGXDeviceUserClient interface

The NotReady gating on direct IOServiceOpen is a positive defense, but the Metal framework still provides a rich attack surface through shader compilation, memory management, and GPU scheduling.

## Artifacts

- Probe tool: `tools/custom/air-m5-agx-probe/agx_probe.c`
- Metal test: `/tmp/metal_gpu_test.m` (ephemeral)
- Hybrid probe: `/tmp/agx_hybrid_probe.m` (ephemeral)
- Deep probe: `/tmp/agx_iokit_deep.m` (ephemeral)

## SIP Blocks

None — all testing performed within SIP constraints. Metal framework access does not require SIP modification.

## Next Steps

1. **Shader compiler fuzzing** — Metal Shading Language parser is complex and receives untrusted input
2. **GPU timing side-channels** — Measure if GPU dispatch timing leaks information across processes
3. **IOSurface+GPU cross-process** — Test if GPU can be used to accelerate IOSurface-based info leaks
4. **Compare with iPhone** — Same AGXG17G family runs on iPhone, Metal access likely same on iOS
