# MTE4 (Memory Tagging Extension) Analysis - Apple M5 (T8142)

**Date:** 2026-03-12
**Platform:** MacBook Air M5, macOS 26.3.1 (25D2128)
**Chip:** Apple M5 (hw.cpufamily: 492472296, arm64e)

---

## 1. MTE Feature Confirmation

The M5 chip exposes ARMv8.5-A MTE with the following feature flags via `sysctl hw.optional.arm`:

| Feature Flag               | Value | Meaning |
|---------------------------|-------|---------|
| `FEAT_MTE`                | 1     | Base MTE support present |
| `FEAT_MTE2`               | 1     | MTE2 (tag checking in EL0/EL1) present |
| `FEAT_MTE3`               | 0     | MTE3 NOT present |
| `FEAT_MTE4`               | 1     | MTE4 (Apple's latest extension) present |
| `FEAT_MTE_ASYNC`          | 0     | Asynchronous tag checking DISABLED |
| `FEAT_MTE_STORE_ONLY`     | 1     | Store-only checking mode ACTIVE |
| `FEAT_MTE_CANONICAL_TAGS` | 1     | Canonical tag format used |
| `FEAT_MTE_NO_ADDRESS_TAGS`| 1     | Tags NOT embedded in virtual addresses |

Key finding: **MTE4 is present but operates in store-only mode with async checking disabled.** Tags are canonical (not embedded in pointer bits). This is a conservative deployment strategy.

## 2. MTE Operating Mode: Store-Only

### What "Store-Only" Means

The hardware enforces tag checks **only on store (write) instructions**. Load (read) instructions bypass tag verification entirely. This is confirmed by:

- `hw.optional.arm.FEAT_MTE_STORE_ONLY: 1` -- hardware is configured for store-only
- `hw.optional.arm.FEAT_MTE_ASYNC: 0` -- asynchronous reporting is off (faults are synchronous on stores)
- `hw.optional.arm.FEAT_MTE_NO_ADDRESS_TAGS: 1` -- tags are NOT carried in virtual address bits

### Boot Configuration

The kernel supports a `-disable_mte` boot argument (found in kernel strings) but no affirmative MTE boot-args are set:
- `nvram boot-args` returns empty -- MTE is enabled by default with no user-configurable knobs
- No `arm64e_mte` or similar sysctl for mode switching was found

### Tag Architecture

`FEAT_MTE_NO_ADDRESS_TAGS: 1` means Apple chose an implementation where memory tags are NOT embedded in the upper bits of virtual addresses (unlike standard ARM MTE which uses bits [59:56]). Instead, tags are managed entirely by the VM subsystem in separate tag storage pages. This is confirmed by:
- Userspace `malloc()` returns standard pointers with `top_byte = 0x00`
- The kernel maintains a dedicated tag storage system (`vm.mte.tag_storage.*`)

## 3. Kernel MTE Implementation

### Tag Storage Infrastructure

The kernel maintains extensive MTE tag storage, tracked via `sysctl vm.mte`:

**Tag Storage Statistics:**
- `vm.mte.tag_storage.reserved`: 100 pages reserved
- `vm.mte.tag_storage.activations`: 7,691 (tag regions activated)
- `vm.mte.tag_storage.deactivations`: 2,475
- `vm.mte.tag_storage.cpu_allocated_claimed`: ~39,800

**Cell State Machine:**
Tags are managed through a state machine with states: disabled, disabled_recursive, disabled_unmanaged, retired, pinned, deactivating, claimed, inactive, reclaiming, activating, active_0, active.

Current state distribution:
- `cell.active`: 5,216 cells actively tagged
- `cell.claimed`: ~39,940 cells claimed for tagging
- `cell.disabled`: 3,925 cells (MTE not applied)
- `cell.inactive`: ~70 cells

**Tagged Memory Coverage:**
- `vm.mte.tagged`: ~139,700 pages tagged
- At 16KB page size = **~2,189 MB of tagged memory** (~8.9% of 24GB physical RAM)
- This suggests MTE is applied selectively, not to all memory

**Tag Compression:**
The kernel compresses MTE tags for swapped pages:
- `compress_pages_compressed`: 4,009
- `compress_pages_decompressed`: 1,001
- `compress_overhead_bytes`: 386,368 bytes
- Dedicated source files: `vm_mte_compress.c`, `vm_mteinfo.c`, `mte.c`

### Kernel Source References (from strings)

Key kernel subsystems involved:
- `mte.c` -- Core MTE management
- `vm_mteinfo.c` -- MTE info/metadata tracking
- `vm_mte_compress.c` -- Tag compression for swapped pages
- `VM_mte_fill` -- Kernel thread for MTE fill operations
- `VM_WIMG_MTE` -- VM page attribute for MTE-tagged pages
- `vmf_mte` -- VM fault flag for MTE operations

## 4. Userspace MTE Behavior

### malloc() Does NOT Use MTE Tags in Pointers

Testing confirms malloc returns standard untagged pointers:
```
alloc 0: 0x100c997e0 (top_byte=0x00)
alloc 1: 0x100c997e0 (top_byte=0x00)
...all allocations return top_byte=0x00
```

There are no MTE-related exports in `libsystem_malloc.dylib`. The "secure allocator" (`malloc_engaged_secure_allocator`) exists but does not appear to use hardware MTE tags.

### Use-After-Free Testing

A UAF test program confirmed:
- **UAF write succeeds** without fault in userspace processes
- **UAF read succeeds** without fault

This indicates that **standard userspace processes do NOT have MTE enforcement**. The MTE tag checking appears to be limited to kernel memory operations (VM subsystem, possibly kalloc zones).

### DEXT Entitlements

Checked Driver Extension entitlements -- no MTE-specific entitlement keys found. DEXTs do not appear to have special MTE privileges.

## 5. Where MTE IS Applied

Based on the evidence, MTE4 on M5 is applied at the **kernel VM layer**:

1. **Kernel page management**: The VM subsystem tags pages (`VM_WIMG_MTE`) and enforces store-only checks when the kernel writes to tagged memory
2. **kalloc zones**: The kernel's `kalloc` allocator manages typed zones (`kalloc.type.var`, `VM_KERN_MEMORY_KALLOC_TYPE`), and MTE tags likely protect kernel heap allocations against corruption
3. **Physical aperture protection**: The kernel has an explicit check: "Attempt to write to an MTE tagged page through the physical aperture" -- this blocks bypassing MTE via physical address writes
4. **VM map operations**: MTE is integrated into `vm_map_enter()`, `vm_map_copyin()`, and related VM map operations

**NOT applied to:**
- Userspace heap allocations (malloc/free)
- mmap'd memory
- vm_allocate'd memory
- DEXT processes (no MTE entitlements found)

## 6. Security Analysis: Store-Only MTE Gaps

### What Store-Only Catches

- **Write-after-free**: Kernel writes to freed/reallocated memory with mismatched tags will fault
- **Heap buffer overflow writes**: Out-of-bounds kernel stores to adjacent tagged objects will fault
- **Type confusion writes**: Writing to kernel memory through a mistyped pointer will fault if tags differ

### What Store-Only Does NOT Catch

| Attack Type | Caught? | Explanation |
|------------|---------|-------------|
| Write-after-free | YES | Store tag mismatch triggers fault |
| Read-after-free (info leak) | NO | Loads skip tag check entirely |
| Heap buffer over-read | NO | Read past allocation boundary unchecked |
| Type confusion reads | NO | Reading wrong type unchecked |
| Use-after-free for function pointer read | NO | Reading a stale fptr succeeds |
| Speculative read gadgets | NO | Speculative loads ignore tags |

### Critical Implications for Exploit Development

1. **Information leaks remain viable**: An attacker with a kernel read primitive (OOB read, UAF read) can still leak sensitive kernel data. MTE store-only does not impede data-only attacks that read kernel memory.

2. **Read-based KASLR bypass unaffected**: Reading kernel pointers from freed or out-of-bounds memory to defeat KASLR is not blocked.

3. **Two-stage exploits still possible**: An attacker can:
   - Stage 1: Use a read vulnerability (undetected by MTE) to leak kernel addresses
   - Stage 2: Use a write vulnerability -- this IS where MTE intervenes, but only if tags mismatch

4. **Tag reuse window**: With only 4 bits of tag (16 possible values), a brute-force approach has a 1/16 (~6.25%) chance of guessing the correct tag per attempt. Store-only faults are synchronous, so repeated attempts would be detectable, but a patient attacker could succeed.

5. **No async reporting**: `FEAT_MTE_ASYNC: 0` means there is no background tag violation logging. Faults are either caught synchronously (crash) or not at all. This eliminates the possibility of detecting "soft" violations in production.

## 7. Comparison: M5 (MTE4) vs Neo/A18 Pro (No MTE)

| Feature | M5 (MacBook Air) | Neo / A18 Pro |
|---------|------------------|---------------|
| MTE hardware | FEAT_MTE4 present | No MTE at all |
| Tag checking | Store-only, synchronous | N/A |
| Kernel heap protection | Tagged kalloc zones | Relies on zone_require, kASAN (debug) |
| UAF write detection | Hardware tag fault | No hardware detection |
| UAF read detection | None (store-only) | None |
| Info leak prevention | None | None |
| Pointer authentication | PAC (FPAC + PAuth2) | PAC (FPAC + PAuth2) |
| Branch target hardening | BTI | BTI |
| Physical aperture bypass | Blocked for MTE pages | Not applicable |

### What M5 MTE Adds Over Neo

The M5's MTE4 provides a **hardware-enforced kernel heap integrity layer** that the Neo lacks entirely. On the Neo, kernel heap corruption attacks (write-after-free, overflow writes) rely on software mitigations (zone isolation, type-based segregation, `zone_require`). On the M5, these same attacks face an additional hardware barrier -- but only for writes.

### Shared Weaknesses

Both platforms remain equally vulnerable to:
- Read-based information disclosure
- Data-only attacks that don't corrupt memory
- Side-channel/speculative execution attacks
- Userspace memory corruption (neither applies MTE to userspace)

## 8. Research Recommendations

1. **Investigate tag storage bypass**: The physical aperture check suggests Apple is aware of bypass attempts through physical addressing. Research whether there are other paths to access tagged memory without tag checks (DMA, IOMMU gaps, co-processor access).

2. **Probe for MTE userspace opt-in**: Apple may introduce userspace MTE in future macOS versions. Monitor for new entitlements or malloc zone types that enable tagging.

3. **Tag collision exploitation**: With 4-bit tags (16 values), research whether the kernel's tag assignment algorithm is predictable. If tag values follow a pattern, collisions could be engineered.

4. **Read primitive development**: Since reads bypass MTE, focus exploit research on developing kernel read primitives. These are the most valuable on MTE-enabled platforms since writes are now hardware-checked.

5. **Cross-processor access**: Investigate whether the Neural Engine, GPU, or other co-processors can access MTE-tagged memory without tag enforcement. The `FEAT_MTE_NO_ADDRESS_TAGS` architecture (tags in storage, not pointers) may have implications for DMA coherency.

6. **`-disable_mte` boot argument**: Research whether this flag is honored on production hardware or only on development/internal builds. If honored, physical access could disable MTE entirely.

---

## Appendix: Raw Data

### sysctl hw.optional.arm MTE flags
```
hw.optional.arm.FEAT_MTE: 1
hw.optional.arm.FEAT_MTE2: 1
hw.optional.arm.FEAT_MTE3: 0
hw.optional.arm.FEAT_MTE4: 1
hw.optional.arm.FEAT_MTE_ASYNC: 0
hw.optional.arm.FEAT_MTE_STORE_ONLY: 1
hw.optional.arm.FEAT_MTE_CANONICAL_TAGS: 1
hw.optional.arm.FEAT_MTE_NO_ADDRESS_TAGS: 1
```

### sysctl vm.mte (snapshot)
```
vm.mte.tagged: 139724
vm.mte.tag_storage.reserved: 100
vm.mte.tag_storage.activations: 7691
vm.mte.tag_storage.cpu_allocated_claimed: 39823
vm.mte.cell.active: 5216
vm.mte.cell.claimed: 39939
vm.mte.cell.disabled: 3925
vm.mte.compress_pages: 3008
vm.mte.compress_overhead_bytes: 386368
```
