# Report-Only Sandbox Profile Audit — macOS 26.4.1

**Date:** 2026-04-15
**Target:** MacBook Neo (A18 Pro), macOS 26.4.1 (25D2140)
**Task:** VS66.5

## Summary

Out of 510 total sandbox profiles on macOS 26.4.1:
- **385** enforce deny-default (properly sandboxed)
- **77** use `(allow (with report) default)` — violations logged but NOT blocked
- **48** use custom rules (varying strictness)

The 77 report-only profiles effectively run unsandboxed — the sandbox exists only for telemetry. Any exploit reaching code inside these daemons is unconstrained.

## Categorized Report-Only Profiles

### 1. Remote Management (21 profiles) — HIGHEST RISK
MDM/classroom/remote management cluster. If any subscriber is compromised, attacker gets:
- Disk management, software update, passcode settings, screen sharing control
- Account management, managed apps/preferences/settings manipulation
- Migration, security policy, legacy profile management

| Profile | Running | User | Notes |
|---------|---------|------|-------|
| remotemanagementd | No | root | Main daemon, network access, symlink race at /private/tmp/rmd_test |
| RemoteManagementAgent | No | user | |
| 14x remotemanagement.*.Subscriber | No | — | Subscriber pattern |
| RemoteManagementMCX* | No | — | Configuration profiles |
| studentd | PID 1294 | user | Classroom management, 13KB profile |
| ClassroomKit.* | No | — | Education services |

**Why this matters:** The remote management system handles device enrollment, configuration profiles, and policy enforcement. Report-only sandbox means a compromised subscriber can perform arbitrary file/network/IOKit operations.

### 2. Firmware Update / UARP (15 profiles) — HIGH RISK
Universal Accessory Resource Protocol firmware update cluster.

| Profile | Running | User | Notes |
|---------|---------|------|-------|
| uarpd | PID 955 | _accessoryupdater | Main daemon, corespeech + TCC entitlements |
| accessoryupdaterd | No | — | Accessory update coordinator |
| uarpassetmanagerd | No | — | Asset manager |
| uarphidd | No | — | HID device updates |
| uarppersonalizationd | No | — | Personalization |
| uarpupdaterservice.display | No | — | Display FW updates, **unrestricted network** |
| 6x MobileAccessoryUpdater.* | No | — | Thunderbolt, USB-C, EA, Kext, HID updaters |
| 3x UARPUpdaterService* | No | — | AFU, HID, LegacyAudio, USBPD updaters |
| UARPAssetManagerServiceMobileAsset | No | — | MobileAsset integration |

**Why this matters:** Firmware update services handle binary firmware blobs. Report-only sandbox means no constraints on file writes during firmware staging, no protection against writing outside approved paths.

### 3. Network-Facing Services (9 profiles)

| Profile | Running | User | Unrestricted Network | Notes |
|---------|---------|------|---------------------|-------|
| usbmuxd | PID 582 | _usbmuxd | No | iPhone/iPad pairing, Lockdown storage |
| softwareupdated | PID 559 | _softwareupdate | **YES** | Can load trust caches (amfi), NVRAM access |
| homeenergyd | PID 27666 | user | **YES** | Home energy management |
| email.maild | PID 47517 | user | No | Email processing |
| remindd | No | user | **YES** | Reminders sync |
| networkqualityd | No | — | No | Network quality testing |
| networkqualityrelay | No | — | No | Network quality relay |
| fskitd | No | — | No | Filesystem kit |
| StocksKitService | No | — | **YES** | Stock data service |

**Highest impact:** `softwareupdated` runs as `_softwareupdate` with entitlements to **load trust caches** (`com.apple.private.amfi.can-load-trust-cache`), APFS allocation, and NVRAM access. Report-only sandbox = unconstrained software update daemon.

### 4. Find My / Location (4 profiles)

| Profile | Running | Notes |
|---------|---------|-------|
| findmybeaconingd | No | BLE beaconing for Find My |
| findmylocateagent | No | Location agent |
| searchpartyd | No | AirTag/Find My network |
| searchpartyuseragent | No | User-side search party |

### 5. Media / Audio (4 profiles)

| Profile | Running | User | Notes |
|---------|---------|------|-------|
| mediaremoted | PID 542 | **root** | Bluetooth, AirPlay, pairing, IOKit. **Already reported as C1** |
| historicalaudiod | PID 47519 | **root** | Can record past data, suppress mic indicator, exclave conclave host |
| micactivityd | No | root | Mic activity tracking |
| amp.mediasharingd | No | user | Media sharing |

**`historicalaudiod` is especially concerning:**
- Entitlements: `CanRecordPastData`, `suppress-mic-indicator`, `dark-wake-audio`, `speaker-tap.user-access`
- Runs as root with exclave conclave-host entitlement
- Report-only sandbox means no file/network restrictions on a daemon that can silently record audio

### 6. Shortcuts / Siri (3 profiles)

| Profile | Running | User | Notes |
|---------|---------|------|-------|
| siriactionsd | PID 1073 | user | Siri action execution, 10KB profile |
| BackgroundShortcutRunner | No | user | Background shortcut execution, 20KB profile |
| assistant_cdmd | PID 1048 | user | Siri assistant |

**Impact:** BackgroundShortcutRunner with report-only sandbox means any shortcut running in background has no file/network constraints beyond what the shortcut system enforces.

### 7. App Install (4 profiles)

| Profile | Running | Notes |
|---------|---------|-------|
| appinstalld | No | App installation daemon |
| installcoordinationd | No | Install coordination |
| StreamingUnzipService | No | Archive extraction |
| mobile.softwareupdated | PID 559 | (see network section) |

### 8. Diagnostics (3 profiles)

| Profile | Running | Notes |
|---------|---------|-------|
| DiagnosticsKit.XPCTestService | No | **Test service** in production — 8KB profile |
| assessmentagent | PID 47516 | Assessment/exam proctoring |
| diagnosticextensionsd | No | Diagnostic extensions |

**`DiagnosticsKit.XPCTestService`** is literally a test service with a report-only sandbox. If reachable, it may have debug/test functionality.

## Top 10 Most Sensitive (Ranked by Exploitation Potential)

| Rank | Daemon | Why | Access | Impact |
|------|--------|-----|--------|--------|
| 1 | **softwareupdated** | Trust cache loading, NVRAM, APFS, network | System daemon | Code signing bypass via trust cache |
| 2 | **mediaremoted** | Root, Bluetooth, AirPlay, pairing | Mach service REACHABLE | Root RCE via BT/AirPlay input |
| 3 | **historicalaudiod** | Root, silent audio recording, exclave | System daemon | Silent surveillance |
| 4 | **usbmuxd** | Device pairing, Lockdown storage | System daemon | iPhone data extraction |
| 5 | **remotemanagementd** | Root, network, device config | System daemon | Full MDM control |
| 6 | **uarpd** | Firmware updates, TCC ListenEvent | System daemon | Firmware injection |
| 7 | **BackgroundShortcutRunner** | Arbitrary shortcut execution | User daemon | Code execution |
| 8 | **appinstalld** | App installation | System daemon | Malicious app install |
| 9 | **siriactionsd** | Siri action execution | User daemon | Action hijacking |
| 10 | **fskitd** | Filesystem operations | System daemon | FS manipulation |

## What Deny-Default Would Block (If Enforced)

For the top 5 sensitive daemons, enforcing deny-default would block:
1. **softwareupdated**: Arbitrary file writes outside update staging, NVRAM writes, network to non-Apple hosts, IOKit access beyond update needs
2. **mediaremoted**: Already has deny for mach-priv-host-port only. Would need: deny network (except AirPlay ports), deny file-write (except cache), deny IOKit (except needed)
3. **historicalaudiod**: Would block: file writes outside audio cache, network access (should be local only), IOKit except audio
4. **usbmuxd**: Has 4 deny rules already. Would add: deny file-write outside Lockdown, deny network except USB
5. **remotemanagementd**: Would block: file writes outside MDM config, arbitrary network, IOKit access

## Reachability from Unprivileged

Cross-referencing with Mach service scan:
- `com.apple.mediaremoted.xpc` — **REACHABLE** from unprivileged (confirmed in scan)
- All other report-only daemon Mach services — NOT tested in the 24-service scan

**This is a gap in coverage.** The vuln surface scan only tested 24 Mach services. Many report-only daemons may have reachable services not in the tested set.

## Recommendations for Further Research

1. **Test reachability** of all 77 report-only daemon Mach services (not just the 24 in the scan)
2. **softwareupdated deep probe** — test what XPC operations are accessible, especially trust cache loading
3. **historicalaudiod probe** — test if audio recording can be triggered via XPC
4. **DiagnosticsKit.XPCTestService** — check if test service has debug functionality reachable from unprivileged
5. **usbmuxd** — test if pairing operations work without user prompt
6. **remotemanagementd subscribers** — check if any subscriber XPC endpoints are accessible

## Artifacts

- Full scan data: `artifacts/vuln-surface-scan-26.4.1.json`
- Probe tools: `tools/custom/userauthd-probe/`
