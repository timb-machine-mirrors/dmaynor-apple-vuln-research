# Sandbox Profile Analysis — Security-Critical Daemons
## macOS 26 Tahoe (25D2140) — A18 Pro (t8140)
## Date: 2026-03-14

---

## Executive Summary

Of 13 high-value daemons analyzed, **7 have NO sandbox profile at all** (running unsandboxed as root or dedicated user). Among the sandboxed daemons, several have critically overpermissive rules including `(allow default)` (report-only), `(allow file*)`, and broad IOKit + network access combinations.

### Highest-Risk Findings

| # | Finding | Daemon | Risk |
|---|---------|--------|------|
| 1 | **`(allow file*)`** — full filesystem access | secinitd | CRITICAL |
| 2 | **`(allow (with report) default)`** — sandbox is report-only, NOT enforcing | mediaremoted | CRITICAL |
| 3 | **`(allow file-read*)`** unfiltered — reads any file on disk | registerassistantservice | HIGH |
| 4 | **`(allow process-info*)`** unfiltered — can inspect any process | registerassistantservice | HIGH |
| 5 | **7 unsandboxed root daemons** including security infrastructure | Multiple | HIGH |
| 6 | Network + broad file access combined | intelligenceflowd, intelligenceplatformd, remotemanagementd | HIGH |
| 7 | Extensive IOKit with GPU+ANE+AVE+ISP+JPEG | intelligencecontextd, h16camerad | MEDIUM |

---

## UNSANDBOXED DAEMONS (No Profile Found)

### 1. alwaysonexclavesd
- **Sandbox profile:** NONE
- **Runs as:** root (no UserName in plist)
- **Status:** Not running at time of check
- **Risk:** CRITICAL — root daemon with no sandbox, manages exclave lifecycle

### 2. configd
- **Sandbox profile:** NONE
- **Runs as:** root
- **PID:** 331 (running)
- **Risk:** HIGH — system configuration daemon, root, unsandboxed. Network-facing via SystemConfiguration framework. Reachable by any process via `com.apple.SystemConfiguration.configd`.

### 3. coreauthd (CoreAuthentication.daemon)
- **Sandbox profile:** NONE
- **Runs as:** root
- **PID:** 557 (running)
- **Risk:** HIGH — handles authentication (Touch ID, passwords). Root, unsandboxed.

### 4. storagekitd
- **Sandbox profile:** NONE
- **Runs as:** root
- **Risk:** HIGH — storage/disk management daemon, root, unsandboxed.

### 5. cryptexd
- **Sandbox profile:** NONE (cryptex-session-*.sb profiles exist but are for cryptex containers, not the daemon itself)
- **Runs as:** root
- **Risk:** HIGH — manages cryptex (security update) mounting. Root, unsandboxed.

### 6. sandboxd
- **Sandbox profile:** NONE
- **Runs as:** root (via DirectoryServices lookup)
- **PID:** 88293 (running)
- **Risk:** MEDIUM — the sandbox enforcement daemon itself runs unsandboxed. Intentional but noteworthy.

### 7. remoted
- **Sandbox profile:** NONE (com.apple.mediaremoted.sb exists but is for mediaremoted, not remoted)
- **Runs as:** root
- **PID:** 338 (running)
- **Risk:** HIGH — device management/pairing daemon, root, unsandboxed. Handles USB/network device communication.

### 8. aonsensed
- **Sandbox profile:** NONE
- **Runs as:** `_aonsensed` (dedicated user — not root)
- **Risk:** MEDIUM — runs as dedicated user (mitigates somewhat), but still no sandbox restrictions on IOKit/Mach/file access.

### 9. cameracaptured
- **Sandbox profile:** NONE (appleh16camerad.sb is for the camera HAL daemon, not cameracaptured)
- **Runs as:** `_cmiodalassistants` (dedicated user)
- **PID:** 552 (running)
- **Risk:** MEDIUM — ISP conclave host, runs as dedicated user but no sandbox.

---

## SANDBOXED DAEMONS — Detailed Analysis

---

### 10. intelligenceflowd
**Profile:** `/System/Library/Sandbox/Profiles/com.apple.intelligenceflow.intelligenceflowd.sb`

#### Default Policy
```
(deny default)
(deny file-map-executable process-info* nvram*)
(deny dynamic-code-generation)
```
Good baseline deny.

#### IOKit Access
```
(iokit-user-client-class "AppleKeyStoreUserClient")      — keychain/crypto
(iokit-user-client-class "AGXDeviceUserClient")           — GPU
(iokit-user-client-class "AGXCommandQueue")               — GPU command submission
(iokit-user-client-class "AGXDevice")                     — GPU device
(iokit-user-client-class "AGXSharedUserClient")           — GPU shared
(iokit-user-client-class "IOAccelContext")                — GPU accel
(iokit-user-client-class "IOAccelDevice")                 — GPU accel
(iokit-user-client-class "IOAccelSharedUserClient")       — GPU accel
(iokit-user-client-class "IOAccelSubmitter2")             — GPU submission
(iokit-user-client-class "IOAccelContext2")               — GPU accel v2
(iokit-user-client-class "IOAccelDevice2")                — GPU accel v2
(iokit-user-client-class "IOAccelSharedUserClient2")      — GPU accel v2
(iokit-user-client-class "IOSurfaceRootUserClient")       — IOSurface
(iokit-user-client-class "AppleVirtIONeuralEngineDeviceUserClient") — ANE
(iokit-user-client-class "H11ANEInDirectPathClient")      — ANE direct path
```
**15 IOKit classes** — full GPU + ANE stack.

#### Mach Service Access (35+ services)
Notable:
- `com.apple.appleneuralengine` — ANE
- `com.apple.biome.access.user` / `.system` — Biome behavioral data
- `com.apple.photos.service` — Photos library
- `com.apple.routined.registration` — Location routines
- `com.apple.locationd.registration` — Location services
- `com.apple.searchd` — Spotlight search
- `com.apple.parsecd` — Parsec (suggestions)
- `com.apple.coreduetd.people` — People/contact interaction data
- `com.apple.intelligenceplatform.View` — Intelligence platform
- `com.apple.containermanagerd` — Container management
- `com.apple.managedcorespotlightd` — Spotlight indexing
- `com.apple.windowserver.active` — Window server

#### File Access
- Read/write: `~/Library/IntelligenceFlow/`, `~/Library/Shortcuts/`, `~/Library/Assistant/SiriVocabulary/`
- Read/write: `~/Library/Caches/com.apple.intelligenceflow.intelligenceflowd`
- Read: CoreDuet People interaction database (`/private/var/db/CoreDuet/People/interactionC.db`)
- Read: Model catalog files, UnifiedAssetFramework
- Read: `~/Library/Trial`
- Read/write: temp dirs
- **Contacts import** — full contacts access via `contacts.sb`

#### Network Access
```
(system-network)
(allow network-outbound
    (literal "/private/var/run/mDNSResponder")
    (remote tcp))
```
**Full outbound TCP network access.**

#### Preference Domains (10 domains)
- `com.apple.intelligenceflow` (r/w)
- `com.apple.siri.DialogEngine` (r/w)
- `com.apple.humanunderstanding` (r/w)
- `kCFPreferencesAnyApplication` (read + managed)
- `com.apple.assistant`, `com.apple.assistant.backedup`
- `com.apple.GenerativeFunctions.GenerativeFunctionsInstrumentation`
- `com.apple.gms.availability`
- `com.apple.siri.generativeassistantsettings` (ChatGPT setting)
- `com.apple.UnifiedAssetFramework`, `com.apple.modelcatalog.ajax`

#### RISK ASSESSMENT
**HIGH** — This daemon combines:
- Full outbound TCP network
- GPU + ANE IOKit access (complex attack surface)
- Contacts database access
- CoreDuet people interaction data
- Location services
- Photos service
- Broad preference reads
- File extension issuing capability

**Attack vector:** If an attacker can influence intelligenceflowd (e.g., through malicious model data, crafted Shortcuts, or a Mach service it exposes), the daemon can exfiltrate contacts, location data, photos metadata, and interaction history over the network.

---

### 11. intelligencecontextd
**Profile:** `/System/Library/Sandbox/Profiles/com.apple.intelligenceflow.intelligencecontextd.sb`

#### IOKit Access — MOST EXTENSIVE of all Intelligence daemons
```
AGXDeviceUserClient, AGXCommandQueue, AGXDevice, AGXSharedUserClient  — GPU
IOAccelContext/Device/SharedUserClient (v1 and v2)                     — GPU accel
IOSurfaceRootUserClient                                                — IOSurface
AppleVirtIONeuralEngineDeviceUserClient, H11ANEInDirectPathClient      — ANE
AppleAVEUserClient, AppleAVE2UserClient                                — VIDEO ENCODE
AppleJPEGDriverUserClient                                              — JPEG HW
IOSurfaceAcceleratorClient                                             — Surface accel
IOGPUDeviceUserClient                                                  — GPU device
AppleKeyStoreUserClient                                                — Keychain
```
**19 IOKit classes** including video encoder and JPEG hardware — more than intelligenceflowd.

#### Mach Service Access (25+ services)
Notable additions beyond intelligenceflowd:
- `com.apple.mediaanalysisd.analysis` — Media analysis
- `com.apple.calaccessd` — Calendar access
- `com.apple.siriinferenced` — Siri inference
- `com.apple.coremedia.videocodecd.decompressionsession` — Video decode
- `com.apple.coremedia.videocodecd.compressionsession` — Video encode
- `com.apple.windowmanager.server` — Window manager
- `com.apple.CARenderServer` — Core Animation
- `com.apple.callkit.callcontrollerhost` — Call control
- `com.apple.dmd.policy` — Device management policy

#### Network Access
**NONE** — no network rules. This is good containment.

#### RISK ASSESSMENT
**MEDIUM-HIGH** — Extremely broad IOKit access (GPU + ANE + AVE video encoder + JPEG hardware) but no network access limits exfiltration. The video codec access (AppleAVE2UserClient) is historically a high-value exploit target.

---

### 12. intelligenceplatformd
**Profile:** `/System/Library/Sandbox/Profiles/com.apple.intelligenceplatformd.sb`

#### IOKit Access
Same GPU + ANE stack as intelligenceflowd (15 classes).

#### Network Access
```
(system-network)
(allow network-outbound
       (remote ip)
       (literal "/private/var/run/mDNSResponder"))
```
**Full outbound IP network access** (not just TCP — any IP protocol). The comment in the profile explicitly notes this is a temporary state:
```
;; Clean this up after Sports Action is moved to it's own appExtension
;; rdar://149009042
```
This is an acknowledged overpermission with an internal radar filed.

#### Mach Service Access
- `com.apple.biome.access.user/.system`
- `com.apple.intelligenceplatform.KnowledgeConstruction`
- `com.apple.intelligenceplatform.Coordination`
- `com.apple.photos.service`
- `com.apple.routined.registration`
- `com.apple.locationd.registration`
- `com.apple.duetactivityscheduler`
- `com.apple.mediaanalysisd.service.public`
- `com.apple.accountsd.accountmanager`
- `com.apple.parsecd`
- `com.apple.coreduetd.people`
- Contacts access via `contacts.sb`

#### RISK ASSESSMENT
**HIGH** — Full outbound IP + GPU/ANE IOKit + contacts + location + photos + people interaction data. The `(remote ip)` rule is even broader than intelligenceflowd's `(remote tcp)`. The TODO comment confirms Apple knows this is overpermissive.

---

### 13. intelligencetasksd
**Profile:** `/System/Library/Sandbox/Profiles/com.apple.intelligencetasksd.sb`

#### IOKit Access
```
(iokit-user-client-class "AppleKeyStoreUserClient")
```
**Minimal** — only keystore. Good.

#### Mach Service Access (5 services)
- `com.apple.lsd.mapdb`, `com.apple.lsd.modifydb`
- `com.apple.metadata.mds`
- `com.apple.biome.access.user`
- `com.apple.SetStoreUpdateService`
- `com.apple.duetactivityscheduler`
- `com.apple.backupd.sandbox.xpc`

#### Network Access
**NONE**

#### RISK ASSESSMENT
**LOW** — Well-contained. Minimal IOKit, no network, limited mach services.

---

### 14. aned
**Profile:** `/System/Library/Sandbox/Profiles/com.apple.aned.sb`

#### IOKit Access
```
(iokit-user-client-class "H11ANEInUserClient")         — ANE driver
(iokit-user-client-class "H1xANELoadBalancerClient")    — ANE load balancer
(iokit-user-client-class "IOSurfaceRootUserClient")     — IOSurface
```
**3 classes** — appropriately scoped to ANE only.

#### Mach Service Access
- `com.apple.powerlog.plxpclogger.xpc`
- `com.apple.PerfPowerTelemetryClientRegistrationService`

**Minimal** — only telemetry.

#### Preference Access
```
(deny user-preference* (with no-report))
```
**All preferences denied** — excellent.

#### Network Access
**NONE**

#### RISK ASSESSMENT
**LOW** — Well-sandboxed. Tight IOKit scope, no network, no preferences, minimal mach services.

---

### 15. wifip2pd
**Profile:** `/System/Library/Sandbox/Profiles/com.apple.wifip2pd.sb`

#### IOKit Access
```
IO80211APIUserClient           — WiFi API
IO80211AsyncEventUserClient    — WiFi events
IO80211P2PDaemonUserClient     — WiFi P2P (WiFi Aware)
IOUserUserClient               — Generic IOUserClient
AppleKeyStoreUserClient        — Keychain
RootDomainUserClient           — Power management
```
**6 classes** — WiFi + power + keychain.

#### Network Access
```
(allow system-socket)
(allow network-outbound (control-name "com.apple.net.netagent"))
```
Raw socket access via `system-socket` — can create raw network sockets.

#### Mach Service Access (10 services)
- `com.apple.private.corewifi.internal-xpc` — CoreWiFi internal
- `com.apple.SystemConfiguration.configd` — System config
- `com.apple.WirelessCoexManager` — Wireless coex
- `com.apple.NetworkSharing` — Network sharing
- `com.apple.securityd.ckks` — CloudKit Keychain Syncing
- `com.apple.managedconfiguration.profiled` — MDM profiles
- `com.apple.MobileInternetSharing` — Tethering

#### RISK ASSESSMENT
**MEDIUM** — WiFi-facing daemon with raw socket access and WiFi IOKit drivers. The `system-socket` permission is powerful. Combined with `IO80211P2PDaemonUserClient`, this is the WiFi Aware attack surface.

---

### 16. registerassistantservice (CMIO)
**Profile:** `/System/Library/Sandbox/Profiles/com.apple.cmio.registerassistantservice.sb`

#### CRITICAL FINDING: Broad unfiltered allow rules
```
(allow process-info*)
(allow file-read*)
```
**These are UNFILTERED.** This daemon can:
- Read ANY file on the filesystem
- Inspect ANY process

#### IOKit Access
```
(iokit-user-client-class "IOSurfaceRootUserClient")
(iokit-user-client-class "AGXDeviceUserClient")
```
GPU access for camera preview surfaces.

#### Mach Service Access (12 services)
- `com.apple.cmio.registerassistantservice` (self)
- `com.apple.sysextd` — System extensions
- `com.apple.tccd.system` / `com.apple.tccd` — TCC (privacy)
- `com.apple.containermanagerd`
- `com.apple.windowserver.active`
- `com.apple.UNCUserNotification` — User notifications

#### RISK ASSESSMENT
**HIGH** — `(allow file-read*)` without any filter means this daemon can read ANY file on the system including `/etc/shadow`, keychain databases, other apps' data. Combined with `(allow process-info*)`, it can enumerate all processes. This is a camera infrastructure daemon reachable via CMIO — if it can be triggered by unprivileged camera access, it's a confused deputy.

---

### 17. secinitd
**Profile:** `/System/Library/Sandbox/Profiles/com.apple.secinitd.sb`

#### CRITICAL FINDING
```
(allow file*)
```
**Full filesystem access** — read, write, create, delete, any operation on any file. This is effectively unsandboxed for file operations.

Additionally:
```
(allow file-write* (subpath "/private/var/folders"))
```
Redundant given the above.

#### Mach Service Access (13 services)
- `com.apple.containermanagerd`
- `com.apple.ContainerRepairAgent`
- `com.apple.SecurityServer`
- `com.apple.FSEvents`
- `com.apple.metadata.mds`
- `com.apple.UNCUserNotification`

#### Authorization Rights
```
(allow authorization-right-obtain
    (right-name "com.apple.app-sandbox.create-symlink"
                "com.apple.app-sandbox.set-attributes"
                "com.apple.app-sandbox.replace-file"))
```
Can create symlinks, set attributes, and replace files via authorization framework.

#### RISK ASSESSMENT
**CRITICAL** — `(allow file*)` grants unrestricted filesystem access. secinitd handles container creation and file migration for sandboxed apps. If an attacker can influence secinitd's operations (e.g., during app installation/migration), they could read/write arbitrary files. This daemon is also noted as killed by jetsam, meaning it restarts — potentially in a state an attacker can influence.

---

### 18. remotemanagementd
**Profile:** `/System/Library/Sandbox/Profiles/com.apple.remotemanagementd.sb`

#### File Access
```
(allow file-read* file-write* (home-subpath ""))
```
**Full read/write to entire HOME directory** of its role account.

Also:
- Read/write: `/private/var/db/ConfigurationProfiles/Settings`
- Read/write: `/private/tmp/rmd_test` (file conduit — test artifact in production?)
- Read/write: Keychain files
- Read: DEP data, LaunchServices

#### Network Access
```
(system-network)
(allow network-outbound
    (literal "/private/var/run/mDNSResponder")
    (remote tcp))
```
**Full outbound TCP.**

#### IOKit Access
```
(iokit-user-client-class "AppleCredentialManagerUserClient")
(iokit-user-client-class "AppleKeyStoreUserClient")
```
Credential manager + keychain hardware.

#### Mach Service Access (18+ services)
Notable:
- `com.apple.securityd` / `com.apple.securityd.xpc` / `com.apple.SecurityServer` — Security framework
- `com.apple.securityd.systemkeychain` — **System keychain**
- `com.apple.CoreAuthentication.daemon` — Authentication
- `com.apple.mobileactivationd` — Device activation
- `com.apple.remoted` — Device management
- `com.apple.mdmclient.daemon.unrestricted` — **Unrestricted MDM client**
- `com.apple.ManagedClient.cloudconfigurationd` — Cloud config
- `com.apple.cookied` — Cookie storage
- `com.apple.accountsd.accountmanager` — Accounts

#### Preference Domains (6 domains)
- `com.apple.remotemanagementd` (r/w)
- `kCFPreferencesAnyApplication`
- `com.apple.CFNetwork`, `com.apple.nsurlcache`, `com.apple.security`
- `com.apple.mdmclient`

#### Authorization Rights
```
(allow authorization-right-obtain
    (right-name "com.apple.trust-settings.admin"))
```
**Can modify trust settings** — certificate trust administration.

#### RISK ASSESSMENT
**HIGH** — Network + file access + system keychain + credential manager IOKit + MDM unrestricted client + trust settings modification. This daemon is the MDM/device management pipeline. The `/private/tmp/rmd_test` read/write path looks like a debug artifact that shipped to production (potential file conduit).

---

### 19. mediaremoted
**Profile:** `/System/Library/Sandbox/Profiles/com.apple.mediaremoted.sb`

#### CRITICAL FINDING: Report-Only Sandbox
```
(allow (with report) default)
(allow (with report) file-map-executable iokit-get-properties process-info* nvram*)
(allow (with report) dynamic-code-generation)
```
**The sandbox is in REPORT-ONLY mode.** Everything is allowed; violations are only logged. This is functionally equivalent to no sandbox.

#### IOKit Access (allowed by default, but explicitly listed)
```
IOBluetoothDeviceUserClient      — Bluetooth device
IOHIDResourceDeviceUserClient    — HID (input devices)
IOBluetoothHCIUserClient         — Bluetooth HCI
IOBluetoothL2CAPChannelUserClient — Bluetooth L2CAP
IOHIDLibUserClient               — HID library
RootDomainUserClient             — Power management
AppleKeyStoreUserClient          — Keychain
```

#### Mach Service Access
- `com.apple.BluetoothServices`
- `com.apple.AirPlayXPCHelper`
- `com.apple.CompanionLink`
- `com.apple.PairingManager`
- `com.apple.audio.audiohald`
- Multiple CoreMedia endpoint services

#### File Access
- Read: `/Applications` (all apps)
- Read: `~/Library/Application Support` (all app support data)

#### RISK ASSESSMENT
**CRITICAL** — Report-only sandbox means NO enforcement. This daemon has Bluetooth IOKit access (HCI + L2CAP), HID access, reads `/Applications` and `~/Library/Application Support`. It handles media remote control — reachable via Bluetooth from paired devices. A Bluetooth-accessible daemon with no real sandbox.

---

## CROSS-CUTTING ANALYSIS

### Confused Deputy Candidates (unprivileged-reachable + broad IOKit)

| Daemon | Reachable By | IOKit Classes | Risk |
|--------|-------------|---------------|------|
| registerassistantservice | Any app using camera (via CMIO) | AGXDeviceUserClient, IOSurface | HIGH — also has `(allow file-read*)` |
| intelligenceflowd | Apps via Siri/Intelligence APIs | 15 classes (GPU+ANE) | HIGH — plus network |
| intelligencecontextd | Intelligence framework | 19 classes (GPU+ANE+AVE+JPEG) | MEDIUM-HIGH |
| mediaremoted | Bluetooth devices, AirPlay | 7 classes (BT+HID) | CRITICAL — no enforcing sandbox |
| h16camerad | Camera access chain | AGX+ISP+ANE+AVE2+JPEG | HIGH |

### Preference Injection Targets (broad user-preference-read)

| Daemon | Domains Readable | Notable |
|--------|-----------------|---------|
| intelligenceflowd | 10 domains | ChatGPT settings, model catalog, Siri |
| intelligencecontextd | 5 domains | assistant, mediaremote, morphun |
| remotemanagementd | 6 domains | CFNetwork, security, MDM |
| registerassistantservice | 4 domains | CMIO, control center |
| h16camerad | prefix-match `com.apple.cmio*` | Broad prefix match |

### Network + File Access (Exfiltration Paths)

| Daemon | Network | File Access | Exfil Risk |
|--------|---------|-------------|------------|
| intelligenceflowd | TCP outbound | Contacts, CoreDuet people, photos, location | HIGH |
| intelligenceplatformd | ALL IP outbound | Contacts, CoreDuet people, location, Biome | CRITICAL |
| remotemanagementd | TCP outbound | Full HOME dir, keychain, config profiles | HIGH |
| mediaremoted | DEFAULT ALLOW | `/Applications`, `~/Library/Application Support` | CRITICAL |

### Broad File Read

| Daemon | Rule | Scope |
|--------|------|-------|
| secinitd | `(allow file*)` | ALL filesystem operations |
| registerassistantservice | `(allow file-read*)` | Read any file |
| mediaremoted | `(allow (with report) default)` | Everything (report only) |
| remotemanagementd | `(home-subpath "")` | Full HOME directory |

---

## RECOMMENDATIONS FOR FURTHER RESEARCH

1. **mediaremoted** — Verify if report-only sandbox is intentional or a development artifact that shipped. Test Bluetooth attack surface.
2. **secinitd** — Investigate jetsam kill behavior and whether restart state can be influenced.
3. **intelligenceplatformd** — The `(remote ip)` permission with rdar://149009042 suggests Apple knows this is wrong. Test what network access it actually uses.
4. **registerassistantservice** — Test if camera access from unprivileged apps triggers this daemon and whether the file-read* can be leveraged.
5. **remotemanagementd** — The `/private/tmp/rmd_test` write path should be investigated as a potential file conduit.
6. **Unsandboxed daemons** — Focus on configd, coreauthd, remoted, and storagekitd as they run as root with no restrictions.
7. **h16camerad** — ISP + ANE + AVE2 + JPEG hardware access with `iokit-get-properties` (all properties) is a large IOKit attack surface.
