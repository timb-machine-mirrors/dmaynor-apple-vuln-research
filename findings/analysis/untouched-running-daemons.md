# Untouched Running Daemons — Attack Surface Assessment

**Date:** 2026-04-22
**Device:** Neo2 (A18, macOS 26.4.1)
**Source:** artifacts/live-state/neo-lsof-20260422.txt + local codesign/sandbox enumeration

Six root-running processes that have never appeared in any prior research finding. Ranked by assessed attack surface interest.

---

## 1. MTLCompilerService — HIGHEST INTEREST

**Binary:** `/System/Library/Frameworks/Metal.framework/Versions/A/XPCServices/MTLCompilerService.xpc/Contents/MacOS/MTLCompilerService`
**PID 476 (root), plus PIDs 1638, 1639, 1666 also root. 4 root instances + 8 user instances running.**
**XPC Service Type:** Application, `_MultipleInstances: true`

### Entitlements
- `com.apple.developer.hardened-process: true`
- That is the ONLY entitlement. No TCC, no keychain, no network.

### Sandbox
- Dedicated profile: `com.apple.mtlcompilerservice.sb`
- `(deny default)` — proper deny-all baseline
- Can read `/System`, `/usr/share`, `/Library/Preferences/Logging`
- Can write to `/Library/Logs/DiagnosticReports/MTLCompiler` and `/Library/Logs/Metal`
- Write access to `_TMPDIR` (parameterized temp)
- On apple-internal builds: full `/tmp` read/write and `/Library/GPUBundles` map-executable
- Mach-lookup allowed: `com.apple.logd`, `com.apple.system.notification_center`, `com.apple.analyticsd`, `com.apple.cfprefsd.agent`, `com.apple.cfprefsd.daemon`
- Allowed Mach traps include `mach_vm_copy`, `mach_memory_entry_ownership`, `task_get_special_port_from_user`

### Open Files (root instance)
- Standard txt mappings: GPUCompiler framework, Metal runtime libs, TensorOps rtlib (52MB), raytracing runtime
- FDs 0-2 to /dev/null, no network connections

### Attack Surface Assessment
**WHY THIS IS INTERESTING:** Any process that calls Metal shader compilation triggers this XPC service. An unprivileged app using Metal (any game, any GPU-accelerated app) sends shader bytecode to a root-running compiler. The compiler parses attacker-influenced AIR (Apple Intermediate Representation) bytecode as root.

- **XPC connection policy:** `ServiceType: Application` with `_MultipleInstances: true` means any process linking Metal.framework can trigger a connection. No entitlement check on the client side.
- **Parser attack surface:** The compiler loads `libair_rt_osx.rtlib`, `libresource_tracking_rt_osx.rtlib`, and the full GPUCompiler framework — all parsing untrusted shader IR.
- **Sandbox escape vector:** Write access to `/Library/Logs/DiagnosticReports/MTLCompiler` and `/Library/Logs/Metal` — if a write primitive is achieved, these are world-readable log directories.
- **Mach trap access:** `mach_vm_copy` and `task_get_special_port_from_user` in a compiler service is unusual — these are memory manipulation primitives.
- **No network, no keychain** — limits post-exploitation utility but root code exec is root code exec.

**VERDICT:** Top research target. Shader compilation as root from unprivileged input is a classic confused-deputy. The GPUCompiler framework is complex C++ parsing untrusted bytecode.

---

## 2. nesessionmanager — HIGH INTEREST

**Binary:** `/usr/libexec/nesessionmanager`
**PID:** 143 (root)

### Entitlements (heavily privileged)
- `com.apple.private.necp.match` / `com.apple.private.necp.policies` — can set network policies
- `com.apple.private.network.socket-delegate` — socket delegation
- `com.apple.private.networkextension.configuration` — NE config access
- `com.apple.private.system-extensions.extension-point` — manages system extensions
- `com.apple.private.system-keychain` — system keychain access
- `com.apple.private.skywalk.default-drop` / `observe-stats` — Skywalk network stack
- `com.apple.private.corewifi` — WiFi stack access
- `com.apple.wlan.authentication` — WLAN auth
- `com.apple.private.xpc.protected-services` — protected XPC
- `com.apple.runningboard.dontterminate` — cannot be killed by RunningBoard
- Keychain groups: `com.apple.certificates`, `com.apple.identities`

### Sandbox
- Dedicated profile: `com.apple.nesessionmanager.sb`
- `(allow file-read*)` — can read ALL files on the system
- `(allow network*)` — unrestricted network access
- `(allow signal)` — can signal any process
- `(allow process-fork)` + `(allow process-exec (literal "/usr/sbin/pppd") (with no-sandbox))` — **can fork pppd WITHOUT sandbox**
- Write access to `/Library/Keychains/System.keychain`, `/private/var/db/urlPrefilter`, NetworkExtension configs
- IOKit: `IOUserEthernetResourceUserClient`
- Authorization: `system.keychain.modify`

### Mach Services Provided
- `com.apple.nesessionmanager`
- `com.apple.nesessionmanager.content-filter`
- `com.apple.nesessionmanager.flow-divert-token`
- `com.apple.nesessionmanager.system-extensions`

### Open Files
- FDs 3, 6-9: NPOLICY (network policy descriptors)
- FD 4, 10: `[ctl com.apple.net.netagent id 3 unit 9]` — kernel netagent control socket

### Attack Surface Assessment
**WHY THIS IS INTERESTING:** This is the Network Extension session manager. It manages VPN, content filters, DNS proxies, and app proxies. Any app that configures a NetworkExtension (VPN apps, content filter apps, DNS-over-HTTPS apps) interacts with this daemon.

- **Exposed Mach services:** 4 services, including `content-filter` and `flow-divert-token` — these handle data-plane tokens from network extensions which can be third-party code.
- **The pppd escape:** `process-exec /usr/sbin/pppd (with no-sandbox)` is a sandbox escape primitive if nesessionmanager itself is compromised.
- **NECP policy control:** With `necp.policies` entitlement, a compromise here means controlling which traffic goes where for the entire system.
- **System keychain write:** Can modify System.keychain — certificate injection vector.
- **File read everything:** The sandbox allows `(allow file-read*)` — no file read restrictions at all.

**VERDICT:** High-value target. Network extension management with system keychain write, unrestricted file read, and the ability to exec pppd unsandboxed. Third-party VPN/content-filter apps are the entry point.

---

## 3. managedappdistributiond — HIGH INTEREST

**Binary:** `/System/Library/Frameworks/ManagedAppDistribution.framework/Support/managedappdistributiond`
**PID:** 1050 (root), also `_rmd` user instance (PID 1049) and user-space agent (PID 1497)
**Binary size:** 10.6MB — substantial codebase

### Entitlements (heavily privileged)
- `com.apple.private.AuthorizationServices`: uninstall, install app-store-software, install apple-software, install software.mdm-provided
- `com.apple.private.FairPlayIOKitUserClient.access` — FairPlay DRM IOKit access
- `com.apple.private.InstallCoordination.allowed` — can coordinate app installs
- `com.apple.private.system_installd.connection` — direct connection to system installer daemon
- `com.apple.private.uninstalld.client` — can trigger uninstalls
- `com.apple.private.store.privileged.task` — App Store privileged operations
- `com.apple.private.applemediaservices` — Apple Media Services
- `com.apple.private.MobileGestalt.AllowedProtectedKeys`: SerialNumber, UniqueDeviceID
- `com.apple.keystore.absinthe` / `com.apple.keystore.sik.access` — attestation key access
- `com.apple.runningboard.terminateprocess` — can terminate other processes
- `com.apple.private.managedclient.managedapps.install` — MDM managed app install
- `com.apple.private.remotemanagement.subscriber` — RemoteManagement subscriber

### Sandbox
- `(allow network-outbound)` — unrestricted outbound network
- `(allow system-socket)` — system sockets
- IOKit: `AppleKeyStoreUserClient`, `AppleNVMeEANUC` (NVMe user client!)
- Authorization: software install rights including `system.install.software`
- Mach-lookups to: appinstalld, containermanagerd, remotemanagementd.store, mdmclient

### Mach Services Provided
- `com.apple.managedappdistributiond.xpc`
- `com.apple.managedappdistributiond.xpc.agent`

### Open Files
- SQLite database in `/private/var/root/Library/Group Containers/group.com.apple.managedappdistributiond/`
- Cache.db, HTTPStorages — all under root's home
- Network: `[ctl com.apple.netsrc id 7 unit 43]` — active network source

### Attack Surface Assessment
**WHY THIS IS INTERESTING:** This daemon handles managed/enterprise app distribution. Even on non-MDM-managed Macs, it runs as root with install/uninstall entitlements.

- **Software install primitives:** Can install and uninstall software as root, including Apple software and App Store software. Compromise = arbitrary app installation.
- **FairPlay IOKit access:** Direct DRM kernel interface as root.
- **AppleNVMeEANUC IOKit:** Direct NVMe user client access — unusual for an app distribution daemon. This is a storage-layer IOKit interface running from a network-facing daemon.
- **Process termination:** `com.apple.runningboard.terminateprocess` means it can kill other processes.
- **Device identity:** Can read SerialNumber and UniqueDeviceID — useful for attestation spoofing.
- **Runs on non-MDM Macs:** The daemon is active even without MDM enrollment, meaning the attack surface exists on consumer devices.

**VERDICT:** High-value. A 10.6MB daemon with software install, process kill, NVMe IOKit, and FairPlay access. The XPC service accepts connections from the user-space agent, which is a potential confused-deputy path.

---

## 4. contextstored — MEDIUM-HIGH INTEREST

**Binary:** `/System/Library/PrivateFrameworks/CoreDuetContext.framework/Versions/A/Resources/contextstored`
**PID:** 133 (root), with user-space ContextStoreAgent (PID 586)

### Entitlements (data-rich)
- `com.apple.private.tcc.allow`: kTCCServiceCalendar, kTCCServiceAddressBook, kTCCServiceLiverpool (location)
- `com.apple.Contacts.database-allow` — direct contacts DB access
- `com.apple.CallHistory.sync.allow` — call history
- `com.apple.CommCenter.fine-grained`: notify-all, spi, data-usage, identity, phone, carrier-space
- `com.apple.locationd.activity` / `com.apple.locationd.effective_bundle` — location services
- `com.apple.private.biome.read-write`: Activity.Level, Display.Backlight, BatteryLevel, PluggedIn, ScreenLocked, TimeZone, NowPlaying
- `com.apple.rootless.storage.coreduet_knowledge_store` — SIP-protected storage access
- `com.apple.notify.root_access` — root notification posting
- `com.apple.rapport.people` — Rapport people data
- `com.apple.sharing.DeviceDiscovery` — device discovery

### Sandbox
- Dedicated profile: `com.apple.contextstored.sb`
- Read/write: `/private/var/db/CoreDuet` (Knowledge database)
- IPC: `ipc-posix-shm*` on name "contextstored" — shared memory IPC!
- Mach-lookups to: biome.access.system, locationd, windowserver, mediaremoted, corewifi

### Mach Services Provided
- `com.apple.coreduetd.context`

### Open Files (root instance, 21 fds)
- `/private/var/db/CoreDuet/Knowledge/knowledgeC.db` — the Knowledge database (open 3 times: read, write, WAL)
- 6 biome streams: Activity.Level, Display.Backlight, ScreenLocked, Power.BatteryLevel, Power.PluggedIn, _DKEvent.Activity.Level

### Attack Surface Assessment
**WHY THIS IS INTERESTING:** This is Apple's behavioral context engine. It aggregates location, contacts, call history, screen state, battery, activity level, and app usage into a single root-running daemon.

- **Data exfiltration value:** Compromise = complete behavioral profile. Calendar, contacts, call history, location, screen lock patterns, app usage patterns, battery/power patterns.
- **Shared memory IPC:** `ipc-posix-shm*` on "contextstored" — any process that can open this shared memory segment can read/write context data. The SHM name is predictable.
- **Biome stream writes:** Direct write access to Biome restricted streams as root — could poison behavioral data that feeds Siri Suggestions, Screen Time, and Apple Intelligence.
- **Knowledge database:** `knowledgeC.db` is the centralized behavioral database. Writable by this daemon.
- **User-space agent:** ContextStoreAgent runs as dmaynor and reads user-level biome streams including App.InFocus and ScreenTime.AppUsage — confused-deputy potential.

**VERDICT:** Medium-high for exploitation difficulty but extreme value. The shared memory IPC and biome write access are the most interesting primitives.

---

## 5. PlugInLibraryService — MEDIUM INTEREST

**Binary:** `/System/Library/Frameworks/NetFS.framework/Versions/A/XPCServices/PlugInLibraryService.xpc/Contents/MacOS/PlugInLibraryService`
**PID:** 268 (root), plus 5 user instances
**XPC Service Type:** Application

### Entitlements
- **NONE** — zero entitlements beyond platform signature

### Sandbox
- **NO dedicated sandbox profile found** — not in /System/Library/Sandbox/Profiles/

### Open Files (root instance)
- Only txt mappings (binary, dyld, logging plist) and /dev/null
- No network, no databases, no IOKit

### Attack Surface Assessment
**WHY THIS IS INTERESTING:** This is the NetFS plugin library host. It loads network filesystem plugins (SMB, NFS, AFP, WebDAV) for the Finder and other file management operations. It runs as root with NO entitlements and NO dedicated sandbox profile.

- **Plugin loading:** As a "PlugInLibraryService" in NetFS.framework, its purpose is to load and execute filesystem plugins. If the plugin loading path can be influenced, this is code execution as root.
- **No sandbox:** The absence of a dedicated sandbox profile for a root XPC service is notable. It may inherit a generic profile or run unsandboxed.
- **XPC ServiceType: Application:** Standard application-type XPC — any process using NetFS can trigger it.
- **Multiple instances:** 6 instances running (1 root, 5 user) suggests frequent use.
- **Low current fd count:** Only standard fds open, suggesting it is idle but available.

**VERDICT:** Medium interest. The lack of sandbox on a root plugin-loading service is the headline finding. Worth checking if plugin paths are user-controllable.

---

## 6. WiFiCloudAssetsXPCService — LOWER INTEREST

**Binary:** `/System/Library/PrivateFrameworks/WiFiPolicy.framework/XPCServices/WiFiCloudAssetsXPCService.xpc/Contents/MacOS/WiFiCloudAssetsXPCService`
**PID:** 325 (root), 580 (dmaynor)
**XPC Service Type:** Application

### Entitlements
- `com.apple.private.assets.accessible-asset-types`: com.apple.MobileAsset.WiFi
- `com.apple.wifi.cloudasset-access`
- Minimal entitlement set.

### Sandbox
- **NO dedicated sandbox profile found**

### Open Files
- Root instance: only /dev/null
- User instance: one unix socket `->0x4fc5ab0bc1aaf3bd`

### Attack Surface Assessment
- Fetches WiFi-related MobileAssets (likely WiFi network lists, known-network databases, hotspot configs)
- MobileAsset fetching involves downloading and parsing plists/archives from Apple CDN
- No dedicated sandbox profile for a root service that fetches remote assets
- Limited entitlements reduce post-exploitation value
- The unix socket on the user instance suggests XPC communication

**VERDICT:** Lower priority but the combination of remote asset fetching + no visible sandbox + root execution is worth a note.

---

## Summary: Priority Ranking

| Rank | Daemon | Key Attack Vector | Difficulty | Impact |
|------|--------|-------------------|------------|--------|
| 1 | **MTLCompilerService** | Shader bytecode parsing as root from any Metal app | Medium | Root code exec via compiler bug |
| 2 | **nesessionmanager** | VPN/content-filter XPC + pppd no-sandbox exec | Medium-Hard | Root + network policy + keychain + unsandboxed exec |
| 3 | **managedappdistributiond** | XPC from user agent + NVMe IOKit + install primitives | Medium | Root + software install + process kill |
| 4 | **contextstored** | Shared memory IPC + biome poisoning | Medium | Behavioral data exfil + data poisoning |
| 5 | **PlugInLibraryService** | Root plugin host with no sandbox | Unknown | Root code exec if plugin path controllable |
| 6 | **WiFiCloudAssetsXPCService** | Remote asset parsing as root, no sandbox | Hard | Root code exec via asset parsing |

## Recommended Next Steps

1. **MTLCompilerService:** Craft a malformed Metal shader and submit it via the public Metal API. Monitor for crashes in the root compiler instance. The GPUCompiler framework's AIR parser is the target.
2. **nesessionmanager:** Enumerate the 4 exposed Mach services from an unprivileged process. Check if `content-filter` or `flow-divert-token` accept data without entitlement checks.
3. **managedappdistributiond:** Connect to `com.apple.managedappdistributiond.xpc` from user space. Check if install/uninstall operations require additional authorization beyond the XPC connection.
4. **PlugInLibraryService:** Determine if NetFS plugin paths include any user-writable locations. Check the plugin discovery mechanism.
5. **contextstored:** Attempt to open the "contextstored" POSIX shared memory segment from an unprivileged process.
