# Phase 1.4: Boot Chain Analysis — A18 Pro (MacBook Neo)

**Date:** 2026-03-12
**Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26.3.2 (25D2140)

---

## Summary

Full Security boot with all protections enabled. The A18 Pro in MacBook Neo uses a single-stage iBoot boot chain (no intermediate bootloader) with Authenticated Root, Kernel CTRR, and Boot Arguments Filtering. The system also includes an Apple Pay Secure Element with JCOP 21.05 OS.

---

## 1. Secure Boot Policy

| Setting | Status |
|---------|--------|
| **Secure Boot** | **Full Security** |
| System Integrity Protection (SIP) | **Enabled** |
| Authenticated Root | **Enabled** |
| Signed System Volume | **Enabled** |
| Kernel CTRR | **Enabled** |
| Boot Arguments Filtering | **Enabled** |
| Allow All Kernel Extensions | No |
| User Approved Privileged MDM | No |
| DEP Approved Privileged MDM | No |

This is the maximum security configuration. Key implications:
- **Full Security:** Only Apple-signed OS can boot. No downgrade to Reduced/Permissive Security.
- **Kernel CTRR:** Configurable Text Read-only Region — kernel code pages are hardware-locked read-only after boot.
- **Boot Arguments Filtering:** Only whitelisted boot-args accepted: `trace,trace_wake,kperf,-x,-v,trm_enabled,trace_typefilter,nox86exec`
- **Signed System Volume:** SSV seal verified at mount time. Tampering with system files breaks the seal.

---

## 2. Boot Mode

| Property | Value |
|----------|-------|
| Boot Mode | Normal |
| Safe Boot | No (`kern.safeboot` = 0) |
| Net Boot | No (`kern.netboot` = 0) |
| Auto Boot | Yes |
| Boot Delay | 0 |
| Boot Type | local |
| Single-Stage Boot | Yes |

---

## 3. Boot Chain Security Properties (from chosen node)

| Property | Value | Interpretation |
|----------|-------|----------------|
| secure-boot | 1 | Secure boot enforced |
| certificate-security-mode | 1 | Production security certificates |
| certificate-production-status | 1 | Production-signed device |
| effective-production-status-ap | 1 | AP in production mode |
| effective-production-status-sep | 1 | SEP in production mode |
| effective-security-mode-ap | 1 | AP full security |
| effective-security-mode-sep | 1 | SEP full security |
| debug-enabled | 0 | Debug disabled |
| external-boot | 0 | External boot disabled |
| crypto-hash-method | sha2-384 | Boot chain hash algorithm |
| boot-manifest-hash | 1ecd69c1...c96154 | SHA-384 of boot manifest |
| boot-nonce | 63bf7d2bb6247325 | Anti-replay nonce |
| security-downgradable | 1 | **Can downgrade security** |
| security-domain | 1 | Security domain identifier |
| darwinos-security-environment | 0 | Not DarwinOS restricted environment |
| csr-allow-device-configuration | 0 | Device config restricted |
| allow-whitelist-disable | 1 | Whitelist can be disabled |
| allow-ap-nonce-retrieval | (present) | AP nonce retrieval allowed |
| restore-security-overrides{0-3} | all zeros | No restore security overrides active |

**Notable:**
- `security-downgradable` = 1: This allows transitioning from Full Security to Reduced or Permissive Security via Recovery mode. This is expected for macOS (unlike iOS).
- `allow-whitelist-disable` = 1: Extension whitelist can be disabled (for third-party kexts)
- All `restore-security-overrides` are zero — no DFU/restore overrides active

---

## 4. Signed System Volume (SSV)

```
APFS Volumes:
├── disk3s1  (System)  — Sealed: YES, Snapshot Sealed: YES
│   └── Mounted at / via sealed snapshot 1B8B3F4E-F300-4F71-BC73-74E48B046344
├── disk3s2  (Preboot) — Sealed: No
├── disk3s3  (Recovery)— Sealed: No
├── disk3s5  (Data)    — Sealed: No
└── disk3s6  (VM)      — Sealed: No
```

Only the System volume is sealed. The sealed snapshot ensures:
- System files cannot be modified without breaking the seal
- The root mount (/) is read-only from the sealed snapshot
- Preboot, Recovery, Data, and VM volumes are read-write (and not sealed)

**Security note:** Data volume is not sealed — this is where user applications, preferences, and mutable system state live. Persistence mechanisms target the Data volume.

---

## 5. Recovery Environment

| Property | Value |
|----------|-------|
| Recovery Partition | disk0s3 |
| Recovery Type | Apple_APFS_Recovery |
| Recovery Size | 5.37 GB |
| Protocol | Apple Fabric |
| Hardware AES | Yes |
| File System | None (raw APFS container) |

The recovery partition is a dedicated APFS partition (not a volume within the main container). It's accessed via the Apple Fabric protocol (Apple's internal storage bus).

---

## 6. Apple Pay / Secure Element

| Property | Value |
|----------|-------|
| Platform ID | N5E00000015D0000 |
| Device Type | 0x37 |
| Production Signed | Yes |
| Restricted Mode | No |
| Hardware Version | 0x00000018 |
| **Firmware Version** | **0x82350500** |
| **JCOP OS** | **21.05** |
| Controller HW | 60.1 |
| Controller FW | 1.33 rev 165162 |
| Middleware | 5.1.4.10 |

The Secure Element runs JCOP (Java Card Open Platform) 21.05 with NXP hardware. The "N5E" platform ID prefix suggests NXP PN80T or similar NFC/SE chip.

**Security notes:**
- JCOP 21.05 is a recent version — Java Card applets for payment, transit, and identity
- Firmware 0x82350500 — SE firmware is independently updateable
- Controller firmware 1.33 rev 165162 manages the NFC/SE interface
- The SE has its own security domain separate from SEP

---

## 7. Boot Chain Architecture

```
┌─────────────────────────────────────────────────┐
│  SecureROM (burned into silicon, immutable)      │
│  Verifies: iBoot signature + boot manifest hash  │
└────────────────────┬────────────────────────────┘
                     │ SHA-384 chain
┌────────────────────▼────────────────────────────┐
│  iBoot 13822.81.10 (single-stage, in NOR flash) │
│  Loads: SEP FW, coprocessor FW, XNU kernel       │
│  Boot-args filtered to whitelist only             │
└────────────────────┬────────────────────────────┘
                     │
    ┌────────────────┼──────────────────┐
    │                │                  │
    ▼                ▼                  ▼
 SEP FW          Copro FW           XNU Kernel
 (SIKA)     RSM3→AVE→ISP→        xnu-12377.91.3~2
             GFX→PMP              RELEASE_ARM64_T8140
                                       │
                                       ▼
                              Authenticated Root
                              (Sealed SSV snapshot)
                                       │
                                       ▼
                              AMFI + SIP enforcement
                              Kernel CTRR locked
```

**Trust chain:** SecureROM → iBoot → SEP FW + Coprocessor FW + XNU → SSV + AMFI + SIP

Each stage verifies the next via SHA-384 signatures against the boot manifest.

---

## 8. NVRAM Security-Relevant Settings

| Key | Value | Notes |
|-----|-------|-------|
| auto-boot | true | Boots automatically |
| bootdelay | 0 | No boot delay |
| supervised | false | Not MDM supervised |
| panicmedic-auxkc-present | false | No auxiliary kernel collection |
| ota-updateType | incremental | Last update was incremental OTA |
| boot-command | 01 (local boot) | Boot from local disk |
| boot-type | local | Local boot (not recovery/DFU) |
| kern.bootargs | (empty) | No custom boot args active |

**Note:** `panicmedic-auxkc-present` = false means no third-party kernel extensions are loaded via the auxiliary kernel collection. This is a clean system.

---

## 9. What's Blocked by SIP

The following boot chain analysis requires SIP disabled or Recovery mode:
- `bputil -d` — detailed boot policy dump (requires root)
- Direct iBoot NVRAM variable manipulation
- Boot manifest inspection
- SecureROM version identification (typically from DFU mode)
- Kernel extension loading
- System volume modification

---

## 10. Security Assessment

**Boot chain strength:** Maximum. Full Security + CTRR + SSV + Boot-arg filtering.

**Potential research angles (all require SIP disable or physical access):**
1. `security-downgradable` = 1 allows transitioning to Permissive Security in Recovery
2. Recovery partition (5.37GB) runs a minimal macOS — attack surface worth examining
3. JCOP 21.05 SE firmware — Java Card attack surface (physical NFC needed)
4. Boot-arg whitelist includes `kperf` and `trace` — profiling may reveal information
5. The `allow-whitelist-disable` = 1 flag combined with `security-downgradable` provides a path to load third-party kexts (by design)

---

## Artifacts

| File | Description |
|------|-------------|
| findings/hw/boot-chain.md | This document |
| (NVRAM/chosen data captured in Phase 1.2/1.3 artifacts) | |
