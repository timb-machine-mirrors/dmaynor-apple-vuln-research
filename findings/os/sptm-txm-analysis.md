# SPTM (Secure Page Table Monitor) and TXM (Trusted Execution Monitor) Analysis

**Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26 Tahoe (25D2140)
**Date:** 2026-03-12
**Status:** Initial analysis complete

## Executive Summary

SPTM and TXM are the replacements for PPL (Page Protection Layer) on Apple Silicon chips starting with A17 Pro / M3. The A18 Pro (t8140) on the MacBook Neo uses SPTM/TXM exclusively — there are no PPL segments in its kernel binary. SPTM manages page table integrity, while TXM handles code signing verification and trust cache management. Together they form a two-component replacement for the monolithic PPL.

## Architecture Overview

### PPL vs SPTM/TXM Transition

Chip-by-chip analysis of all kernels present on this system:

| Chip | Segment | Architecture |
|------|---------|-------------|
| t6000 (M1 Pro/Max) | `__PPLTEXT`, `__PPLDATA_CONST`, `__PPLDATA` | PPL (legacy) |
| t8103 (M1) | `__PPLTEXT`, `__PPLDATA_CONST`, `__PPLDATA` | PPL (legacy) |
| t6020 (M2 Pro/Max) | `__DATA_SPTM` | SPTM/TXM |
| t6030 (M3) | `__DATA_SPTM` | SPTM/TXM |
| t6031 (M3 Pro) | `__DATA_SPTM` | SPTM/TXM |
| t6041 (M4 Pro) | `__DATA_SPTM` | SPTM/TXM |
| t6050 (M5) | `__DATA_SPTM` | SPTM/TXM |
| t8112 (M2) | `__DATA_SPTM` | SPTM/TXM |
| t8122 (M3) | `__DATA_SPTM` | SPTM/TXM |
| t8132 (M4) | `__DATA_SPTM` | SPTM/TXM |
| **t8140 (A18 Pro)** | **`__DATA_SPTM`** | **SPTM/TXM** |
| t8142 | `__DATA_SPTM` | SPTM/TXM |

**Key finding:** The transition happened at M2/t8112 generation. M1/M1 Pro (t8103/t6000) are the last PPL chips. All subsequent chips use SPTM/TXM.

### Architectural Differences: PPL vs SPTM/TXM

**PPL (legacy, M1 era):**
- Single monolithic component embedded in the kernel
- Three dedicated segments: `__PPLTEXT` (code, 192KB), `__PPLDATA_CONST` (16KB), `__PPLDATA` (32KB)
- Total ~240KB in-kernel
- PPL code ran at the same exception level as the kernel but in a separate "guarded" mode using Apple's SPRR/GXF (Guarded eXecution Framework)

**SPTM/TXM (current, M2+):**
- Two separate components: SPTM for page tables, TXM for code signing
- Only `__DATA_SPTM` segment (344KB, const data only) remains in the kernel binary
- SPTM and TXM are loaded as **separate firmware images** at boot, not embedded in XNU
- Boot loader (iBoot) loads SPTM and TXM into their own isolated memory regions
- XNU communicates with SPTM/TXM via a defined API (libsptm, libTXM)

## SPTM Details

### Role
SPTM (Secure Page Table Monitor) controls all page table modifications. The XNU kernel cannot directly modify page tables — it must request changes through SPTM.

### Kernel Interface (libsptm)

Exported symbols in `kernel.release.t8140`:
```
_sptm_retype                          — Change page type classification
_sptm_cputrace_get_carveout_addr      — CPU trace carveout address
_sptm_cputrace_get_carveout_size      — CPU trace carveout size
_sptm_cputrace_is_mode_supported      — Check trace mode support
_sptm_cputrace_set_base               — Set trace base
_sptm_cputrace_start                  — Start CPU tracing
_sptm_cputrace_stop                   — Stop CPU tracing
_sptm_cputrace_va_init                — Init VA-based tracing
_sptm_cputrace_va_deinit              — Deinit VA-based tracing
_sptm_cputrace_va_frame_lock          — Lock VA trace frame
_sptm_cputrace_va_frame_unlock        — Unlock VA trace frame
_sptm_cputrace_va_set_base            — Set VA trace base
_sptm_cputrace_va_start               — Start VA tracing
_sptm_cputrace_va_stop                — Stop VA tracing
```

### Internal Functions (referenced in strings)
```
libsptm_init                          — Initialize SPTM library
sptm_retype                           — Core page type reclassification
sptm_get_frame_type                   — Query page type
sptm_get_page_table_refcnt            — Get page table reference count
sptm_check_inflight                   — Check inflight page operations
sptm_paddr_is_inflight                — Check if physical address has inflight ops
sptm_frame_is_last_mapping            — Check if frame has single mapping
sptm_get_paddr_type                   — Get physical address type
sptm_get_table_mapping_count          — Count table mappings
pmap_sptm_update_cache_attr_ops_collect — Cache attribute update batching
sptm_stability_hacks                  — Stability workarounds (interesting)
```

### SPTM Integration Points
- **NVMe SPTM**: Storage controller integration (`nvme sptm: bincompat breakage`, `nvme sptm: This mode is not supported`)
- **SART SPTM**: SART (System Address Region Translation) integration for DMA protection
- **UAT SPTM**: Unified Address Translation (GPU page tables) integration
- **pmap**: All pmap operations go through SPTM (`pmap_sptm_update_cache_attr_ops_collect`)

### Kernel Segment
```
Segment: __DATA_SPTM
  vmaddr:  0xfffffe000728c000
  vmsize:  0x54000 (344,064 bytes = 336KB)
  Section: __const (read-only data — SPTM dispatch tables and configuration)
  Prot:    RW (maxprot 0x3)
```

### Boot-Time Memory Regions (from IODeviceTree memory-map)
```
SPTM           — Base image
SPTM-virt      — Virtual mapping
SPTM-rx        — Executable code (read-execute)
SPTM-ro        — Read-only data
SPTM-rw        — Read-write data
SPTM-rs        — Reserved/stack
SPTM-rm        — Runtime metadata
SPTM-le        — LINKEDIT
SPTM-bx        — Boot-execute region
SPTM-entry     — Entry point
```

### SPTM Boot Verification
Device tree contains SPTM hash entries for boot chain verification:
- `sptm` boot hash in `chosen/manifest-properties` (iBoot stage)
- `sptm` runtime hash in `chosen/manifest-properties` (kernel stage)

### Source References
- `arm_init_sptm.c` — SPTM initialization during ARM boot
- `sptm.h` — SPTM header definitions
- Bundle ID: `com.apple.sptm`

## TXM Details

### Role
TXM (Trusted Execution Monitor) handles code signing verification, trust cache management, and code integrity enforcement. It replaced AMFI's in-kernel PPL code signing path.

### Kernel Interface (libTXM)

Key operations identified from error strings:
- **Thread management**: Associate/disassociate TXM threads for code signing operations
- **Address space management**: Dedicated TXM address space (separate from kernel)
- **Memory transfer**: Transfer/reclaim page-aligned memory to/from TXM
- **Trust management**: Per-pmap trust state tracking
- **Selector-based API**: TXM uses numbered selectors for operations
- **Secure channel**: Communication via a secure channel mechanism

### TXM Subsystems (from error strings)
```
TrustCache operations     — Trust cache loading/querying/unloading
CodeSignature operations  — Code signature verification
Image4 operations         — Image4 manifest validation (with limitations)
Free page management      — TXM-owned memory pool
Signature unregistration  — Cleanup during shutdown
```

### TXM Error Categories
```
TXM [Error]: TrustCache:      selector: %u | 0x%02X | 0x%02X | %u
TXM [Error]: CodeSignature:   selector: %u | 0x%02X | 0x%02X | %u
TXM [Error]: Errno:           selector: %u | %d
TXM [Error]:                  selector: %u | %u
```

### Boot-Time Memory Regions (from IODeviceTree memory-map)
```
TXM            — Base image
TXM-virt       — Virtual mapping
TXM-rx         — Executable code
TXM-ro         — Read-only data
TXM-rw         — Read-write data
TXM-rs         — Reserved/stack
TXM-rm         — Runtime metadata
TXM-le         — LINKEDIT
TXM-bx         — Boot-execute region
TXM-entry      — Entry point
```

### Code Signing Monitor Sysctl
```
security.codesigning.monitor: 2           — Monitor type (2 = TXM)
security.codesigning.config: 1946157056   — Code signing configuration flags
security.codesigning.trustcaches.num_static: 2
security.codesigning.trustcaches.num_loadable: 2
security.codesigning.trustcaches.num_engineering: 0
```

### Source References
- `txm.c` — TXM implementation
- Bundle ID: `com.apple.txm`
- `txm_code_signing_lck_grp` — Lock group for TXM code signing

### TXM Limitations (from strings)
- Image4 object execution is not supported by TXM
- Image4 object copying is not supported by TXM
- Some features remain unimplemented on SPTM-based systems

## Security Implications

### Attack Surface Analysis

1. **libsptm API surface**: The `_sptm_retype` function is the most security-critical — it changes page type classifications. A bug here could allow retyping executable pages or page tables.

2. **TXM selector interface**: TXM uses a numbered selector dispatch (similar to syscalls). The selector numbers, argument counts, and return word counts are validated, but the validation logic itself is a target.

3. **Memory transfer boundary**: Memory must be page-aligned when transferred to/from TXM. The kernel validates alignment, but the handoff is a trust boundary.

4. **NVMe/SART/UAT integration**: Three hardware subsystems have SPTM integration for DMA-safe page table management. Each is a separate attack surface where hardware-facing code meets SPTM policy.

5. **`sptm_stability_hacks`**: This string suggests workarounds exist for stability issues — stability hacks in security-critical code are worth investigating.

6. **No sysctl exposure**: SPTM has zero sysctl visibility — no runtime knobs, no status queries. This is good security practice but limits research observability.

7. **Development/Release mismatch detection**: The kernel checks for "Development SPTM / Release XNU" mismatches, suggesting debug SPTM builds exist but are rejected on production XNU.

### Comparison with PPL

| Aspect | PPL | SPTM/TXM |
|--------|-----|----------|
| Components | 1 (monolithic) | 2 (split responsibilities) |
| Code location | In-kernel segments | Separate firmware images |
| Isolation | SPRR/GXF register masking | Separate memory regions loaded by iBoot |
| Page table ops | PPL code in __PPLTEXT | SPTM via libsptm API |
| Code signing | PPL code in __PPLTEXT | TXM via libTXM API |
| Boot chain | Kernel-embedded | iBoot-loaded, separately verified |
| In-kernel size | ~240KB (code+data) | 336KB (data/dispatch tables only) |
| Debuggability | Same binary | Separate binaries, harder to analyze |

### Research Vectors

1. **SPTM firmware extraction**: SPTM and TXM are loaded by iBoot as separate images. The `SPTM-rx` and `TXM-rx` memory regions contain the actual executable code. Extracting these from a firmware update (IPSW) would reveal the full SPTM/TXM implementation.

2. **Selector fuzzing**: TXM's selector-based API could be fuzzed by crafting XNU-to-TXM calls with invalid selectors, wrong argument counts, or malformed data.

3. **Page retype confusion**: `sptm_retype` is the gatekeeper for page type transitions. Understanding the valid type transition graph could reveal impossible-state bugs.

4. **UAT SPTM for GPU attacks**: The GPU's Unified Address Translation has SPTM integration. GPU-side page table manipulation through AGX could probe SPTM's UAT validation.

5. **NVMe SPTM bincompat**: The "bincompat breakage" error string suggests version-sensitive integration — older NVMe firmware might interact differently with newer SPTM.

## SPRR/TPRO References

The kernel contains `sprr_tpro` and `sprr_tpro_pagers` strings, indicating SPRR (System Protection Register Region) and TPRO (a newer permission mechanism) are still used on A18 Pro, likely as the hardware mechanism underlying SPTM isolation.

## Related Components

- **ExclaveOSTrustCache**: A separate trust cache for ExclaveOS, managed alongside TXM trust caches
- **TrustCache memory regions**: Multiple boot-time regions (rx, ro, rw, rs, rm, le, bx, entry, virt) for trust cache data
- **`nvme-iboot-sptm-security`**: IORegistry property on the NVMe controller, confirming iBoot-level SPTM security integration for storage

## Raw Data

### hw.optional ARM features relevant to SPTM
```
hw.optional.arm.FEAT_PAuth: 1      — Pointer Authentication
hw.optional.arm.FEAT_PAuth2: 1     — PAuth v2
hw.optional.arm.FEAT_FPAC: 1       — Faulting PAuth
hw.optional.arm.FEAT_BTI: 1        — Branch Target Identification
hw.optional.arm.FEAT_SME: 1        — Scalable Matrix Extension
hw.optional.arm.FEAT_MTE: 0        — Memory Tagging (DISABLED)
```

### System Security State
```
kern.secure_kernel: 0               — Not in secure kernel mode
kern.securelevel: 0                  — Securelevel 0
hw.features.allows_security_research: 0  — Not SRD device
security.mac.lockdown_mode_state: 0  — Lockdown mode off
```
