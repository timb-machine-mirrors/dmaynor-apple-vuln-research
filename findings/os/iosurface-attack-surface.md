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

## Property Injection Deep Dive (Phase 5.8 continued)

### Architecture: Dual Storage Model

IOSurface uses two separate storage tiers:

1. **Internal kernel metadata** (`IOSurfaceDescriptor`) — Plane dimensions, offsets, BPR
   are parsed at creation time by `IOSurface::parse_properties()` (49 error/cold paths =
   extensive validation), stored in typed C++ object. **Immutable after creation.**

2. **User property dictionary** (`IOSurfaceSetValue`/`IOSurfaceCopyValue`) — Arbitrary
   key-value store that can hold any CFPropertyList data. Separate from kernel internals.

The typed getter APIs (`IOSurfaceGetWidth()`, `IOSurfaceGetWidthOfPlane()`, etc.) read from
**internal kernel metadata via shared memory mapping**, NOT the user property dictionary.

### kIOSurfaceCreationProperties Investigation

The key is actually `"CreationProperties"` (resolved from private `kIOSurfaceCreationProperties`
symbol in IOSurface.framework). The kernel auto-populates this with the original creation
dictionary at surface creation time.

**Overwrite test result:**
- `IOSurfaceSetValue(surf, "CreationProperties", craftedDict)` returns without error
- **BUT readback returns original creation values** (width=64, not -1)
- The kernel protects `CreationProperties` as effectively read-only
- Internal kernel state completely unaffected (IOSurfaceGetWidth still returns 64)

**Conclusion:** The `CreationProperties` key is protected against overwrite. The AGX Metal
driver's use of `IOSurfaceCopyValue(kIOSurfaceCreationProperties)` is **safe** — it always
gets the original creation dictionary regardless of user SetValue calls.

### Property Persistence Across Mach Port Transfer

**CONFIRMED:** User properties survive `IOSurfaceCreateMachPort` → `IOSurfaceLookupFromMachPort`.

- Custom property `"AttackerControlled" = "INJECTED_VALUE_12345"` persisted across transfer
- `CreationProperties` also survives with original values
- Any process receiving a surface via Mach port sees all user properties set by the creator

This means:
1. If a service receives an IOSurface via Mach message and reads custom properties
   without type validation, the sender can inject crafted values
2. The `IOSurfaceName` property auto-leaks the creating process name

### CopyAllValues — Full Property Enumeration

`IOSurfaceCopyAllValues()` returns all user properties. For a test surface with custom
properties set:

| Key | Source | Notes |
|-----|--------|-------|
| IOSurfaceName | Auto-set | Leaks creating process name |
| CreationProperties | Auto-set | Original creation dict, protected |
| HorizontalDisparityAdjustment | Auto-set | Unknown system property |
| AttackerControlled | User-set | Persists across Mach transfer |
| BulkTest_0..4 | User-set | Custom properties |

### Burst Lock Test Results

Created 16 × 256MB surfaces (4GB total) with only ~473MB free. Wrote 1 byte per page
(1M page faults in 0.427s = 2.4M faults/sec). `vm_statistics64.free_count` did NOT change.

**Finding:** IOSurface physical memory is tracked in a separate accounting bucket (likely
purgeable/wired), not reflected in `free_count`. Jetsam monitors may not see IOSurface
memory pressure accurately. Need `task_info` per-process physical footprint for correct
measurement.

### GPU Driver Property Consumption Analysis

| Component | How it reads IOSurface | Vulnerable to SetValue? |
|-----------|----------------------|------------------------|
| AGXMetalG17P (userspace) | `IOSurfaceCopyValue("CreationProperties")` | **NO** — key is protected |
| AGXMetalG17P (userspace) | `IOSurfaceGet*OfPlane()` typed APIs | **NO** — reads kernel struct |
| IOSurface.kext | Internal `IOSurfaceDescriptor` | **NO** — separate storage |
| SkyLight/WindowServer | Typed APIs + surface binding | **NO** |
| CoreAnimation | `CAIOSurfaceCreate`, typed APIs | **NO** |

**Assessment:** The dual-storage architecture effectively prevents property injection attacks
against GPU/compositor code. The typed getter APIs read from immutable kernel state, not
the user property dictionary. The `CreationProperties` key is protected against overwrite.

The remaining attack surface is:
1. **Custom properties traveling to other processes** via Mach port — if any receiving
   service reads custom properties without type checking
2. **`IOSurfaceName` auto-leak** — discloses creating process name to any process that
   receives the surface

## Recommendations

1. **[DEPRIORITIZED] Property injection to GPU/compositor** — The dual-storage model effectively
   mitigates this. CreationProperties is protected, typed APIs read kernel state.

2. **Custom property injection via Mach transfer** — Find services that receive IOSurfaces
   via Mach messages and read custom properties. WindowServer, GPU services, camera pipeline.

3. **IOSurface memory accounting** — vm_statistics64 doesn't track IOSurface physical pages.
   Test with `task_info(TASK_VM_INFO)` for phys_footprint to see if jetsam can be evaded.

4. **Property fuzzing during GPU operations** — Create surface, set crafted properties,
   then use the surface with Metal (create texture from surface) to see if any code path
   reads user properties during GPU operations.

## Tool Inventory

| Tool | Purpose | Location |
|------|---------|----------|
| iosurface_stress | Memory exhaustion, property injection, enumeration, underflow | `tools/custom/uc-scanner/iosurface_stress.c` |
| iosurface_propinject | CreationProperties overwrite, Mach port transfer, bulk values | `tools/custom/uc-scanner/iosurface_propinject.c` |
| iosurface_burst | Burst-lock physical allocation test | `tools/custom/uc-scanner/iosurface_burst.c` |
| aks_timing_probe | AKS sel 1 timing oracle investigation | `tools/custom/uc-scanner/aks_timing_probe.c` |
