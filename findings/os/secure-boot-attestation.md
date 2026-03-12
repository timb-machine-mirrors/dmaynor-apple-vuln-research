# Secure Boot Attestation — MacBook Neo (A18 Pro / t8140)

**Date:** 2026-03-12
**Target:** Mac17,5 (MacBook Neo), Apple A18 Pro (t8140), macOS 26.3.2 Tahoe (25D2140)
**Firmware:** iBoot-13822.81.10
**SIP Status:** Enabled (full security)

---

## 1. Boot Chain Overview

### Full Boot Chain: SecureROM → iBoot → Kernel → Kext Collection

| Stage | Component | Hash Algorithm | Verification |
|-------|-----------|----------------|--------------|
| Stage 0 | **SecureROM** (burned in silicon) | SHA2-384 | Hardware root of trust, immutable |
| Stage 1 | **iBoot** (ibot) | SHA2-384 | Verified by SecureROM via Image4 manifest |
| Stage 2 | **SPTM** (Secure Page Table Monitor) | SHA2-384 | Verified by iBoot, replaces traditional XNU PPL |
| Stage 3 | **TrustCache** (trst) | SHA2-384 | Loaded by iBoot, gates code execution |
| Stage 4 | **Device Tree** (dtre) | SHA2-384 | Hardware description, verified by iBoot |
| Stage 5 | **Kernel** (krnl) | SHA2-384 | XNU kernel, verified against boot manifest |
| Stage 6 | **Boot Kext Collection** (bstc) | SHA2-384 | System kexts loaded at boot |
| Stage 7 | **System Kext Collection** (isys/csys) | SHA2-384 | Immutable and auxiliary system kexts |
| Stage 8 | **Cryptexes** (excl/exic/extc) | SHA2-384 | ExclaveOS, OS, and App cryptexes |

### Boot Breadcrumbs (Stage Two Sequence)

The boot breadcrumbs reveal the exact iBoot firmware loading order:

1. `siof` — System I/O Firmware
2. `pmpf` — Power Management Platform Firmware
3. `sm3f` — Storage Manager 3 Firmware
4. `dtre` — Device Tree
5. `ibdt` — iBoot Data
6. `isys` — Immutable System (kext collection)
7. `csys` — mutable/Codeless System kexts
8. `bstc` — Boot Static Trust Cache
9. `trst` — Trust Cache
10. `krnl` — Kernel (XNU)
11. `rtrx`/`trxm` — TXM (Trust eXecution Monitor) / runtime exclave
12. `rxcl`/`excl` — ExclaveOS
13. `rspt`/`sptm` — SPTM (Secure Page Table Monitor)
14. `exic` — Exclave Init Cache
15. `extc` — External Trust Cache

### Coprocessor Firmware (also verified via Image4)

| Tag | Component | Description |
|-----|-----------|-------------|
| `aopf` | AOP Firmware | Always-On Processor |
| `anef` | ANE Firmware | Apple Neural Engine |
| `avef` | AVE Firmware | Video Encoder |
| `ispf` | ISP Firmware | Image Signal Processor |
| `dcpf` | DCP Firmware | Display Coprocessor |
| `dcp2` | DCP2 Firmware | Secondary Display Coprocessor |
| `gfxf` | GFX Firmware | GPU firmware |
| `gf1f` | GFX1 Firmware | GPU firmware (secondary) |
| `mtpf` | MTP Firmware | Multi-Touch Processor |
| `ansf` | ANS Firmware | Apple NVMe Storage |

---

## 2. Boot Manifest Hash

```
boot-manifest-hash = 1ecd69c19406d7e3ffc6edce25ad1d9dcb819ddc80d39e2c3d1c85d34e5c4adfb05ce85e75f40c6717de185ee5c96154
```

- **Algorithm:** SHA2-384 (48 bytes)
- **Location:** Preboot volume at `/System/Volumes/Preboot/BEDC40F3-4251-408A-85F0-198BC93BBDED/boot/1ECD69C1.../`
- This hash is the root of the Image4 verification chain — all boot objects must match manifests signed with this hash

### Boot Nonce

```
boot-nonce = 63bf7d2bb6247325
```

- 8-byte anti-replay nonce
- Managed by SEP, prevents replay of old boot manifests
- Changed on each restore/update cycle

---

## 3. Secure Boot Hashes

All verified boot objects share one of two manifest hashes:

**Primary manifest** (matches boot-manifest-hash):
```
1ecd69c19406d7e3ffc6edce25ad1d9dcb819ddc80d39e2c3d1c85d34e5c4adfb05ce85e75f40c6717de185ee5c96154
```
Objects: ibot, ibdt, krnl, dtre, bstc, trst, isys, csys, sptm, trxm, excl, exic, extc, siof, pmpf, sm3f, anef, avef, aopf, ispf, dcp2, gfxf, gf1f, mtpf

**Secondary manifest** (SFR/Recovery):
```
f231d4dfde9f3d4f51fcf5e6fc754e6178fd634b0a43e80d8e0412604372b62f8770ecf1f46159b2e85fbf73b24d4ec8
```
Objects: logo, dcpf, ibd1, ansf
Also matches: `sidp-rom-manifest-hash`, `sfr-manifest-hash`

**LocalPolicy hash:**
```
lpol = 4f21bf6c05f3a44c9ee3bbc8e1fc337ec8fdc3ccb5cc0dc3e365ea2f62b9d6f2d5034c1f794aae83953f86d001817404
```

---

## 4. SIP and Authenticated Root Status

```
System Integrity Protection status: enabled
Authenticated Root status: enabled
```

- **Full Security** boot mode (certificate-production-status = 1, effective-security-mode-ap = 1)
- Production certificate (production-cert = 1, development-cert = 0)
- Debug disabled (debug-enabled = 0)
- External boot disabled (external-boot = 0)
- Non-apple-or-untrusted-code = 1 (third-party kexts allowed via reduced security, but not loaded here)

### System Volume Authentication

```
root-snapshot-name = com.apple.os.update-9D92AAB661B13088B712B1C1BBF9C90C46B6DBE9FAD51890DD7E7A203B59E83F
```

The system volume is sealed with a cryptographic snapshot. The `system-volume-auth-blob` contains the volume's authentication ticket binding the APFS snapshot hash to the Image4 boot chain.

---

## 5. SEP Attestation State

### SEP Status

| Property | Value |
|----------|-------|
| sep-booted | Yes |
| effective-production-status-sep | 1 (production) |
| effective-security-mode-sep | 1 (full security) |
| HasXART | Yes |
| SEPCameraDisable | No |
| IOMatchedAtBoot | Yes |

### SEP Endpoints (12 active)

| Endpoint | Function |
|----------|----------|
| `sep-endpoint,cntl` | SEP Control |
| `sep-endpoint,hibe` | SEP Hibernation (SEPHibernation.kext) |
| `sep-endpoint,stac` | Secure Token / Authentication |
| `sep-endpoint,xars` | xART Service (anti-replay tickets) |
| `sep-endpoint,xarm` | xART Manager |
| `sep-endpoint,pnon` | Persistent Nonce |
| `sep-endpoint,hdcp` | HDCP key management |
| `sep-endpoint,sbio` | Secure Biometrics (Touch ID) |
| `sep-endpoint,skdl` | Secure Key Deletion |
| `sep-endpoint,sse` | Secure Storage Engine |
| `sep-endpoint,scrd` | Secure Credential |
| `sep-endpoint,sks` | Secure Key Store |

### NVMe-SEP Integration
- `NVMeSEPNotifier` is registered, binding NVMe storage encryption to SEP
- xART (anti-replay token) service is active — prevents rollback of SEP-protected data

---

## 6. Cryptex Status

### Active Cryptexes

| Cryptex | Path | Purpose |
|---------|------|---------|
| OS | `/System/Cryptexes/OS` -> Preboot | System software updates |
| App | `/System/Cryptexes/App` -> Preboot | App-layer updates |
| ExclaveOS | `/System/Cryptexes/ExclaveOS` -> Preboot | ExclaveOS/ExclaveKit runtime |

### ExclaveOS Cryptex Structure
```
ExclaveOS/System/ExclaveKit/
  System/
  usr/
```

The ExclaveOS cryptex contains the ExclaveKit runtime — this is the userspace component of Apple's exclave (secure enclave coprocessor) framework. It is verified via the `excl` and `exic` boot hashes.

### Cryptex Integrity
- All three cryptexes are symlinks from `/System/Cryptexes/` to `/System/Volumes/Preboot/Cryptexes/`
- Verified via Image4 manifests (excl, exic, extc hashes in secure-boot-hashes)
- `cryptexctl` is not available on this system (not installed or not in PATH)
- An `Incoming` directory exists at `/System/Volumes/Preboot/Cryptexes/Incoming` — staging area for updates

---

## 7. Local Signing Policy

### Image4 Properties

| Property | Value | Meaning |
|----------|-------|---------|
| image4-supported | (present) | Image4 verification active |
| image4-cert-type | 0x00000000 | Production certificate |
| certificate-security-mode | 0x01 | Full security |
| certificate-production-status | 0x01 | Production |
| security-domain | 0x01 | Domain 1 (standard) |

### Device Identity

| Property | Value |
|----------|-------|
| chip-id | 0x00008140 (t8140 / A18 Pro) |
| board-id | 0x00000064 (100 decimal) |
| unique-chip-id | 0x001a350a220b001c |

### Boot Policy

- `bputil -d` and `bputil -l` both require root access (SIP-blocked for unprivileged users)
- The LocalPolicy (lpol) has its own unique hash, separate from the boot manifest
- LocalPolicy is signed by SEP and binds the boot policy to this specific device's unique chip ID

### Allowed Boot Arguments
```
trace, trace_wake, kperf, -x, -v, trm_enabled, trace_typefilter, nox86exec
```

These are the only boot-args permitted under Full Security. Notably:
- No `amfi_get_out_of_my_way` — AMFI enforcement cannot be bypassed
- No `cs_enforcement_disable` — code signing cannot be disabled
- `kperf` allowed — performance counters accessible (research useful)
- `-v` allowed — verbose boot available

---

## 8. Apple Fabric / Secure Element Status

### Apple Fabric
- No `AppleFabric` entries found in IORegistry
- No `JCOP` (Java Card OpenPlatform) Secure Element detected
- The MacBook Neo does not appear to have a discrete Secure Element (SE) — the A18 Pro's integrated SEP serves this role

### SecureROM
- `sidp-rom-manifest-hash` confirms SecureROM's Image4 manifest is present
- SecureROM hash matches the SFR (System Firmware Recovery) manifest hash — both are part of the immutable boot chain

### Hardware Security Fuses

| Property | Value | Meaning |
|----------|-------|---------|
| gid-aes-key | 1 | Group ID AES key present (shared across chip family) |
| uid-aes-key | 1 | Unique ID AES key present (per-device) |
| esdm-fuses | 0 | No ESDM (Engineering Secure Disable Mode) fuses blown |
| security-downgradable | 1 | Firmware downgrade is possible (within signed window) |

---

## 9. Disk Partition Layout

```
disk0 (500.3 GB internal):
  disk0s1 — Apple_APFS_ISC (576.7 MB) — iBoot System Container
  disk0s2 — Apple_APFS (494.3 GB) — Main system container
  disk0s3 — Apple_APFS_Recovery (5.4 GB) — System Recovery

Main container (disk3):
  disk3s1  — Macintosh HD (12.5 GB, sealed snapshot)
  disk3s2  — Preboot (8.7 GB)
  disk3s3  — Recovery (1.6 GB)
  disk3s5  — Data (34.5 GB)
  disk3s6  — VM (1.1 GB)
```

### ISC (iBoot System Container)
- 576.7 MB dedicated partition (disk0s1)
- Only 4.1% used (23.5 MB) — contains iBoot firmware and boot policies
- Separate APFS container isolated from user data

---

## 10. Kernel Collection

```
Boot KC path: /System/Volumes/Preboot/BEDC40F3-4251-408A-85F0-198BC93BBDED/boot/<manifest-hash>/System/Library/Caches/com.apple.kernelcaches/kernelcache
Boot KC UUID: 2F37C30D-6B71-BB9D-82CB-FA94C7F2EBE3
```

Notable kexts in the boot collection:
- `AppleT8140.kext` — A18 Pro platform driver
- `AppleMobileFileIntegrity.kext` (AMFI) — code signing enforcement
- `AppleSEPManager.kext` — SEP communication
- `AppleSystemPolicy.kext` — system policy enforcement
- `AppleNVMeController.kext` — storage (SEP-bound encryption)

---

## 11. Attestation Services

### DeviceCheck / App Attest
- `DeviceCheck.framework` — present at `/System/Library/Frameworks/DeviceCheck.framework`
- `DeviceCheckInternal.framework` — present (includes `devicecheckd` daemon, 228KB)
- `AppAttestInternal.framework` — present at `/System/Library/PrivateFrameworks/AppAttestInternal.framework`

### secd (Security Daemon) Entitlements
Key entitlements include:
- `allow-obliterate-device` — can trigger device wipe
- `com.apple.accounts.appleaccount.fullaccess` — Apple account access
- `com.apple.authkit.client.private` — AuthKit private API access
- `com.apple.developer.device-information.user-assigned-device-name` — device identity

---

## 12. What's Verifiable vs. What Requires SIP Disable

### Accessible WITH SIP enabled (current state):
- All IORegistry properties (boot hashes, SEP status, device tree)
- System Integrity Protection and Authenticated Root status
- Kernel collection inspection via `kmutil inspect`
- Disk layout and cryptex symlinks
- Codesign entitlement extraction
- Boot breadcrumbs and firmware version
- Attestation framework presence

### Requires root (but not SIP disable):
- `bputil -d` / `bputil -l` — boot policy details
- `cryptexctl` operations

### Requires SIP disable (1TR/recoveryOS):
- Modifying boot policy (bputil changes)
- Loading custom kernel extensions
- Modifying AMFI policy
- Changing authenticated root status
- Accessing raw kernel memory
- Modifying LocalPolicy
- Reading full Image4 manifests from raw storage

### Requires hardware access:
- Reading SecureROM contents
- Dumping SEP firmware
- Extracting UID/GID keys
- JTAG/SWD debug access (if available)

---

## 13. Security Implications for A18 Pro

### Unique A18 Pro Characteristics

1. **SPTM replaces PPL**: The A18 Pro uses Secure Page Table Monitor instead of the older Page Protection Layer. SPTM runs as a separate firmware object (`sptm` in boot chain) rather than being part of XNU. This is a more robust isolation model — attacking page tables now requires compromising a separate verified firmware.

2. **TXM (Trust eXecution Monitor)**: `trxm` appears in the boot chain — this is the A18 Pro's hardware-backed trust execution environment, separate from both SPTM and SEP.

3. **ExclaveOS is boot-verified**: The exclave runtime (`excl`, `exic`) is verified as part of the boot chain, not loaded dynamically. This means exclave services cannot be tampered with post-boot.

4. **12 SEP endpoints**: Extensive SEP service surface including Secure Key Store (`sks`), Secure Storage Engine (`sse`), and Secure Credential (`scrd`). Each endpoint is a potential attack surface for SEP communication.

5. **Anti-replay (xART)**: Active anti-replay token service prevents rollback attacks on SEP-protected data. The `HasXART = Yes` and dedicated xART manager/service endpoints confirm this.

6. **NVMe-SEP binding**: Storage encryption is bound to SEP via `NVMeSEPNotifier`, meaning data-at-rest protection depends on SEP integrity.

7. **Same silicon as iPhone 16 Pro**: All boot chain components (SecureROM, SEP, SPTM, TXM) are identical silicon to iPhone 16 Pro. A boot chain vulnerability found on MacBook Neo would likely affect iPhone 16 Pro and vice versa.

### Attack Surface Assessment

- **Highest value**: SPTM firmware — if compromised, attacker gains page table control
- **Most accessible**: Coprocessor firmware (ANE, ISP, DCP, AVE) — all loaded via Image4 but run on coprocessors with DMA access
- **Novel surface**: TXM (trxm) — new trust execution model, less audited than legacy PPL
- **Persistence angle**: LocalPolicy (lpol) — SEP-signed, but if SEP is compromised, boot policy can be modified
- **Remote surface**: None of the boot chain is remotely attackable — all verification happens locally in hardware
