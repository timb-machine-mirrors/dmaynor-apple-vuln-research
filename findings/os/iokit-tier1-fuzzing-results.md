# IOKit Tier 1 Fuzzing Results — AppleKeyStore, AppleAPFSContainer, IOSurfaceRoot

**Date:** 2026-03-12
**Target:** MacBook Neo (A18 Pro / t8140), macOS 26 Tahoe (25D2140)
**Tools:** `uc_fuzz`, `ks_scalar_probe`, `iosurface_probe`

## Summary

Extended fuzzing and probing of the three highest-value unprivileged IOKit UserClient targets.
50K iterations on AppleKeyStore, 20K on AppleAPFSContainer, framework-level probing on IOSurfaceRoot.

**Key findings:**
- **AppleKeyStore:** 436 interesting results across 50K iterations. Only sel 0, 1, 16, 19 trigger non-standard behavior. Sel 0,1,16 are info queries that succeed with any input. **Sel 19 returns 0xe00002e2 (kIOReturnNoResources)** — a unique error not seen on other selectors.
- **AppleKeyStore scalar-gated selectors:** All 12 tested selectors (3,4,13,23,27,31,42,43,55,57,58,68) return BadArg regardless of scalar values 0-0xFFFFFFFF. Need struct input, not just scalars.
- **AppleAPFSContainer:** 0 interesting findings in 20K iterations. All random inputs return expected error codes. Well-hardened.
- **IOSurfaceRoot:** Framework API works fully from unprivileged user. **2GB IOSurface allocations succeed** (memory pressure concern). Surface creation, memory mapping, Mach port sharing, property set/get all operational. Raw selectors all return BadArg.
- **One timing anomaly:** AppleKeyStore sel=1 took 5828us (40x normal) with random 4-scalar + 256-byte struct.

## AppleKeyStore Fuzzing (50K iterations)

### Configuration
- Selector range: 0-511
- Iterations: 50,000
- Seed: 20260312
- Mutation strategies: all 8 (zero, max, random, boundary, bit-flip, byte-set, truncate, extend)
- Auto scalar/struct variation

### Results by Selector

| Selector | Count | Result Type | Return Code | Significance |
|----------|-------|-------------|-------------|-------------|
| 0 | 105 | SUCCESS | 0x00000000 | Info query — always succeeds |
| 1 | 124 | SUCCESS | 0x00000000 | Info query — always succeeds |
| 16 | 107 | SUCCESS | 0x00000000 | Status check — always succeeds, <2us |
| 19 | 100 | UNEXPECTED | 0xe00002e2 | **NoResources** — unique error |

No other selectors (out of 512) produced interesting results. The remaining ~49,564
iterations all returned standard BadArg (0xe00002c2) or NotPrivileged (0xe00002c1).

### Timing Analysis

| Selector | Typical Duration | Max Duration | Notes |
|----------|-----------------|-------------|-------|
| 0 | 70-134 us | 134 us | Consistent |
| 1 | 160-210 us | **5828 us** | One extreme outlier with random sc=4 ss=256 |
| 16 | 0-2 us | 2 us | Lightweight — no kernel work |
| 19 | 2-3 us | 3 us | Fast rejection |

**The 5828us outlier on sel=1** is notable — 40x slower than typical. This occurred with
`mut=random sc=4 ss=256`, suggesting certain random scalar combinations cause the kernel
to do significantly more work. Sel 1 is a keychain bag status query that processes
scalar inputs as key identifiers — certain values may trigger SEP communication.

### Selector 19 (NoResources)

Sel 19 consistently returns `0xe00002e2` (kIOReturnNoResources) regardless of input:
- No args → NoResources
- 1 scalar → NoResources
- Struct input → NoResources
- Scalar + struct → NoResources

This is distinct from the other 508 selectors which return BadArg or NotPrivileged.
kIOReturnNoResources indicates the kernel attempted to allocate a resource for this
operation but failed. Possible interpretations:
1. This is a keybag creation selector that needs SEP resources
2. The resource pool for this operation type is exhausted
3. The error masks a deeper access control check

### Scalar-Gated Selectors (12 tested)

Phase 5.4 identified sel 3,4,13,23,27,31,42,43,55,57,58,68 as changing behavior with
scalar input. The `ks_scalar_probe` tool tested each with:
- 55+ specific scalar values (0-20, powers of 2, UID values, boundary values)
- Multiple scalar counts (1, 2, 4, 8, 16)

**Result: All return BadArg with scalar-only input.**

The Phase 5.4 finding that these selectors "change to NotPrivileged with 1 scalar"
was based on the uc_scanner's 6-probe scan which tested specific calling conventions.
The discrepancy indicates these selectors likely need **struct input together with
scalar input** — the scalar alone is insufficient. The struct likely carries:
- AppleKeyStoreKeyBagData (keybag handle/ID)
- Key operation parameters (key class, key type, wrapping keys)
- SEP communication buffers

## AppleAPFSContainer Fuzzing (20K iterations)

### Configuration
- Selector range: 0-82
- Iterations: 20,000
- Seed: 20260312

### Results

**0 interesting findings.** Every iteration returned expected error codes (BadArg or
NotPrivileged). The APFS driver validates all input before processing. The 13
struct-sensitive selectors identified in Phase 5.4 require properly formatted APFS
volume/snapshot operation structures — random mutation does not produce valid inputs.

**Conclusion:** AppleAPFSContainer is well-hardened against random fuzzing. Effective
fuzzing would require reverse-engineering APFS private API structures from
`apfs.util`, `diskutil`, and `fsck_apfs` to generate valid-looking mutated inputs.

## IOSurfaceRoot Framework Probing

### Framework API Results

| Operation | Result | Security Implication |
|-----------|--------|---------------------|
| Create 64x64 surface | SUCCESS | Any process can create IOSurfaces |
| Create 4Kx4K (64MB) | SUCCESS | Large allocations allowed |
| Create 16Kx16K (1GB) | SUCCESS | **Very large allocations** |
| Create 1x1 bpr=0x7FFFFFFF (2GB) | **SUCCESS** | **Extreme allocation** |
| Create 0x0 | FAILED | Zero-size rejected |
| Create -1x-1 | FAILED | Negative rejected |
| Lock + write memory | SUCCESS | Direct kernel memory mapping |
| Mach port creation | SUCCESS | Cross-process sharing enabled |
| Property set/get/remove | SUCCESS | Custom properties work |
| Increment/Decrement use count | SUCCESS | Reference counting exposed |
| Lookup by valid ID | SUCCESS | Cross-process surface discovery |
| Lookup by invalid ID (0) | NOT FOUND | Properly validates |
| Lookup by 0xFFFFFFFF | NOT FOUND | Properly validates |
| Raw UserClient sel 0-33 | BadArg | Framework wraps structured calls |

### Security Concerns

1. **Memory exhaustion:** Any unprivileged app can allocate 2GB IOSurfaces. Repeated
   allocation could exhaust physical memory without triggering jetsam limits designed
   for process virtual memory.

2. **Cross-process surface sharing:** IOSurfaceCreateMachPort() creates a Mach send
   right that can be transferred to other processes. Combined with IOSurfaceLookup(),
   this enables shared memory between any two processes without entitlements.

3. **Direct memory mapping:** IOSurfaceLock() + IOSurfaceGetBaseAddress() maps kernel-
   managed memory directly into the process address space. This memory is backed by
   IOKit and potentially DART-mapped for GPU access.

4. **Property injection:** IOSurfaceSetValue() can attach arbitrary key-value pairs
   to surfaces. If consuming code (GPU drivers, WindowServer) reads these properties
   without validation, type confusion is possible.

## Fuzzing Tool Inventory

| Tool | Purpose | Location |
|------|---------|----------|
| uc_fuzz | Black-box IOKit UserClient fuzzer | `tools/custom/uc-scanner/uc_fuzz.c` |
| ks_scalar_probe | AppleKeyStore scalar sweep | `tools/custom/uc-scanner/ks_scalar_probe.c` |
| iosurface_probe | IOSurface framework probe | `tools/custom/uc-scanner/iosurface_probe.c` |

## Recommendations for Future Work

1. **AppleKeyStore sel 19:** Investigate why kIOReturnNoResources is returned. This may
   indicate a keybag creation path that could be exploited if resources can be freed.

2. **AppleKeyStore sel 1 timing:** The 5828us outlier needs investigation. If certain
   scalar values cause SEP communication, this could be a timing oracle.

3. **IOSurface memory exhaustion:** Build a PoC that creates maximum-size surfaces
   to test jetsam behavior and potential kernel panic on OOM.

4. **APFS structured fuzzing:** Extract APFS operation structs from `diskutil` and
   `fsck_apfs` binaries to build structure-aware mutations.

5. **AppleKeyStore struct+scalar combined:** The scalar-gated selectors need struct
   input. Reverse AppleKeyStore struct formats from `security` command and
   Security.framework.
