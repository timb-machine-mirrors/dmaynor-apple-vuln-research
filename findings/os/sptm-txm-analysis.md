# SPTM (Secure Page Table Monitor) and TXM (Trusted Execution Monitor) Analysis

**Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26 Tahoe (25D2140)
**Date:** 2026-03-12
**Status:** Deep analysis — trust boundary mapping, CTRR, Image4, cryptex, entitlements

## Executive Summary

SPTM and TXM are the replacements for PPL (Page Protection Layer) on Apple Silicon chips starting with A17 Pro / M3. The A18 Pro (t8140) on the MacBook Neo uses SPTM/TXM exclusively — there are no PPL segments in its kernel binary. SPTM manages page table integrity, while TXM handles code signing verification and trust cache management. Together they form a two-component replacement for the monolithic PPL.

## Architecture Overview

### GXF Privilege Model (GL0/GL1/GL2)

Apple Silicon uses a custom hardware extension called **GXF (Guarded eXecution Framework)** that adds
a parallel privilege hierarchy alongside ARM's standard EL0-EL3. GXF uses custom instructions
(`GENTER`/`GEXIT`) and **SPRR (Shadow Permission Remap Registers)** to create isolated execution
domains at the same exception level:

```
┌─────────────────────────────────────────────────────────────┐
│  GL2 (Guarded Level 2) — HIGHEST PRIVILEGE                  │
│    SPTM: Secure Page Table Monitor                          │
│    Sole authority over page tables and frame retyping        │
│    185KB firmware (sptm.t8140.release.im4p)                 │
├─────────────────────────────────────────────────────────────┤
│  GL1 (Guarded Level 1)                                      │
│    Secure Kernel / ExclaveOS runtime                        │
│    Manages conclave lifecycle, sensor control, audio capture │
│    31MB core bundle + 96MB shared cache                     │
├─────────────────────────────────────────────────────────────┤
│  GL0 (Guarded Level 0) — LOWEST GUARDED PRIVILEGE           │
│    TXM: Trusted Execution Monitor                           │
│    Code signing verification and trust cache management     │
│    173KB firmware (txm.macosx.release.im4p)                 │
│    Conclaves (isolated Exclave domains)                     │
├─────────────────────────────────────────────────────────────┤
│  Standard ARM EL1 (Kernel)                                  │
│    XNU — cannot modify page tables or verify signatures     │
│    Must call SPTM (via libsptm) and TXM (via pmap_cs)      │
├─────────────────────────────────────────────────────────────┤
│  Standard ARM EL0 (Userspace)                               │
│    All user processes, _exclaves_ctl_trap for Exclave IPC   │
└─────────────────────────────────────────────────────────────┘
```

**Key security property:** A TXM compromise (GL0) does NOT automatically compromise SPTM (GL2) due
to the hardware-enforced privilege separation. SPTM at GL2 can restrict what GL0/GL1 can do, while
GL0 cannot escalate to GL2 without exploiting SPTM itself.

**SPRR/TPRO:** The kernel contains `sprr_tpro` and `sprr_tpro_pagers` strings, confirming SPRR and
TPRO (a newer permission mechanism) underlie the GXF privilege isolation on A18 Pro. SPRR remaps
page table permission bits differently per guarded level, so the same page can be RW at GL2 but
read-only at EL1.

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

## CTRR (Configurable Text Read-only Region)

### CTRR Version
```
machdep.ctrr_type: ctrrv3
```

CTRRv3 is the latest generation of hardware-enforced read-only memory protection. CTRR locks down kernel text and read-only data regions at boot time, preventing modification even by EL1 (kernel). On SPTM-based systems, CTRR works in concert with SPTM to ensure:
- Kernel text pages cannot be remapped as writable
- SPTM's own code regions are locked before kernel handoff
- TXM's code regions are similarly protected

CTRRv3 is specific to A17+/M3+ generation chips. The "v3" designation likely adds Exclave-aware protections compared to CTRRv1 (A14-A16) and CTRRv2 (M1/M2).

**Research note:** No sysctl exposes CTRR range addresses or lock status. The CTRR configuration is set by iBoot before kernel boot and is not modifiable at runtime. The `machdep.ctrr_type` sysctl is the only observable indicator.

---

## Trust Domain Map

### Exception Levels and Execution Domains

```
┌────────────────────────────────────────────────────────────────────────┐
│  EL3 (Secure Monitor)                                                  │
│    SecureROM / iBoot secure services                                   │
│    Not directly observable from macOS                                  │
├────────────────────────────────────────────────────────────────────────┤
│  EL2 (Hypervisor / SPTM)                                              │
│    SPTM runs here — owns all page table operations                    │
│    Memory regions: SPTM, SPTM-virt, SPTM-rx, SPTM-ro, SPTM-rw,     │
│                    SPTM-rs, SPTM-rm, SPTM-le, SPTM-bx, SPTM-entry  │
│    Firmware: sptm.t8140.release.im4p (185KB)                          │
│    CTRR-locked at boot                                                 │
│                                                                        │
│  EL2 (TXM — co-resident with SPTM at EL2)                            │
│    TXM runs here — owns code signing verification                     │
│    Memory regions: TXM, TXM-virt, TXM-rx, TXM-ro, TXM-rw,          │
│                    TXM-rs, TXM-rm, TXM-le, TXM-bx, TXM-entry       │
│    Firmware: txm.macosx.release.im4p (173KB)                          │
│    CTRR-locked at boot                                                 │
│                                                                        │
│  EL2 (ExclaveOS — hardware-isolated domain)                           │
│    ExclaveOS runtime with own dyld shared cache (96MB)                │
│    37+ frameworks (audio, speech, ISP, ML, sensors)                   │
│    Firmware: exclavecore_bundle.t8140.RELEASE.im4p (31MB)             │
│    Own trust cache, own cryptex (ExclaveOS cryptex)                   │
│    Communicates with kernel via mailboxes + _exclaves_ctl_trap        │
├────────────────────────────────────────────────────────────────────────┤
│  EL1 (Kernel / XNU)                                                    │
│    XNU kernel (krnl), Boot Kext Collection, System Kext Collection    │
│    Cannot modify page tables directly — must call SPTM                │
│    Cannot verify code signatures — must call TXM                      │
│    pmap_cs_* functions are the kernel-side TXM interface              │
│    __DATA_SPTM segment (336KB) = dispatch tables for SPTM calls      │
│    AMFI (AppleMobileFileIntegrity) enforces policy using TXM results  │
├────────────────────────────────────────────────────────────────────────┤
│  EL0 (Userspace)                                                       │
│    All userspace processes                                             │
│    Trust cache loading requires entitlement + AMFI approval + TXM     │
│    Code must be in trust cache OR validly signed                      │
│    _exclaves_ctl_trap provides direct Exclave communication           │
└────────────────────────────────────────────────────────────────────────┘
```

### Boot Mode Detection in Kernel

The kernel's `ConfigurationSettings` class has three boot mode checks:
```
ConfigurationSettings::bootedWithTXM()   — Returns true on this system (monitor=2)
ConfigurationSettings::bootedWithCSM()   — CSM = Code Signing Monitor (alternate name)
ConfigurationSettings::bootedWithPPL()   — Returns false on A18 Pro
```

`security.codesigning.monitor = 2` means TXM is active. Values: 0=none, 1=PPL, 2=TXM.

---

## Image4 Trust Chain — How TXM Verifies Code

### Architecture

```
SecureROM (GID key) → iBoot → Image4 Manifest (AP ticket) → Individual payloads
                                    ↓
                              TXM loads trust caches
                                    ↓
                              AMFI enforces at runtime
```

### Boot Chain Payloads (all Image4 verified, SHA2-384)

| FourCC | Payload | Verified By |
|--------|---------|-------------|
| `ibot` | iBoot | SecureROM |
| `sptm` | SPTM firmware | iBoot |
| `trxm` | TXM firmware | iBoot |
| `excl` | ExclaveOS | iBoot |
| `exic` | Exclave Init Cache | iBoot |
| `extc` | External Trust Cache | iBoot |
| `trst` | Boot Trust Cache | iBoot |
| `bstc` | Boot Static Trust Cache | iBoot |
| `krnl` | XNU Kernel | iBoot (via manifest) |
| `dtre` | Device Tree | iBoot |
| `isys` | Immutable System kexts | iBoot |

### Boot Breadcrumbs (decoded from NVRAM)

The actual iBoot firmware loading order observed on this device:
1. `rsm3` — Storage Manager firmware
2. `avef` — AVE (video encoder) firmware
3. `ispf` — ISP firmware
4. `gfxf` — GPU firmware
5. `rtsc` — RTC/clock firmware
6. `rspt` — **SPTM** (Secure Page Table Monitor)
7. `pmpf` — Power Management firmware
8. `rdtr` — Device Tree
9. `rdsk` — RAM Disk
10. `rkrn` — **Kernel** (XNU)

**Key observation:** SPTM loads BEFORE the kernel. This is by design — SPTM must be running and controlling page tables before XNU starts. TXM is similarly loaded by iBoot before the kernel.

### SPTM Firmware Images on Disk

Per-chip SPTM images found in restore firmware:
```
sptm.t6020.release.im4p    — M2 Pro/Max
sptm.t6030.release.im4p    — M3
sptm.t6031.release.im4p    — M3 Pro
sptm.t6041.release.im4p    — M4 Pro
sptm.t6050.release.im4p    — M5
sptm.t8112.release.im4p    — M2
sptm.t8122.release.im4p    — M3
sptm.t8132.release.im4p    — M4
sptm.t8140.release.im4p    — A18 Pro (this device, 185KB)
sptm.t8142.release.im4p    — (unknown, possibly A18)
```

**TXM has a single image for all chips:** `txm.macosx.release.im4p` (173KB). This means TXM is architecture-independent (runs on a virtual machine or has a generic ISA), while SPTM is chip-specific (tied to the physical page table format of each SoC).

### ExclaveOS Core Bundles
```
exclavecore_bundle.t6050.RELEASE.im4p    — M5 (29MB)
exclavecore_bundle.t8140.RELEASE.im4p    — A18 Pro (31MB)
exclavecore_bundle.t8142.RELEASE.im4p    — (31MB)
```

### Trust Cache Runtime

TXM manages trust caches through the `pmap_cs` kernel interface:

```
_pmap_lookup_in_loaded_trust_caches    — Query if cdhash is trusted
_pmap_lookup_in_static_trust_cache     — Query static (boot) trust cache
_pmap_cs_configuration                 — Get CS configuration
__pmap_cs_runtime_init                 — Initialize TXM CS runtime
__pmap_cs_runtime_execute_object       — Execute Image4 object in TXM
__pmap_cs_runtime_resolve_expert       — Resolve trust expert
__pmap_cs_runtime_set_nonce            — Set anti-replay nonce
__pmap_cs_runtime_roll_nonce           — Roll nonce forward
__pmap_cs_runtime_copy_nonce           — Copy current nonce
__pmap_cs_runtime_get_identifier_*     — Extract identifiers from trust objects
__img4_runtime_pmap_cs                 — Image4 runtime bridge to pmap CS
```

The kernel embeds `_img4_chip_*` and `_img4_nonce_domain_*` symbols that define the Image4 evaluation policies for different trust cache types:
- `_img4_chip_cryptex1_boot_reduced` — Reduced-trust boot cryptex
- `_img4_chip_cryptex1_generic` — Generic (OTA update) cryptex
- `_img4_chip_cryptex1_asset` — Asset (ML model) cryptex
- `_img4_nonce_domain_trust_cache` — Nonce domain for trust cache anti-replay
- `_img4_nonce_domain_cryptex` — Nonce domain for cryptex operations

### Trust Cache Statistics
```
security.codesigning.trustcaches.num_static: 2       — Boot trust caches (loaded by iBoot)
security.codesigning.trustcaches.num_loadable: 2     — Runtime-loaded trust caches (by cryptexd)
security.codesigning.trustcaches.num_engineering: 0  — No engineering trust caches
security.mac.amfi.trust_cache_interface: 4           — Interface version 4
```

---

## Cryptex Infrastructure and TXM Trust

### Three Cryptex Domains

```
/System/Volumes/Preboot/Cryptexes/
├── OS/          — Operating system cryptex (Safari, WebKit, system updates)
├── App/         — Application cryptex (Safari.app, browser extensions)
└── ExclaveOS/   — ExclaveOS cryptex (Exclave frameworks, dyld cache)
```

### OS Cryptex Trust Chain

Each cryptex has its own trust verification:
```
os.dmg                          — 6.8GB OS cryptex disk image
os.dmg.root_hash                — Merkle tree root hash
os.dmg.trustcache               — Trust cache (3.9KB, cdhash list)
app.dmg                         — 52MB app cryptex
app.dmg.root_hash               — Root hash
app.dmg.trustcache              — Trust cache (2KB)
apticket.j700ap.*.im4m          — Per-device AP ticket (Image4 manifest)
BuildManifest.plist             — 6MB build manifest with all valid configurations
```

The `apticket.j700ap.1A350A220B001C.im4m` file is the **personalized** AP ticket for this specific device (ECID 1A350A220B001C). This ties the cryptex to this hardware instance, preventing transplantation.

### ExclaveOS Cryptex Contents

```
ExclaveOS/System/ExclaveKit/
├── System/Library/
│   ├── dyld/
│   │   ├── dyld_shared_cache_arm64e     — 96MB shared cache
│   │   ├── dyld_shared_cache_arm64e.atlas
│   │   └── dyld_shared_cache_arm64e.symbols — 36MB symbols
│   └── Frameworks/                       — 37 frameworks including:
│       ├── Accelerate.framework
│       ├── AOPVoiceTriggerSecure.framework
│       ├── AVFAudio.framework
│       ├── CoreFoundation.framework
│       ├── DeviceTreeKit.framework
│       ├── ExclavesAudioDrivers.framework
│       ├── ExclavesMessageQueue{Consumer,Producer,Types}.framework
│       ├── Foundation.framework
│       ├── MobileAssetExclaveComponent.framework
│       ├── MobileGestalt.framework
│       ├── OSLogExclaves.framework
│       ├── SharedMemory.framework
│       ├── SoundAnalysis.framework
│       ├── T8140_RGB_ISP_EK_Component.framework  — ISP for THIS chip
│       ├── TransitKit.framework
│       ├── Vision.framework
│       ├── VoiceTriggerSecure.framework
│       └── XnuNotifications.framework
└── usr/
    ├── bin/tightbeam_stub                — IPC stub binary
    └── lib/
        ├── dyld                          — ExclaveOS dynamic linker (823KB)
        ├── swift/                        — Swift runtime
        └── system/                       — System libraries
```

### Cryptex Trust Loading

`cryptexd` is the central daemon that loads cryptex trust caches into the kernel via TXM. Its entitlements reveal the full trust type taxonomy:

```
com.apple.private.pmap.load-trust-cache:
  - global.pdi                              — Personalized Device Identity (global)
  - personalized.cryptex-research           — Research cryptex (SRD devices)
  - personalized.pdi                        — Personalized PDI
  - personalized.ddi                        — Developer Disk Image
  - personalized.supplemental-persistent    — Persistent supplemental
  - personalized.supplemental-ephemeral     — Ephemeral supplemental
  - cryptex1.boot.os                        — OS boot cryptex
  - cryptex1.boot.app                       — App boot cryptex
  - cryptex1.preboot.app                    — App preboot cryptex
  - cryptex1.preboot.os                     — OS preboot cryptex
  - cryptex1.safari-downlevel               — Safari downlevel update
  - cryptex1.generic                        — Generic OTA
  - cryptex1.generic.supplemental           — Generic supplemental

com.apple.private.amfi.can-load-trust-cache: true
com.apple.private.unload-trust-cache: true
com.apple.private.security.AppleImage4.user-client: true
```

---

## SPTM/TXM Entitlement Catalog

### Trust Cache Loading Entitlements

Only 5 binaries on the system can load trust caches into TXM:

| Binary | Entitlement | Trust Types |
|--------|-------------|-------------|
| `/usr/libexec/cryptexd` | `pmap.load-trust-cache` | 13 types (OS, App, PDI, DDI, research, generic, supplemental) |
| `/usr/libexec/cryptexd` | `amfi.can-load-trust-cache` | Boolean gate |
| `/usr/libexec/cryptexd` | `unload-trust-cache` | Can also UNLOAD trust caches |
| `/usr/libexec/MobileStorageMounter` | `pmap.load-trust-cache` | (developer disk images) |
| `/usr/libexec/MobileStorageMounter` | `amfi.can-load-trust-cache` | Boolean gate |
| `/usr/libexec/mobileassetd` | `pmap.load-trust-cache` | (ML model assets) |
| `/usr/libexec/NRDUpdated` | `pmap.load-trust-cache` | (NRD updates) |
| `/usr/bin/trustcachectl` | `pmap.load-trust-cache` | (manual trust cache loading) |

### Image4 UserClient Entitlements

Only 7 binaries can open the AppleImage4UserClient:

| Binary | Purpose |
|--------|---------|
| `/usr/libexec/cryptexd` | Cryptex installation and verification |
| `/usr/libexec/MobileStorageMounter` | Developer disk mounting |
| `/usr/libexec/mobileassetd` | Asset management |
| `/usr/libexec/corerepaird` | System repair (also has `img4.nonce.trust-cache`) |
| `/usr/libexec/MobileAssetEarlyBootTask` | Early boot asset loading |
| `/usr/libexec/mobile_storage_proxy` | Storage proxy |
| `/usr/libexec/mobilerepaird` | Mobile repair |

### AMFI Policy Entitlements

| Binary | Entitlement | Significance |
|--------|-------------|-------------|
| `/usr/libexec/amfid` | `amfi.developer-mode-control` | Can toggle developer mode |
| `/usr/libexec/automation_trampoline` | `amfi.can-allow-non-platform` | Can allow non-platform code |
| `/usr/libexec/automation_trampoline` | `amfi.set-permissive` | Can set permissive AMFI mode |
| `/usr/libexec/lsd` | `amfi.can-check-trust-cache` | Launch Services trust cache queries |
| `/usr/libexec/online-auth-agent` | `amfi.can-set-denylist` | Can set AMFI denylist |
| `/usr/libexec/online-auth-agent` | `amfi.garbage-collect-profiles` | Can GC provisioning profiles |

---

## SPTM/TXM Interaction with Exclaves

SPTM and ExclaveOS are closely integrated:

1. **SPTM protects Exclave memory**: Exclave memory regions are typed as SPTM-managed pages, preventing kernel access
2. **ExclaveOS has its own trust cache**: The ExclaveOS cryptex (`/System/Volumes/Preboot/Cryptexes/ExclaveOS/`) is verified via Image4 separately from the OS cryptex
3. **Exclave boot stage**: `kern.exclaves_boot_stage: 100` (fully booted) — ExclaveOS is loaded after SPTM/TXM but before userspace
4. **IORegistry evidence**: `nvme-iboot-sptm-security` property on the NVMe controller confirms iBoot established SPTM security context for storage before kernel boot
5. **DART isolation**: 11+ DART mapper channels provide hardware-level DMA isolation for Exclave coprocessors (AOP, SEP, DCP, ISP)

### Exclave-SPTM Trust Flow
```
iBoot loads sptm.t8140 → SPTM takes control of page tables
iBoot loads txm.macosx → TXM takes control of code signing
iBoot loads exclavecore_bundle.t8140 → ExclaveOS boots in SPTM-protected memory
iBoot loads kernel + trust caches → Kernel boots, can only call SPTM/TXM APIs
cryptexd loads runtime trust caches → TXM validates via Image4, kernel enforces via AMFI
```

---

## SPRR/TPRO References

The kernel contains `sprr_tpro` and `sprr_tpro_pagers` strings, indicating SPRR (System Protection Register Region) and TPRO (a newer permission mechanism) are still used on A18 Pro, likely as the hardware mechanism underlying SPTM isolation.

---

## IORegistry Evidence

```
nvme-iboot-sptm-security = <>    — Empty data, but presence confirms SPTM security for NVMe
exclave-io-ranges = <...>         — Physical address ranges allocated to Exclave coprocessors
```

---

## Related Components

- **ExclaveOSTrustCache**: A separate trust cache for ExclaveOS, managed alongside TXM trust caches
- **TrustCache memory regions**: Multiple boot-time regions (rx, ro, rw, rs, rm, le, bx, entry, virt) for trust cache data
- **`nvme-iboot-sptm-security`**: IORegistry property on the NVMe controller, confirming iBoot-level SPTM security integration for storage
- **Bootability.trustcache**: Image4-wrapped trust cache for boot capability verification (contains IMG4 manifest with BOARD, CEPO, CHIP, CPRO, CSEC, SDOM properties)

---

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
machdep.ctrr_type: ctrrv3           — CTRR version 3
security.codesigning.monitor: 2      — TXM active (not PPL)
security.mac.amfi.trust_cache_interface: 4  — Trust cache interface v4
security.mac.amfi.launch_constraints_enforced: 1
security.mac.amfi.developer_mode_status: 1
kern.exclaves_status: 1              — Exclaves active
kern.exclaves_boot_stage: 100        — Fully booted
```

### SPTM/TXM Firmware Sizes
```
sptm.t8140.release.im4p:                    185KB  (chip-specific)
txm.macosx.release.im4p:                    173KB  (universal)
exclavecore_bundle.t8140.RELEASE.im4p:       31MB  (chip-specific)
ExclaveOS dyld_shared_cache_arm64e:          96MB  (shared cache)
```

---

## Public Research References

- **arXiv 2510.09272** — "Modern iOS Security Features — A Deep Dive into SPTM, TXM, and Exclaves" (Oct 2025): First comprehensive academic reverse-engineering. Covers frame retyping, domain model, GXF privilege levels, xnuproxy, Tightbeam IPC.
- **Dataflow Forensics (df-f.com)** — Multi-part SPTM analysis series including "SPTM - The Last Bits" (Nov 2025): disassembly analysis, libsptm layout, IOMMU init.
- **Proteas's Blog** (Jun 2023) — Early SPTM notes from A15/A16 appearance.
- **Sven Peter (blog.svenpeter.dev)** — Original SPRR/GXF hardware documentation from M1 reverse engineering.
- **Asahi Linux (asahilinux.org/docs/hw/cpu/sprr-gxf/)** — Community SPRR/GXF documentation.
- **Antid0te SG** — Commercial training course on SPTM/TXM/SK/Exclaves.
- **Apple Platform Security Guide (March 2026)** — Official documentation: SPTM/TXM replace PPL on A15+/M2+.

## Known Gaps (Future Work)

1. **SPTM firmware static analysis** — Extract and disassemble `sptm.t8140.release.im4p` from IPSW
2. **Frame retype transition graph** — Map all valid page type transitions in `sptm_retype`; impossible-state bugs could allow page table corruption
3. **TXM selector fuzzing** — Enumerate all TXM selectors via error response probing
4. **SPRR register state dump** — Document actual SPRR permission mappings per guarded level
5. **UAT SPTM interaction** — GPU page table manipulation through AGX as SPTM probe
6. **`sptm_stability_hacks`** — Investigate what stability workarounds exist in security-critical code
7. **Update kernel-hardening.md** — Currently incorrectly describes PPL as active on A18 Pro; should reference SPTM/TXM
