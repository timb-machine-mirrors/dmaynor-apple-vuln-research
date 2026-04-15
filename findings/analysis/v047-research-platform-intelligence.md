# V-047 as Research Platform: macOS 26 Kernel Defense Intelligence

**Date:** 2026-04-15
**Platform:** A18 Pro (t8140), macOS 26.4.1 (25E253)
**Method:** Used V-047 (AppleJPEGDriver heap write) as an active probe to systematically map kernel defense architecture from unprivileged userspace.

## Approach

Rather than treating V-047 purely as an exploit primitive, we used it as an intelligence collection platform — each exploitation attempt that fails reveals information about a defensive mechanism. The bug provides controllable interaction with kernel heap allocation, zone management, PAC authentication, and IOKit object lifecycle that would otherwise require kernel debugging (blocked by SIP/SPTM).

## Findings

### 1. Zone Isolation Architecture (290 zones)

macOS 26.4.1 maintains ~290 distinct kernel zones (per `zprint`). Key findings:

| Zone | Size | Isolation | Notes |
|------|------|-----------|-------|
| `iokit.IOSurface` | 992 | **DEDICATED** | Completely isolated from all kalloc zones |
| `iokit.OSDictionary` | 40 | **DEDICATED** | Not in general kalloc despite growing during IOKit calls |
| `iokit.IOCommandGate` | 80 | **DEDICATED** | 1:1 with IOKit connections |
| `iokit.IOMachPort` | 40 | **DEDICATED** | Per-connection |
| `kalloc.N` | various | **General** | C++ `operator new` lands here |
| `data.kalloc.N` | various | **SEPARATE** | mach_msg OOL, pipe buffers — distinct from `kalloc.N` |

**Implication:** Apple's typed zone allocator effectively prevents cross-object heap corruption for all IOKit objects. Classic heap spray techniques (IOSurface spray, OOL spray, pipe spray) cannot reach `kalloc.N` allocations from kext C++ code. This is a fundamental architectural defense, not just a mitigation.

### 2. PAC Coverage on Kernel Heap Objects

Apple extended Pointer Authentication beyond code pointers to **heap data pointers** in kernel OSObject containers:

| Object | Field | Offset | PAC | Instruction |
|--------|-------|--------|-----|-------------|
| OSData | data ptr | +0x18 | **YES** | `autdza` |
| OSData | length | +0x0C | NO | plain `ldr w0` |
| OSString | string ptr | +0x10 | **YES** | `autdza` |
| OSString | length | +0x0C | NO | plain `ldr w8` |
| OSArray | array ptr | — | **YES** | `autdza` |
| OSArray | count | +0x14 | NO | plain `ldr w0` |

**Implication:** Data-pointer corruption attacks (redirecting where an object reads/writes) are blocked by PAC on modern macOS. This was not previously publicly documented for macOS 26. However, integer fields (lengths, counts) remain unsigned — creating a gap where length corruption could cause over-reads through legitimately-authenticated pointers.

### 3. KASLR Hardening Audit

Comprehensive scan of all userspace-accessible kernel information sources:

| Source | Leaks KASLR? | Notes |
|--------|-------------|-------|
| `kinfo_proc.p_addr` | NO | Zeroed (was a classic leak vector) |
| IOKit struct outputs (65 svc) | NO | All properly zeroed |
| IOKit scalar outputs (65 svc) | NO | No kernel pointers |
| IORegistry properties | NO | No kernel pointers in any value |
| `proc_info` task/fd info | NO | No kernel pointers |
| Thread state registers | NO | Clean |
| `mach_port_kobject` | NO | Not accessible |
| Panic logs | **YES** | 13+ values, world-readable |

**Implication:** Apple has sealed every KASLR leak vector we tested EXCEPT panic logs. The panic log is a single point of failure — world-readable (`-rw-rw-rw-`) and containing the complete kernel memory layout. This is likely an oversight since the file needs to be readable by CrashReporter/diagnosticd but doesn't need to be world-readable.

### 4. IOKit Unprivileged Attack Surface

65 IOKit services openable without entitlements. Notable findings:

- **AppleAVD, AppleCLCD2, AppleM2ScalerCSCDriver**: Accept 5 connection types (0-4) each — significantly expanding attack surface beyond type 0
- **AppleMultitouchDevice**: Exposes shared memory mapping (65KB, type 0)
- **42 notification port registrations** accepted across drivers — async callback surface
- **AppleJPEGDriver**: 10 selectors, struct sizes 0x58/0x1000/0xDA0, no entitlement gates

### 5. Transient Allocation Dynamics

The JPEG vector allocation lifecycle reveals how the kernel allocator handles short-lived objects:

- `operator new` (from kext C++) → `kheap_alloc` → `kalloc.N` zone
- Allocation, write, and free occur within a single `IOConnectCallStructMethod` syscall
- Freed slot retains attacker data (no scrubbing on free)
- However, typed zones prevent ANY tested object type from reusing the slot
- 2,700+ allocation cycles produced zero observable cross-zone contamination

**Implication:** The "allocate-write-free-reuse" exploitation pattern that worked on older XNU kernels is effectively defeated by typed zone isolation on macOS 26. The stale data exists but is unreachable by security-relevant kernel objects.

### 6. AppleJPEGDriver Complete Reverse Engineering

| Selector | Method | Struct Size | Status |
|----------|--------|-------------|--------|
| 0 | initializeDecoder | 0 | Works |
| 1 | startDecoder | 0x58 | Rejects (NoSpace) |
| 2 | initializeEncoder | 0 | Works |
| 3 | startEncoder | 0x58 | Rejects (NoSpace) |
| 4 | startDecoderExt | 0x1000 | **VULNERABLE** |
| 5 | startEncoderExt | 0x1000 | Rejects |
| 6 | startDecoder2024 | 0xDA0 | Rejects |
| 7 | startEncoder2024 | 0xDA0 | Rejects |
| 8 | turnOnJPEGHWForTunables | 4 | Rejects |
| 9 | clearCoreAnalysisCounter | 0 | Invalid |

Full `_AppleJPEGDriverIOStructExt` layout documented with 20+ field offsets and their kernel destinations.

## Value of This Research

This intelligence has value independent of whether V-047 becomes a full exploit chain:

1. **Zone isolation documentation** — first empirical mapping of macOS 26 typed zone behavior under adversarial conditions
2. **PAC coverage on data pointers** — not previously publicly documented; changes the calculus for heap exploitation research
3. **KASLR hardening audit** — identifies panic logs as the remaining weak link in an otherwise comprehensive defense
4. **IOKit surface expansion** — multiple connection types on media drivers is an under-explored attack surface
5. **Defensive effectiveness proof** — documents that Apple's zone isolation WORKS against controlled heap write primitives, which is useful for both attackers and defenders
