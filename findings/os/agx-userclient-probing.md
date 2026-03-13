# AGXDeviceUserClient Probing — A18 Pro (G17P)

**Date:** 2026-03-13
**Target:** AGXAcceleratorG17P / AGXDeviceUserClient
**Chip:** Apple A18 Pro (t8140), 5 GPU cores, Apple GPU Family 9
**Kext:** com.apple.AGXG17P v345.20.4

## Summary

AGXDeviceUserClient is the kernel-side GPU interface for the A18 Pro GPU. It is accessible from unprivileged processes through two paths: direct IOKit (limited) and Metal framework (full access). This is **by design** — any app using Metal (which is nearly every macOS app) creates an AGXDeviceUserClient connection.

26 AGXDeviceUserClient instances are active at any given time, one per Metal-using process.

## Phase 1: Direct IOKit Access

### Connection Types

Tested IOServiceOpen with types 0-20 on AGXAcceleratorG17P:

| Type | Result | Notes |
|------|--------|-------|
| 0-4 | NotReady | Requires initialization |
| **5** | **SUCCESS** | Opens, 76 selectors NotPrivileged, 436 NotReady |
| 6 | NotReady | |
| **7** | **SUCCESS** | Opens, 6 selectors NotPrivileged, 506 NotReady |
| 8-20 | Varies | No additional successes |

### Type 5 vs Type 7 Comparison

- **Type 5:** 76 NotPrivileged selectors (0-5, 6-59, 256-274), 436 NotReady. All traps NotPrivileged.
- **Type 7:** 6 NotPrivileged selectors (0-5 only), 506 NotReady. **All traps succeed.**
- **70 selectors differ**: selectors 6-59 and 256-274 are NotPrivileged in type 5 but NotReady in type 7.
- Neither type has any selectors that return SUCCESS or BadArgument.

**Interpretation:** Type 5 appears to be a "full" client type that performs privilege checks on more selectors. Type 7 is a "reduced" client type where most selectors just check initialization state. Both clients are opened in an uninitialized state — the initialization sequence (which requires proper shared memory setup) is handled by the Metal framework internally.

### Selector Enumeration (512 selectors)

Probed selectors 0-511 with scalar, struct, and combined input:

- **0 SUCCESS** — no selector succeeds with any input format
- **0 BadArgument** — no selector accepts input but rejects the format
- All selectors return either NotPrivileged (privilege gate) or NotReady (initialization gate)
- No timing anomalies detected (max 13μs, all consistent)

### IOConnectTrap Analysis (Type 7)

**All traps succeed on type 7:**
- Trap indices 0-15: all return SUCCESS
- Trap arguments 0 through 0xFFFFFFFFFFFFFFFF: all return SUCCESS
- Trap arities 0-6: all succeed
- Average latency: **0.3μs/call** (1000 calls in 283μs)

This is consistent with a **no-op default trap handler** for an uninitialized client. In a properly initialized client (via Metal), the trap handler would process GPU command submissions through a shared memory ring buffer.

### Shared Memory Mapping

All 32 memory types return NotPrivileged on both type 5 and type 7. No shared memory can be mapped through direct IOKit without initialization.

### Notification Ports

Type 7: notification type 0 returns NotPrivileged, types 1-15 return NotReady.

## Phase 2: Metal Framework Access

The Metal framework provides the normal app-level GPU access path and handles the AGXDeviceUserClient initialization internally.

### Capabilities Confirmed (Unprivileged)

| Capability | Result |
|------------|--------|
| MTLCreateSystemDefaultDevice | SUCCESS — "Apple A18 Pro" |
| GPU Family | Apple 9 (MTLGPUFamilyApple9) |
| Unified memory | YES |
| Max buffer length | 4096 MB |
| Recommended working set | 5461 MB |
| Max threadgroup memory | 32768 bytes |
| Command queue creation | SUCCESS |
| Command buffer creation | SUCCESS |
| GPU execution (blit fill) | **CONFIRMED** — wrote 0xBB, read back 0xBB |

### Memory Allocation (All Unprivileged)

| Buffer | Size | Type | Result |
|--------|------|------|--------|
| Shared buffer | 4 KB | StorageModeShared | SUCCESS, CPU+GPU accessible |
| Shared buffer | 128 MB | StorageModeShared | SUCCESS |
| Private buffer | 256 MB | StorageModePrivate | SUCCESS, GPU-only |
| Texture | 4096x4096 RGBA8 | StorageModeShared | SUCCESS |
| Heap | 64 MB | StorageModeShared | SUCCESS |
| **Total** | **513 MB** | | |

### GPU Execution

Full GPU command execution works from unprivileged:
1. Create command queue
2. Create command buffer
3. Create blit command encoder
4. Submit `fillBuffer` with value 0xBB
5. Commit and wait
6. Read back: 0xBB confirmed

This means any unprivileged app can execute arbitrary GPU commands including:
- Blit operations (memory fills, copies)
- Compute shaders (arbitrary GPU code execution)
- Render passes
- Memory-to-memory DMA within the GPU address space

## Phase 3: Security Analysis

### Access Model

The AGX GPU uses a **two-tier access model**:

1. **Metal Framework (normal path):** Full GPU access. Handles initialization, command buffer management, and submission. Uses IOConnectTrap for fast-path GPU submission. Available to any app.
2. **Direct IOKit (raw path):** Client opens (type 5, 7) but is uninitialized. No usable selectors. Traps succeed on type 7 but are no-op. The initialization protocol is not documented.

### What's Protected

- Direct IOKit selector access is gated by initialization state (NotReady)
- Shared memory mapping requires initialization
- 76 selectors (type 5) perform explicit privilege checks
- Type 5 traps are explicitly privilege-gated

### What's NOT Protected

- **Any app can create GPU contexts via Metal** — this is by design for Metal apps
- **Arbitrary GPU code execution** — compute shaders can run any GPU-compatible code
- **Large memory allocations** — up to 4GB per buffer, tested 513MB
- **GPU address space access** — shared buffers provide CPU+GPU mapped memory
- **26+ concurrent clients** — no apparent limit on UserClient connections

### GPU Shared Memory (128MB Carveout)

Per Phase 3.2 findings, there is a 128MB GPU shared region with "carveout enforcement DISABLED." The Metal framework creates shared buffers that both CPU and GPU can access. These are backed by IOSurface and DART-mapped. While individual processes can't access each other's GPU buffers through Metal (address space isolation via DART), the carveout enforcement gap identified in Phase 3.2 may allow cross-process GPU memory access at the DART level.

### Comparison with Previous UserClients

| UserClient | Open? | Methods Reachable | Severity |
|------------|-------|-------------------|----------|
| AppleKeyStore | Yes | 424 (3 succeed) | High |
| IOSurfaceRoot | Yes | 512 (catch-all) | High |
| AGXDeviceUserClient | Yes (type 5,7) | 0 via IOKit, full via Metal | Medium |
| AppleAPFSContainer | Yes | 73 | Medium |

AGX is unique in that direct IOKit access is effectively blocked by initialization state, but the Metal framework provides a legitimate, designed-in path to full GPU access. This differs from AppleKeyStore or IOSurface where direct IOKit is the attack surface.

### High-Value Attack Vectors

1. **GPU shader-based side channels** — compute shaders can probe cache timing, power states, memory patterns
2. **GPU memory DMA** — shared buffers bridging CPU/GPU could be leveraged for DART bypass if the 128MB carveout lack of enforcement is exploitable
3. **Resource exhaustion** — 513MB allocated trivially, recommended working set is 5.4GB, max buffer is 4GB
4. **Type 7 trap fast-path** — if the trap handler can be made to operate on attacker-controlled shared memory without proper initialization, it could lead to kernel memory corruption

## Tools Built

- `tools/custom/agx-probe/agx_probe.c` — comprehensive A18 Pro AGX IOKit probe
- `/tmp/agx_metal_fw_probe.m` — Metal framework access probe
- `/tmp/agx_type7_probe.c` — type 5 vs type 7 comparison
- `/tmp/agx_trap_probe.c` — IOConnectTrap deep analysis

## Artifacts

- `artifacts/agx-userclient/agx-probe-results.json` — structured probe results

## Recommendations for Further Research

1. **Reverse-engineer AGX initialization sequence** — understand what Metal does to move from NotReady to functional, to determine if a partial initialization could create a vulnerable state
2. **Probe GPU DART mapper** — GPU has DART ID with known bypass SIDs, test if GPU DMA can escape
3. **Test compute shader side channels** — Apple GPU architecture may leak information through shared caches or power management
4. **Test IOSurface-backed GPU buffer sharing** — cross-process GPU memory access through IOSurface Mach port transfer
5. **Fuzz type 7 traps with IOSurface-backed shared memory** — if shared memory can be set up without full initialization, trap handler may operate on attacker-controlled data
