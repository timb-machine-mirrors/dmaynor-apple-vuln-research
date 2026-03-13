# Unsandboxed Root Daemons — MacBook Neo (A18 Pro)

**Date:** 2026-03-13
**System:** macOS 26 Tahoe (25D2140), Apple A18 Pro (t8140)
**Method:** `launchctl procinfo` sandbox check + `launchctl print system/` endpoint enumeration

## Summary

Of ~130 running system daemons, **48 run without a sandbox profile**. Of those, **38 run as root (UID 0)** and expose Mach/XPC services in the system bootstrap domain (accessible to all processes on the system).

## Unsandboxed Root Daemons with XPC Services

### Tier 1: High-Interest (root, unsandboxed, XPC services, links IOKit/XPC)

| PID | Label | Binary | XPC Service(s) | Key Frameworks | Notes |
|-----|-------|--------|----------------|----------------|-------|
| 331 | com.apple.configd | /usr/libexec/configd | com.apple.SystemConfiguration.configd | IOKit, Security, CF, Foundation | Network config. Has network-related entitlements, IOKit user-clients |
| 333 | com.apple.powerd | powerd.bundle/powerd | com.apple.PowerManagement.control | IOKit, Security, CF, Foundation | Power management. IOKit rootdomain access, SMC access |
| 338 | com.apple.remoted | /usr/libexec/remoted | com.apple.remoted.coredevice | IOKit, XPC, Security, CF, Foundation | Remote device management. Keystore, VSOCK access. **High value** |
| 351 | com.apple.diskarbitrationd | /usr/libexec/diskarbitrationd | com.apple.DiskArbitration.diskarbitrationd | IOKit, Security, CF, Foundation | Disk arbitration. disk-device-access entitlement |
| 510 | com.apple.storagekitd | /usr/libexec/storagekitd | com.apple.storagekitd.dm | IOKit, Security, CF, Foundation | Storage management. APFS unlock, FileVault, effaceable access |
| 557 | com.apple.CoreAuthentication.daemon | coreauthd | com.apple.LocalAuthentication.AuthenticationHintsProvider | IOKit, Security, CF, Foundation | Auth daemon. Keystore, WVEK, SEP access. **High value** |
| 336 | com.apple.MobileFileIntegrity | /usr/libexec/amfid | com.apple.amfi.nsxpc | IOKit, XPC, Security, CF, Foundation | Code signing enforcement. NVRAM R/W, AMFI user-client |
| 410 | com.apple.corecaptured | /usr/libexec/corecaptured | com.apple.corecaptured | IOKit, CF | Diagnostic capture. WiFi/BT/CoreCapture driverkit access |
| 430 | com.apple.eligibilityd | /usr/libexec/eligibilityd | com.apple.eligibilityd | IOKit, XPC, CF, Foundation | Feature eligibility. Install coordination, MobileAsset access |
| 477 | com.apple.security.syspolicy | /usr/libexec/syspolicyd | com.apple.security.AppleSystemPolicy.mig | IOKit, XPC, Security, CF, Foundation | System policy (Gatekeeper). MIG interface (host-special port 29). FileVault, CloudKit |
| 508 | com.apple.WirelessRadioManager | /usr/sbin/WirelessRadioManagerd | com.apple.WirelessRadioManager | IOKit, CF, Foundation | Radio management. WiFi driverkit access, BT system access |
| 946 | com.apple.sysmond | /usr/libexec/sysmond | com.apple.sysmond | IOKit, CF | System monitor. Has `system-task-ports.read` entitlement |
| 22964 | com.apple.deviceinterfaced | deviceinterfaced | com.apple.deviceinterfaced.tadfu-transport-server | IOKit, CF, Foundation | Device interface. USB host client, RSMChannel, DFU transport. **High value** |
| 24004 | com.apple.powerexperienced | /usr/libexec/powerexperienced | com.apple.powerexperienced.powermitigationsmanager.service | IOKit, CF, Foundation | Power experience. SMC access, AOP HID driver, CLPC policy |

### Tier 2: Root, Unsandboxed, XPC Services (less IOKit surface)

| PID | Label | Binary | XPC Service(s) | Key Frameworks | Notes |
|-----|-------|--------|----------------|----------------|-------|
| 363 | com.apple.coreservices.launchservicesd | launchservicesd | com.apple.coreservices.launchservicesd | Security, CF, Foundation | Launch services. TCC AllFiles, job-manager |
| 373 | com.apple.corerepaird | /usr/libexec/corerepaird | com.apple.corerepair.intentControl | CF | Repair intents |
| 379 | com.apple.logind | logind | com.apple.logind | CF | Login management |
| 383 | com.apple.mobile.usermanagerd | /usr/libexec/usermanagerd | com.apple.system.libinfo.muser | CF | User management |
| 403 | com.apple.lsd | /usr/libexec/lsd | com.apple.lsd.personaobserver | Foundation | Launch services database |
| 424 | com.apple.alf | socketfilterfw | com.apple.ALF.ApplicationFirewall.message | Security, CF, Foundation | Application firewall |
| 507 | com.apple.symptomsd (UID=24 _networkd) | /usr/libexec/symptomsd | com.apple.symptom_analytics | Foundation | Network diagnostics (runs as _networkd, not root) |
| 547 | com.apple.backupd | backupd | com.apple.backupd | IOKit, XPC, Security, CF, Foundation | Time Machine backup |
| 589 | com.apple.icloud.findmydeviced | /usr/libexec/findmydeviced | com.apple.icloud.findmydeviced.aps-production | CF | Find My device |
| 633 | com.apple.FileCoordination | /usr/sbin/filecoordinationd | com.apple.FileCoordination | CF | File coordination |
| 740 | com.apple.audioanalyticsd | /usr/libexec/audioanalyticsd | com.apple.audioanalyticsd | CF | Audio analytics |
| 754 | com.apple.ospredictiond | /usr/libexec/ospredictiond | com.apple.usernotifications.delegate.com.apple.osintelligence.notifications | IOKit, CF, Foundation | OS intelligence predictions. Camera viewfinder, CoreRoutine |
| 779 | com.apple.rtcreportingd | /usr/libexec/rtcreportingd | com.apple.rtcreportingd | CF | RTC reporting |
| 856 | com.apple.deleted_helper | deleted_helper | com.apple.cache_delete_orphan_dir_handler | CF | Cache deletion |
| 902 | com.apple.installd | installd | com.apple.installd | Security, CF, Foundation | App installation |
| 903 | com.apple.system_installd | system_installd | com.apple.system_installd.CacheDelete | Security, CF, Foundation | System installation |
| 922 | com.apple.fairplayd (UID=265 _fpsd) | fairplayd | com.apple.fairplayd.xpc | IOKit, Security, CF, Foundation | FairPlay DRM (runs as _fpsd) |
| 526 | com.apple.suhelperd | suhelperd | com.apple.suhelperd | CF | Software Update helper |
| 1010 | com.apple.CrashReporterSupportHelper | CrashReporterSupportHelper | com.apple.CrashReporterSupportHelper | CF | Crash reporter |
| 1032 | com.apple.online-auth-agent.xpc | /usr/libexec/online-auth-agent | com.apple.online-auth-agent.xpc | CF | Online auth |

### Tier 3: Root, Unsandboxed, Limited/No XPC, or Utility Daemons

| PID | Label | Binary | XPC Service(s) | Notes |
|-----|-------|--------|----------------|-------|
| 320 | com.apple.xpc.smd | /usr/libexec/smd | com.apple.xpc.smd | Service management |
| 321 | com.apple.UserEventAgent-System | UserEventAgent | com.apple.xpc.activity.unmanaged | System event agent |
| 323 | com.apple.fseventsd | fseventsd | com.apple.FSEvents | Filesystem events |
| 340 | com.apple.mobile.keybagd | /usr/libexec/keybagd | com.apple.mobile.keybagd.xpc | Key bag (SEP) |
| 344 | com.apple.watchdogd | /usr/libexec/watchdogd | com.apple.unblock | System watchdog |
| 357 | com.apple.thermalmonitord | /usr/libexec/thermalmonitord | (no endpoints listed) | Thermal monitoring |
| 371 | com.apple.autofsd | autofsd | (no endpoints listed) | Automount config |
| 376 | com.apple.AppleCredentialManagerDaemon | AppleCredentialManagerDaemon | (no endpoints listed) | Credential manager |
| 381 | com.apple.KernelEventAgent | KernelEventAgent | (no endpoints listed) | Kernel events |
| 334 | com.apple.iomfb_bics_daemon | IOMFB_bics_daemon | (no endpoints listed) | Display framebuffer |
| 405 | com.apple.liquiddetectiond | liquiddetectiond | com.apple.ldcm.ldcm-server | Liquid detection |
| 407 | com.apple.apfsd | /usr/libexec/apfsd | (no endpoints listed) | APFS filesystem |
| 411 | com.apple.biometrickitd | /usr/libexec/biometrickitd | com.apple.biometrickitd | Biometric auth |
| 412 | com.apple.backupd-helper | backupd-helper | com.apple.backupd-helper.status | TM helper |
| 535 | com.apple.PerfPowerTelemetryClientRegistrationService | PerfPowerTelemetry... | com.apple.PerfPowerTelemetryClientRegistrationService | Perf telemetry |
| 831 | com.apple.filesystems.userfsd | userfsd | com.apple.filesystems.userfsd | User filesystem |
| 898 | com.apple.automountd | automountd | com.apple.automountd | Automount |
| 959 | com.apple.XprotectFramework.PluginService | XProtectPluginService | com.apple.XprotectFramework.PluginService | XProtect scanning |
| 990 | com.apple.coresymbolicationd | coresymbolicationd | (checked) | Symbolication |
| 1080 | com.apple.prngseedd | /usr/libexec/seputil | (no endpoints listed) | SEP PRNG seed |
| 1118 | com.apple.memory-maintenance | /usr/libexec/mmaintenanced | com.apple.mmaintenanced.server | Memory maintenance |
| 1186 | com.apple.ReportCrash.Root | ReportCrash | com.apple.ReportCrash.DirectoryService | Crash reporting |
| 9212 | com.apple.spindump | /usr/sbin/spindump | com.apple.spindump | Hang detection |
| 21319 | com.apple.taskgated | /usr/libexec/taskgated | com.apple.taskgated | Task port gating |
| 22356 | com.apple.ifdreader | ifdreader | (no endpoints listed) | Smart card reader |
| 22967 | com.apple.bsd.dirhelper | /usr/libexec/dirhelper | (no endpoints listed) | Directory helper |
| 886 | com.vix.cron | /usr/sbin/cron | (no endpoints) | Cron daemon |

## Non-Root Unsandboxed Daemons (also notable)

| PID | UID | User | Label | XPC Service(s) |
|-----|-----|------|-------|----------------|
| 364 | 266 | _timed | com.apple.timed | com.apple.timed.xpc |
| 507 | 24 | _networkd | com.apple.symptomsd | com.apple.symptom_analytics |
| 548 | 262 | _cmiodalassistants | com.apple.cmio.videodriverkithostextension | com.apple.cmio.videodriverkithostextension |
| 552 | 262 | _cmiodalassistants | com.apple.cameracaptured | com.apple.cameracaptured |
| 803 | 265 | _fpsd | com.apple.adid | com.apple.adid |
| 922 | 265 | _fpsd | com.apple.fairplayd | com.apple.fairplayd.xpc |
| 1527 | 302 | _reportsystemmemory | com.apple.ReportSystemMemory | com.apple.ReportSystemMemory |

## Not Running (from prior research)

- **com.apple.alwaysonexclavesd** — not running at time of check (exclave daemon)
- **com.apple.aonsensed** — not running at time of check (always-on sensor daemon)

## Active XPC Probing Results (Phase 12.2)

### Connection Testing
All 26 tier-1 XPC services accept raw XPC connections from UID 501 (unprivileged). Results:

| Response Pattern | Services | Meaning |
|-----------------|----------|---------|
| `{"result": "ERROR"}` (dict reply) | **com.apple.remoted** ONLY | Daemon processes message and returns structured reply |
| TIMEOUT (2s, no reply) | WirelessRadioManager, ospredictiond, liquiddetectiond | Connection accepted, held open, no rejection |
| CONNECTION_INTERRUPTED | 22 services (storagekitd, coreauthd, amfid, etc.) | Daemon receives message, rejects/drops connection |
| CONNECTION_INVALID | Extra endpoints (remoted.lockdown, powerd.user, etc.) | Service name not registered in bootstrap |

### Notable: remoted (com.apple.remoted)
- **Only daemon that returns a structured XPC dictionary reply** to unprivileged callers
- Returns `{"result": "ERROR"}` for ALL message formats (string commands, integer commands 0-20, empty)
- The `.coredevice` sub-endpoint properly rejects (INTERRUPTED)
- Base `com.apple.remoted` endpoint is the interesting one
- Daemon is unsandboxed, root, with keystore/VSOCK/device-admin entitlements
- Needs binary RE to discover valid message keys

### Notable: WirelessRadioManager (TIMEOUT)
- Accepts XPC connections without rejection
- Holds connections open without responding (2s timeout reached)
- Unsandboxed root with WiFi/BT driverkit access
- Potential resource exhaustion vector (connection state held in memory)

### Notable: liquiddetectiond (TIMEOUT)
- Same behavior as WirelessRadioManager — silent connection acceptance
- `com.apple.ldcm.ldcm-server` endpoint

### NSXPC Connections
All 8 tested high-value services accept NSXPCConnection without immediate invalidation:
- remoted.coredevice, coreauthd, storagekitd, amfid, sysmond, eligibilityd, keybagd, powerd

## Key Observations

1. **38 root unsandboxed daemons** with XPC services accessible in the system bootstrap domain
2. **remoted** is the ONLY daemon that processes and replies to arbitrary unprivileged XPC messages
3. **WirelessRadioManager** and **liquiddetectiond** silently accept connections (potential DoS)
4. **syspolicyd** exposes a MIG interface on host-special port 29 — classic attack surface
5. **remoted** has keystore/VSOCK/device-admin entitlements with no sandbox — rich target
6. **storagekitd** can unlock APFS, access effaceable storage, revert snapshots — no sandbox
7. **coreauthd** accesses SEP/keystore/WVEK with no sandbox — authentication bypass target
8. **deviceinterfaced** has USB host/DFU/RSMChannel access — hardware interface without sandbox
9. **configd** has network stack IOKit user-client access + WiFi driverkit — network config pivot
10. **powerd** has SMC/IOKit/rootdomain access — power management with hardware access
11. **sysmond** has `system-task-ports.read` — can read task ports of any system process
12. **amfid** has NVRAM read/write + AMFI user-client — code signing enforcement daemon
13. **WirelessRadioManagerd** has WiFi driverkit + BT system access — radio control without sandbox
14. **powerexperienced** has AOP HID driver + SMC + CLPC policy — power mitigation control
