# kernelmanagerd and avbdeviced Deep Enumeration

**Date:** 2026-04-22
**Platform:** macOS 26.4 / A18 Pro (MacBook Neo)
**Priority:** 2 task list

---

## kernelmanagerd

**Binary:** `/usr/libexec/kernelmanagerd` (3.9 MB, universal x86_64+arm64e)
**LaunchDaemon:** `/System/Library/LaunchDaemons/com.apple.kernelmanagerd.plist`
**Sandbox:** `/System/Library/Sandbox/Profiles/com.apple.kernelmanagerd.sb` (YES - sandboxed)
**Helper:** `/usr/libexec/kernelmanager_helper` with separate sandbox `com.apple.kernelmanager_helper.sb`
**Runs as:** root
**Code Signing:** `flags=0x10000(runtime)`, Platform ID 26, Apple Software Signing chain
**Written in:** Swift (mangled symbols throughout)

### Entitlements (Full List)

| Entitlement | Security Impact |
|-------------|-----------------|
| `com.apple.keystore.filevault` | FileVault keystore access |
| `com.apple.private.KextAudit.user-access` | Kext audit subsystem |
| `com.apple.private.allow-bless` | Can bless boot volumes |
| `com.apple.private.applecredentialmanager.allow` | Credential manager access |
| `com.apple.private.iokit.nvram-panicmedic` | NVRAM panic medic |
| `com.apple.private.iokit.system-nvram-allow` | **System NVRAM R/W** |
| `com.apple.private.kernel.get-kext-info` | Query kernel kext state |
| `com.apple.private.kernelmanagement.helper` | Helper daemon coordination |
| `com.apple.private.security.bootpolicy` | **Modify boot policy** |
| `com.apple.private.security.iocatalog-management` | **IOKit catalog modification** |
| `com.apple.private.security.kext-collection-management` | **Build/modify kernel collections** |
| `com.apple.private.security.kext-management` | **Core kext management** |
| `com.apple.private.security.storage.SystemExtensionManagement` | System extension storage |
| `com.apple.private.security.syspolicy.kext-management` | Kext approval policy |
| `com.apple.private.spawn-driver` | **Spawn DriverKit drivers** |
| `com.apple.private.storagekitd.statuschange` | Storage status notifications |
| `com.apple.private.system-extensions.extension-point` | System extension entry point |
| `com.apple.private.tcc.allow` -> `kTCCServiceSystemPolicyAllFiles` | **Full disk access (TCC bypass)** |
| `com.apple.private.xpc.launchd.job-manager` | **Can manage launchd jobs** |
| `com.apple.rootless.storage.KernelExtensionManagement` | **SIP bypass: kext dirs** |
| `com.apple.rootless.storage.KernelExtensionStaging` | **SIP bypass: staging dirs** |
| `com.apple.rootless.volume.Preboot` | **SIP bypass: Preboot volume** |
| `com.apple.rootless.volume.iSCPreboot` | **SIP bypass: iSCPreboot** |

**Dangerous entitlements count:** 10+ entitlements that bypass SIP, TCC, or grant kernel-level primitives.

### Mach Services (XPC Endpoints)

| Service | HostSpecialPort | Notes |
|---------|----------------|-------|
| `com.apple.KernelExtensionServer` | - | Primary kext management interface |
| `com.apple.KernelManagementPingServer` | **15** | Kernel-to-userspace direct channel |
| `com.apple.kernelmanagerd.system-extensions` | - | System/driver extension mgmt (sysextd connects here) |

Helper also exposes: `com.apple.KernelManagementHelperServer`

### Sandbox Profile Analysis

```
(deny default)                    -- default deny
(deny file-map-executable ...)    -- deny executable mapping
(deny dynamic-code-generation)    -- no JIT
(allow iokit*)                    -- UNRESTRICTED IOKIT
(allow process-exec*)             -- CAN EXEC ANYTHING
(allow file-read*)                -- CAN READ ANYTHING
(allow mach-priv-host-port)       -- privileged host port
(allow system-kext*)              -- kext loading/unloading
(allow job-creation)              -- submit launchd jobs
```

File write access: `/Library/DriverExtensions`, `/Library/KernelCollections`, `/Library/StagedExtensions`, `/private/var/db/KernelExtensionManagement`, `/private/var/dextcores`, Preboot, iSCPreboot, NVRAM variables.

Mach lookups allowed to: SecurityServer, ocspd, quarantine-resolver, lsd.mapdb, UNCUserNotification, syspolicy, syspolicy.kext, FSEvents, diskarbitrationd, diskmanagementd, sysextd, storagekitd.dm, KernelManagementHelperServer.

### XPC Reachability from Unprivileged

**Partially reachable.** The daemon validates connecting clients:
- Checks entitlements via `process-info-codesignature` (sandbox allows this)
- `com.apple.KernelExtensionServer` - can connect but operations require admin approval + entitlements
- `com.apple.kernelmanagerd.system-extensions` - `sysextd` is the expected client (sandbox references confirm)
- `com.apple.KernelManagementPingServer` on HostSpecialPort 15 - **kernel-only channel**, not reachable from userspace

Internal strings show: `AllowAllSystemPolicyClient`, `AllowARVOnlySystemPolicyClient`, `SPKernelExtensionPolicy is unavailable` fallback paths -- suggesting when SystemPolicy framework is absent, the daemon may **approve all kext loads**.

### Linked Frameworks (Key)

- `KernelManagement.framework` - core kext/dext API
- `libKernelCollectionBuilder.dylib` - builds kernel caches
- `libbootpolicy.dylib` - boot policy manipulation
- `libauthinstall.dylib` - authenticated install verification
- `libimage4.dylib` - Image4 secure boot chain
- `SystemExtensions.framework` - system extension lifecycle
- `SystemPolicy.framework` - kext approval policy
- `LocalAuthentication.framework` - biometric/password for approvals
- `AppleKeyStore.framework` - keystore operations
- `RunningBoardServices.framework` - process lifecycle
- `libswiftXPC.dylib` - Swift XPC support
- `libswiftIOKit.dylib` - Swift IOKit bindings

### LaunchDaemon Configuration

- **`_PanicOnCrash` -> `PanicOnConsecutiveCrash: true`** -- consecutive crashes = KERNEL PANIC
- `WatchPaths`: `/Library/Extensions`, `/AppleInternal/Library/Extensions`
- `RunAtLoad: true`
- `LimitLoadToHardware: use_kernelmanagerd: [1]` -- hardware-gated load
- `POSIXSpawnType: Interactive`
- `StandardErrorPath: /dev/console`

### Notable Strings

Swift protocol names reveal internal architecture:
- `KernelManagementDaemon`, `MainDaemon` - top-level daemon protocols
- `KernelRequestFromUser`, `KernelRequestFromKernel` - two request source types
- `NSXPCRequestDelegate`, `NSXPCRequestSource` - NSXPC-based client handling
- `XPCEventPublisher` - publishes XPC events
- `SystemPolicyClient` - kext approval integration
- `BootPolicyClient`, `BlessClient` - boot chain manipulation
- `DeveloperKitClient` (Real/Minimal/Null variants) - developer mode support
- `DistNote` - distributed notification support
- `KextHistoryItem` - tracks kext load history

### Attack Surface Summary

1. **PanicOnConsecutiveCrash** = crasher bug -> kernel panic DoS
2. **SIP-bypassing writes** to kext directories, Preboot, kernel collections
3. **IOKit catalog management** = influence which drivers load
4. **Spawn-driver entitlement** = launch DriverKit processes
5. **NVRAM write** = persistent storage manipulation across reboots
6. **Full disk access (TCC)** = read any file on system
7. **SystemPolicy fallback** paths suggest reduced validation in edge cases
8. **XPC attack surface**: connection to KernelExtensionServer is possible from unprivileged, even if operations are gated

---

## avbdeviced

**Binary:** `/usr/sbin/avbdeviced` (1.0 MB, universal x86_64+arm64e)
**LaunchDaemon:** `/System/Library/LaunchDaemons/com.apple.avbdeviced.plist`
**Sandbox:** **NONE** -- no sandbox profile found
**Runs as:** root
**Code Signing:** `flags=0x0(none)` -- **NO HARDENED RUNTIME**, Platform ID 26, Apple Software Signing chain
**Written in:** Objective-C (source paths visible: `IOAVBFamily_executables/avbdeviced/`)
**Source project:** IOAVBFamily_executables (Apple internal)

### Entitlements

**NONE.** The binary has zero entitlements.

### Mach Services (XPC Endpoints)

| Service | Notes |
|---------|-------|
| `com.apple.avb.audio.driver` | Audio driver control |
| `com.apple.avb.audio.driver2` | Audio driver control (v2) |
| `com.apple.avb.audio.configuration` | Audio configuration management |
| `com.apple.avb.acquiremode` | AVB entity acquire mode |
| `com.apple.avb.daemonconfig` | Daemon configuration |

**Five Mach services, NO entitlement gating visible.** The binary has no entitlements and strings show no entitlement checking logic.

Additional internal services (from strings):
- `com.apple.avb.AVBMediaClockConnectionServer` - media clock synchronization
- `com.apple.avb.acquiremode.connections` / `.entities`
- `com.apple.avb.audio.connections` / `.entities`
- `com.apple.avb.daemonconfig.acquiremode` / `.connections`
- `com.apple.avb.entityids.deferred`

### Protocol Details

AVB = Audio Video Bridging, IEEE 802.1 family:
- **IEEE 1722.1 (AVDECC)** - discovery, enumeration, connection management, control
- **IEEE 1722** - transport protocol for audio/video streams over Ethernet
- **IEEE 802.1AS (gPTP)** - generalized Precision Time Protocol for synchronization
- **ACMP** - AVB Connection Management Protocol (stream connections)
- **AECP** - AVB Enumeration and Control Protocol (entity control)
- **AEM** - AVB Entity Model (descriptor-based device model)

The daemon processes `AVB17221AECPMessage` and `AVB17221ACMPMessage` types directly.

### Network Exposure

**YES - Layer 2 Ethernet protocol.**
- AVB operates at Ethernet layer (not TCP/IP) -- link-local, same-LAN only
- Creates stream connections between AVB entities over Ethernet
- Uses IOKit matching on `IOAVB17221RemoteEntity` -- activates when AVB traffic appears
- Link layer ports on network interfaces
- gPTP time synchronization over Ethernet
- **Any device on the same Ethernet segment can send AVB protocol frames**

### Linked Frameworks

| Framework | Purpose |
|-----------|---------|
| `AudioVideoBridging.framework` | Core AVB protocol handling |
| `IOKit.framework` | Hardware/driver interaction |
| `IOSurface.framework` | Shared memory surfaces (video) |
| `CoreMedia.framework` | Media pipeline |
| `CoreVideo.framework` | Video processing |
| `AVFoundation.framework` | AV capture/playback |
| `AudioServerDriver.framework` (private) | Audio driver plugin hosting |
| `AudioServerApplication.framework` (private) | Audio server integration |
| `IOKitten.framework` (private) | IOKit helper library |
| `TimeSync.framework` (private) | PTP/gPTP time sync |
| `SystemConfiguration.framework` | Network interface monitoring |
| `CoreAnalytics.framework` (private) | Telemetry |

### LaunchDaemon Configuration

- **KeepAlive on PathState**: `/Library/Application Support/Apple/com.apple.avbdeviced.devices`, `.virtual`
- **IOKit LaunchEvent**: matches `IOAVB17221RemoteEntity` with `IOMatchLaunchStream: true`
- `EnablePressuredExit: true` -- can be killed under memory pressure
- `EnableTransactions: true`
- `ProcessType: Interactive`
- No `RunAtLoad` -- only starts when AVB hardware/entities detected or config files exist

### Persistent State Files

Located in `/Library/Application Support/Apple/`:
- `com.apple.avbdeviced.devices` - configured entities
- `com.apple.avbdeviced.virtual` - virtual entity configs
- `com.apple.avbdeviced.connections` - connection state
- `com.apple.avbdeviced.entityIDs` - allocated entity IDs
- `com.apple.avbdeviced.entityModelIDs` - entity model IDs
- `com.apple.avbdeviced.persistentinfo` - persistent entity info

These files can **trigger daemon launch** via KeepAlive PathState. Writing to `/Library/Application Support/Apple/com.apple.avbdeviced.devices` would activate the daemon.

### XPC Reachability from Unprivileged

**HIGH.** Critical findings:
1. Five Mach services registered with no entitlement requirements
2. Binary has NO entitlements itself (nothing to check against)
3. No sandbox profile to restrict incoming connections
4. Uses NSXPCListener (NSXPCListenerDelegate visible in strings)
5. No entitlement-checking strings found in binary
6. `flags=0x0(none)` -- no hardened runtime, no library validation

**Any process can likely connect to all five XPC services.**

To test: `launchctl kickstart system/com.apple.avbdeviced` or create the PathState trigger file, then attempt XPC connection.

### Virtual Entity Management

The daemon creates and manages virtual AVB audio entities:
- `CustomVirtualAudio` and `SimpleVirtualAudio` entity types
- `ADDVirtualEntity` - virtual entity base class
- `ADDVirtualAudioInputStream` / `ADDVirtualAudioOutputStream` - stream endpoints
- `ADDVirtualMediaClockInputStream` / `ADDVirtualMediaClockOutputStream` - clock streams
- `ADDEntityIDManager` - allocates IEEE EUI-64 entity identifiers
- `ADDAcquireModeEntity` - entity acquisition handling
- `ADDAudioDriver` - HAL audio driver plugin
- `ADDReconnectController` - reconnection state machine

### Attack Surface Summary

1. **ROOT + NO SANDBOX + NO ENTITLEMENTS + NO HARDENED RUNTIME** = worst-case configuration
2. **Five XPC endpoints with no visible access control** - any local process can connect
3. **IEEE 1722.1 protocol parser** - complex protocol parsing from network (Ethernet layer 2)
4. **Persistent state files triggerable** - creating `/Library/Application Support/Apple/com.apple.avbdeviced.devices` activates the daemon
5. **Virtual entity creation** - can create audio devices, streams, media clocks via XPC
6. **IOKit driver interaction** - IOAVB driver family, IOSurface, AudioServerDriver
7. **No library validation** (flags=0x0) - injectable via DYLD_INSERT_LIBRARIES
8. **Entity ID allocation** - IEEE EUI-64 ID management could have integer/allocation bugs
9. **Reconnect state machine** - `ADDReconnectController` manages connection lifecycle with race potential
10. **Media clock synchronization** - `AVBMediaClockConnectionServer` processes timing data

---

## Comparative Assessment

| Property | kernelmanagerd | avbdeviced |
|----------|---------------|------------|
| **Binary** | /usr/libexec/kernelmanagerd | /usr/sbin/avbdeviced |
| **Size** | 3.9 MB | 1.0 MB |
| **Language** | Swift | Objective-C |
| **Runs as** | root | root |
| **Sandbox** | YES (but permissive) | **NONE** |
| **Entitlements** | 23 (many dangerous) | **NONE** |
| **Hardened Runtime** | YES (0x10000) | **NO (0x0)** |
| **XPC Services** | 3 (+ 1 helper) | 5 |
| **XPC Gating** | Entitlement + admin checks | **None visible** |
| **Network** | No | YES (Ethernet L2) |
| **Unprivileged reach** | Partial (connect yes, operate limited) | **HIGH (full access likely)** |
| **PanicOnCrash** | YES (DoS vector) | No |
| **Currently running** | Yes (RunAtLoad) | No (on-demand) |

## Research Priorities

### avbdeviced - IMMEDIATE (highest bang for buck)

The combination of root/no-sandbox/no-entitlements/no-hardened-runtime/5-XPC-endpoints makes this possibly the weakest root daemon on the system. Next steps:
1. **XPC probe**: Connect to each of the 5 Mach services, enumerate available methods
2. **DYLD injection**: `flags=0x0` means DYLD_INSERT_LIBRARIES should work (if SIP allows)
3. **Protocol fuzzing**: Send malformed IEEE 1722.1 frames on Ethernet
4. **PathState trigger**: Create the trigger file to force-activate without hardware
5. **Virtual entity creation**: Can we create arbitrary audio devices via XPC?

### kernelmanagerd - STRATEGIC (higher impact, harder to exploit)

The sandbox is permissive but exists. The real value is the entitlements (SIP bypass, boot policy, kext loading). Next steps:
1. **XPC method enumeration**: What operations does KernelExtensionServer accept?
2. **SystemPolicy fallback**: When does AllowAllSystemPolicyClient kick in?
3. **PanicOnCrash weaponization**: Can repeated XPC requests crash the daemon?
4. **Helper abuse**: kernelmanager_helper has its own sandbox -- different attack surface
5. **Confused deputy**: Can legitimate callers be tricked into making privileged requests?
