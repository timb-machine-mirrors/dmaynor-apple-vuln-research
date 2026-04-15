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

## Recommended Follow-Up

1. **Disassemble the kernel handler**: Extract the kernel binary and reverse the `mach_vm_reallocate` implementation to understand the in-place growth code path and look for race conditions
2. **Thread race test**: Spawn multiple threads calling reallocate on adjacent regions simultaneously to test for TOCTOU
3. **ZERO_FILL_SOURCE contract violation**: Write a more targeted test that forces the kernel to actually move the region (e.g., by pre-allocating adjacent space) and verify ZERO_FILL_SOURCE works when a move actually occurs
4. **Check iOS 26 beta**: Confirm this routine exists on iOS — if so, it's a cross-platform primitive
5. **Kernel heap shaping**: Test using rapid reallocate calls to influence kernel zone allocator behavior for exploit feng shui

## Tool Location

- Probe: `tools/custom/vm-reallocate-probe/vm_reallocate_probe.c`
- Follow-up tests: `tools/custom/vm-reallocate-probe/test_src_zero.c`
- Build: `clang -o vm_reallocate_probe vm_reallocate_probe.c -framework Foundation`
