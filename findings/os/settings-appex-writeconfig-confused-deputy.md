# Finding: Settings .appex Extensions as Confused Deputy Candidates

**Date:** 2026-03-14
**Severity:** Medium (requires social engineering / user interaction)
**Target:** macOS 26 Tahoe, A18 Pro

## Summary

27 Settings .appex extensions hold `com.apple.private.admin.writeconfig` entitlement, granting access to a root XPC service with TCC manager capabilities. All are URL-activatable from any unprivileged process. The admin password dialog (SFAuthorization) is the sole barrier.

## Attack Surface

### Activation (No Permission Required)
Any process can navigate to any Settings pane:
```
open "x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility"
```

### Critical Extensions

**SecurityPrivacyExtension.appex** (90+ entitlements):
- TCC manager: delete/modify/read for Accessibility, FDA, Screen Capture, PostEvent
- Gatekeeper override
- FileVault recovery keys
- Lockdown Mode control
- System extension management
- Kext policy management

**Sharing.appex** (22 entitlements):
- SSH enable/disable (`setSSHServerEnabled:`)
- Screen Sharing/VNC (`setScreenSharingEnabled:`, `writeVNCPassword:`)
- Apple Remote Desktop (`setARDEnabled:`)
- File Sharing (SMB/AFP share points)
- TCC modify/read

**UsersGroups.appex** (24 entitlements):
- User account creation/deletion
- Password extraction (`com.apple.authorization.extract-password`)
- Secure Token management
- Platform SSO password changes

**Network.appex** (17 entitlements):
- Firewall (socketfilterfw) enable/disable/rules
- Wi-Fi configuration
- Network service proxy

### Call Chain
```
Attacker app -> URL scheme -> System Settings -> .appex (with writeconfig entitlement)
  -> SystemAdministration.framework -> SFAuthorization (password dialog)
  -> writeconfig XPC (root, allow-default sandbox, TCC manager)
```

## Why It's Not Directly Exploitable
1. SFAuthorization requires admin password for privileged operations
2. Extensions run only inside System Settings (not directly callable)
3. writeconfig validates caller entitlements AND authorization rights

## Why It Matters
1. **Social engineering amplification**: Attacker navigates to exact correct pane; user sees legitimate System Settings
2. **Authorization caching risk**: Once unlocked, the session may allow additional operations without re-prompting
3. **Massive entitlement surface**: SecurityPrivacyExtension alone has 90+ entitlements — any bug in authorization checking exposes all of them
4. **No entitlement to trigger**: Any sandboxed app can open these URLs
5. **Sub-pane targeting**: URL anchors navigate directly to TCC, FileVault, etc.

## Follow-Up Research
- [ ] Test authorization caching across panes within a session
- [ ] Check if Apple Events/Accessibility APIs can interact with unlocked Settings panes
- [ ] Fuzz URL parameters for parameter injection
- [ ] Enumerate writeconfig methods that may not require authorization
- [ ] Test if extensions share authorization state
