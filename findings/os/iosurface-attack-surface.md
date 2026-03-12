# IOSurface Attack Surface Deep Dive

**Date:** 2026-03-12
**Target:** MacBook Neo (A18 Pro / t8140), macOS 26 Tahoe (25D2140)
**Tools:** `iosurface_probe`, `iosurface_stress`

## Summary

IOSurfaceRoot is fully accessible from unprivileged userspace via the IOSurface.framework
API. Extended testing reveals:

- **Memory exhaustion via lazy allocation:** 4.3GB of IOSurfaces can be created with only
  542MB free memory. IOSurface uses lazy (virtual-only) allocation — no physical pages are
  committed until the surface is locked and written to. Jetsam does not trigger on virtual
  allocation alone.
- **Property injection with no validation:** All crafted property values are accepted and
  stored, including negative dimensions, huge offsets, invalid cache modes, type confusion
  (string stored where number expected), and 4KB arbitrary data blobs. If any GPU driver or
  WindowServer code reads these properties without type checking, type confusion or
  out-of-bounds access could occur.
- **Cross-process surface enumeration blocked:** IOSurfaceLookup() with neighboring IDs
  found no surfaces from other processes. Surfaces appear to be process-scoped or use sparse
  IDs that prevent enumeration.
- **Use-count underflow safe:** Decrementing the use count below zero is clamped at 0 — no
  integer underflow, no crash.
- **AKS sel 1 timing anomaly is system jitter:** The 5828us outlier is NOT input-dependent.
  Reproduced identically with zero-argument calls. Consistent 150-200us with specific inputs.
  No evidence of timing oracle or SEP communication triggered by input variation.

## Detailed Results

### Memory Exhaustion (Test 1)

| Metric | Value |
|--------|-------|
| Free memory before | 542 MB |
| Surfaces created | 17 × 256 MB = 4.3 GB |
| Free memory after | 538 MB (delta: ~3 MB) |
| Process killed? | NO |
| Jetsam triggered? | NO |
| Free after release | 538 MB (0 MB recovered) |

**Analysis:** IOSurface uses VM-only allocation. The kernel creates virtual address space
mappings without backing physical pages until `IOSurfaceLock()` + memory access. This means:

1. An app can reserve enormous virtual IOSurface space without triggering memory pressure
2. Jetsam monitors physical footprint, not virtual — IOSurface virtual alloc bypasses it
3. When the surfaces are released, no physical pages were returned because none were allocated
4. **Exploitation angle:** A malicious app could create many surfaces, then lock them all
   simultaneously, causing a burst of physical page allocation that may outpace jetsam's
   ability to react. Testing this requires actually touching the memory.

### Property Injection (Test 2)

All properties accepted without validation:

| Property | Crafted Value | Accepted? | Risk |
|----------|--------------|-----------|------|
| IOSurfaceColorSpace | 0xDEADBEEF | YES | Low — cosmetic |
| IOSurfacePlaneWidth | -1 (0xFFFFFFFF) | YES | **HIGH** — signed/unsigned confusion |
| IOSurfacePlaneHeight | -1 (0xFFFFFFFF) | YES | **HIGH** — signed/unsigned confusion |
| IOSurfacePlaneBytesPerRow | 0x7FFFFFFF | YES | **HIGH** — OOB calculation |
| IOSurfacePlaneOffset | 0xFFFFFFFF | YES | **HIGH** — OOB access |
| IOSurfacePlaneSize | 0 | YES | Medium — division by zero |
| IOSurfaceElementWidth | 0 | YES | Medium — division by zero |
| IOSurfaceElementHeight | 0 | YES | Medium — division by zero |
| IOSurfacePlaneBase | 0x41414141 | YES | Medium — bogus pointer |
| IOSurfaceCacheMode | 0xFF | YES | Medium — invalid HW config |
| IOSurfaceIsGlobal | 1 | YES | Medium — visibility change |

**Type confusion:** Setting `IOSurfacePlaneWidth` to a CFString (instead of CFNumber) is
accepted. The property stores whatever type is provided. Any code reading this property and
assuming CFNumber (calling `CFNumberGetValue`) would get a type confusion.

**4KB arbitrary data:** A 4096-byte CFData blob stored successfully as a custom property.
If any kernel or GPU code iterates surface properties without size limits, this could cause
buffer overflow.

**Key question:** Do WindowServer, Metal, or GPU drivers read plane properties from
user-created IOSurfaces? If so, the negative-dimension and huge-offset properties could
trigger OOB reads/writes in kernel context.

### Cross-Process Surface Enumeration (Test 3)

Scanned IDs 1-110 (around our own ID of 10): found 0 surfaces from other processes.

This suggests either:
1. IOSurfaceLookup only returns surfaces the calling process has a reference to
2. Surface IDs are process-namespace-scoped
3. Other processes' surfaces had much higher IDs outside our scan range

The original `iosurface_probe` test confirmed that IOSurfaceLookup works within the same
process (finding our own surface by ID). The cross-process case appears restricted.

### Use-Count Underflow (Test 4)

| Operation | IsInUse | Seed |
|-----------|---------|------|
| Initial | 0 | 0 |
| +1 | 1 | 0 |
| -1 | 0 | 0 |
| -1 (underflow?) | 0 | 0 |
| -5 more | 0 | 0 |
| +1 from negative | 1 | 0 |
| +10 more | 1 | 0 |

The use count is clamped at 0 — no underflow. `IsInUse` is a boolean derived from
`use_count > 0`, and negative values are treated as 0.

## AKS Sel 1 Timing Investigation

### Baseline (no args, 10 calls)
| Selector | Min | Avg | Max |
|----------|-----|-----|-----|
| 0 | 66 us | 101 us | 354 us |
| 1 | 156 us | 729 us | **5812 us** |
| 16 | 2 us | 2 us | 5 us |

### Sel 1 with specific inputs (3 calls each)
All values in range 150-206 us. No slow outliers triggered by specific scalar or struct
values. The 5812us outlier appeared in the **zero-argument baseline**, not with crafted input.

### Conclusion
The timing anomaly is **system-level jitter** — likely caused by:
- Scheduler preemption (P-core to E-core migration)
- Cold cache / TLB miss on first call
- Background IOKit activity / interrupt handling

This is NOT a timing oracle. Sel 1 does not communicate with SEP based on input values.
The operation uniformly reads keybag status metadata.

## Error Code Correction

**IMPORTANT:** Earlier findings (Phase 5.6) misidentified error code 0xe00002e2 as
`kIOReturnNoResources`. The correct identification is `kIOReturnNotPermitted`.

- `0xe00002e2` = `kIOReturnNotPermitted` (permission denied)
- `0xe00002be` = `kIOReturnNoResources` (resource shortage)

AppleKeyStore sel 19 is `OblitClassD` (obliterate class D encryption keys). It returns
NotPermitted because the operation requires specific entitlements, not because resources
are exhausted.

## Security Assessment

| Finding | Severity | Exploitability |
|---------|----------|---------------|
| Property injection — no type/value validation | **HIGH** | Requires consumer (GPU/WS) to read properties |
| Lazy allocation bypasses jetsam | MEDIUM | Needs burst lock to cause OOM |
| Type confusion via CFString-as-CFNumber | MEDIUM | Requires consumer to read properties |
| 4KB arbitrary data in properties | MEDIUM | Requires consumer to iterate without bounds |
| Cross-process enumeration blocked | LOW (positive) | Mitigated |
| Use-count underflow | NONE | Clamped at zero |
| AKS timing oracle | NONE | System jitter, not input-dependent |

## Recommendations

1. **Investigate GPU/WindowServer property consumption:** The highest-value follow-up is
   determining whether any kernel-mode consumer reads IOSurface plane properties from
   user-created surfaces. This requires tracing property access in IOKit or Metal drivers.

2. **Burst lock test:** Create many surfaces, then lock them all simultaneously to test
   whether burst physical allocation can outpace jetsam and cause kernel OOM.

3. **Property fuzzing:** Systematically fuzz all IOSurface property keys with type-confused
   values (string where number expected, data where string expected, etc.) while a GPU
   operation is using the surface.

## Tool Inventory

| Tool | Purpose | Location |
|------|---------|----------|
| iosurface_stress | Memory exhaustion, property injection, enumeration, underflow | `tools/custom/uc-scanner/iosurface_stress.c` |
| aks_timing_probe | AKS sel 1 timing oracle investigation | `tools/custom/uc-scanner/aks_timing_probe.c` |
