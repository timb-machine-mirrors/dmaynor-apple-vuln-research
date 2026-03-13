# MTE4 Memory Tagging Analysis — MacBook Air M5 (T8142)

**Date:** 2026-03-12
**Device:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Severity:** HIGH — first Apple Silicon with hardware memory tagging, but in conservative mode

---

## Executive Summary

The M5 is Apple's first Mac with ARM Memory Tagging Extension (MTE). However, Apple has
deployed it in **store-only mode** with **async faults disabled**, which significantly
limits its effectiveness against many exploit techniques.

## Hardware Feature Flags

| Feature | Value | Meaning |
|---------|-------|---------|
| FEAT_MTE | 1 | Base MTE support |
| FEAT_MTE2 | 1 | MTE2 (tag checking on loads and stores) |
| FEAT_MTE3 | **0** | MTE3 NOT present |
| FEAT_MTE4 | 1 | MTE4 (latest generation) |
| FEAT_MTE_ASYNC | **0** | Asynchronous tag check faults DISABLED |
| FEAT_MTE_STORE_ONLY | **1** | Only stores are checked, NOT loads |
| FEAT_MTE_CANONICAL_TAGS | 1 | Canonical tag form enforcement |
| FEAT_MTE_NO_ADDRESS_TAGS | 1 | Address tag bits not used in translation |

## Configuration Analysis

### Store-Only Mode: What It Means

With `FEAT_MTE_STORE_ONLY = 1`:
- **Stores to tagged memory ARE checked** — writing to memory with a mismatched tag causes a fault
- **Loads from tagged memory are NOT checked** — reading memory with a mismatched tag succeeds silently
- This means **use-after-free reads** and **out-of-bounds reads** are NOT detected by MTE
- Only **use-after-free writes** and **out-of-bounds writes** are caught

### Async Faults Disabled

With `FEAT_MTE_ASYNC = 0`:
- Tag check faults are **synchronous** — they trap immediately on the faulting instruction
- This is actually stronger than async mode (async just sets a flag, checked later)
- Synchronous faults provide precise fault information for debugging

### Implications for Exploit Development

| Technique | MTE Protection | Notes |
|-----------|---------------|-------|
| Heap buffer overflow (write) | **DETECTED** | Store-only catches OOB writes |
| Heap buffer overflow (read) | **NOT DETECTED** | Loads not checked |
| Use-after-free (write) | **DETECTED** | Tag mismatch on freed memory |
| Use-after-free (read) | **NOT DETECTED** | Can still read freed memory |
| Stack buffer overflow | **DETECTED** (if tagged) | Depends on stack tagging policy |
| Type confusion (read) | **NOT DETECTED** | |
| Type confusion (write) | **DETECTED** (if different tags) | |
| Info leak (OOB read) | **NOT DETECTED** | Primary gap in store-only mode |
| Double-free detection | **DETECTED** | Tag mismatch on second free |

### Key Gap: Read Primitives Bypass MTE

An attacker who achieves an arbitrary read primitive (e.g., via info leak, OOB read,
type confusion read) can **read any tagged memory without triggering MTE faults**.
This means:
1. Info leaks remain viable for ASLR defeat
2. Reading kernel data structures works even with MTE
3. Read-based exploitation chains are unaffected
4. Only the write phase of an exploit would be detected

## VM Statistics

| Metric | Value | Analysis |
|--------|-------|----------|
| vm.mte.tagged | 142,173 pages | ~556 MB of tagged memory |
| vm.mte.tag_storage.reserved | 100 pages | Tag metadata storage |
| vm.mte.tag_storage.activations | 7,743 | Tag region activations |
| vm.mte.tag_storage.reclaims | 1,373 | Tag storage reclamation events |
| vm.mte.cell.active | 5,204 | Active MTE-protected memory cells |
| vm.mte.cell.disabled | 3,925 | Disabled MTE cells |
| vm.mte.cell.claimed | 39,944 | Total claimed cells |
| vm.mte.compress_pages | 2,907 | MTE-tagged pages in compressor |
| vm.mte.compress_pages_corrupted | **0** | No corrupted compressed MTE pages |

### Key Observation: 3,925 Disabled MTE Cells

A significant number of MTE cells are **disabled**. This could mean:
- Certain memory regions opt out of MTE (e.g., device memory, MMIO)
- Some allocators don't use MTE tagging
- Legacy code paths that haven't been MTE-hardened

The ratio of disabled (3,925) to active (5,204) means ~43% of MTE-eligible memory
regions have MTE disabled. This is a substantial gap in coverage.

## Comparison: M5 vs Neo (A18 Pro)

| Property | Neo (A18 Pro / T8140) | M5 (T8142) |
|----------|----------------------|------------|
| MTE Present | **NO** | YES (MTE4) |
| FEAT_MTE | 0 | 1 |
| FEAT_MTE4 | 0 | 1 |
| FEAT_MTE_STORE_ONLY | N/A | 1 (conservative) |
| FEAT_MTE_ASYNC | N/A | 0 (sync faults) |
| FPAC | Yes | Yes |
| BTI | Yes | Yes |

The Neo has **no MTE at all**. The M5's store-only MTE is a significant improvement
but leaves read-based exploitation chains viable.

## Potential MTE Bypass Techniques

1. **Read-first exploitation**: Build info leak/ASLR defeat through OOB reads (not
   detected), then use the read primitive to discover tag values, then craft writes
   with the correct tag.

2. **Tag brute-forcing**: With 4-bit tags (16 possible values), a 1/16 probability
   of guessing correctly on each write attempt. If the target allocator doesn't
   crash on tag faults, an attacker could brute-force the tag in ~8 attempts on
   average.

3. **Tag oracle via timing**: Synchronous faults may have different timing than
   successful stores. A timing side-channel could reveal the correct tag without
   triggering a full crash.

4. **Untagged regions**: The 3,925 disabled MTE cells are not protected at all.
   If an exploit target lives in an untagged region, MTE provides no protection.

5. **Compressor interaction**: MTE tag storage interacts with the VM compressor
   (2,907 compressed MTE pages). Compressed pages may have different tag handling
   that could be exploitable.

## Empirical Test Results (mte_test.c)

### MTE Instructions: ALL EXECUTE WITHOUT FAULT

| Instruction | Purpose | Result |
|-------------|---------|--------|
| IRG | Insert random tag | SUCCESS (but returns tag 0) |
| STG | Store allocation tag | SUCCESS |
| LDG | Load allocation tag | SUCCESS (returns tag 0) |
| ADDG | Add with tag offset | SUCCESS |
| SUBG | Subtract with tag offset | SUCCESS |

### Tag Enforcement: NOT ACTIVE ON USERSPACE MEMORY

| Test | Expected (if enforcing) | Actual |
|------|------------------------|--------|
| Store with wrong tag (0xA) | FAULT | **No fault** — store succeeded |
| Load with wrong tag (0xB) | No fault (store-only) | No fault — as expected |
| Timing: matched tag | ~0.3 ns/op | 0.3 ns/op |
| Timing: mismatched tag | slower or fault | **0.3 ns/op (identical)** |

### Critical Conclusion

**MTE4 hardware is present and instructions execute, but Apple has NOT enabled MTE
tag enforcement on regular userspace memory (mmap'd pages).** The `vm.mte.tagged`
counter showing 142K pages likely reflects kernel-internal use only.

This means:
1. **Userspace heap exploits are NOT protected by MTE** on current macOS 26.x
2. The MTE hardware is there but Apple hasn't turned it on for userspace yet
3. The `FEAT_MTE_STORE_ONLY` flag describes hardware capability, not policy
4. MTE enforcement requires the OS to set PROT_MTE-equivalent flags on page tables

### Security Implication

The M5's MTE4 provides **zero additional protection for userspace exploitation**
on macOS 26.3.1. All conventional exploit techniques (heap overflow, UAF, OOB
read/write) work exactly as they would on non-MTE hardware. The 142K tagged pages
in kernel space suggest Apple may be using MTE for kernel heap hardening, but
userspace applications get no benefit.

This contrasts with Android, where MTE is enforced on userspace heap allocations
in compatible devices with Android 14+.

## Recommendations for Further Research

1. **Kernel MTE verification**: Build a kernel extension or use DTrace to verify
   if kernel heap (kalloc) uses MTE tags — the `vm.mte.tagged` counter suggests yes

2. **IOKit allocation tagging**: Check if IOKit objects allocated in kernel space
   are MTE-tagged, providing defense against kernel heap corruption

3. **Future macOS versions**: Monitor for Apple enabling userspace MTE — the
   hardware and instructions are ready, just not the page table flags

4. **Investigate the 3,925 disabled MTE cells**: These are kernel memory regions
   with MTE explicitly disabled — potential targets for kernel exploits

5. **mmap PROT_MTE equivalent**: Check if macOS exposes any mmap flag or
   vm_protect option to enable MTE on userspace pages (undocumented API)
