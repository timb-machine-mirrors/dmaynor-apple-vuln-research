# Settings .appex Confused Deputy Analysis

**Date:** 2026-03-14
**Target:** macOS 26 Tahoe (25D2140), A18 Pro (t8140)
**Focus:** 27 Settings extensions with `com.apple.private.admin.writeconfig` entitlement

## Executive Summary

27 Settings .appex extensions in `/System/Library/ExtensionKit/Extensions/` hold the `com.apple.private.admin.writeconfig` entitlement, granting access to writeconfig — a root-level XPC service with `(allow default)` sandbox and TCC manager capabilities (Accessibility, Full Disk Access, PostEvent, Screen Capture).

**Key findings:**
1. All 27 extensions are URL-activatable from any unprivileged process via `x-apple.systempreferences:` scheme
2. Extensions use SFAuthorization (password dialog) as the only gate before writeconfig operations
3. The authorization dialog is the sole confused deputy barrier — no intermediate entitlement check
4. Sharing.appex controls SSH, VNC/Screen Sharing, ARD, SMB file sharing — all via writeconfig
5. SecurityPrivacyExtension.appex directly manages TCC services (Accessibility, Screen Capture, FDA)
6. Network.appex controls firewall (socketfilterfw) via writeconfig

## 1. Complete Extension Inventory

### Extensions with writeconfig entitlement (27 total)

| Extension | Bundle ID | Entitlement Count | High-Value |
|---|---|---|---|
| AboutExtension.appex | com.apple.SystemProfiler.AboutExtension | ~40 | No |
| AccessibilitySettingsExtension.appex | com.apple.Accessibility-Settings.extension | ~30 | No |
| AccessibilitySettingsWidgetExtension.appex | com.apple.AccessibilitySettingsWidgetExtension | ~5 | No |
| AirDropHandoffExtension.appex | com.apple.AirDrop-Handoff-Settings.extension | ~10 | No |
| AppleIDSettings.appex | com.apple.systempreferences.AppleIDSettings | ~40 | Medium |
| ControlCenterSettings.appex | com.apple.ControlCenter-Settings.extension | ~5 | No |
| ControlCenterSettingsIntents.appex | com.apple.controlcenter.ControlCenterSettingsIntents | ~10 | No |
| DateAndTime Extension.appex | com.apple.Date-Time-Settings.extension | ~10 | No |
| DateTimeIntentsExtension.appex | com.apple.settings-intents.DateTimeIntents | ~5 | No |
| DisplaysExt.appex | com.apple.Displays-Settings.extension | ~10 | No |
| FamilySettings.appex | com.apple.Family-Settings.extension | ~20 | No |
| InternetAccountsSettingsExtension.appex | com.apple.Internet-Accounts-Settings.extension | ~20 | No |
| Localization.appex | com.apple.Localization-Settings.extension | ~10 | No |
| LockScreen.appex | com.apple.Lock-Screen-Settings.extension | ~12 | Medium |
| **Network.appex** | **com.apple.Network-Settings.extension** | **~17** | **HIGH** |
| PowerPreferences.appex | com.apple.Battery-Settings.extension | ~10 | Low |
| PrinterScannerSettings.appex | com.apple.Print-Scan-Settings.extension | ~5 | No |
| ScreenTimePreferencesExtension.appex | com.apple.Screen-Time-Settings.extension | ~10 | No |
| **SecurityPrivacyExtension.appex** | **com.apple.settings.PrivacySecurity.extension** | **~90** | **CRITICAL** |
| **Sharing.appex** | **com.apple.Sharing-Settings.extension** | **~22** | **CRITICAL** |
| **StartupDisk.appex** | **com.apple.Startup-Disk-Settings.extension** | **~18** | **HIGH** |
| TimeMachineSettings.appex | com.apple.Time-Machine-Settings.extension | ~6 | Medium |
| **Touch ID & Password.appex** | **com.apple.Touch-ID-Settings.extension** | **~17** | **HIGH** |
| **UsersGroups.appex** | **com.apple.Users-Groups-Settings.extension** | **~24** | **CRITICAL** |
| VPN.appex | com.apple.NetworkExtensionSettingsUI.NESettingsUIExtension | ~5 | Medium |
| Wallpaper.appex | com.apple.Wallpaper-Settings.extension | ~5 | No |
| Wi-Fi.appex | com.apple.wifi-settings-extension | ~20 | Medium |

## 2. Extension Activation Mechanism

### Extension Point
All 27 extensions register as: `com.apple.Settings.extension.ui`

This means they are **only** hosted by the System Settings app — they cannot run standalone.

### URL Scheme Activation
All extensions set `allowsXAppleSystemPreferencesURLScheme = true` in their Info.plist.

**Activation from any unprivileged process:**
```bash
# Opens the extension inside System Settings
open "x-apple.systempreferences:<bundleID_or_legacyID>"
```

**Confirmed URL patterns that System Settings handles:**
- `x-apple.systempreferences:com.apple.settings.PrivacySecurity` (Security & Privacy)
- `x-apple.systempreferences:com.apple.preference.security` (legacy format works too)
- `x-apple.systempreferences:com.apple.preferences.sharing` (Sharing/Remote Access)
- `x-apple.systempreferences:com.apple.preferences.users` (Users & Groups)
- `x-apple.systempreferences:com.apple.preference.network` (Network/Firewall)
- `x-apple.systempreferences:com.apple.preference.startupdisk` (Startup Disk)

**Sub-pane anchors work:**
- `x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility`
- `x-apple.systempreferences:com.apple.preference.security?Privacy_AllFiles`
- `x-apple.systempreferences:com.apple.preference.security?Privacy_ScreenCapture`
- `x-apple.systempreferences:com.apple.preference.security?FDE` (FileVault)
- `x-apple.systempreferences:com.apple.preferences.sharing?Services_ARDService`
- `x-apple.systempreferences:com.apple.preferences.sharing?Services_sshd`

### Direct Access NOT Possible
- LaunchServices does NOT discover extensions by bundle ID (NOT FOUND for all)
- Direct XPC connection to extension bundle IDs: all INVALIDATED immediately
- Mach service lookup for extension bundle IDs: all INVALIDATED
- ExtensionKit classes (EXAppExtensionBrowserViewController, EXHostViewController): NOT available outside System Settings

**Conclusion:** Extensions can ONLY be activated through System Settings. URL scheme triggers System Settings to load the extension. There is no way to directly invoke the extension or its XPC interface from outside System Settings.

## 3. writeconfig Call Chain

### Architecture
```
Unprivileged Process
    |
    | open "x-apple.systempreferences:..."
    v
System Settings (com.apple.systempreferences)
    |
    | hosts extension via ExtensionKit
    v
Settings .appex Extension (runs in System Settings process space)
    |
    | SystemAdministration.framework
    | SFAuthorization (password prompt)
    v
writeconfig XPC Service (root, allow-default sandbox)
    |
    | TCC manager entitlements
    v
TCC database / system configuration / user management
```

### Key Framework: SystemAdministration.framework
All high-value extensions link `SystemAdministration.framework`, which provides:
- `SFAuthorization` — the password dialog class
- XPC connection management to writeconfig
- Protocol selection based on caller entitlements

### Authorization Flow
1. Extension calls `performForWindowID:withAuthorization:` or `createSharedConfiguration:authorizationStrings:`
2. SFAuthorization presents password dialog to user
3. On success, an AuthorizationRef is passed to writeconfig
4. writeconfig validates the caller has `com.apple.private.admin.writeconfig` entitlement
5. writeconfig validates authorization rights (e.g., `system.preferences.sharing`)
6. writeconfig executes privileged operation

### Authorization Rights Per Extension
| Extension | Authorization Rights |
|---|---|
| SecurityPrivacy | system.preferences, system.preferences.security, system.preferences.energysaver, system.preferences.network, system.preferences.sharing, system.preferences.softwareupdate, system.preferences.startupdisk, system.preferences.timemachine, system.services.directory.configure |
| Sharing | system.preferences, system.preferences.sharing, system.sharepoints.*, system.sharing.admin |
| UsersGroups | system.csfde.requestpassword, system.preferences.accounts, system.services.directory.configure |
| Network | system.preferences.network, system.services.systemconfiguration.network |
| StartupDisk | system.preferences.startupdisk |

**Notable:** SecurityPrivacyExtension has authorization rights for ALL preference domains — it can authorize operations across the entire Settings scope.

## 4. Highest-Value Targets (Confused Deputy Candidates)

### CRITICAL: SecurityPrivacyExtension.appex
**Bundle ID:** com.apple.settings.PrivacySecurity.extension
**What it controls:**
- TCC services: Accessibility, Screen Capture, Full Disk Access, Automation, Camera, Microphone, Audio Capture, Developer Tools, PostEvent
- Gatekeeper settings (`com.apple.private.syspolicy.gatekeeper-override`, `gatekeeper.settings-management`)
- FileVault (`com.apple.private.AuthenticationServicesAgent.fileVaultRecoveryKeys`)
- Location services (`com.apple.locationd.authorizeapplications`)
- Lockdown Mode (`com.apple.private.lockdownmoded.read-write`)
- System extension management (`com.apple.private.system-extensions.manager`)
- Apple Intelligence privacy (`com.apple.private.intelligenceplatform.use-cases`)
- Kext policy management (`com.apple.private.security.syspolicy.kext-policy-management`)

**Entitlements of note:**
- `com.apple.private.tcc.manager.access.delete` — can DELETE TCC entries
- `com.apple.private.tcc.manager.access.modify` — can MODIFY TCC entries
- `com.apple.private.tcc.manager.access.read` — can READ TCC entries
- `com.apple.private.tcc.manager.service-composition` — TCC service composition
- `com.apple.private.syspolicy.gatekeeper-override` — override Gatekeeper
- `com.apple.private.findmymac.locking` — Find My Mac locking
- 90+ total entitlements (most of any Settings extension)

**URL trigger:** `open "x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility"`

### CRITICAL: Sharing.appex
**Bundle ID:** com.apple.Sharing-Settings.extension
**What it controls:**
- SSH/Remote Login (`setSSHServerEnabled:`, `com.apple.access_ssh`)
- Screen Sharing / VNC (`setScreenSharingEnabled:`, `writeVNCPassword:`, `com.apple.access_screensharing`)
- Apple Remote Desktop (`setARDEnabled:`, ARD user management, privilege control)
- File Sharing (SMB/AFP, share point management)
- Firewall awareness (`com.apple.private.appfirewallclient`)
- `com.apple.private.tcc.manager.access.modify` — can modify TCC
- `com.apple.private.tcc.manager.access.read`
- `com.apple.private.screensharing.xpcaccepted`
- `com.apple.private.canmodifysharepoints`

**URL triggers:**
- `open "x-apple.systempreferences:com.apple.preferences.sharing?Services_ARDService"`
- `open "x-apple.systempreferences:com.apple.preferences.sharing?Services_sshd"`
- `open "x-apple.systempreferences:com.apple.preferences.sharing?Services_ScreenSharing"`

### CRITICAL: UsersGroups.appex
**Bundle ID:** com.apple.Users-Groups-Settings.extension
**What it controls:**
- User account creation and management (`com.apple.private.opendirectoryd.identity`, `modify_uuid`)
- Password management (`com.apple.authorization.extract-password`, `com.apple.private.CoreAuthentication.SPI`)
- Secure Token authorization (`com.apple.private.LocalAuthentication.ExtractCredential`)
- Platform SSO password changes (`com.apple.private.platformsso.passwordchange`)
- Find My Device account modification (`com.apple.private.icloud.findmydevice.account.modify`)

### HIGH: Network.appex
**Bundle ID:** com.apple.Network-Settings.extension
**What it controls:**
- Firewall (socketfilterfw) — enable/disable, rules, stealth mode, application allow/block
- Wi-Fi scanning, association, priority
- Network configuration (`system.services.systemconfiguration.network`)
- `com.apple.private.appfirewallclient` — direct firewall control

### HIGH: StartupDisk.appex
**Bundle ID:** com.apple.Startup-Disk-Settings.extension
**What it controls:**
- Boot policy (`com.apple.private.security.bootpolicy`)
- NVRAM access (`com.apple.private.iokit.system-nvram-allow`)
- FileVault keystore (`com.apple.keystore.filevault`)
- Destructive storage operations (`com.apple.private.storagekitd.destructive`)
- Preboot/Recovery volume access

### HIGH: Touch ID & Password.appex
**Bundle ID:** com.apple.Touch-ID-Settings.extension
**What it controls:**
- Biometric enrollment and management (`biometrickit.allow-enroll`, `allow-id-mgmt`, `allow-config`)
- Unlock manager (`com.apple.private.sharing.unlock-manager`)
- Octagon (security key management) (`com.apple.private.octagon`)
- Platform SSO password changes

## 5. Confused Deputy Attack Assessment

### Attack Scenario
An unprivileged application could:
1. Open a specific Settings pane via URL scheme (no permission required)
2. System Settings loads the .appex extension with all its entitlements
3. The extension presents a UI that requires admin password to unlock
4. **The password dialog is the ONLY barrier** between the attacker and the privileged operation

### What Makes This Interesting
1. **URL-triggerable from any app**: `NSWorkspace openURL:` with `x-apple.systempreferences:` works from any process
2. **No entitlement required to trigger**: Any app can open any Settings pane
3. **Extensions inherit massive entitlements**: SecurityPrivacyExtension has 90+ entitlements including TCC manager
4. **Single authorization gate**: Only an admin password dialog separates the trigger from the privileged operation
5. **Sub-pane targeting**: Anchors like `?Privacy_Accessibility` navigate directly to the sensitive section

### What Limits Exploitability
1. **Password dialog required**: SFAuthorization presents a modal password dialog for privileged operations
2. **User interaction needed**: The dialog requires the user to type their admin password
3. **Extension runs inside System Settings**: Not directly callable — always mediated by System Settings app
4. **writeconfig validates caller entitlements**: Even if you could connect to writeconfig directly, it checks for `com.apple.private.admin.writeconfig`
5. **writeconfig validates authorization rights**: The AuthorizationRef must contain the correct right strings

### Potential Weaknesses
1. **Social engineering amplification**: An attacker can navigate to exactly the right Settings pane, so a phished "please enter your password" could seem legitimate
2. **Pre-authorized sessions**: If the user has already unlocked a Settings pane, the authorization may be cached — subsequent operations may not re-prompt
3. **URL parameter injection**: Need to test if URL parameters can influence extension behavior beyond navigation
4. **Authorization right confusion**: SecurityPrivacyExtension holds rights for ALL preference domains — could a TCC modification ride on a less-sensitive authorization?

## 6. Command-Line Triggers (Confirmed Working)

All of these are valid and will open System Settings to the specified pane:

```bash
# Security & Privacy (TCC, Gatekeeper, FileVault)
open "x-apple.systempreferences:com.apple.preference.security"
open "x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility"
open "x-apple.systempreferences:com.apple.preference.security?Privacy_AllFiles"
open "x-apple.systempreferences:com.apple.preference.security?Privacy_ScreenCapture"
open "x-apple.systempreferences:com.apple.preference.security?FDE"
open "x-apple.systempreferences:com.apple.preference.security?General"

# Sharing (SSH, VNC, ARD, File Sharing)
open "x-apple.systempreferences:com.apple.preferences.sharing"
open "x-apple.systempreferences:com.apple.preferences.sharing?Services_ARDService"
open "x-apple.systempreferences:com.apple.preferences.sharing?Services_sshd"
open "x-apple.systempreferences:com.apple.preferences.sharing?Services_ScreenSharing"
open "x-apple.systempreferences:com.apple.preferences.sharing?Services_PersonalFileSharing"

# Users & Groups
open "x-apple.systempreferences:com.apple.preferences.users"

# Network & Firewall
open "x-apple.systempreferences:com.apple.preference.network"

# Startup Disk
open "x-apple.systempreferences:com.apple.preference.startupdisk"

# Touch ID / Login Password
open "x-apple.systempreferences:com.apple.Touch-ID-Settings"
```

## 7. Recommendations for Further Research

1. **Authorization caching**: Test if unlocking one Settings pane pre-authorizes operations in other panes within the same session
2. **URL parameter fuzzing**: Test if parameters beyond the anchor can influence extension behavior
3. **Apple Events to System Settings**: Can AppleScript/Apple Events interact with the extension UI after it's opened?
4. **Accessibility API interaction**: Can an app use Accessibility APIs to click through the authorization dialog?
5. **Extension-to-extension communication**: Do extensions share authorization state within System Settings?
6. **writeconfig method enumeration**: The 60+ writeconfig methods need individual analysis for which require authorization and which don't

## Files

- Probe tool: `/Users/dmaynor/code/apple-vuln-research/tools/custom/settings-probe/settings_appex_probe.m`
- Probe results: `/Users/dmaynor/code/apple-vuln-research/artifacts/settings-probe/probe-results.txt`
- Full entitlements dump: `/Users/dmaynor/code/apple-vuln-research/artifacts/settings-probe/full-entitlements.txt`
- This analysis: `/Users/dmaynor/code/apple-vuln-research/artifacts/settings-probe/settings-appex-confused-deputy-analysis.md`
- Prior writeconfig analysis: `/Users/dmaynor/code/apple-vuln-research/findings/os/writeconfig-xpc-validation-analysis.md`
