# Root Daemon Sandbox Audit

**Date:** 2026-04-22
**Target:** macOS (A18 / neo2)
**Method:** Enumerate all running root processes, cross-reference sandbox profiles, entitlements, and Mach services
**Source:** `artifacts/live-state/neo-lsof-20260422.txt` + live `ps` enumeration

---

## Summary

| Category    | Count | Description                                        |
|-------------|-------|----------------------------------------------------|
| UNSANDBOXED | 16    | No sandbox profile, no app-sandbox entitlement      |
| WEAK        | 3     | Has profile but with dangerous allows               |
| REPORT-ONLY | 12    | Sandbox exists but in report/audit mode (not enforcing) |
| STRONG      | 23+   | Properly restrictive profile                        |

**Total unique root daemons audited:** 65 (50 from lsof + 15 additional high-value)

---

## UNSANDBOXED ROOT DAEMONS (Highest Priority)

These run as root with **no sandbox confinement whatsoever**.

### Critical — Security-Relevant + Privileged Entitlements

| Daemon | PID | Path | Key Entitlements |
|--------|-----|------|-----------------|
| **coreauthd** | 341 | `/System/Library/Frameworks/LocalAuthentication.framework/Support/coreauthd` | keystore.device, keystore.filevault, apfs.wvek, CoreAuthentication.SPI, applecredentialmanager, endpoint-security |
| **amfid** | 111 | `/usr/libexec/amfid` | developer-mode-control, nvram-read/write, tcc.allow(AllFiles), MobileFileIntegrityUserClient |
| **syspolicyd** | 207 | `/usr/libexec/syspolicyd` | keystore.filevault, CoreAuthentication.SPI, bootability, icloud-services, applecredentialmanager |
| **ReportCrash** | 357 | `/System/Library/CoreServices/ReportCrash` | private.kernel, ApplePMGRUserClient, AppleSoCMiscUserClient, MobileGestalt(UniqueDeviceID), endpoint-security |
| **IOMFB_bics_daemon** | 109 | `/usr/libexec/IOMFB_bics_daemon` | applesepmanager, iomfb.set-block, disk-device-access, touch.eeprom.access, afk.user |

### High — Credential/Storage Access

| Daemon | PID | Path | Key Entitlements |
|--------|-----|------|-----------------|
| **AppleCredentialManagerDaemon** | 150 | `...PrivateFrameworks/AppleCredentialManager.framework/AppleCredentialManagerDaemon` | applecredentialmanager, iokit(AppleCredentialManagerUserClient) |
| **backupd-helper** | 180 | `/System/Library/CoreServices/TimeMachine/backupd-helper` | security.storage.TimeMachine, tcc.allow(AllFiles) |
| **ANEStorageMaintainer** | 1559 | `...AppleNeuralEngine.framework/.../ANEStorageMaintainer` | platform-application |
| **CategoriesService** | 583 | `...Categories.framework/.../CategoriesService` | private.security.storage |
| **XProtectPluginService** | 784 | `/Library/Apple/.../XProtectPluginService` | private.security.storage |

### Medium — Less-Privileged but Still Unsandboxed Root

| Daemon | PID | Path | Notes |
|--------|-----|------|-------|
| **CVMServer** | 522 | `...OpenGL.framework/.../CVMServer` | **allow-jit + jit-codesigning** — can generate executable code at runtime |
| **liquiddetectiond** | 205 | `/System/Library/CoreServices/liquiddetectiond.app/liquiddetectiond` | Hardware sensor daemon |
| **thermalmonitord** | 132 | `/usr/libexec/thermalmonitord` | SMC access, nvram access, HID event monitor |
| **com.apple.ifdreader** | 213 | `...CryptoTokenKit/com.apple.ifdreader.slotd/...` | Smart card reader |
| **com.apple.ColorSyncXPCAgent** | 263 | `...ColorSync.framework/.../com.apple.ColorSyncXPCAgent` | Color management |
| **PlugInLibraryService** | 268 | `...NetFS.framework/.../PlugInLibraryService` | Network filesystem plugins |

---

## WEAK SANDBOX PROFILES (High Priority)

These have sandbox profiles but with dangerous exceptions that undermine confinement.

### fseventsd (PID 98)
- **Path:** `...FSEvents.framework/.../fseventsd`
- **Profile:** `com.apple.Photos.CPLDiagnose.sb` (referenced)
- **Weakness:** `(allow process-exec (with no-sandbox) (subpath "/usr/local/bin"))` — but **gated behind `(system-attribute apple-internal)`**, so only active on internal/dev builds
- **Also has:** `(allow file-read* file-write*)` on multiple paths
- **Entitlements:** disk-device-access, storage-exempt.heritable, SystemPolicyAllFiles, datavault.metadata, APFS IOKit client
- **Assessment:** The no-sandbox escape is dev-only. However, the broad file-write* and full-disk entitlements make this a high-value target if the profile itself can be bypassed.

### ctkahp (PID 617) — CryptoTokenKit Authentication Hints Provider
- **Path:** `...CryptoTokenKit.framework/ctkahp.bundle/.../ctkahp`
- **Profile:** `com.apple.CryptoTokenKit.ctkahp.sb`
- **Weakness:** `(allow mach-priv-host-port)` — grants host-privileged Mach port access
- **Also has:** `(allow file-write*)` on specific paths, `(allow network-outbound (remote ip))`, `(allow process-fork)`, `(allow process-exec ... (subpath "/Library/Frameworks/"))`
- **Entitlements:** keystore.device, keystore.filevault, authorization.extract-password, endpoint-security.submit, opendirectoryd.securetoken, Preboot volume access
- **Mach Services:** `com.apple.CryptoTokenKit.AuthenticationHintsProvider`, `...IntermediateKey`
- **Assessment:** CRITICAL. mach-priv-host-port + password extraction + keystore access + network outbound = credential theft chain. Weak sandbox on a credential-handling daemon.

### authd (PID 224) — Authorization Daemon
- **Path:** `...Security.framework/.../authd`
- **Profile:** `com.apple.authd.sb`
- **Weakness:** `(allow mach-priv-host-port)` — grants host-privileged Mach port access
- **Also has:** `(deny default)` base (good), but broad `(allow file-write*)`, `(allow network-outbound)`, `(allow system-audit system-sched)`
- **Entitlements:** keystore.filevault, LocalAuthentication.ExtractCredential, security.clear-library-validation, endpoint-security.submit.authorization, storage.authdb, Preboot volume access
- **Mach Services:** Referenced via CoreAuthentication.agent
- **Assessment:** HIGH. Authorization daemon with mach-priv-host-port + credential extraction + clear-library-validation. The library validation clearing is especially concerning — could allow loading unsigned code.

---

## REPORT-ONLY SANDBOX (Medium Priority)

These daemons have sandboxes that **log violations but do not enforce** — effectively unsandboxed with telemetry.

| Daemon | PID | Path |
|--------|-----|------|
| deviceinterfaced | 536 | `/Library/Apple/.../DeviceInterface.framework/Support/deviceinterfaced` |
| coreservicesd | 172 | `/System/Library/CoreServices/coreservicesd` |
| logind | 153 | `/System/Library/CoreServices/logind` |
| backupd | 298 | `/System/Library/CoreServices/TimeMachine/backupd` |
| AudioComponentRegistrar | 244 | `...AudioToolbox.framework/AudioComponentRegistrar` |
| com.apple.audio.SandboxHelper | 472 | `...AudioToolbox.framework/.../com.apple.audio.SandboxHelper` |
| mds (Spotlight) | 123 | `...Metadata.framework/.../mds` |
| GSSCred | 315 | `...GSS.framework/Helpers/GSSCred` |
| managedappdistributiond | 1050 | `...ManagedAppDistribution.framework/.../managedappdistributiond` |
| MTLCompilerService | 476 | `...Metal.framework/.../MTLCompilerService` |
| apsd | 136 | `...ApplePushService.framework/apsd` |
| cloudd | 241 | `...CloudKitDaemon.framework/Support/cloudd` |

**Notable:** `coreservicesd`, `logind`, `mds`, and `apsd` are core system services running as root with report-only sandboxing. An attacker who compromises any of these gets root with no sandbox enforcement.

---

## EXPOSED MACH SERVICES (Attack Surface)

Mach services from UNSANDBOXED/WEAK daemons reachable by other processes:

| Service Name | Daemon | Category |
|-------------|--------|----------|
| `com.apple.CoreAuthentication.daemon` | coreauthd | UNSANDBOXED |
| `com.apple.CoreAuthentication.daemon.EndpointProvider` | coreauthd | UNSANDBOXED |
| `com.apple.CoreAuthentication.daemon.libxpc` | coreauthd | UNSANDBOXED |
| `com.apple.LocalAuthentication.apctk` | coreauthd | UNSANDBOXED |
| `com.apple.LocalAuthentication.apd` | coreauthd | UNSANDBOXED |
| `com.apple.LocalAuthentication.appassword` | coreauthd | UNSANDBOXED |
| `com.apple.LocalAuthentication.aptouchid` | coreauthd | UNSANDBOXED |
| `com.apple.ReportCrash` (ExceptionServer) | ReportCrash | UNSANDBOXED |
| `com.apple.cvmsServ` | CVMServer | UNSANDBOXED |
| `com.apple.CryptoTokenKit.AuthenticationHintsProvider` | ctkahp | WEAK |
| `com.apple.CryptoTokenKit.IntermediateKey` | ctkahp | WEAK |

---

## TOP ATTACK CHAINS

### 1. ctkahp Credential Extraction
**Chain:** Compromised app -> Mach message to `com.apple.CryptoTokenKit.AuthenticationHintsProvider` -> exploit weak sandbox (mach-priv-host-port) -> extract-password entitlement -> keystore.device/filevault access
**Impact:** Full credential theft including FileVault keys
**Sandbox gap:** mach-priv-host-port allows host special port access, bypassing Mach port namespace isolation

### 2. coreauthd Full Auth Bypass
**Chain:** Compromised app -> Mach message to any of 7 coreauthd services -> unsandboxed root daemon with keystore, APFS WVEK, credential manager access
**Impact:** Authentication bypass, disk encryption key access
**Sandbox gap:** No sandbox at all on the authentication daemon

### 3. CVMServer JIT Code Injection
**Chain:** Compromised GPU workload -> `com.apple.cvmsServ` Mach service -> unsandboxed root with JIT entitlement
**Impact:** Arbitrary code execution as root via JIT codesigning
**Sandbox gap:** No sandbox + allow-jit + jit-codesigning = write+execute as root

### 4. authd Library Validation Bypass
**Chain:** Compromised app -> authd XPC -> clear-library-validation entitlement -> load unsigned dylib into auth context
**Impact:** Code injection into authorization decisions
**Sandbox gap:** mach-priv-host-port + clear-library-validation in sandbox profile

### 5. amfid Code Signing Override
**Chain:** Exploit amfid (unsandboxed, root) -> developer-mode-control + MobileFileIntegrity IOKit -> disable code signing enforcement
**Impact:** Load unsigned code system-wide
**Sandbox gap:** No sandbox on the code signing enforcement daemon itself

---

## RECOMMENDATIONS FOR FURTHER RESEARCH

1. **Fuzz coreauthd Mach services** — 7 exposed services, no sandbox, credential access
2. **Audit ctkahp mach-priv-host-port usage** — determine if host special ports can be abused for privilege escalation
3. **CVMServer JIT abuse** — test if cvmsServ Mach service can be used to get JIT pages mapped into attacker process
4. **Compare A18 vs M-series** — check if these same daemons run on M5 Air and whether sandbox profiles differ
5. **Report-only audit** — determine why 12 root daemons have report-only sandboxes (transitional? performance?)
6. **authd clear-library-validation** — test if this can be triggered via XPC to load attacker dylib
