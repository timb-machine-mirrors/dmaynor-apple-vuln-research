# writeconfig XPC Service Analysis

## Date: 2026-03-14
## Target: MacBook Neo (A18 Pro, macOS 26 Tahoe)

---

## 1. Binary Location & Identity

**Path:** `/System/Library/PrivateFrameworks/SystemAdministration.framework/XPCServices/writeconfig.xpc/Contents/MacOS/writeconfig`

- **Type:** Mach-O universal binary (x86_64 + arm64e), 387,360 bytes
- **Bundle ID:** `com.apple.systemadministration.writeconfig`
- **Package Type:** `XPC!` (XPC Service)
- **ServiceType:** `System` — runs as root in the system domain
- **Signed by:** Apple (Software Signing, Platform identifier 26)
- **Source files** (from build paths):
  - `WriteConfigDispatch.m` — XPC dispatch/listener
  - `WriteConfigFiles.m` — file operations
  - `WriteConfigGroups.m` — user/group management
  - `WriteConfigKeyChain.m` — keychain operations
  - `WriteConfigOthers.m` — miscellaneous
  - `WriteConfigSharing.m` — sharing services (SSH, VNC, SMB, firewall, NAT)
  - `WriteConfigUsers.m` — user account management
  - `SFAuthorizationExtentions.m` — authorization helpers

## 2. Service Registration

Registered in the **system domain** (launchctl):
```
system/com.apple.systemadministration.writeconfig
  type = XPCService
  state = not running (on-demand)
  spawn type = adaptive
  jetsam priority = 40
  exit timeout = 5
```

**Not** registered in the user (GUI) domain. It runs as root when triggered.

## 3. Sandbox Profile

**File:** `/System/Library/Sandbox/Profiles/com.apple.writeconfig.sb`

```scheme
(version 1)
(allow default)
(deny appleevent-send hid-control)
(deny file* (literal (param "PATH_TO_DENY")))
```

### Analysis

This is one of the most permissive sandbox profiles on the system:

- `(allow default)` — **ALL operations are allowed by default**
- Only 2 denies:
  1. `appleevent-send` and `hid-control` — cannot send AppleEvents or control HID
  2. `file*` on a parameterized `PATH_TO_DENY` — a single path can be blocked

The `PATH_TO_DENY` parameter is passed at sandbox initialization. The binary itself decides what path to deny. This is effectively **no sandbox** for filesystem operations.

## 4. Entitlements (Critical)

```xml
com.apple.private.AuthorizationServices: [com.apple.security.assessment.update]
com.apple.private.assessment.recording: true
com.apple.private.canmodifysharepointswithoutauthright: true
com.apple.private.coreservices.canaccessanysharedfilelist: read-write
com.apple.private.netfs.server.control: true
com.apple.private.security.storage-exempt.heritable: true
com.apple.private.security.storage.Messages: true
com.apple.private.security.storage.scripting: true
com.apple.private.syspolicy.gatekeeper.settings-management: true

com.apple.private.tcc.manager.access.modify:
  - kTCCServiceAccessibility
  - kTCCServiceSystemPolicyAllFiles
  - kTCCServicePostEvent
  - kTCCServiceScreenCapture

com.apple.private.tcc.manager.check-by-audit-token:
  - kTCCServiceSystemPolicyAllFiles

com.apple.rootless.storage.Accessibility: true
com.apple.rootless.volume.Preboot: true
com.apple.timed: true
com.apple.tzlink.allow: true
```

### High-Value Entitlements

| Entitlement | Impact |
|---|---|
| `tcc.manager.access.modify` (Accessibility, AllFiles, PostEvent, ScreenCapture) | Can **grant TCC permissions** to any app for these services |
| `security.storage-exempt.heritable` | Bypasses data protection, children inherit |
| `security.storage.Messages` | Can read Messages data |
| `security.storage.scripting` | Can access scripting-related storage |
| `rootless.storage.Accessibility` | Can write to SIP-protected Accessibility paths |
| `rootless.volume.Preboot` | Can write to Preboot volume |
| `syspolicy.gatekeeper.settings-management` | Can modify Gatekeeper settings |
| `canmodifysharepointswithoutauthright` | Share point modification without auth |

## 5. XPC Protocol Segmentation

The service exposes **6 different XPC protocols**, each gated by a different entitlement:

| Protocol | Required Entitlement |
|---|---|
| `XPCWriteConfigProtocol` | `com.apple.private.admin.writeconfig` |
| `XPCWriteConfigProtocol_DMAPD` | `com.apple.private.admin.writeconfig.dmapd` |
| `XPCWriteConfigProtocol_FileSharingOnly` | `com.apple.private.admin.writeconfig.enable-sharing` |
| `XPCWriteConfigProtocol_LanguageAndRegion` | `com.apple.private.admin.writeconfig.language-region` |
| `XPCWriteConfigProtocol_VoiceOver` | `com.apple.private.admin.writeconfig.voiceover` |
| `XPCWriteConfigSync` | (sync variant) |

**Additional entitlements checked:**
- `com.apple.private.admin.writeconfig.imkey`
- `com.apple.private.admin.writeconfig.usersme`

### Client Validation

The binary performs a **3-layer client check**:
1. **Path validation:** Client must be in `/System/` or `/usr/` or `/usr/local/`
2. **Code signature validation:** `SecCodeCheckValidity`, `SecCodeCopyGuestWithAttributes`
3. **Entitlement check:** `SecTaskCopyValueForEntitlement` for the specific protocol entitlement

If any check fails: `"Access denied! Client path: %@, bundle id: %@"`

**Known authorized clients:**
- `com.apple.DirectoryUtility`
- `com.apple.finder` (has `writeconfig.enable-sharing` entitlement)
- `com.apple.systempreferences`
- TimeZoneAdminTool (has `writeconfig` entitlement)
- TimeZoneService XPC (has `writeconfig` entitlement)
- UniversalAccess remote service

## 6. Exposed Operations (Attack Surface)

### File Operations (arbitrary as root)
- `removeFileAtPath:_withAuthorization:` — delete any file
- `asyncRemoveFileAtPath:authorization:result:` — async delete
- `asyncSecurelyRemoveFileAtPath:withOptions:authorization:result:` — secure delete
- `movePath:toPath:_withAuthorization:` — move/rename files
- `createPath:attributes:_withAuthorization:` — create directories
- `createFileWithContents:path:attributes:_withAuthorization:` — create files with content
- `setOwner:group:forDirectory:_withAuthorization:` — chown
- `setCopyPermissionsForNodeAtPath:authorization:result:` — set permissions
- `directorySizeAtPath:authorization:result:` — read directory metadata

### System Configuration
- `scSetComputerName:_withAuthorization:` — change computer name
- `scSetZeroConfName:_withAuthorization:` — change Bonjour name
- `scWriteDomains:forKey:_withAuthorization:` — write SC preferences
- `setMachineString:forKey:inDomain:forHost:authorization:result:` — write any machine pref
- `setMachineArray/Bool/Data/Dictionary/Int:...` — write typed prefs
- `setMachinePreferencesForDomain:authorization:result:` — bulk pref write

### Service Control
- `setInetDServiceEnabled:enabled:authorization:result:` — enable/disable services (SSH, etc.)
- `setNSCProtocolEnabled:enabled:authorization:result:` — enable network services
- `setARDEnabled:_withAuthorization:` — enable/disable Remote Desktop
- `setPrinterSharingEnabled:_withAuthorization:` — printer sharing
- `setRemoteListening:_withAuthorization:` — enable remote listening
- `setSSHBaseSystemEnabled:` — SSH on base system

### Firewall
- `setFirewallConfigurationData:_withAuthorization:` — modify firewall rules

### User/Group Management
- `createGroupWithName:realName:gid:authorization:reply:` — create groups
- `addMember:isGroup:toGroupName:authorization:reply:` — add to groups
- `removeMember:isGroup:fromGroupNamed:authorization:reply:` — remove from groups
- `setGroupName:newName:authorization:reply:` — rename groups
- `createHomeDirectory:authorization:result:` — create home dirs
- `setPreHashedPassword:forUserWithName:authorization:result:` — set passwords
- `setNAPrivs:forUserWithName:authorization:result:` — set privileges

### Keychain
- `storeKeyInSystemKeychain:forUser:serverURL:description:authorization:result:`
- `storeSystemKeychainPassword:account:service:authorization:result:`
- `setAutologinPassword:accountName:keychainPath:_withAuthorization:`
- `setGuestPassword:accountName:_withAuthorization:`
- `writeVNCPassword:_withAuthorization:`
- `setODSDPassword:accountName:_withAuthorization:`

### Power Management
- `writePowerManagerActivityProfile:_withAuthorization:`
- `writePowerManagerSystemPowerSettings:_withAuthorization:`
- `writePowerManagerUPSSettings:forKey:_withAuthorization:`
- `scheduleRepeatingPowerEvent:_withAuthorization:`
- `cancelAllRepeatingPowerEvents_withAuthorization:`

### Time/Date
- `setTime:_withAuthorization:` — set system time
- `setTimeZone:_withAuthorization:` — set timezone
- `setNTPServers:_withAuthorization:` — change NTP servers
- `setAutomaticTimeEnabled:_withAuthorization:`
- `use12HourClockForLoginWindow:_withAuthorization:`

### Security Policy
- `setRestrictAppInstallations:_withAuthorization:` — Gatekeeper settings
- `setLockSecurePrefs:authStrings:_withAuthorization:` — lock prefs
- `setCRAutoSubmitEnabled:_withAuthorization:` — crash reporter auto-submit
- `setThirdPartyApplicationDataSubmissionEnabled:_withAuthorization:`

### Process Control
- `killProcessID:withSignal:_withAuthorization:` — kill any process
- `sendSIGHUPToProcess:_withAuthorization:` — SIGHUP any process
- `suspendPerUserLaunchd:suspend:_withAuthorization:` — suspend user sessions

### NVRAM
- `issueNVRAMCommand:_withAuthorization:` — write NVRAM variables
- `issueNVRAMCommandSync:authorization:result:`

### Disk/Boot
- `createDiskImage:fromPath:asUID:authorization:result:` — create disk images
- `setStartupFromNetBootImage:_withAuthorization:` — change boot source
- `touchEFIResourceBuilder_withAuthorization:` — touch EFI resources
- `runKextcacheWithAuthorization:result:` — rebuild kext cache

### Network
- `scSaveNatPrefs:_withAuthorization:` — NAT/sharing config
- `setGuestForProtocol:enabled:authorization:result:` — guest access
- `requestNumberOfClientsForProtocols:authorization:result:`
- `nscServerShutdown:withDelay:authorization:result:`

## 7. Exploitation Analysis

### 7.1 Confused Deputy Potential: HIGH

writeconfig runs as root with `(allow default)` sandbox and powerful TCC entitlements. If an attacker can make an authorized client (e.g., Finder, System Settings) send crafted XPC messages, writeconfig will execute them with root privileges.

**Attack vectors:**
1. **Finder has `writeconfig.enable-sharing` entitlement** — if Finder can be made to connect to writeconfig and send messages via the `XPCWriteConfigProtocol_FileSharingOnly` protocol, it could modify sharing settings as root
2. **Any process in `/System/` or `/usr/` could potentially connect** if it also has the right entitlement

### 7.2 Authorization Bypass Potential: MEDIUM

Most methods take an `authorization:` parameter (external form of AuthorizationRef). The binary calls `verifyAuthorization:permitsRightString:` with right `system.preferences`. This right typically requires admin credentials but:
- The authorization check appears to be per-method, not per-connection
- If a method doesn't properly verify, it could be called without auth
- Some methods like `setSSHBaseSystemEnabled:` don't have `_withAuthorization:` suffix

### 7.3 TCC Manager Abuse: HIGH

The most dangerous entitlement is `com.apple.private.tcc.manager.access.modify` for:
- **kTCCServiceAccessibility** — grant accessibility to any app
- **kTCCServiceSystemPolicyAllFiles** — grant full disk access to any app
- **kTCCServicePostEvent** — grant event posting to any app
- **kTCCServiceScreenCapture** — grant screen capture to any app

If writeconfig can be tricked into calling `TCCAccessSetForBundleId` or `TCCAccessSetForPath` (which it imports), it could grant arbitrary TCC permissions.

### 7.4 Input Validation Concerns

- `setMachineString:forKey:inDomain:forHost:` — validates domain and key against allowlists (`allowedCFPreferencesDomain`, `allowedCFPreferencesKeys`), but validation uses regex (`SELF MATCHES %@`)
- `issueNVRAMCommand:_withAuthorization:` — has validation (`failed validation %@`), but NVRAM writes could be dangerous
- `killProcessID:withSignal:_withAuthorization:` — can kill any process by PID
- `setNTPServers:_withAuthorization:` — writes to `/etc/ntp.conf` — no apparent path traversal protection visible

### 7.5 The `PATH_TO_DENY` Sandbox Parameter

The sandbox only denies file operations on one parameterized path. If this path is empty or can be controlled, the sandbox effectively allows ALL file operations as root.

### 7.6 Methods Without `_withAuthorization:` Suffix

These methods may not require authorization:
- `setSSHBaseSystemEnabled:` — enable SSH without auth?
- `setLanguageRegionClient:` — set language without auth?
- `setVoiceOverClient:` — VoiceOver settings without auth?
- `setClientAuditToken:` / `setClientPath:` — client identity setters

## 8. Summary of Risk

| Factor | Rating | Detail |
|---|---|---|
| Sandbox | MINIMAL | `(allow default)` with 2 trivial denies |
| Privileges | ROOT | ServiceType=System, runs as root |
| TCC Powers | CRITICAL | Can grant Accessibility, Full Disk, Screen Capture, PostEvent |
| Attack Surface | LARGE | 60+ XPC methods across 6 protocols |
| Client Validation | MODERATE | Entitlement + path check, but path check only validates `/System/` or `/usr/` prefix |
| Authorization | MODERATE | Most methods check `system.preferences` right, but some may not |
| Input Validation | WEAK | Domain/key allowlists for prefs, but many methods take unchecked paths |

**Overall Risk: HIGH** — writeconfig is a privileged helper with near-unrestricted capabilities, protected primarily by entitlement checks on connecting clients. Its TCC manager entitlements make it a high-value target for privilege escalation. The `(allow default)` sandbox means if the entitlement check is bypassed, there are no further barriers.

## 9. Recommended Next Steps

1. **Fuzz the XPC interface** — send malformed messages to each protocol variant
2. **Test authorization bypass** — try calling methods with NULL/empty authorization data
3. **Map the allowlists** — determine exact `allowedCFPreferencesDomain` and `allowedCFPreferencesKeys` values
4. **Check PATH_TO_DENY** — determine what path is actually denied at sandbox init
5. **Test the path validation** — verify if symlinks or mount points can bypass `/System/` or `/usr/` prefix check
6. **Audit TCC method calls** — determine under what conditions `TCCAccessSetForBundleId` is called
7. **Check setSSHBaseSystemEnabled:** — this lacks `_withAuthorization:` — does it skip auth?
