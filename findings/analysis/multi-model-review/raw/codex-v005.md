OpenAI Codex v0.114.0 (research preview)
--------
workdir: /Users/dmaynor/code/apple-vuln-research
model: gpt-5.4
provider: openai
approval: never
sandbox: read-only
reasoning effort: none
reasoning summaries: none
session id: 019cf2a3-083f-74b3-b043-75e780840247
--------
user
You are reviewing an Apple Silicon vulnerability finding for a security research campaign. For this finding, answer:
1. Is the severity rating correct? If not, what should it be and why?
2. Is the PoC sufficient for a vendor (Apple) report? What's missing?
3. What is missing from the analysis?
4. Would you report this to Apple? Why or why not?
Be specific and actionable. Keep response under 500 words.

FINDING:
# writeconfig XPC Service: Client Validation Reverse Engineering

**Date:** 2026-03-14
**Target:** /System/Library/PrivateFrameworks/SystemAdministration.framework/XPCServices/writeconfig.xpc
**Binary:** Universal (x86_64 + arm64e)
**Chip:** A18 Pro (t8140), macOS 26 Tahoe

## Executive Summary

writeconfig is a privileged XPC service with `(allow default)` sandbox, TCC manager
capabilities (Accessibility, FDA, PostEvent, Screen Capture), and 60+ methods spanning
system configuration, user management, keychain operations, firewall control, power
management, and more. Its 3-layer client validation has one notable bypass path:
**SIP-disabled or internal-build fallback allows /usr/local/ binaries** to connect.

## 1. Client Validation Architecture

### Entry Point: `-[WriteConfigDispatch listener:shouldAcceptNewConnection:]`

Source file: `WriteConfigDispatch.m`

The validation runs in `shouldAcceptNewConnection:` and proceeds through three layers:

### Layer 1: Code Signature Validation

```
1. SecTaskCreateWithAuditToken(NULL, auditToken)
   - Gets SecTaskRef from the connecting client's audit token
   - If fails: logs "SecTaskCreateWithAuditToken failed!" and continues

2. _task:hasEntitlement:
   - Checks for specific entitlements using SecTaskCopyValueForEntitlement
   - Called with the entitlement string and the SecTaskRef

3. proc_pidpath(pid, buffer, 0x1000)
   - Gets the filesystem path of the connecting process

4. SecCodeCopyGuestWithAttributes(NULL, auditTokenDict, 0, &codeRef)
   - Gets SecCodeRef for the client process
   - If fails: logs "SecCodeCopyGuestWithAttributes error: %d"

5. SecCodeCheckValidity(codeRef, 0, NULL)
   - Validates the code signature with DEFAULT flags (no requirement)
   - NOTE: Passes NULL requirement - just checks "is it signed at all"
   - If fails: logs "SecCodeCheckValidity error: %d"

6. SecCodeCopyPath(codeRef, 0, &pathURL)
   - Gets the verified code path from the code signature

7. SecCodeCopySigningInformation(codeRef, 0, &infoDict)
   - Extracts kSecCodeInfoIdentifier (bundle ID) from signing info
```

### Layer 2: Path Prefix Check

After code signature validation, the client path is checked with `hasPrefix:`:

```
Path check sequence:
  IF isSIPDisabled() -> skip path check (allow any path)
  ELSE:
    IF clientPath hasPrefix: "/System/" -> PASS
    IF clientPath hasPrefix: "/usr/" -> PASS
    IF neither -> REJECT ("Access denied! Client path: %@, bundle id: %@")
```

**Key finding:** The path check uses `/usr/` which includes `/usr/local/`. This means
binaries installed by Homebrew (`/usr/local/bin/*`) or other third-party installers
pass the path prefix check.

### Layer 3: Entitlement-Based Protocol Selection

After path validation passes, entitlements determine which XPC protocol the client gets:

```
Entitlements checked (in order via _task:hasEntitlement:):
  1. com.apple.private.admin.writeconfig.enable-sharing (hasEnableSharingEntitlement)
  2. com.apple.private.admin.writeconfig.language-region (hasLanguageAndRegion)
  3. com.apple.private.admin.writeconfig.dmapd (hasDMAPDEntitlement)
  4. com.apple.private.admin.writeconfig.imkey (hasIMKeyEntitlement)
  5. com.apple.private.admin.writeconfig.usersme (hasUMEEntitlement)
  6. com.apple.private.admin.writeconfig.voiceover (voiceOverClient)

Logged: "hasEnableSharingEntitlement:%d, hasLanguageAndRegion:%d,
         hasDMAPDEntitlement:%d, hasIMKeyEntitlement:%d, hasUMEEntitlement:%d"
```

### Fallback Path (CRITICAL)

When the code signature check fails (e.g., unsigned binary in /usr/local/):

```
IF SecTaskCreateWithAuditToken succeeded AND hasEntitlement("com.apple.private.admin.writeconfig"):
  -> Continue to protocol selection (full access)

IF code signature fails:
  -> Check isSIPDisabled()
  -> If SIP disabled: check clientPath hasPrefix "/usr/local/"
  -> If NOT SIP disabled: check isInternalBuild()
  -> If internal build: check clientPath hasPrefix "/usr/local/"
  -> If match: allow connection but only get base XPCWriteConfigProtocol
```

### `isSIPDisabled()` Implementation

```c
bool isSIPDisabled(void) {
    return csr_check(2) == 0;  // CSR_ALLOW_UNRESTRICTED_FS = 0x2
}
```

Checks for CSR_ALLOW_UNRESTRICTED_FS flag (SIP filesystem protections disabled).

### `isInternalBuild()` Implementation

```c
bool isInternalBuild(void) {
    static int8_t cached = -1;
    if (cached != -1) return cached;
    struct stat sb;
    cached = (stat("/AppleInternal", &sb) == 0);
    return cached;
}
```

Checks if `/AppleInternal` directory exists. On production machines, this directory
does not exist. **This is NOT exploitable** - creating `/AppleInternal` requires SIP bypass.

## 2. Protocol-to-Entitlement Mapping

| Protocol Name | Required Entitlement | Access Level |
|---|---|---|
| `XPCWriteConfigProtocol` | `com.apple.private.admin.writeconfig` | Full - all _withAuthorization: methods |
| `XPCWriteConfigProtocol_VoiceOver` | `com.apple.private.admin.writeconfig.voiceover` | VoiceOver config only |
| `XPCWriteConfigProtocol_LanguageAndRegion` | `com.apple.private.admin.writeconfig.language-region` | Language/locale settings |
| `XPCWriteConfigProtocol_DMAPD` | `com.apple.private.admin.writeconfig.dmapd` | DMAPD (music sharing) |
| `XPCWriteConfigProtocol_FileSharingOnly` | `com.apple.private.admin.writeconfig.enable-sharing` | File sharing only |
| `XPCWriteConfigSync` | `com.apple.private.admin.writeconfig` (base) | Sync methods with authorization: param |
| `UsersWriteConfigSync` | (part of base) | User management |
| `GroupsWriteConfigSync` | (part of base) | Group management |
| `KeyChainWriteConfigSync` | (part of base) | Keychain operations |
| `FilesFinderWriteConfigSync` | (part of base) | File/Finder operations |
| `SharingWriteConfigSync` | (part of base) | Sharing service control |

### Protocol Selection Logic

Clients with `com.apple.private.admin.writeconfig` get the full `XPCWriteConfigProtocol`.
Clients with specialized entitlements get restricted protocol variants.

When a client has BOTH `hasEnableSharingEntitlement` AND lacks base writeconfig entitlement,
the protocol is set based on a priority chain. The `allowedCFPreferencesDomain` and
`allowedCFPreferencesKeys` properties are set per-protocol to restrict what preferences
can be modified.

## 3. Methods WITHOUT Authorization Suffix

### XPCWriteConfigSync Protocol Methods (all take `authorization:` parameter)

These use the external Authorization Framework (`authorization:` as NSData parameter).
Each method checks authorization internally using `AuthorizationCreateFromExternalForm`
and `AuthorizationCopyRights`. The authorization data is passed by the client.

```objc
// User management
addMember:isGroup:toGroupName:authorization:reply:
removeMember:isGroup:fromGroupNamed:authorization:reply:
removeMemberUUID:fromGroupNamed:authorization:reply:
createGroupWithName:realName:gid:authorization:reply:
setGroupName:newName:authorization:reply:
setPreHashedPassword:forUserWithName:authorization:result:
setNAPrivs:forUserWithName:authorization:result:

// File operations
asyncRemoveFileAtPath:authorization:result:
asyncSecurelyRemoveFileAtPath:withOptions:authorization:result:
createDiskImage:fromPath:asUID:authorization:result:
createHomeDirectory:authorization:result:
directorySizeAtPath:authorization:result:
setCopyPermissionsForNodeAtPath:authorization:result:

// Machine preferences (IMPORTANT - very broad)
setMachineString:forKey:inDomain:forHost:authorization:result:
setMachineArray:forKey:inDomain:forHost:authorization:result:
setMachineBOOLValue:forKey:inDomain:forHost:authorization:result:
setMachineData:forKey:inDomain:forHost:authorization:result:
setMachineDictionary:forKey:inDomain:forHost:authorization:result:
setMachineIntValue:forKey:inDomain:forHost:authorization:result:
setMachinePreferencesForDomain:authorization:result:

// Sharing / network services
setGuestForProtocol:enabled:authorization:result:
setInetDServiceEnabled:enabled:authorization:result:
setNSCProtocolEnabled:enabled:authorization:result:
requestNumberOfClientsForProtocols:authorization:result:
nscServerShutdown:withDelay:authorization:result:
nscServerCancelShutdown:refNum:authorization:result:

// NVRAM
issueNVRAMCommandSync:authorization:result:

// Keychain
storeKeyInSystemKeychain:forUser:serverURL:description:authorization:result:
storeSystemKeychainPassword:account:service:authorization:result:

// Other
notifyCFPreferencesOfImpendingUserDeletion:authorization:result:
```

### XPCWriteConfigProtocol Methods (all use `_withAuthorization:` suffix)

These carry authorization as an NSData blob appended to the method name:

```objc
// Date/Time
setTimeZone:_withAuthorization:
setNTPServers:_withAuthorization:
setAutomaticTimeEnabled:_withAuthorization:
setTime:_withAuthorization:
use12HourClockForLoginWindow:_withAuthorization:

// Power Management
writePowerManagerActivityProfile:_withAuthorization:
writePowerManagerSystemPowerSettings:_withAuthorization:
writePowerManagerUPSSettings:forKey:_withAuthorization:
cancelAllRepeatingPowerEvents_withAuthorization:
scheduleRepeatingPowerEvent:_withAuthorization:

// System Configuration
scSetComputerName:_withAuthorization:
scSetZeroConfName:_withAuthorization:
scWriteDomains:forKey:_withAuthorization:
scSaveNatPrefs:_withAuthorization:

// Sharing / Remote Access
setARDEnabled:_withAuthorization:
writeVNCPassword:_withAuthorization:
setPrinterSharingEnabled:_withAuthorization:
setRemoteListening:_withAuthorization:

// Firewall
setFirewallConfigurationData:_withAuthorization:

// Security
setRestrictAppInstallations:_withAuthorization:  (Gatekeeper)
setLockSecurePrefs:authStrings:_withAuthorization:

// File Operations
createFileWithContents:path:attributes:_withAuthorization:
createPath:attributes:_withAuthorization:
removeFileAtPath:_withAuthorization:
movePath:toPath:_withAuthorization:
setOwner:group:forDirectory:_withAuthorization:

// Process Control
killProcessID:withSignal:_withAuthorization:
sendSIGHUPToProcess:_withAuthorization:
suspendPerUserLaunchd:suspend:_withAuthorization:

// Keychain / Passwords
setAutologinPassword:accountName:keychainPath:_withAuthorization:
setGuestPassword:accountName:_withAuthorization:
setODSDPassword:accountName:_withAuthorization:
setKeyForDomain:_withAuthorization:

// Boot / Recovery
setStartupFromNetBootImage:_withAuthorization:
setStartupFromNetBootImage:reportSuccessTo:_withAuthorization:
issueNVRAMCommand:_withAuthorization:
touchEFIResourceBuilder_withAuthorization:

// MCX / Parental Controls
kickMCXDForUID:_withAuthorization:
updateDSAppsForUser:bundleIDs:kickMCX:_withAuthorization:

// Find My Mac
setFMMGoodSamaritanMessage:_withAuthorization:

// Hardware
launchFibreConfig:_withAuthorization:
setXServeLockEnclosureState:_withAuthorization:

// Crash Reporter
setCRAutoSubmitEnabled:_withAuthorization:
setThirdPartyApplicationDataSubmissionEnabled:_withAuthorization:

// Misc
wakeup_withAuthorization:
```

### Methods with NEITHER (internal/accessor, not part of XPC protocols)

```objc
runKextcacheWithAuthorization:result:        // Takes auth, runs kextcache
wakeupWithAuthorization:reply:               // Reply-based wakeup variant
setSSHBaseSystemEnabled:                     // NO authorization parameter!
```

**`setSSHBaseSystemEnabled:`** is notable: it takes no authorization parameter. However,
it is an internal method (not part of any declared XPC protocol), so it cannot be
called directly by XPC clients - it would be called internally by other methods.

## 4. Confused Deputy Candidates

### Binaries with writeconfig Entitlements

| Binary | Entitlement | Attack Surface |
|---|---|---|
| `/usr/sbin/systemsetup` | `com.apple.private.admin.writeconfig` (full) | CLI tool, requires admin |
| `/usr/sbin/networksetup` | `com.apple.private.admin.writeconfig` (full) | CLI tool, requires admin |
| `/System/Library/CoreServices/Finder.app` | `writeconfig.enable-sharing` | GUI app, file sharing only |
| `/System/Library/CoreServices/VoiceOver.app` | `writeconfig.voiceover` | Accessibility tool |

### Settings Extensions (appex) with Entitlements

| Extension | Entitlement |
|---|---|
| `LockScreen.appex` | `writeconfig` (full) |
| `AccessibilitySettingsExtension.appex` | `writeconfig` (full) |
| `AccessibilitySettingsWidgetExtension.appex` | `writeconfig` (full) |
| `InternetAccountsSettingsExtension.appex` | `writeconfig` (full) |
| `Touch ID & Password.appex` | `writeconfig` (full) |
| `TimeMachineSettings.appex` | `writeconfig` (full) |
| `DateAndTime Extension.appex` | `writeconfig` (full) |
| `Wi-Fi.appex` | `writeconfig` (full) |
| `FamilySettings.appex` | `writeconfig` (full) |
| `AirDropHandoffExtension.appex` | `writeconfig` (full) |
| `PowerPreferences.appex` | `writeconfig` (full) |
| `VPN.appex` | `writeconfig` (full) |
| `ScreenTimePreferencesExtension.appex` | `writeconfig` (full) |
| `Localization.appex` | `writeconfig` (full) |
| `StartupDisk.appex` | `writeconfig` (full) |
| `PrinterScannerSettings.appex` | `writeconfig` (full) |
| `Network.appex` | `writeconfig` (full) |
| `SecurityPrivacyExtension.appex` | `writeconfig` (full) |
| `AboutExtension.appex` | `writeconfig` (full) |
| `AppleIDSettings.appex` | `writeconfig` (full) |
| `DateTimeIntentsExtension.appex` | `writeconfig` (full) |
| `DisplaysExt.appex` | `writeconfig` (full) |
| `Wallpaper.appex` | `writeconfig` (full) |
| `Sharing.appex` | `writeconfig` (full) |
| `UsersGroups.appex` | `writeconfig` (full) |
| `ControlCenterSettings.appex` | `writeconfig.usersme` (limited) |
| `ControlCenterSettingsIntents.appex` | `writeconfig.usersme` (limited) |

### Confused Deputy Vectors

1. **systemsetup / networksetup** - Both are CLI tools with full writeconfig entitlement.
   They are in `/usr/sbin/` (passes path check) and Apple-signed. If they have command
   injection or argument injection bugs, they could be used as confused deputies.

2. **Finder** - Has `writeconfig.enable-sharing` entitlement. Finder AppleScript is
   heavily sandboxed but historically has had TCC bypasses.

3. **Settings Extensions** - 25+ appex bundles have full `writeconfig` entitlement.
   These run inside the System Settings process. Any vulnerability in a Settings
   extension that allows controlled XPC method invocation would provide full
   writeconfig access.

4. **VoiceOver.app** - Has `writeconfig.voiceover` entitlement. VoiceOver has
   AppleScript support and historically broad accessibility permissions.

## 5. Probe Results

Testing from an unprivileged process (ad-hoc signed, in /Users/):

| Test | Result | Notes |
|---|---|---|
| Code signing validity | Valid (0) | Ad-hoc signed binary passes SecCodeCheckValidity |
| writeconfig entitlement | None | Expected - we're unprivileged |
| XPCWriteConfigSync connection | TIMEOUT | Connection interrupted after method call |
| XPCWriteConfigProtocol connection | TIMEOUT | Connection interrupted immediately |
| XPCWriteConfigProtocol_VoiceOver | TIMEOUT | Connection interrupted immediately |
| Raw NSXPCConnection (NSObject protocol) | ALIVE after 3s | Connection NOT rejected at transport level |

**Key observation:** The raw connection stays alive. The rejection happens at the
`shouldAcceptNewConnection:` level when the protocol-specific interface is set up.
The validation check rejects based on:
1. Path not under /System/ or /usr/ (our binary is in /Users/)
2. No writeconfig entitlement

## 6. Potential Bypass Paths

### Path 1: /usr/local/ Binary (Requires SIP Disabled or Internal Build)
- Place a binary in `/usr/local/bin/`
- If SIP is disabled OR `/AppleInternal` exists, the fallback path allows connection
- Gets base `XPCWriteConfigProtocol` access
- **Status:** Not exploitable on production systems with SIP enabled

### Path 2: Symlink/Hardlink from /usr/ (MITIGATED)
- `SecCodeCopyPath` returns the real path from the code signature, not the filesystem path
- `proc_pidpath` gets the actual execution path
- Both are checked, so symlinks don't help

### Path 3: Homebrew Binary Injection (Path check passes, entitlement fails)
- A Homebrew binary in `/usr/local/` passes the path prefix check (`/usr/`)
- But it won't have `com.apple.private.admin.writeconfig` entitlement
- The entitlement check happens AFTER the path check
- **However:** On SIP-disabled systems, the fallback path allows connection without entitlement

### Path 4: Confused Deputy via Settings Extensions
- 25+ Settings extensions have full writeconfig entitlement
- If any extension has an XPC interface or URL handler that allows controlled input
  to trigger writeconfig calls, it could be used as a confused deputy
- **Priority target:** Extensions that handle user-provided data (Wi-Fi.appex,
  Network.appex, VPN.appex)

### Path 5: Authorization Data Forgery
- Methods take authorization as `NSData` (serialized AuthorizationExternalForm)
- `AuthorizationCreateFromExternalForm` deserializes it
- If an attacker can obtain a valid authorization ref from another context,
  they could serialize it and pass it to writeconfig
- The authorization check uses `system.preferences` right by default
- **Research needed:** Can authorization refs be stolen across process boundaries?

### Path 6: Null Authorization Handling
- Many methods receive authorization as NSData parameter
- If the authorization parameter is nil/empty, the method should fail at
  `AuthorizationCreateFromExternalForm` with "Authorization data is NULL"
- **Research needed:** Are there any methods that proceed despite null authorization?

## 7. writeconfig's Entitlements (Service-Side)

```
com.apple.private.tcc.manager.access.modify:
  - kTCCServiceAccessibility
  - kTCCServiceSystemPolicyAllFiles (FDA)
  - kTCCServicePostEvent
  - kTCCServiceScreenCapture

com.apple.private.tcc.manager.check-by-audit-token:
  - kTCCServiceSystemPolicyAllFiles

com.apple.private.AuthorizationServices:
  - com.apple.security.assessment.update

com.apple.rootless.storage.Accessibility: true
com.apple.rootless.volume.Preboot: true
com.apple.private.netfs.server.control: true
com.apple.private.canmodifysharepointswithoutauthright: true
com.apple.private.coreservices.canaccessanysharedfilelist: read-write
com.apple.private.security.storage-exempt.heritable: true
com.apple.private.security.storage.Messages: true
com.apple.private.security.storage.scripting: true
com.apple.private.syspolicy.gatekeeper.settings-management: true
com.apple.private.assessment.recording: true
com.apple.timed: true
com.apple.tzlink.allow: true
```

**Impact if exploited:** An attacker who can make authenticated calls to writeconfig
could modify TCC database entries for Accessibility, FDA, Screen Capture, and PostEvent.
This is effectively a TCC bypass.

## 8. High-Value Methods for Further Research

1. **`setInetDServiceEnabled:enabled:authorization:result:`** - Controls SSH, Screen Sharing,
   Apple Events via SMJobSetEnabled. Has TCC check for some services.

2. **`setMachineString:forKey:inDomain:forHost:authorization:result:`** - Writes arbitrary
   CFPreferences. Has domain/key validation but worth checking for bypasses.

3. **`killProcessID:withSignal:_withAuthorization:`** - Sends arbitrary signals to
   arbitrary PIDs. Could be used for DoS or process manipulation.

4. **`createFileWithContents:path:attributes:_withAuthorization:`** - Creates files
   with arbitrary contents and attributes. Path validation unknown.

5. **`issueNVRAMCommand:_withAuthorization:`** - NVRAM manipulation. Has validation
   but worth checking bypass.

6. **`setRestrictAppInstallations:_withAuthorization:`** - Controls Gatekeeper via
   SecAssessmentControl. Could weaken system security.

## 9. Linked Libraries (Attack Surface)

writeconfig links against 27 frameworks/libraries including:
- TCC.framework (TCCAccessSetForBundleId, TCCAccessSetForPath)
- FindMyMac.framework (FMMSetComputerName, FMMSetGoodSamaritanMessage)
- OpenDirectory.framework (user/group management)
- DiskManagement.framework (disk operations)
- ServiceManagement.framework (SMJobSetEnabled)
- Security.framework (keychain, code signing, authorization)
- MediaToolbox.framework (HDR settings)
- libBSDPClient (NetBoot)
- libcsfde/libCoreStorage (FileVault)

## Next Steps

1. Test `setMachineString:forKey:inDomain:forHost:authorization:result:` domain/key validation bypass
2. Test null authorization handling on each method
3. Investigate Settings extension XPC interfaces for confused deputy attacks
4. Check if authorization refs can be captured/replayed across sessions
5. Test from a binary placed in /usr/local/bin/ (with Homebrew) to verify path check behavior
mcp startup: no servers
codex
1. The severity is not correct. This should be `Informational` at most, or `Low` only if you can show a production-reachable confused deputy. The main claimed bypass requires `SIP disabled` or an `internal build`, which Apple will treat as unsupported / non-security-relevant for customer systems. The `/usr/` prefix including `/usr/local/` is not enough by itself because the service still requires the relevant entitlement or a non-production fallback path. As written, there is no demonstrated privilege escalation, sandbox escape, or TCC bypass on a default production system.

2. The PoC is not sufficient for an Apple report. What is missing:
- A reproduction on a stock production device with SIP enabled.
- Exact client code showing successful connection and successful invocation of a sensitive method.
- Expected vs actual behavior, with logs, return values, and crash-free repro steps.
- Proof that an unprivileged or less-privileged attacker gains capability they should not have.
- If the claim is confused deputy, a concrete deputy chain end-to-end, not just candidate binaries/extensions.
- If the claim is auth replay/forgery, an actual stolen/replayed `AuthorizationExternalForm` that works.

3. Missing analysis:
- Threat model: local attacker, sandboxed app, non-admin user, root-without-entitlement, etc.
- Default configuration reachability: what happens on production macOS 26 Tahoe with SIP enabled.
- Whether `com.apple.private.admin.writeconfig` is realistically obtainable outside Apple-signed code.
- Method-level authorization review: which rights are required per method, and whether any method is callable without valid authorization.
- Whether protocol selection alone grants meaningful attack surface absent entitlement/auth bypass.
- Whether the raw `NSXPCConnection` staying alive has any security significance or is just framework behavior.
- A concrete impact chain from service-side TCC capabilities to attacker-controlled TCC modification.
- Versioning/scope: whether this is new, regressed, or longstanding intended behavior.

4. I would not report this to Apple in its current form. Apple is likely to close it as expected behavior / not applicable to production because the only concrete bypass depends on SIP-disabled or internal environments. I would report only after one of these is proven:
- A production-reachable client validation bypass.
- A real confused deputy in an Apple-signed entitled client.
- A method that accepts forged/replayed/missing authorization and performs a privileged action.
- A production path to abuse the service’s TCC-related capabilities.

The best next step is to convert this from reverse engineering notes into one demonstrated exploit path on a stock system.
tokens used
6,589
1. The severity is not correct. This should be `Informational` at most, or `Low` only if you can show a production-reachable confused deputy. The main claimed bypass requires `SIP disabled` or an `internal build`, which Apple will treat as unsupported / non-security-relevant for customer systems. The `/usr/` prefix including `/usr/local/` is not enough by itself because the service still requires the relevant entitlement or a non-production fallback path. As written, there is no demonstrated privilege escalation, sandbox escape, or TCC bypass on a default production system.

2. The PoC is not sufficient for an Apple report. What is missing:
- A reproduction on a stock production device with SIP enabled.
- Exact client code showing successful connection and successful invocation of a sensitive method.
- Expected vs actual behavior, with logs, return values, and crash-free repro steps.
- Proof that an unprivileged or less-privileged attacker gains capability they should not have.
- If the claim is confused deputy, a concrete deputy chain end-to-end, not just candidate binaries/extensions.
- If the claim is auth replay/forgery, an actual stolen/replayed `AuthorizationExternalForm` that works.

3. Missing analysis:
- Threat model: local attacker, sandboxed app, non-admin user, root-without-entitlement, etc.
- Default configuration reachability: what happens on production macOS 26 Tahoe with SIP enabled.
- Whether `com.apple.private.admin.writeconfig` is realistically obtainable outside Apple-signed code.
- Method-level authorization review: which rights are required per method, and whether any method is callable without valid authorization.
- Whether protocol selection alone grants meaningful attack surface absent entitlement/auth bypass.
- Whether the raw `NSXPCConnection` staying alive has any security significance or is just framework behavior.
- A concrete impact chain from service-side TCC capabilities to attacker-controlled TCC modification.
- Versioning/scope: whether this is new, regressed, or longstanding intended behavior.

4. I would not report this to Apple in its current form. Apple is likely to close it as expected behavior / not applicable to production because the only concrete bypass depends on SIP-disabled or internal environments. I would report only after one of these is proven:
- A production-reachable client validation bypass.
- A real confused deputy in an Apple-signed entitled client.
- A method that accepts forged/replayed/missing authorization and performs a privileged action.
- A production path to abuse the service’s TCC-related capabilities.

The best next step is to convert this from reverse engineering notes into one demonstrated exploit path on a stock system.
