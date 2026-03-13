# IOSurface Cross-Process Attack Primitives — Air M5 Phase 14.3

## Summary

Systematic testing of IOSurface as a cross-process attack vector. **IOSurface is well-isolated in macOS 26:** lookup is process-scoped, IDs are non-predictable, IOKit UserClient selectors are all Unsupported, and sharing requires explicit Mach port/XPC transfer.

## Findings

### IOSurface Cross-Process Isolation: STRONG

| Test | Result |
|------|--------|
| IOSurfaceLookup by child's ID | **FAILED** — not accessible |
| IOSurfaceLookup IDs 1-2000 | **0 found** — complete isolation |
| Orphaned surface after creator exits | **Cleaned up** — not accessible |
| IOSurfaceRoot IOKit sel 6 (lookup) | **Unsupported** — raw IOKit blocked |

### IOSurface ID Allocation: NON-PREDICTABLE

Sequential surface creation produces non-sequential IDs:
```
IDs: 31, 41, 49, 130, 152, 205, 206, 207, 324, 328
```

IDs appear to reuse freed slots from a global pool. While they are monotonically increasing over short spans, the jumps make prediction impractical. An attacker cannot reliably guess what ID a target surface will receive.

### IOSurfaceRoot IOKit UserClient

IOSurfaceRoot opens from unprivileged (type=0), but **ALL selectors return kIOReturnUnsupported** (0xe00002c2):
- Scalar methods: all 40 selectors → Unsupported
- Struct methods: all 40 selectors → Unsupported/BadArg/NotReady
- Plist-based create (sel 0): Unsupported
- Lookup by ID (sel 6): Unsupported

The IOSurfaceRoot UserClient is completely non-functional via raw IOKit calls. All surface operations are mediated through the IOSurface framework, which performs its own validation.

### IOSurface Properties

Custom properties can be set on IOSurface objects:
- String, binary data, numbers all supported
- Properties round-trip correctly within same process
- `IOSurfaceName` auto-populated with process binary name (minor info leak — see Phase 5.8)
- `CreationProperties` includes full creation parameters
- `HorizontalDisparityAdjustment` auto-set to 0

### IOSurface Sharing Mechanisms

| Mechanism | Works | Notes |
|-----------|-------|-------|
| IOSurfaceLookup (by ID) | Process-scoped only | Cannot access other processes' surfaces |
| IOSurfaceCreateMachPort | Yes (within process) | Creates Mach send right |
| IOSurfaceCreateXPCObject | Yes | XPC type = "mach send right" |
| IOSurfaceLookupFromMachPort | Yes | Requires Mach port from creator |
| IOSurfaceLookupFromXPCObject | Yes | Requires XPC object from creator |

Sharing requires the creator to explicitly provide a Mach port or XPC object. There is no way to discover or access another process's surfaces without cooperation.

### Resource Exhaustion

| Test | Result |
|------|--------|
| Small surfaces (16x16x4) | 10,000 created, 156MB total |
| 256MB surface | OK |
| 512MB surface | OK |
| 1GB surface | OK |
| 2GB surface | OK |

No creation limit hit at 10,000 surfaces. Large surfaces (up to 2GB) succeed. All lazy-backed — physical memory only consumed when written.

## Security Assessment

### IOSurface as Cross-Process Attack Vector: NOT VIABLE

1. **Lookup isolation**: IOSurfaceLookup is process-scoped — cannot discover or access foreign surfaces
2. **ID unpredictability**: Non-sequential IDs prevent targeted access even if lookup were possible
3. **IOKit dead end**: IOSurfaceRoot UserClient is non-functional (all selectors Unsupported)
4. **Sharing gated**: Requires explicit Mach port or XPC transfer from surface owner

### Minor Issues

1. **Process name leak**: IOSurfaceName auto-set to process binary name — survives Mach port transfer (known from Phase 5.8)
2. **No creation rate limit**: Can create 10,000+ surfaces without throttling — potential for kernel memory pressure
3. **Large allocations**: 2GB+ surfaces from unprivileged — DoS potential via lazy-backed memory

### What Would Be Needed for Exploitation

An IOSurface cross-process attack would require:
1. A vulnerability in IOSurfaceLookup that bypasses process-scoping (or)
2. A Mach port interception/spoofing primitive to intercept shared surfaces (or)
3. A kernel bug that exposes surface page mappings to wrong process

None of these were found.

## Artifacts

- IOSurface property probe: `tools/custom/air-m5-gpu-memory-probe/iosurface_attack.m`
- IOSurface cross-process probe: `tools/custom/air-m5-gpu-memory-probe/iosurface_xproc.m`

## SIP Blocks

None — all testing within SIP constraints.
