# Sandbox Follow-up Analysis

**Date:** 2026-03-14
**Target:** MacBook Neo (A18 Pro / t8140), macOS 26 Tahoe (25D2140)

---

## Task 1: mediaremoted Report-Only Sandbox

### Status: CONFIRMED -- Report-Only Sandbox (Violations Logged, NOT Blocked)

**Process:**
- PID: 324
- User: **root**
- Binary: `/System/Library/PrivateFrameworks/MediaRemote.framework/Support/mediaremoted`
- Sandbox profile: `/System/Library/Sandbox/Profiles/com.apple.mediaremoted.sb`

**Launchd plist:** `/System/Library/LaunchDaemons/com.apple.mediaremoted.plist`
- MachServices: `com.apple.mediacontrol.xpc`, `com.apple.mediaremoted.xpc`
- KeepAlive: yes (on non-successful exit)
- No sandbox designation in plist (profile applied via binary or framework)

**Key sandbox rules:**
```scheme
(allow (with report) default)                    ;; LINE 9 -- ALL operations ALLOWED, violations only LOGGED
(allow (with report) file-map-executable iokit-get-properties process-info* nvram*)
(allow (with report) dynamic-code-generation)
(deny mach-priv-host-port)                       ;; Only deny: host-priv port
```

**Security implications:**
- Root process with effectively NO sandbox enforcement
- Can access ANY file, ANY mach service, ANY IOKit device
- Only restriction: `mach-priv-host-port` (host-privileged port)
- IOKit access includes: Bluetooth (HCI, L2CAP, device), HID, RootDomain, AppleKeyStore
- Has network capabilities via AirPlay, CompanionLink
- Reads `/Applications` and `~/Library/Application Support` broadly

**Attack surface:**
- XPC service `com.apple.mediaremoted.xpc` and `com.apple.mediacontrol.xpc` are registered as MachServices
- Any unprivileged process can connect to these XPC endpoints
- If message handling has bugs, exploitation runs as root with no sandbox containment
- The daemon handles AirPlay, Bluetooth media controls, and DACP notifications -- complex protocol parsing

---

## Task 2: registerassistantservice File-Read Exploitation

### Status: CONFIRMED -- Unrestricted file-read* in Sandbox

**Process:**
- PID: 390
- User: **root**
- Binary: `/System/Library/Frameworks/CoreMediaIO.framework/Versions/A/Resources/com.apple.cmio.registerassistantservice`
- Sandbox profile: `/System/Library/Sandbox/Profiles/com.apple.cmio.registerassistantservice.sb`

**Launchd plist:** `/System/Library/LaunchDaemons/com.apple.cmio.registerassistantservice.plist`
- MachServices:
  - `com.apple.cmio.registerassistantservice`
  - `com.apple.cmio.registerassistantservice.system-extensions`
  - `com.apple.cmio.registerassistantservice.usernotification`
  - `com.apple.cmio.system-extensions`
  - `com.apple.continuitycaptureaudio.providerhelper.xpc`
  - `com.apple.continuitycaptureaudio.receiverhelper.xpc`

**Key sandbox rules:**
```scheme
(deny default)                    ;; Starts with deny-default
(allow process-info*)
(allow file-read*)                ;; LINE 18 -- UNFILTERED file-read* (reads ANY file on system)
(allow file-read-metadata)
```

**Entitlements of interest:**
- `com.apple.private.tcc.manager.check-by-audit-token` for `kTCCServiceCamera`
- `com.apple.private.system-extensions.extension-point`
- `com.apple.private.xpc.launchd.enable-disable-system-services` for `com.apple.cameracaptured`
- `com.apple.systemstatus.publisher.domains` for `media`

**Security implications:**
- Root daemon with unrestricted `file-read*` -- can read ANY file on the filesystem
- 6 MachServices registered, at least some accessible from unprivileged
- Handles camera/continuity capture system extensions -- complex input parsing
- If an XPC message can trigger the daemon to read a user-specified path and return contents, this is an arbitrary file read primitive
- Also has `IOSurfaceRootUserClient` and `AGXDeviceUserClient` IOKit access

**Preference injection surface:**
```scheme
(allow user-preference-read
       (preference-domain "com.apple.cmio")
       (preference-domain "com.apple.cmio.registerassistantservice")
       (preference-domain "kCFPreferencesAnyApplication")            ;; Reads global prefs
       (preference-domain "group.com.apple.secure-control-center-preferences.av"))
```
- Reads `kCFPreferencesAnyApplication` -- any app can write to this global domain
- If behavior changes based on preference values, unprivileged preference writes could influence daemon behavior

---

## Task 3: Daemons with Broad Preference Injection Surface

### Daemons Reading kCFPreferencesAnyApplication (50+ profiles)

The following high-value daemons read the global `kCFPreferencesAnyApplication` domain and are likely accessible via XPC from unprivileged processes:

| Daemon | Sandbox Type | Notable Access |
|--------|-------------|----------------|
| intelligenceplatformd | deny-default | AI/ML platform, writes to `com.apple.intelligenceplatform` |
| intelligenceplatform.IntelligencePlatformComputeService | deny-default | AI compute service |
| generativeexperiencesd | deny-default | Apple Intelligence, writes to `com.apple.sage` |
| intelligenceflow.intelligencecontextd | deny-default | Intelligence context |
| intelligenceflow.intelligenceflowd | deny-default | Intelligence flow |
| knowledgeconstructiond | deny-default | Knowledge graph |
| locationd | deny-default | Location services |
| healthd | deny-default | Health data |
| remotemanagementd | deny-default (was report-only) | MDM management |
| securityd | deny-default | Security/keychain |
| kernelmanagerd | deny-default | Kernel extension management |
| siriinferenced | deny-default | Siri inference |
| nearbyd | deny-default | Nearby device discovery |
| coreduetd | deny-default | Usage data |
| duetexpertd | deny-default | Background task scheduling |
| donotdisturbd | deny-default | Focus modes |

### Daemons That Write to kCFPreferencesAnyApplication

These are especially dangerous -- they can write preferences that other daemons read:

| Profile | Description |
|---------|-------------|
| `AudioAccessoryAssetManagementXPCService.sb` | Audio accessory assets |
| `com.apple.appinstalld.sb` | App installation |
| `com.apple.AssetCacheTetheratorService.sb` | Content caching |
| `com.apple.installcoordinationd.sb` | Install coordination |
| `com.apple.intelligentroutingd.sb` | Intelligence routing |
| `com.apple.milod.sb` | ML inference |
| `com.apple.STExtractionService.sb` | Structured text extraction |
| `findmylocateagent.sb` | Find My locate |
| `searchpartyuseragent.sb` | Find My search party |
| `SensingPredictXPCService.sb` | Sensing prediction |
| `SpatialAudioProfileXPCService.sb` | Spatial audio |

**Attack pattern:** If any of these writable daemons can be triggered to write attacker-controlled values to `kCFPreferencesAnyApplication`, those values are read by 50+ other daemons, potentially altering their behavior (file paths, feature flags, URL endpoints, etc.).

---

## Task 4: Report-Only and Allow-Default Sandbox Profiles

### Active Report-Only Profiles: `(allow (with report) default)`

These daemons have sandboxes that LOG violations but do NOT block them:

| # | Profile | Notable |
|---|---------|---------|
| 1 | `com.apple.accessoryupdaterd.sb` | Accessory firmware updates |
| 2 | `com.apple.auearlyboot.sb` | Audio early boot |
| 3 | `com.apple.email.AccountsUISupportService.sb` | Email account validation |
| 4 | `com.apple.FeatureAccessAgent.sb` | Feature access gating |
| 5 | `com.apple.icdd.sb` | Image Capture (running, PID 817, user: dmaynor) |
| 6 | `com.apple.Magnifier.sb` | Accessibility magnifier |
| 7 | **`com.apple.mediaremoted.sb`** | **Media remote (running, PID 324, root)** |
| 8 | `com.apple.MobileAccessoryUpdater.EAUpdaterService.sb` | EA accessory updater |
| 9 | `com.apple.MobileAccessoryUpdater.GenericKextUpdaterService.sb` | Generic kext updater |
| 10 | `com.apple.MobileAccessoryUpdater.ThunderboltAccessoryUpdaterService.sb` | Thunderbolt updater |
| 11 | `com.apple.MobileAccessoryUpdater.USBCAccessoryUpdaterService.sb` | USB-C updater |
| 12 | `com.apple.networkqualityd.sb` | Network quality testing |
| 13 | `com.apple.networkqualityrelay.sb` | Network quality relay |
| 14 | `com.apple.uarpassetmanagerd.sb` | UARP asset manager |
| 15 | `com.apple.UARPAssetManagerServiceMobileAsset.sb` | UARP mobile asset |
| 16 | `com.apple.uarpd.sb` | UARP daemon |
| 17 | `com.apple.uarphidd.sb` | UARP HID |
| 18 | `com.apple.uarppersonalizationd.sb` | UARP personalization |
| 19 | `com.apple.UARPUpdaterServiceAFU.sb` | UARP AFU updater |
| 20 | `com.apple.UARPUpdaterServiceHID.sb` | UARP HID updater |
| 21 | `com.apple.UARPUpdaterServiceLegacyAudio.sb` | UARP legacy audio |
| 22 | `com.apple.UARPUpdaterServiceUSBPD.sb` | UARP USB-PD updater |
| 23 | `sensornetd.sb` | Sensor network |

**Total: 23 report-only profiles**

### Active Allow-Default Profiles: `(allow default)`

These profiles allow ALL operations with no restrictions (except specific denies):

| # | Profile | Notable |
|---|---------|---------|
| 1 | `com.apple.writeconfig.sb` | System Preferences helper -- `(allow default)` with deny on appleevent-send, hid-control, and one parameterized path |
| 2 | `CryptegraftService.sb` | Cryptex service -- full access |
| 3 | `cryptex-session-default.sb` | Cryptex session default (version 2) -- full access |
| 4 | `darwin-container-default.sb` | Darwin container default (version 2) -- full access |

**Total: 4 allow-all profiles**

### Commented-Out (Inactive) Report-Only Profiles

Many profiles have `(allow (with report) default)` commented out with `;;`, indicating they were in "training wheels" mode during development and have since been tightened to `(deny default)`. Notable examples:
- `com.apple.remotemanagementd.sb` -- explicitly comments "Training wheels on/off"
- `com.apple.remindd.sb`
- `com.apple.appinstalld.sb`
- `com.apple.amp.mediasharingd.sb`

This pattern suggests Apple develops sandboxes iteratively: start permissive (report-only), tighten over time. The 23 still-active report-only profiles may be in transition or have been deprioritized.

---

## Task 5: remotemanagementd /private/tmp/rmd_test Path

### Status: SYMLINK RACE CONDITION POTENTIAL

**Sandbox rule (line 200-203 of com.apple.remotemanagementd.sb):**
```scheme
;; Read/write access to /tmp/rmd_test for making use of the file conduit
(allow file-read* file-write*
    (subpath "/private/tmp/rmd_test"))
```

**Comment in profile:** "for making use of the file conduit" -- this is a development/debug artifact.

**remotemanagementd details:**
- Runs as user `_rmd`, group `_rmd`
- Sandbox: deny-default (was report-only, now tightened)
- Has full home directory access for role account
- Has network access (mDNS, TCP outbound)
- Has keychain access
- Has IOKit access (AppleCredentialManagerUserClient, AppleKeyStoreUserClient)

**Test results:**
1. `/private/tmp/rmd_test` does NOT exist by default
2. Unprivileged user CAN create directory at this path: `mkdir -p /private/tmp/rmd_test` -- **success**
3. Unprivileged user CAN write files inside: `echo "test" > /private/tmp/rmd_test/testfile` -- **success**
4. Unprivileged user CAN create symlink: `ln -s /etc/passwd /private/tmp/rmd_test` -- **success**

**Attack scenario:**
1. The sandbox allows remotemanagementd to read/write anything under `/private/tmp/rmd_test`
2. `/private/tmp` is world-writable (sticky bit)
3. An unprivileged user can pre-create `/private/tmp/rmd_test` as a symlink to a sensitive location
4. If remotemanagementd follows the symlink, it operates on the symlink target with `_rmd` privileges
5. Since remotemanagementd has the sandbox rule as `(subpath ...)`, symlink resolution may allow accessing paths outside the sandbox intent

**Risk assessment:**
- The path appears to be a debug/test artifact ("rmd_test" naming)
- If remotemanagementd actually uses this path at runtime, a symlink race could redirect reads/writes
- The `_rmd` user likely has limited file access beyond the sandbox, but sandbox rules explicitly allow this path
- Combined with remotemanagementd's network access and credential handling, this could be a conduit for data exfiltration or privilege escalation
- Cleanup: symlink was removed after testing

---

## Summary of High-Priority Findings

### Critical
1. **mediaremoted (root, report-only sandbox)** -- Root daemon with effectively no sandbox. XPC services accessible from unprivileged. Complex media protocol parsing.
2. **registerassistantservice (root, unrestricted file-read*)** -- Can read any file. 6 XPC endpoints. If triggered to read attacker-specified paths, arbitrary file disclosure.

### High
3. **23 report-only sandbox profiles** -- All effectively unsandboxed. UARP cluster (10 profiles) is notable as firmware update services.
4. **4 allow-default profiles** -- writeconfig, CryptegraftService, cryptex-session-default, darwin-container-default have zero sandbox enforcement.
5. **remotemanagementd /private/tmp/rmd_test** -- Symlink race condition. Unprivileged users can pre-create this path as symlink. Debug artifact in production sandbox.

### Medium
6. **50+ daemons read kCFPreferencesAnyApplication** -- Including Apple Intelligence services, security daemons, and location services. Preference injection surface.
7. **11 profiles write kCFPreferencesAnyApplication** -- Can inject preferences read by 50+ other daemons. Cross-daemon influence chain.

### Recommended Next Steps
- [ ] Fuzz mediaremoted XPC interface (com.apple.mediaremoted.xpc, com.apple.mediacontrol.xpc) -- root + no sandbox
- [ ] Test registerassistantservice XPC for file path oracle / disclosure
- [ ] Monitor remotemanagementd behavior when /private/tmp/rmd_test exists as symlink
- [ ] Map which kCFPreferencesAnyApplication keys influence daemon behavior (file paths, URLs, feature flags)
- [ ] Audit UARP cluster for firmware update path traversal (10 report-only profiles)
