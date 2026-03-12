# SIP (System Integrity Protection) Configuration — MacBook Neo A18 Pro

**Date:** 2026-03-12
**Target:** Mac17,5 (A18 Pro / t8140), macOS 26.3.2 Tahoe (25D2140)
**Firmware:** iBoot-13822.81.10

---

## 1. SIP Status Summary

| Property | Value |
|---|---|
| SIP | **Enabled** |
| Secure Boot | **Full Security** |
| Authenticated Root | **Enabled** |
| Signed System Volume (SSV) | **Enabled / Sealed** |
| Kernel CTRR | **Enabled** |
| Boot Arguments Filtering | **Enabled** |
| FileVault | **Yes** |
| Allow All Kernel Extensions | **No** |
| MDM Privileged Ops (User) | **No** |
| MDM Privileged Ops (DEP) | **No** |
| Configuration Profiles | **None installed** |
| System Extensions | **0 loaded** |
| Boot Arguments | **(empty)** |

**Assessment:** This is the most restrictive stock configuration possible. Every protection is at its default maximum.

---

## 2. CSR Flags

NVRAM `csr-active-config` variable is **not set**, which means all CSR flags are at their default (all protections enabled). When the variable is absent, the system treats it as `0x0` — full protection.

The full set of CSR flags that are **active** (enforced):

| Flag | Bit | Status | Effect |
|---|---|---|---|
| CSR_ALLOW_UNTRUSTED_KEXTS | 0x1 | **Blocked** | Cannot load unsigned kexts |
| CSR_ALLOW_UNRESTRICTED_FS | 0x2 | **Blocked** | Cannot write to SIP-protected paths |
| CSR_ALLOW_TASK_FOR_PID | 0x4 | **Blocked** | Cannot task_for_pid() protected processes |
| CSR_ALLOW_KERNEL_DEBUGGER | 0x8 | **Blocked** | Cannot attach kernel debugger |
| CSR_ALLOW_APPLE_INTERNAL | 0x10 | **Blocked** | Not an Apple internal build |
| CSR_ALLOW_UNRESTRICTED_DTRACE | 0x20 | **Blocked** | Cannot dtrace restricted processes |
| CSR_ALLOW_UNRESTRICTED_NVRAM | 0x40 | **Blocked** | Cannot modify security NVRAM vars |
| CSR_ALLOW_DEVICE_CONFIGURATION | 0x80 | **Blocked** | Cannot reconfigure device security |
| CSR_ALLOW_ANY_RECOVERY_OS | 0x100 | **Blocked** | Cannot boot unsigned recovery |
| CSR_ALLOW_UNAPPROVED_KEXTS | 0x200 | **Blocked** | Cannot load user-unapproved kexts |
| CSR_ALLOW_EXECUTABLE_POLICY_OVERRIDE | 0x400 | **Blocked** | Cannot override executable policy |
| CSR_ALLOW_UNAUTHENTICATED_ROOT | 0x800 | **Blocked** | Cannot boot from unsealed root |

---

## 3. Signed System Volume (SSV) and Authenticated Root

### Root Mount
```
/dev/disk3s1s1 on / (apfs, sealed, local, read-only, journaled)
```

Key observations:
- The root volume is mounted from a **snapshot** (`disk3s1s1` — the `s1` suffix indicates snapshot mount)
- It is **sealed** — cryptographic hash tree verified at boot
- It is **read-only** — no writes possible even with root access
- Snapshot name: `com.apple.os.update-9D92AAB...` (system update snapshot)

### Volume Group Structure
```
Container disk3 (BC8CEF46-501F-402B-88EA-63BE5FD1488A)
  Volume Group BEDC40F3-4251-408A-85F0-198BC93BBDED
    disk3s1 (System) — "Macintosh HD" — 12.5 GB — sealed, read-only
    disk3s5 (Data)   — "Data"         — 34.5 GB — writable
```

The system volume (12.5 GB) is cryptographically sealed. The data volume (34.5 GB) is writable and where user/app data lives.

**Note:** There are 3 APFS containers total — disk1 (4 volumes, no groups), disk2 (2 volumes, no groups), disk3 (the boot group). The additional containers likely correspond to Preboot/Recovery and possibly the internal storage partitioning unique to this hardware.

---

## 4. What SIP Protects

### Protected Paths (from rootless.conf — 106 entries, 20 wildcard)

**Fully protected (no process exceptions):**
- `/System` (entire system volume)
- `/bin`, `/sbin`, `/usr` (core Unix binaries)
- `/Applications/Safari.app`
- `/Library/Apple`
- `/Library/Frameworks/iTunesLibrary.framework`

**Protected with process exceptions (labeled processes can write):**

| Exception Label | Protected Path | Implication |
|---|---|---|
| `KernelExtensionManagement` | `/Library/KernelCollections`, `/Library/StagedExtensions`, `/Library/StagedDriverExtensions`, `/Library/GPUBundles` | Only `syspolicyd` / `kernelmanagerd` can manage kexts |
| `MobileAsset` | `/System/Library/Assets*`, `/System/Library/PreinstalledAssets*` | Only `mobileassetd` can update assets |
| `SoftwareUpdate` | `/Library/Updates` | Only software update can stage updates |
| `CoreAnalytics` | `/Library/CoreAnalytics` | Analytics data protected |
| `ConfigurationProfilesPrivate` | `/private/var/db/ConfigurationProfiles/Settings` | Profile storage protected |
| `SystemPolicyConfiguration` | `/private/var/db/SystemPolicyConfiguration` | Gatekeeper DB protected |
| `MobileStorageMounter` | `/System/Developer`, `/System/Volumes/FieldService*` | Developer disk images |
| `apfs_boot_mount` | `/System/Volumes/Data`, `/System/Volumes/VM`, `/System/Volumes/Update`, etc. | Boot-time mount points |
| `early_boot_mount` | `/System/Volumes/Preboot`, `/System/Volumes/xarts` | Early boot volumes |
| `oahd` | `/private/var/db/oah` | Rosetta 2 translation cache |
| `dyld` | `(template) /private/var/db/dyld` | dyld shared cache |
| `cvms` | `/private/var/db/CVMS` | Metal shader cache |

**Wildcard exceptions (marked with `*`):**
These paths have *relaxed* SIP — any root process can write to them:
- `/System/Library/Caches`
- `/System/Library/Extensions` (writing, but not loading unsigned)
- `/System/Library/Speech`
- `/Users`
- `/usr/local`
- `/usr/share/man`, `/usr/share/snmp`
- `/usr/libexec/cups`
- `/private/var/folders`

### File-Level Protection
Binaries carry the `restricted` flag:
```
-rwxr-xr-x  1 root  wheel  restricted,compressed 154624 Mar  7 01:55 /bin/ls
```

Kernel extensions carry the `restricted` flag:
```
drwxr-xr-x@ 3 root  wheel  restricted  96 Mar  7 01:55 AFKACIPCKext.kext
```

The `com.apple.rootless` xattr is present on `/System/Library/Extensions/System.kext`.

---

## 5. Code Signing Enforcement

| Sysctl | Value | Meaning |
|---|---|---|
| `vm.cs_system_enforcement` | **1** | System-level code signing enforced |
| `vm.cs_process_enforcement` | **0** | Per-process enforcement (handled by AMFI) |
| `vm.cs_force_kill` | **0** | Don't kill on invalid signature (normal) |
| `vm.cs_force_hard` | **0** | Don't hard-fail (normal) |
| `vm.cs_library_validation` | **0** | Library validation not globally forced (per-process via entitlements) |
| `vm.cs_defer_to_csm` | **0** | No defers to code signing monitor |
| `vm.cs_defer_to_csm_not` | **690,062** | 690K decisions made without CSM deferral |
| `vm.cs_blob_count` | **1,003** | Active code signature blobs |
| `vm.cs_blob_size` | **~38 MB** | Total code signature data in memory |
| `vm.cs_debug` | **0** | No debug mode |

**Note:** The legacy `kern.cs_enforcement` / `kern.cs_force_kill` / `kern.cs_force_hard` sysctls do **not exist** on this platform. They have been replaced by the `vm.cs_*` equivalents. This is consistent with newer Apple Silicon kernels moving code signing enforcement into the VM subsystem.

---

## 6. Kernel Extension / System Extension Policy

### Loaded Kexts
- **253 kernel extensions loaded** (including KPI stubs)
- Kernel version: 25.3.0
- All kexts are Apple-signed, loaded from the sealed system volume
- No third-party kexts

### System Extensions
- **0 system extensions** installed
- This is a clean system with no third-party drivers

### Boot Security
- **Kernel CTRR: Enabled** — Configurable Text Read-only Region. Hardware-enforced kernel code integrity on Apple Silicon. The kernel text segment is locked read-only by the hardware after boot. Kernel code patching is physically impossible.
- **Boot Arguments Filtering: Enabled** — Even in recovery, only allowed boot-args can be set.

---

## 7. Security Implications for A18 Pro Research

### What SIP Blocks (research constraints)
1. **No kernel debugging** — Cannot attach lldb to kernel, cannot use KDK
2. **No dtrace on restricted processes** — Cannot trace system daemons marked `restricted` (most Apple daemons)
3. **No task_for_pid on protected processes** — Cannot inspect memory of system processes
4. **No unsigned kext loading** — Cannot load custom kernel drivers
5. **No filesystem writes** to `/System`, `/usr`, `/bin`, `/sbin`
6. **No NVRAM modification** of security variables
7. **Sealed root volume** — Cannot modify any system binary, library, or framework

### What SIP Does NOT Block (available attack surface)
1. **User-space process analysis** — Can debug/trace own processes and non-restricted third-party processes
2. **IOKit UserClient access** — The 240 unprotected UserClients are accessible from user-space without SIP bypass
3. **Mach port manipulation** — Can send messages to exposed Mach services
4. **Network services** — Can interact with all network-facing services
5. **DriverKit extensions** — Run in user-space, debuggable
6. **`/usr/local`** — Writable by root (wildcard exception in rootless.conf)
7. **`/Library`** (most of it) — Not SIP-protected except specific subdirectories
8. **User-space daemons without `restricted` flag** — Can be dtrace'd
9. **Hardware MMIO** — IOKit mappings from UserClients bypass SIP (it's a software protection)
10. **Apple Intelligence services** — New, running in user-space, likely many not marked restricted yet

### A18 Pro Specific Observations
1. **Kernel CTRR is hardware-enforced** — This is not just a software lock. The A18 Pro's memory controller physically prevents writes to kernel text regions after boot. This is identical to iPhone 16 Pro behavior.
2. **No T2 chip** — Unlike Intel Macs, there is no separate Bridge OS / T2. The `SPiBridgeDataType` reports the main SoC itself (Mac17,5). Security policy is enforced by the Secure Enclave Processor (SEP) on the same die.
3. **iBoot firmware version 13822.81.10** — This is the A18-family iBoot. The boot chain is: ROM -> iBoot -> kernel, all verified by the SEP.
4. **Three APFS containers** — Slightly unusual. Typical Macs have one or two. The third may relate to the A18's internal storage controller partitioning or a diagnostic/recovery partition specific to this first-gen A-series Mac.
5. **`/usr/bin` does not exist** — Binaries are in `/bin` (unified). The `/usr/bin` -> `/bin` merge appears complete on this platform, which is a change from earlier macOS versions.

### Key Research Vectors Despite SIP
Given full SIP enforcement, the most productive research paths are:
1. **IOKit UserClient fuzzing** from user-space (240 unprotected interfaces)
2. **Mach service enumeration** and message fuzzing
3. **Apple Intelligence daemon analysis** (new attack surface, user-space)
4. **MediaTek MT7932 driver analysis** via DriverKit (user-space)
5. **DART/IOMMU configuration analysis** via IORegistry (read-only but informative)
6. **Entitlement analysis** of running processes to find privilege boundaries

---

## 8. Raw Command Outputs

### csrutil status
```
System Integrity Protection status: enabled.
```

### system_profiler SPiBridgeDataType
```
Controller:
  Model Identifier: Mac17,5
  Firmware Version: iBoot-13822.81.10
  Boot UUID: BFDBCADD-5A5F-4E75-812B-FDCB3851B27D
  Boot Policy:
    Secure Boot: Full Security
    System Integrity Protection: Enabled
    Signed System Volume: Enabled
    Kernel CTRR: Enabled
    Boot Arguments Filtering: Enabled
    Allow All Kernel Extensions: No
    User Approved Privileged MDM Operations: No
    DEP Approved Privileged MDM Operations: No
```

### mount (root)
```
/dev/disk3s1s1 on / (apfs, sealed, local, read-only, journaled)
```

### Boot arguments
```
kern.bootargs: (empty)
kern.osversion: 25D2140
kern.osproductversion: 26.3.2
```
