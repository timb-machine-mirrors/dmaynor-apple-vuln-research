# Boot Chain & Secure Boot Analysis: MacBook Air M5

**Date:** 2026-03-12
**Device:** MacBook Air (Mac17,3) -- Apple M5
**Model Number:** MDHK4LL/A
**macOS:** 26.3.1 (Build 25D2128)
**Firmware:** iBoot-13822.81.10
**Chip ID:** 0x8142 | **Board ID:** 0x24 | **Chip Epoch:** 1 | **Security Domain:** 1

---

## 1. Secure Boot Policy

| Property | Status |
|---|---|
| **Secure Boot** | Full Security |
| **System Integrity Protection (SIP)** | Enabled |
| **Authenticated Root (SSV)** | Enabled |
| **Signed System Volume** | Sealed (Yes) |
| **Boot Arguments Filtering** | Enabled |
| **Allow All Kernel Extensions** | No |
| **User Approved Privileged MDM** | No |
| **DEP Approved Privileged MDM** | No |
| **MDM Enrollment** | No |
| **DEP Enrollment** | No |

**Assessment:** Maximum security posture. No MDM policy weakening. No custom boot-args set.
Boot arguments are empty (`kern.bootargs: ""`), confirming no debug flags or policy overrides.

---

## 2. SIP & NVRAM Configuration

### SIP Details
- `csrutil status`: **enabled**
- `csrutil authenticated-root status`: **enabled**
- `kern.securelevel`: 0 (normal -- not recovery mode)
- `kern.safeboot`: 0 (normal boot)
- `kern.netboot`: 0
- `kern.darkboot`: 0
- `kern.minimalboot`: 0

### NVRAM Notable Values
- `auto-boot`: true
- `bootdelay`: 0
- `supervised`: false
- `panicmedic-auxkc-present`: false (no auxiliary kernel collection)

### Boot Breadcrumbs (decoded hex tags)
The `boot-breadcrumbs` NVRAM variable contains the full boot stage trace:
- `69626474` = "ibdt" (iBoot device tree)
- `72736d33` = "rsm3" (restore mode 3)
- `61766566` = "avef" (AVE firmware)
- `69737066` = "ispf" (ISP firmware)
- `67667866` = "gfxf" (GFX firmware)
- `72747363` = "rtsc" (RTC/secure clock)
- `72737074` = "rspt" (restore point)
- `706d7066` = "pmpf" (PMP firmware)
- `72647472` = "rdtr" (ramdisk trust)
- `7264736b` = "rdsk" (ramdisk)
- `726b726e` = "rkrn" (restore kernel)

This shows a complete, unmodified boot chain traversal through all firmware stages.

---

## 3. Kernel Integrity & Hardware Enforcement

### CTRR (Configurable Text Read-only Region)
| Property | Value |
|---|---|
| **CTRR Type** | **CTRRv3** |
| **Kernel CTRR** | Enabled |

CTRRv3 is the latest generation of hardware-enforced kernel text region lockdown.
This is an advancement over CTRRv2 (M3/M4 series).

### SPTM/TXM (Secure Page Table Monitor / Trust eXecution Monitor)
| Property | Value |
|---|---|
| **security.codesigning.monitor** | 2 (SPTM active) |
| **Exclaves status** | 1 (active) |
| **Exclaves boot stage** | 100 (fully booted) |
| **Exclaves relaxed requirements** | 0 (strict) |

`security.codesigning.monitor: 2` confirms SPTM is the active code signing monitor (replacing the older PPL/KTRR model). Exclaves (hardware-isolated execution environments for TXM) are fully operational.

---

## 4. Code Signing & Trust Configuration

| Property | Value |
|---|---|
| **Static trust caches** | 2 |
| **Engineering trust caches** | 0 |
| **Loadable trust caches** | 2 |
| **AMFI developer mode** | Enabled (resolved) |
| **Launch constraints enforced** | Yes |
| **Launch constraints 3rd party** | Allowed |
| **Forced CS kill** | Yes |
| **Platform policy** | 1 (enforced) |
| **QA root certs allowed** | No |
| **Gatekeeper** | Enabled |
| **Lockdown Mode** | Off |

**Note:** `security.mac.amfi.developer_mode_status: 1` indicates Developer Mode is enabled. This is expected for a security research machine but does widen the local attack surface (allows attaching debuggers, running unsigned code locally).

---

## 5. ARM Hardware Security Features

| Feature | Status |
|---|---|
| **PAC (Pointer Authentication)** | FEAT_PAuth + PAuth2 |
| **FPAC (Faulting PAC)** | FEAT_FPAC + FPACCOMBINE |
| **PACIMP (Implementation-defined PAC)** | Yes |
| **BTI (Branch Target Identification)** | Yes |
| **MTE (Memory Tagging Extension)** | MTE + MTE2 + MTE4 |
| **MTE3** | No |
| **MTE Store-Only** | Yes |
| **SHA-256 / SHA-512 / SHA-3** | All present |
| **AES / PMULL** | Present |
| **LSE (Large System Extensions)** | Yes |
| **SB (Speculation Barrier)** | Yes |

**Key findings:**
- **FPAC** is present -- invalid PAC signatures generate synchronous faults rather than corrupted pointers. This eliminates PAC brute-force/forgery as an attack primitive.
- **MTE4** is new to M5 (not present on M4). MTE4 provides enhanced tag checking granularity. However, MTE3 is reported as absent, and MTE_ASYNC is 0 (synchronous checking only).
- **BTI** enforcement hardens JIT and ROP chains.

---

## 6. Disk Layout & Sealed System Volume

```
disk0 (1.0 TB internal NVMe):
  disk0s1  Apple_APFS_ISC    576.7 MB   (iBoot System Container)
  disk0s2  Apple_APFS         994.6 GB   (Main container)
  disk0s3  Apple_APFS_Recovery 5.4 GB    (System recovery)

Main APFS Container (disk3):
  disk3s1   System (Macintosh HD)  12.5 GB  -- SEALED, FileVault: Yes
  disk3s2   Preboot                 8.7 GB
  disk3s3   Recovery                1.6 GB
  disk3s5   Data                   34.4 GB  -- FileVault: Yes (Unlocked)
  disk3s6   VM                     20.5 KB
```

- **SSV sealed snapshot** mounted at `/` (snapshot `57F6E2BF-6B32-44C3-A654-B244F8AA68B0`)
- **FileVault** enabled on both System and Data volumes
- **ISC partition** (disk0s1) contains iBoot stage firmware -- this is the hardware root of trust storage
- **Separate recovery container** (disk0s3, 5.4 GB) for 1TR (One True Recovery)

---

## 7. Boot Chain Reconstruction (Image4)

Based on firmware version, loaded kexts, and device tree data:

```
SecROM (Mask ROM)
  |
  +-- LLB (Low-Level Bootloader) [Image4 signed, hardware-fused keys]
       |
       +-- iBoot (iBoot-13822.81.10) [Image4: AP ticket, nonce-bound]
            |
            +-- Firmware payloads (parallel load):
            |     - SEP firmware
            |     - ISP firmware (ispf)
            |     - AVE firmware (avef)
            |     - GFX firmware (gfxf)
            |     - PMP firmware (pmpf)
            |     - DCP firmware
            |
            +-- SPTM + TXM (Secure Page Table Monitor + Trust eXecution Monitor)
            |     [Loaded before kernel, establishes Exclaves]
            |
            +-- kernelcache (Boot KC at Preboot volume)
            |     - Sealed with Image4 manifest
            |     - CoreTrust + AppleImage4 kexts loaded
            |     - AMFI enforcing
            |
            +-- Auxiliary KC: NOT PRESENT (panicmedic-auxkc-present: false)
```

**Kernel collection path:**
`/System/Volumes/Preboot/FEE2CB9D-.../boot/F48FCDD0.../System/Library/Caches/com.apple.kernelcaches/kernelcache`

Key loaded security kexts:
- `com.apple.security.AppleImage4` (7.0.0) -- Image4 manifest verification
- `com.apple.kext.CoreTrust` (1) -- Certificate trust evaluation
- `com.apple.driver.AppleMobileFileIntegrity` (1.0.5) -- AMFI runtime enforcement
- `com.apple.security.sandbox` (300.0)
- `com.apple.AppleSystemPolicy` (2.0.0) -- Gatekeeper/notarization
- `com.apple.kec.corecrypto` (26.0) -- Kernel crypto

---

## 8. Comparison: MacBook Air M5 vs Neo (M4 reference)

| Property | Air M5 (Mac17,3) | Neo (M4 reference) |
|---|---|---|
| **Secure Boot** | Full Security | Full Security |
| **SIP** | Enabled | Enabled |
| **Authenticated Root (SSV)** | Enabled | Enabled |
| **CTRR Version** | **CTRRv3** | CTRR (v2 assumed) |
| **Hash Chain** | SHA-384 (Image4) | SHA-384 |
| **SPTM + TXM** | Active (monitor=2, exclaves=1) | Active |
| **Exclaves** | Fully booted (stage 100) | Present |
| **PAC** | PAuth2 + FPAC + FPACCOMBINE | PAuth2 + FPAC |
| **BTI** | Yes | Yes |
| **MTE** | **MTE + MTE2 + MTE4** | MTE + MTE2 |
| **MTE3** | No | No |
| **FileVault** | Yes | (varies) |
| **Developer Mode** | On | (varies) |
| **Lockdown Mode** | Off | (varies) |
| **Chip ID** | 0x8142 | (different) |
| **iBoot Version** | 13822.81.10 | (older) |
| **corecrypto kext** | 26.0 | (older) |
| **Aux KC** | Not present | Not present |

### Key Differences from Neo (M4)

1. **CTRRv3**: M5 introduces the third generation of CTRR. The specific hardening improvements over v2 are not publicly documented but likely include expanded lockdown regions and tighter timing constraints on configuration lock.

2. **MTE4**: New memory tagging capability not present on M4. Combined with MTE_STORE_ONLY and MTE_CANONICAL_TAGS, this suggests enhanced heap/stack corruption detection at the hardware level. The absence of MTE_ASYNC (asynchronous checking disabled) means all tag violations are caught synchronously -- stronger security but potential performance cost.

3. **FPACCOMBINE**: Present on M5, allows combined PAC operations. This is a micro-architectural optimization that also hardens the PAC verification path.

4. **iBoot generation jump**: 13822.x vs M4's earlier iBoot suggests significant boot chain code changes.

---

## 9. Attack Surface Assessment

### Hardened (difficult to exploit)
- Kernel text integrity: CTRRv3 hardware-locked, no runtime modification possible
- Page tables: SPTM-managed, kernel cannot modify its own page tables
- Code signing: AMFI + CoreTrust + Image4 chain, no engineering trust caches
- Boot chain: Full Image4 verification, no custom boot-args, no permissive policies
- Pointer integrity: FPAC means PAC forgery = immediate fault (no oracle attacks)
- Memory safety: MTE4 hardware tagging for heap/stack corruption detection

### Potential research vectors
- **Developer Mode is ON**: allows debugging, `task_for_pid` on some processes, reduced AMFI restrictions for local development. Consider testing with Developer Mode off for comparison.
- **Lockdown Mode is OFF**: enabling would further restrict attack surface (disable JIT, reduce media parsing, etc.)
- **Exclaves boundary**: SPTM/TXM split introduces new IPC boundaries between kernel and exclaves -- boundary parsing is a research target
- **Firmware coprocessors**: SEP, ISP, AVE, GFX, PMP, DCP all load separate firmware images -- each is a distinct attack surface
- **CTRRv3 lock timing**: if there is a window between CTRR region population and lock assertion, that is a theoretical attack window (requires hardware-level investigation)
- **MTE gaps**: MTE_ASYNC=0 and MTE3=0 suggest not all tagging modes are active; stack tagging coverage should be verified

---

## 10. Raw Data References

### Chip Identity
- ECID (unique-chip-id): `1c40c20e14301900`
- Hardware UUID: `304E85A4-3069-5F62-B455-5E364DA58B3F`
- Provisioning UDID: `00008142-001930140EC2401C`
- Apple Pay Platform ID: `N5E00000015D0000`

### Security Sysctls of Note
- `security.codesigning.monitor: 2` (SPTM)
- `security.codesigning.config: 1946157056`
- `security.codesigning.trustcaches.num_static: 2`
- `security.codesigning.trustcaches.num_loadable: 2`
- `security.mac.amfi.launch_constraints_enforced: 1`
- `security.mac.amfi.forced_cs_kill: 1`
- `hw.features.allows_security_research: 0` (not an SRD unit)
- `kern.cpc.secure: 1`
