# Phase 2.7: System Daemons — Entitlement Analysis

**Date:** 2026-03-12
**Target:** MacBook Neo (A18 Pro, t8140), macOS 26 Tahoe (25D2140)
**Status:** Complete

## Summary

324 of 422 daemon binaries carry entitlements, with 1,782 unique entitlement keys total. The most entitled daemon is `corespeechd` (155 entitlements), followed by `bluetoothd` (142). 112 daemons carry `com.apple.private.tcc.allow`, granting them TCC bypass for specific services.

## Most Entitled Daemons (Top 20)

| Entitlements | Daemon | Notes |
|-------------|--------|-------|
| 155 | `corespeechd_system` | Speech recognition, Exclave host, ANE access, Intelligence |
| 142 | `bluetoothd` | MT7932 control, 15 Mach services, BT/LE/GATT full stack |
| 125 | `PerfPowerServicesExtended` | Power/performance metrics, Centauri, battery intelligence |
| 125 | `perfpowermetricd` | Same power metrics stack |
| 125 | `powerlogHelperd` | Power logging helper |
| 124 | `mediaremoted` | Media control, wide framework access |
| 122 | `rapportd` | Device proximity/handoff |
| 113 | `akd` | Apple ID/auth |
| 112 | `PerfPowerServices` | Core power management |
| 94 | `dasd` | Duet Activity Scheduler |
| 93 | `loginwindow` | Login UI, session management |
| 75 | `mdmclient.daemon` | MDM client |
| 71 | `locationd` | Location services |
| 66 | `searchpartyd` | Find My network |
| 66 | `nearbyd` | Nearby interactions |
| 57 | `mobileassetd` | Asset management, Exclave FS registration |
| 56 | `BTServer.le` | Bluetooth LE server |
| 54 | `cloudd` | CloudKit daemon |
| 54 | `coreduetd` | Duet/context system |

## Security-Critical Entitlements

### No-Sandbox (2 daemons)
`com.apple.private.security.no-sandbox`:
- **`aonsensed`** — Always-on sensor daemon. Runs as `_aonsensed` but explicitly unsandboxed. Has Exclave conclave-host and CoreML neural engine access.
- **`inboxupdaterd`** — Inbox update helper. Runs as root, unsandboxed.

**Security note:** `aonsensed` is a sensor-processing daemon with neural engine access running without sandbox. Combined with its Exclave hosting capability, this is a notable privilege combination.

### Exclave Conclave Hosts (11 daemons)

`com.apple.private.exclaves.conclave-host` — Can host Exclave conclaves:

| Daemon | User | Additional Exclave Entitlements |
|--------|------|---------------------------------|
| `WindowServer` | root | + indicator_min_on_time |
| `alwaysonexclavesd` | root | - |
| `aonsensed` | _aonsensed | - |
| `audiomxd` | _audiomxd | + kernel-domain |
| `cameracaptured` | _cmiodalassistants | - |
| `corespeechd_system` | _corespeechd | - |
| `historicalaudiod` | root | - |
| `micactivityd` | root | - |
| `mobileassetd` | root | + vfs.exclave-fs-register |

`com.apple.private.exclaves.kernel-domain` — Kernel Exclave domain access:
- `coreaudiod`, `audiomxd`, `logd`

**Security note:** `mobileassetd` can register filesystems in the Exclave domain (`vfs.exclave-fs-register`). This is a unique capability — compromising mobileassetd could potentially influence Exclave filesystem content.

### TCC Bypass (112 daemons)
`com.apple.private.tcc.allow` is the most widespread privileged entitlement, present in 112 daemons. These daemons can access protected resources (camera, microphone, location, contacts, etc.) without user consent.

### NVRAM Access (24 daemons)
`com.apple.private.iokit.system-nvram-allow` — Direct NVRAM read/write:
Key daemons: `airportd`, `kernelmanagerd`, `powerd`, `mobileassetd`, `syspolicyd`, `storagekitd`

### Trust Cache Loading (4 daemons)
`com.apple.private.amfi.can-load-trust-cache`:
- `NRDUpdated`, `softwareupdated`, `storage_mounter`, `cryptexd`

These can load new code signing trust caches — compromising any of these could allow loading unsigned code.

### Library Validation Bypass (6 daemons)
`com.apple.private.security.clear-library-validation`:
- `coreaudiod`, `AEServer`, `loginwindow`, `security.agent.login`, `security.authhost`, `smd`

These can load arbitrary dylibs without signature verification.

### Rootless Install (8 daemons)
`com.apple.rootless.install` — Can write to SIP-protected locations:
- `applekeystored`, `bootinstalld`, `erasecontentsettingshelperd`, `logd_helper`, `mbsystemadministration`, `softwareupdated`, `system_installd`, `suhelperd`

## Intelligence/AI Entitlement Map

| Entitlement | Daemons | Description |
|-------------|---------|-------------|
| `intelligenceplatform.use-cases` | 16 | Intelligence platform access |
| `intelligenceplatform.client-identifier` | 8 | Intelligence client identity |
| `centaurid.xpc` | 6 | Centauri framework access |
| `storage.MobileAssetGenerativeModels` | 5 | Generative model storage |
| `storage.AppleIntelligencePlatform` | 1 | Intelligence storage (modelcatalogd) |
| `aned.private.allow` | 3 | Direct ANE driver access |
| `ANECompilerService.allow` | 2 | ANE model compilation |
| `ane.iokit-user-access` | 2 | ANE IOKit interface |
| `ane-client` (security.ts) | 2 | ANE client credential |
| `modelcatalog.full-access` | 2 | Full model catalog |
| `modelmanager.assertion` | 4 | Model manager assertions |
| `speech-model-training` | 1 | Speech model training (corespeechd) |
| `intelligenceflow.context` | 1 | Intelligence flow (corespeechd) |
| `generativeexperiences.availabilityService` | 1 | GenAI availability |
| `generativeexperiences.FailureTracking` | 1 | GenAI failure tracking |

**16 daemons have Intelligence platform access**, spanning crash reporters (DumpPanic), authentication (CoreAuthentication), sensor daemons, and AI services. This is a wider distribution than expected for AI entitlements.

## Sandbox Profile Distribution

32 daemons reference named sandbox profiles via the `seatbelt-profiles` entitlement. Notable:
- `bluetoothd` → `BTServer` profile
- `aned`/`aneuserd` → dedicated ANE profiles
- `dasd`, `mediaremoted`, `griddatad` → `temporary-sandbox` (weak sandbox)

**Security note:** `temporary-sandbox` profiles are known to be minimal/permissive. `dasd` (94 entitlements, root) using `temporary-sandbox` is a notable gap.

## Top Entitlements by Frequency

| Count | Entitlement | Category |
|-------|-------------|----------|
| 112 | `private.tcc.allow` | Privacy bypass |
| 79 | `exception.mach-lookup.global-name` | IPC expansion |
| 68 | `iokit-user-client-class` | Hardware access |
| 48 | `keychain-access-groups` | Credential access |
| 41 | `bluetooth.system` | BT access |
| 41 | `keystore.sik.access` | Secure enclave keys |
| 40 | `applecredentialmanager.allow` | Credential manager |
| 40 | `network.client` | Network |
| 34 | `platform-application` | Platform binary |
| 33 | `exception.files.absolute-path.read-only` | File access |
| 32 | `seatbelt-profiles` | Sandbox config |
| 31 | `MobileGestalt.AllowedProtectedKeys` | Device identity |
| 30 | `activityscheduler.allow` | DASD scheduling |
| 27 | `system-keychain` | System keychain |
| 24 | `system-nvram-allow` | NVRAM access |

## Security Observations

1. **`corespeechd` (155 entitlements)** — Most privileged daemon. Has Exclave conclave-host, ANE access, Intelligence platform, speech model training. Runs as `_corespeechd` (not root), but the entitlement breadth is exceptional.

2. **`bluetoothd` (142 entitlements)** — Root, 15 Mach services, controls MediaTek MT7932. Combined with its score-20 attack surface rating, this is the #1 daemon target.

3. **`aonsensed` (no-sandbox + Exclave + neural engine)** — Explicitly unsandboxed sensor daemon with Exclave hosting and CoreML neural engine access. Running as `_aonsensed` limits damage but the lack of sandbox is unusual.

4. **`mobileassetd` (Exclave FS registration)** — Can register filesystems in the Exclave domain. This is a supply-chain-like attack vector: compromise asset management to influence Exclave data.

5. **4 daemons can load trust caches** — `cryptexd`, `softwareupdated`, `NRDUpdated`, `storage_mounter`. These are the gatekeepers for code signing trust.

6. **16 daemons have Intelligence platform access** — Wider than expected. Includes crash reporters and authentication daemons, not just AI services.

7. **`dasd` uses `temporary-sandbox`** — The Duet Activity Scheduler (94 entitlements, root) has only a temporary sandbox profile. It schedules work for many other daemons.

8. **79 daemons have global Mach lookup exceptions** — Can look up any Mach service, bypassing normal lookup restrictions.

## Artifacts

- `artifacts/system-daemons/daemon_entitlements.json` — Full entitlement data for 324 daemons

## Commands Used

```bash
codesign -d --entitlements - --xml <binary>  # For each daemon binary
python3 plistlib — Parsed entitlement plists
```
