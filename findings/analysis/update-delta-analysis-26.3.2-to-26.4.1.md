# macOS Update Delta Analysis: 26.3.2 (25D2140) -> 26.4.1 (25E253)

**Date:** 2026-04-14
**Machine:** MacBook Neo (Mac17,5), Apple A18 Pro (t8140)
**Baseline Before:** baseline-20260414_164246 (26.3.2)
**Baseline After:** baseline-26.4.1-20260414_194030 (26.4.1)

---

## Executive Summary

macOS 26.4.1 is a **major point release** with changes across all 12 baseline categories. The firmware version jumped from 13822.81.10 to 18000.101.7 (new firmware train). The kernel moved from xnu-12377.91.3 to xnu-12377.101.15. All security-relevant subsystems were rebuilt, including the MT7932 Bluetooth/WiFi stack, AMFI, sandbox, and IOKit drivers.

**Impact on our 44 verified vulnerabilities:** Multiple findings may be affected. Key binaries for V-001 (BT DEXT), V-003 (IOAESAccelerator), V-036 (networksetup), and the entire Apple Intelligence stack were rebuilt. Re-verification is required.

---

## 1. Firmware & Boot Chain

| Component | Before | After | Delta |
|-----------|--------|-------|-------|
| System Firmware (iBoot) | 13822.81.10 | 18000.101.7 | **New firmware train** (~4200 version jump) |
| Kernel (XNU) | xnu-12377.91.3~2 | xnu-12377.101.15~1 | Point release |
| Darwin | 25.3.0 | 25.4.0 | Minor bump |
| USB-C PD Controller | rid0=009930000e00 | rid0=000231000e00 | **Significant change** |
| ISP Firmware | 5.311 (Feb 2 2026) | 5.405 (Mar 31 2026) | New build |
| MTP Firmware | 5330.61.16~30 | 5340.61.4~151 | **New train** (5330->5340) |
| NVMe Firmware | 2914.80 | 2973.100 | Updated |
| GPU Firmware (AGX) | 345.20.4 | 350.38 | **New train** |

**Security Note:** The 13822->18000 iBoot jump is a generation change, not an incremental patch. This suggests substantial boot chain and possibly TXM/SPTM changes. The USB-C controller firmware change is also notable.

---

## 2. MediaTek MT7932 WiFi/BT Stack (V-001, V-004)

### Bluetooth
| Component | Before | After |
|-----------|--------|-------|
| BT Firmware | MT7932B1_OS_TypeB_0.1.**129**.0 | MT7932B1_OS_TypeB_0.1.**133**.0 |
| BT Firmware Size | 611,616 bytes | 611,680 bytes (+64) |
| BT Firmware Build | 260112 (Jan 12) | 260128 (Jan 28) |
| AppleCentauriAlpha.dext | hash changed | rebuilt |
| AppleCentauriBeta.dext | hash changed | rebuilt |
| AppleCentauriControl.dext | hash changed | rebuilt |

### WiFi
| Component | Before | After |
|-----------|--------|-------|
| WiFi Driver | AppleSunriseWLAN_driverkit-**290.14** | AppleSunriseWLAN_driverkit-**300.22** |
| WiFi Driver Build | Mar 6 2026 | Apr 5 2026 |
| WiFi Firmware | Sunrise_mt7932_FW_**4.20**20260112 | Sunrise_mt7932_FW_**4.10**20260209 |
| All IZUBA firmware blobs | hashes changed | rebuilt |
| AppleSunrise kext | size 0x3cfd -> 0x3dfd (+256 bytes) | rebuilt |

**Security Notes:**
- BT firmware version bump 129->133 may address V-001 SendImage crash and V-004 firmware validation bypass
- **WiFi firmware version appears to have gone DOWN** (4.20 -> 4.10) with a newer build date — likely a branch switch, not a rollback
- WiFi driver major version bump (290 -> 300) is a new train — may fix the spontaneous WLAN DEXT crashes we observed
- **ACTION: Re-extract MT7932 BT firmware binary, check if `jtag_detect_enable` and `test-driver` entitlement persist**
- **ACTION: Re-test V-001 BT DEXT crash vectors (static analysis only — do NOT actively probe)**

---

## 3. IOKit Kext Changes Affecting Known Vulns

### AppleS8000AES (V-003: IOAESAccelerator Kernel Hang)
- Binary size: 0x1a29 -> **0x1a51** (+40 bytes)
- UUID changed (recompiled)
- **+40 bytes could be a fix for the uninterruptible hang on selector 2**
- **ACTION: Re-verify V-003 — check if service still opens unprivileged, test --check mode**

### AppleMobileFileIntegrity (V-002: TXM Kernel Panic)
- Version: unchanged (1.0.5)
- Binary size: 0x1e8ca -> **0x1e1a2** (-1,832 bytes — got smaller)
- **AMFI binary shrunk — code was removed or refactored**
- **NOTE: DO NOT re-test actively. TXM sel 16 remains on the blocklist.**

### Sandbox Kext
- Version: unchanged (300.0)
- Binary size: 0x2929f -> **0x295ed** (+846 bytes — grew)
- **Sandbox enforcement code grew — possible new rules or checks**

### EndpointSecurity Kext
- Binary size: 0xd9eb -> **0xe36d** (+2,434 bytes — significant growth)

### IOUSBHostFamily
- Binary size: 0x13c40 -> **0x15098** (+5,208 bytes — significant USB code addition)

### IOSurface
- Version: 393.3.2 -> 393.5.7

### IOBluetoothFamily
- Binary size: 0xec35 -> **0xebe0** (-85 bytes — slightly smaller)

---

## 4. Major Kext Version Bumps

| Kext | Before | After | Significance |
|------|--------|-------|-------------|
| AGXG17P (GPU) | 345.20.4 | 350.38 | New GPU train |
| IOGPUFamily | 129.3.2 | 130.13 | Major version |
| IOGraphicsFamily | 599 | 600 | Major version |
| AppleAVD (video decode) | 908 | 960 | Major jump |
| AppleProResHW | 526.5 | 575 | Major jump |
| AppleH16ANEInterface | 9.300.0 | **9.511.3** | Major ANE update |
| AppleT8140ANEHAL | 9.300.3 | **9.511.3** | ANE HAL update |
| AppleH16CameraInterface | 5.311 | 5.405 | Camera update |
| filesystems.apfs | 2632.80.1 | **2811.101.1** | Major APFS update |
| IOAudioFamily | 700.2 | 740.1 | Major audio update |
| AppleMultitouchDriver | 9430.5 | 9440.9 | Input driver |
| AppleAOPAudio | 500.14 | 540.1 | New AOP train |

---

## 5. Sandbox Profile Changes

### New Profiles (9 added)
| Profile | Attack Surface Notes |
|---------|---------------------|
| `com.apple.icloudwebd.sb` | New iCloud web daemon |
| `com.apple.peopled.sb` | Contacts daemon now sandboxed |
| `com.apple.remotemanagement.ManagedPreferencesSubscriber.sb` | New MDM surface |
| `com.apple.remotemanagement.MigrationSubscriber.sb` | New MDM surface |
| `com.apple.ScreenTimeSettingsAgent.sb` | ScreenTime agent sandboxed |
| `com.apple.searchdiagnose.sb` | Search diagnostics |
| `com.apple.siriappintents.siriappintentsd.sb` | New Siri subsystem |
| `com.apple.speechmaintenanced.sb` | Speech maintenance |
| `com.apple.AppSSODaemon.preboot.sb` | SSO auth preboot variant |

### Critical system.sb Changes
1. **NEW Mach service exposed:** `com.apple.securityd.general` added to global sandbox — sandboxed apps can now reach this service
2. **NEW kernel MIG routines allowed:** `mach_vm_reallocate` / `vm_reallocate` — new kernel attack surface for libmalloc
3. **iOSSupport library path added:** `/System/iOSSupport/usr/lib` now accessible

### Changed Security-Critical Profiles
All Apple Intelligence sandbox profiles changed hashes:
- `intelligencecontextd`, `intelligenceflowd`, `intelligentroutingd`
- `generativeexperiencesd`, `ModelCatalogAgent`, `siriinferenced`

Also changed: `secd`, `cfprefsd`, `applekeystored`, `container.sb`, `application.sb`, `system.sb`, `frameworks.sb`, `uarpd`

**ACTION: Check if UARP V-008 deny-default still commented out in new uarpd.sb**

---

## 6. New Daemons and Services

### New LaunchDaemons
| Service | Notes |
|---------|-------|
| `com.apple.LocalAuthentication.userauthd` | **NEW auth daemon — high-value target** |
| `com.apple.DumpPanicRecoveryOS` | Panic dump in RecoveryOS |
| `com.apple.storagede.helper` | Storage daemon helper |

### New LaunchAgents
| Service | Notes |
|---------|-------|
| `com.apple.icloudwebd` | iCloud web service |
| `com.apple.mdworker.application` | Spotlight worker variant |
| `com.apple.ScreenTimeSettingsAgent` | ScreenTime settings |
| `com.apple.toolkitd` | New toolkit daemon |

### Removed Services
| Service | Notes |
|---------|-------|
| `com.apple.aonsensed` | **Always-on sensor daemon REMOVED** — check if merged elsewhere |
| `com.apple.ODSAgent` | Open Directory agent removed |

---

## 7. System Binary Changes

### New Binary
- **`/usr/bin/archiveutil`** — New binary, needs entitlement/functionality audit

### Key Binaries Rebuilt (affecting known vulns)
| Binary | Vuln Reference |
|--------|---------------|
| `/usr/sbin/networksetup` | V-036 confused deputy — **REBUILT** |
| `/usr/sbin/scutil` | V-036 validation tool — rebuilt |
| `/usr/libexec/amfid` | V-002 AMFI daemon — rebuilt |
| `/usr/libexec/configd` | Network config — rebuilt |
| `/usr/libexec/sandboxd` | Sandbox enforcement — rebuilt |
| `/usr/libexec/uarpd` | V-008 UARP — rebuilt |
| `/usr/libexec/uarpassetmanagerd` | V-008 UARP — rebuilt |

---

## 8. Dyld Shared Cache Restructuring

**Major hardening change:** The shared cache split from 3 monolithic slices into 13 typed segments:
- `.dylddata` — mutable data (separate mapping)
- `.dyldreadonly` — read-only data (R-- protection)
- `.dyldlinkedit` — linkedit metadata

**Security Impact:** This enables tighter W^X enforcement at the cache level — separating code, read-only data, and mutable data into distinct VM mappings. The base cache file shrank from 2.68GB to 573KB (now just a header).

### Framework Changes
- **CoreADI REMOVED** — Apple device identity/attestation framework disappeared
- **CoreKE** (key exchange) — changed
- **CoreLSKD** (secure key deposit) — changed
- **RemotePairingDevice** — changed
- **Hydra** (AI/ML pipeline) — changed

---

## 9. Vulnerability Re-Verification Priority Matrix

### MUST RE-TEST (binary changes directly affect finding)
| Vuln | Finding | Change | Priority |
|------|---------|--------|----------|
| V-003 | IOAESAccelerator hang | +40 bytes in kext binary | **HIGH** — may be patched |
| V-001 | BT DEXT kernel panic | BT firmware 129->133, all DEXTs rebuilt | **HIGH** — static analysis only |
| V-036 | networksetup confused deputy | networksetup binary rebuilt | **HIGH** — re-test all 7 vectors |
| V-006 | AI preference injection | All Intelligence sandboxes changed | **HIGH** — check if prefs still injectable |
| V-008 | UARP sandbox gaps | uarpd.sb hash changed, binaries rebuilt | **MEDIUM** — check deny-default |
| V-042 | sandbox.audio_active | Sandbox kext grew +846 bytes | **MEDIUM** — re-verify sysctl writable |

### SHOULD CHECK (ecosystem changes may affect)
| Vuln | Finding | Change |
|------|---------|--------|
| V-004 | MT7932 firmware validation | WiFi/BT firmware updated |
| V-041 | vm.panic_ws_crash chain | Kernel updated |
| V-043 | ASLR toggle_address_reuse | Kernel updated |
| V-044 | iCloud prevent_materialization | Kernel updated |
| V-024 | ANE crash cascade | ANE jumped 9.300->9.511 |
| V-038 | Device fingerprint | May have new data points |

### NEW ATTACK SURFACE TO INVESTIGATE
1. **`com.apple.securityd.general`** Mach service now in system.sb — what does it do?
2. **`mach_vm_reallocate`/`vm_reallocate`** new kernel MIG routines
3. **`LocalAuthentication.userauthd`** new auth daemon
4. **`/usr/bin/archiveutil`** new binary
5. **ANE load balancer (H1xANELoadBalancer)** new IOKit service
6. **9 new sandbox profiles** — new services to probe
7. **Dyld cache segment split** — changes to exploit primitives
8. **AppleUserHIDEventService** — new DriverKit HID event driver (DeviceUsagePage 65280)

---

## 10. Recommended Next Steps

### Immediate (safe, no active probing of blocklisted services)
1. Re-test V-036 networksetup — run all 7 vectors, check if auth dialogs added
2. Re-test V-003 IOAESAccelerator — `--check` mode only (service open, no sel 2)
3. Re-test V-006 AI preference injection — write test prefs, check if still accepted
4. Re-test V-042/041/043/044 sysctl writes
5. Check new `archiveutil` binary entitlements
6. Probe `com.apple.securityd.general` Mach service
7. Check `LocalAuthentication.userauthd` entitlements and XPC interface

### Static Analysis (no probing)
8. Extract and diff MT7932 BT firmware v133 — check `jtag_detect_enable`
9. Diff AppleCentauri DEXT binaries for V-001 fixes
10. Diff AMFI binary (-1832 bytes) for TXM-related changes
11. Check uarpd.sb for deny-default fix

### New Enumeration
12. Map all 9 new sandbox profiles for gaps
13. Enumerate `mach_vm_reallocate` kernel MIG handler
14. Full IOKit re-enumeration to detect new UserClients
