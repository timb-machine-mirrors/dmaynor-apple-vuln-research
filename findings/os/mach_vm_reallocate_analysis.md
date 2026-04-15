# mach_vm_reallocate() — New Kernel MIG Routine Analysis

**Date:** 2026-04-14  
**Researcher:** dmaynor  
**Target:** macOS 26.4.1 (25E253) on A18 Pro (MacBook Neo)  
**Status:** NEW in 26.4.1 — not present in 26.3.2  

## Overview

`mach_vm_reallocate` is a new Mach VM kernel trap (MIG routine #4829, vm_map subsystem routine #3833) that relocates virtual memory pages within the same VM map. It is effectively a kernel-level `realloc()` for Mach VM regions.

## Signature

```c
kern_return_t mach_vm_reallocate(
    vm_map_t target_task,           // target task port
    mach_vm_address_t src,          // source address
    mach_vm_size_t src_size,        // source region size
    mach_vm_address_t *dst,         // [inout] destination address
    mach_vm_size_t dst_size,        // destination size (must be >= src_size)
    mach_vm_offset_t align_mask,    // alignment mask for destination
    int options,                    // VM_REALLOCATE_DEALLOCATE_SOURCE (0) or VM_REALLOCATE_ZERO_FILL_SOURCE (1)
    int flags                       // VM_FLAGS_ANYWHERE, VM_FLAGS_FIXED, etc.
);
```

## Symbols (libsystem_kernel.dylib)

| Symbol | Offset | Notes |
|--------|--------|-------|
| `_mach_vm_reallocate` | 0x1ca94 | High-level wrapper |
| `__kernelrpc_mach_vm_reallocate` | 0x27684 | Kernel RPC stub |
| `_vm_reallocate` | 0x1cb38 | 32-bit compat wrapper |
| `__kernelrpc_vm_reallocate` | 0x31844 | 32-bit compat RPC |

## Options Flags (from vm_statistics.h)

- `VM_REALLOCATE_DEALLOCATE_SOURCE` (0x0): Source VA is unmapped after relocation
- `VM_REALLOCATE_ZERO_FILL_SOURCE` (0x1): Source VA is replaced with zero-filled pages (preserves mapping with fresh content)

## MIG Definitions

Found in:
- `/Applications/Xcode.app/.../MacOSX.sdk/usr/include/mach/mach_vm.defs`
- `/Applications/Xcode.app/.../MacOSX.sdk/usr/include/mach/vm_map.defs`
- Headers: `mach_vm.h`, `vm_map.h`

## Behavioral Findings

### 1. In-Place Optimization (CRITICAL FINDING)
When `VM_FLAGS_ANYWHERE` is used and the region can stay in place, the kernel returns the **same address** as source. This is a realloc-style optimization — no actual page move occurs.

- Same size + ANYWHERE: returns same address (no-op move)
- Grow + ANYWHERE: returns same address if space is available (in-place growth!)
- ZERO_FILL_SOURCE with same address: becomes a no-op (data preserved, source NOT zeroed)

### 2. Shrink is Not Supported
`dst_size < src_size` always returns `KERN_INVALID_ARGUMENT`. The routine only supports same-size or growth operations.

### 3. src=0 (Unmapped Source)
Calling with `src=0` (unmapped) returns `KERN_SUCCESS` with `dst=0`. This appears to be a degenerate case — the kernel recognizes there are no pages to move and returns success with a null destination. Not directly exploitable but worth noting.

### 4. Data Integrity
- Pattern data is perfectly preserved across relocations
- 100 consecutive reallocations with data verification: all passed
- Growth zero-fills extra pages (expected behavior)

### 5. Protection Preservation
Read-only pages reallocated via `mach_vm_reallocate` retain their read-only protection at the destination. No protection stripping observed.

### 6. Fixed Address Placement
`VM_FLAGS_FIXED` works correctly — destination is placed at the exact requested address if the space is free.

### 7. Alignment Mask
Works as expected. `align_mask = (1<<20)-1` produces 1MB-aligned destinations. Notably, non-power-of-2 alignment masks (0xDEADBEEF) are accepted without error.

## Error Code Map

| Condition | Return |
|-----------|--------|
| src_size=0 | KERN_INVALID_ARGUMENT |
| dst_size=0 | KERN_INVALID_ARGUMENT |
| dst_size < src_size (shrink) | KERN_INVALID_ARGUMENT |
| Non-page-aligned src | KERN_INVALID_ARGUMENT |
| Invalid options (0xDEAD) | KERN_INVALID_ARGUMENT |
| Invalid flags (0x7FFFFFFF) | KERN_INVALID_ARGUMENT |
| src+size overflow | KERN_INVALID_ARGUMENT |
| Huge dst_size | KERN_NO_SPACE |
| Overlapping src==dst FIXED | KERN_NO_SPACE |
| task=MACH_PORT_NULL | 0x10000003 (MIG error) |
| src=0 (unmapped) | KERN_SUCCESS (dst=0) |
| Non-power-of-2 align_mask | KERN_SUCCESS (accepted) |

## Security Assessment

### Exploitation Potential: MODERATE

**As a primitive:**
- This is a kernel-level `realloc()` — directly useful for heap shaping/feng shui attacks against the kernel VM subsystem
- The in-place growth behavior is significant: it means the kernel can extend a mapping's backing without moving it, which could be useful for spraying adjacent to target allocations
- Cross-task operation requires a task port (gated by task_for_pid, which requires root + appropriate entitlements on SIP-enabled systems)

**Potential vulnerability vectors:**
1. **Race condition in in-place growth**: If the kernel extends a mapping in-place, there may be a TOCTOU window between checking if adjacent space is free and actually claiming it
2. **ZERO_FILL_SOURCE no-op when same address**: When the kernel optimizes to keep the same address, `VM_REALLOCATE_ZERO_FILL_SOURCE` is silently ignored — the source is NOT zeroed. This violates the documented contract and could lead to information disclosure if callers rely on source being zeroed.
3. **Non-power-of-2 alignment masks accepted**: The kernel does not validate that `align_mask` is of the form `(1<<n)-1`. Arbitrary masks like 0xDEADBEEF are accepted. This could cause unexpected placement behavior.
4. **src=0 success case**: While benign (returns dst=0), this is a weird edge case that indicates the kernel doesn't validate the source mapping exists before returning success.

### Cross-Platform Applicability
The A18 Pro shares silicon with iPhone 16 Pro. If this MIG routine is in the XNU kernel (not a Mac-only addition), it would be available on iOS 26 as well. The MIG definition is not gated by any platform conditional.

## ZERO_FILL_SOURCE Info Disclosure — CONFIRMED (2026-04-15)

Dedicated test (`test_zerofill_infodisclosure.c`) confirms the in-place ZERO_FILL_SOURCE no-op is a reproducible bug:

| Test | Result |
|------|--------|
| In-place same-size + ZERO_FILL_SOURCE | **BUG:** 16384/16384 bytes retain original 0xDE pattern |
| Forced move (grow past blocker) + ZERO_FILL_SOURCE | **CORRECT:** source properly zeroed after move |
| 10 consecutive in-place iterations | **BUG in 10/10** — 100% reproduction rate |
| DEALLOCATE_SOURCE in-place comparison | Also no-op (both options are no-ops when in-place) |

**Root cause:** When the kernel optimizes `mach_vm_reallocate` to keep the same address (in-place, no actual page move), BOTH `VM_REALLOCATE_ZERO_FILL_SOURCE` and `VM_REALLOCATE_DEALLOCATE_SOURCE` are silently skipped. The source cleanup only runs when pages are actually relocated to a new address.

**Security impact:**
- Any code using ZERO_FILL_SOURCE to sanitize sensitive data (keys, tokens, passwords) from the source region will fail silently when the kernel chooses the in-place path.
- Caller has no way to detect in-place optimization occurred (dst==src is the only indicator, but caller must check post-hoc).
- In-place path is the *common case* for same-size reallocations and growth with available adjacent space.

**Test evidence:** `artifacts/vm-reallocate-zerofill/test_output_20260415.txt`

## iOS 26 Cross-Platform Status — CONFIRMED (2026-04-15)

| Platform | `mach_vm_reallocate` (64-bit) | `vm_reallocate` (32-bit compat) | Notes |
|----------|------|------|-------|
| macOS 26.4.1 SDK | YES (mach_vm.h, MIG #4829) | YES (vm_map.h) | Both present |
| iOS 26.4 SDK | NO (not in mach_vm.h) | YES (vm_map.h, vm_statistics.h) | 32-bit wrapper present |

`vm_reallocate` in the iOS SDK maps to the same kernel implementation (`__kernelrpc_vm_reallocate` → same MIG subsystem). The ZERO_FILL_SOURCE bug is in the kernel handler, not the userspace wrapper, so **the bug applies to iOS 26 via `vm_reallocate()`**.

## VM_FLAGS_FIXED Behavior — CONFIRMED (2026-04-15)

Dedicated test (`test_vmflags_fixed.c`) confirms the following behavior:

| Test | Result | Security Note |
|------|--------|---------------|
| FIXED to occupied address | `KERN_NO_SPACE` (rejected) | Correct — no silent overwrite |
| FIXED to free address | `KERN_SUCCESS`, exact placement | Working as documented |
| FIXED \| OVERWRITE to occupied | `KERN_SUCCESS`, B replaced by A | **Confirmed replace primitive** |
| FIXED targeting self (A→A) | `KERN_NO_SPACE` (rejected) | Cannot self-target without OVERWRITE |
| FIXED with growth (1→2 pages) | `KERN_SUCCESS`, growth zeroed | Data preserved, extension zeroed |
| FIXED with shrink (2→1 page) | `KERN_INVALID_ARGUMENT` | Shrink still not supported |

**Key finding:** `VM_FLAGS_FIXED | VM_FLAGS_OVERWRITE` is a confirmed primitive for **atomically replacing** an existing VM mapping with relocated data from another region. This could be weaponized to overwrite critical in-memory structures if an attacker controls the target address.

## Kernel Binary Analysis (2026-04-15)

### MIG Dispatch Table

Located the mach_vm MIG subsystem dispatch table in `kernel.release.t8140`:

- **Location:** `__DATA_CONST` segment, file offset 0x165b68
- **Subsystem range:** routines 4800–4830 (30 routines)
- **Routine 4829 (mach_vm_reallocate):** argc=12 (8 parameters × word/double-word)
- **Function pointer:** PAC-encoded, points into `__TEXT_EXEC` segment

### Kernel Function Names

The kernel contains `vm_map_reallocate` as a `__func__` string at file offset 0x52384, clustered with other vm_map functions:
- `vm_map_wire`, `vm_map_unwire`, `vm_map_protect`, `vm_map_inherit`
- `vm_map_copy_overwrite`, `vm_map_copyin`, `vm_map_msync`
- **`vm_map_reallocate`** — the kernel-internal implementation
- `vm_map_relocate` — related function (also new, at 0x54fba)

### Kernel MIG Routine Table (4800-4830)

| MIG # | Routine | argc |
|-------|---------|------|
| 4800 | mach_vm_allocate | 5 |
| 4801 | mach_vm_deallocate | 5 |
| 4802 | mach_vm_protect | 7 |
| 4803 | mach_vm_inherit | 6 |
| 4804 | mach_vm_read | 7 |
| 4810 | mach_vm_map | 6 |
| 4829 | **mach_vm_reallocate** | **12** |
| 4824 | (NULL — not implemented) | — |

**Note:** Routine 4824 is NULL (not implemented) — a gap in the dispatch table. All other routines 4800-4830 have valid function pointers.

### Static Analysis Limitations

- Kernel binary is stripped (no symbol addresses from `nm`)
- Function pointers in MIG table use PAC encoding (bits 48-62)
- Chained fixups format requires resolver to get actual VAs
- No KDK (Kernel Debug Kit) installed — would provide full symbols
- Requires SIP disable for live kernel debugging via lldb

### MIG Definition (from SDK headers)

```c
routine mach_vm_reallocate (
    target_task    : vm_map_t;
    src            : mach_vm_address_t;
    src_size       : mach_vm_size_t;
    inout dst      : mach_vm_address_t;
    dst_size       : mach_vm_size_t;
    align_mask     : mach_vm_offset_t;
    options        : int;
    flags          : int
);
```

The `inout dst` parameter is significant — the kernel reads AND writes this value, making it a bidirectional parameter in the MIG message.

## Recommended Follow-Up

1. ~~**ZERO_FILL_SOURCE contract violation**~~ — **DONE.** Bug confirmed 10/10.
2. ~~**Check iOS 26**~~ — **DONE.** `vm_reallocate` present in iOS 26.4 SDK.
3. ~~**Disassemble kernel handler**~~ — **DONE.** Located MIG dispatch entry, identified `vm_map_reallocate` in kernel. Full disassembly blocked by stripped symbols + PAC encoding. Would need KDK for complete analysis.
4. ~~**VM_FLAGS_FIXED behavior**~~ — **DONE.** FIXED placement works. FIXED|OVERWRITE confirmed as a mapping replacement primitive.
5. **Thread race test**: Spawn multiple threads calling reallocate on adjacent regions simultaneously to test for TOCTOU in the in-place growth path
6. **Kernel heap shaping**: Test using rapid reallocate calls to influence kernel zone allocator behavior for exploit feng shui
7. **Find callers**: Search dyld shared cache for code that uses ZERO_FILL_SOURCE — these are the actual info disclosure victims

## Tool Location

- Probe: `tools/custom/vm-reallocate-probe/vm_reallocate_probe.c`
- Follow-up tests: `tools/custom/vm-reallocate-probe/test_src_zero.c`
- ZERO_FILL info disclosure test: `tools/custom/vm-reallocate-probe/test_zerofill_infodisclosure.c`
- VM_FLAGS_FIXED test: `tools/custom/vm-reallocate-probe/test_vmflags_fixed.c`
- Build: `clang -o vm_reallocate_probe vm_reallocate_probe.c -framework Foundation`
- Build: `clang -o test_zerofill_infodisclosure test_zerofill_infodisclosure.c`
- Build: `clang -o test_vmflags_fixed test_vmflags_fixed.c`
