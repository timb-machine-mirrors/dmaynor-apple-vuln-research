# GPU Memory & IOSurface Cross-Process Probing — Air M5 Phase 14.1

## Summary

Systematic probing of GPU memory initialization and IOSurface cross-process isolation on Apple M5. **All memory is properly zeroed across all allocation modes.** IOSurface is properly process-scoped — no cross-process lookup possible.

**Key finding:** macOS 26 on M5 provides comprehensive defense against GPU memory info leaks and IOSurface cross-process data access. This is a dead end for unprivileged info leak via these vectors.

## GPU Memory Initialization Tests

### Test Matrix

| Allocation Mode | Size Range | Result | Notes |
|----------------|-----------|--------|-------|
| Shared (CPU+GPU) | 4KB - 16MB | **All zeros** | Consistent across all sizes |
| Private (GPU-only) | 4MB | **All zeros** | Blit to shared for readback |
| Threadgroup | 1KB | **All zeros** | 5 runs, all identical |
| Realloc after pattern write | 1MB × 5 | **All zeros** | 0xDEADBEEF never survives release |
| Rapid alloc/free cycle | 4MB × 100 | **All zeros** | 0/100 rounds had non-zero data |
| IOSurface-backed texture | 4MB (1024²) | **All zeros** | GPU texture readback all zeros |

### GPU Compute Shader Tests

- **Uninit shared buffer GPU read:** GPU shader reads buffer never written to → all zeros
- **CPU view matches GPU view:** Both see zeros for uninit buffers
- **Threadgroup memory uninit read:** Metal spec says threadgroup memory is undefined; macOS zeroes it anyway

### Analysis

macOS appears to zero all pages at the VM level before mapping into GPU-accessible address space. This applies to:
- `MTLResourceStorageModeShared` (CPU+GPU coherent)
- `MTLResourceStorageModePrivate` (GPU-only)
- Threadgroup (tile/shared) memory within compute shaders
- IOSurface-backed textures

The zeroing is at page allocation, not buffer creation — even 16MB allocations are fully zeroed, suggesting the kernel zeros pages on first fault (or maintains a zero-page pool).

## IOSurface Cross-Process Isolation Tests

### IOSurfaceLookup by ID

| Test | Result |
|------|--------|
| Lookup child's surface by ID | **FAILED** — not accessible |
| Scan IDs 1-2000 (system surfaces) | **0 found** — complete isolation |
| Orphaned surface after creator exits | **NOT accessible** — properly cleaned up |
| Same-process Mach port recreation | Works (expected behavior) |

### Critical Security Finding: IOSurfaceLookup Is Process-Scoped

`IOSurfaceLookup(surfaceID)` only returns surfaces **created within the calling process** (or explicitly shared via Mach port). This is a significant improvement over earlier macOS versions where IOSurfaceLookup was a known cross-process information leak vector.

- **No system surface accessible:** WindowServer, Dock, Safari etc. create IOSurfaces for compositing, but none are visible via IOSurfaceLookup from an unprivileged process
- **Orphan cleanup works:** When a process exits, its IOSurfaces are properly deallocated and become inaccessible
- **Mach port sharing still works:** The intended sharing mechanism (IOSurfaceCreateMachPort → IOSurfaceLookupFromMachPort) functions correctly within a process

### Surface ID Observations

- Our test surfaces got IDs starting at 19 (first test) and 26 (second test)
- IDs 1-18 and 20-25 likely belong to system processes but are invisible to us
- This confirms per-process namespace isolation in the IOSurface subsystem

## Comparison with Neo (A18 Pro)

| Property | Air (M5) | Neo (A18 Pro) |
|----------|----------|---------------|
| GPU memory zeroing | All modes zeroed | Expected same (same kernel) |
| IOSurface isolation | Process-scoped | Expected same |
| UAT (no dedicated DART) | Confirmed | Same |
| Metal access model | Full unprivileged | Same |

Same kernel, same behavior expected. The defenses are in the VM subsystem and IOSurface kernel extension, not chip-specific.

## Security Assessment

### GPU Memory Info Leak: NOT VIABLE
- All allocation modes return zeroed memory
- No stale data survives deallocation/reallocation
- GPU and CPU views are consistent (no GPU-specific bypass)

### IOSurface Cross-Process: NOT VIABLE (from unprivileged)
- IOSurfaceLookup properly scoped to process
- System surfaces invisible to non-privileged processes
- Orphaned surfaces properly cleaned up
- Sharing requires explicit Mach port transfer (intended design)

### Remaining GPU Attack Surface
1. **Shader compiler bugs** — Metal Shading Language compiler is complex, receives untrusted input
2. **GPU timing side-channels** — Compute dispatch timing could leak cross-process info
3. **Framework bugs in Metal/IOAccelerator** — The framework layer that gates IOServiceOpen
4. **UAT (Unified Address Translation) bugs** — GPU page table manipulation

## Artifacts

- GPU probe tool: `tools/custom/air-m5-gpu-memory-probe/gpu_uninit_probe.m`
- IOSurface cross-process probe: `tools/custom/air-m5-gpu-memory-probe/iosurface_xproc.m`

## SIP Blocks

None — all testing within SIP constraints.
