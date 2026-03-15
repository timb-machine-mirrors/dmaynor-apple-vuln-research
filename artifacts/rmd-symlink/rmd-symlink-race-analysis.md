# remotemanagementd /private/tmp/rmd_test Symlink Race Analysis

**Date:** 2026-03-14
**Target:** macOS 26 Tahoe (25D2140), A18 Pro (t8140)
**Daemon:** remotemanagementd (RemoteManagement.framework)
**Severity Assessment:** Medium (requires specific trigger conditions)

## Summary

The remotemanagementd sandbox profile explicitly grants `file-read* file-write*` access to
`(subpath "/private/tmp/rmd_test")` for use by the "file conduit" — an alternative to HTTP
for Apple's Declarative Device Management (DDM) protocol. The path does not exist by default,
and an unprivileged user (UID 501) can pre-create it as a symlink, potentially redirecting
the daemon's file I/O to an attacker-controlled location.

## Findings

### 1. Daemon Configuration

- **Binary:** `/System/Library/PrivateFrameworks/RemoteManagement.framework/remotemanagementd`
- **Runs as:** `_rmd:_rmd` (UID 277, GID 277)
- **Home directory:** `/var/db/rmd` (permission denied to UID 501)
- **Activation:** On-demand via launchd (MachServices, notifications, background tasks)
- **Not always running:** Jetsam idle-exits it; last exit was `JETSAM_REASON_MEMORY_IDLE_EXIT`
- **SIP-protected:** Cannot `kickstart -k` to restart

**Launchd triggers:**
- Mach services: `com.apple.remotemanagementd`, `com.apple.remotemanagementd.store`, two APNS endpoints
- Notification: `com.apple.remotemanagement.accountsChanged`
- Distributed notification: `CPCloudConfigIsMDMv2Notification`
- Background tasks: periodic sync (daily), on-reboot task

### 2. Sandbox Profile (line 200-203 of com.apple.remotemanagementd.sb)

```scheme
;; Read/write access to /tmp/rmd_test for making use of the file conduit
(allow file-read* file-write*
    (subpath "/private/tmp/rmd_test")
)
```

Apple's own comment confirms this is for the "file conduit" feature.

### 3. Hardcoded URL in Binary

The string `file:///tmp/rmd_test/Status` is hardcoded in both:
- `/System/Library/PrivateFrameworks/RemoteManagement.framework/remotemanagementd`
- `/System/Library/PrivateFrameworks/RemoteManagement.framework/RemoteManagementAgent`

This is the base URL for the `RMFileConduit` class, which implements DDM file-based sync.
The `Status` subdirectory is where the daemon writes device status reports.

### 4. FileConduit Architecture

The daemon implements three conduit types for DDM:
- **RMHTTPConduit** — standard HTTP-based MDM communication
- **RMMDMConduit** — legacy MDM protocol bridge
- **RMFileConduit** — file-based conduit using `/tmp/rmd_test/`

Key classes: `RMFileConduit`, `RMFileConduitConfig`, `RMFileConduitState`, `RMFileConduitDelegate`

Log messages found:
- "FileConduit: enrolling"
- "FileConduit: starting"
- "FileConduit: syncing only if needed"
- "FileConduit: unenrolling"
- "Started file conduit for %{public}@"

### 5. Feature Gating

The FileConduit is gated by `[RMFeatureFlags isFileConduitEnabled]`:

```
_OBJC_CLASS_$_RMFeatureFlags -> isFileConduitEnabled
```

This class lives in the RemoteManagement.framework shared library (dyld cache).
On this non-enrolled device, the feature flag returns false, so the file conduit
code path is never executed.

**Attempted activation methods (all failed to trigger file access):**
- Sending `com.apple.remotemanagement.accountsChanged` notification
- Sending `CPCloudConfigIsMDMv2Notification` distributed notification
- `profiles renew -type enrollment` (no enrollment exists)
- Writing `isFileConduitEnabled = true` to `/Library/Preferences/com.apple.remotemanagementd`
- SIGHUP to the daemon process

The feature flag likely requires either:
1. Apple Configurator / Apple Business Manager enrollment
2. A specific server-side feature flag via CKRemoteConfiguration
3. An internal/debug build of macOS

### 6. Symlink Creation — Confirmed Exploitable Pre-condition

| Test | Result |
|------|--------|
| `/private/tmp/rmd_test` exists by default | No |
| Create as directory (UID 501) | Success |
| Create as symlink (UID 501) | Success |
| Create subdirectories through symlink | Success |
| Daemon follows symlink | Not tested (code path not triggered) |
| Symlink persists across daemon restarts | Yes (tmpdir survives reboot on macOS) |

### 7. Entitlements of remotemanagementd

Notable entitlements that amplify impact if symlink is followed:
- `com.apple.keystore.sik.access` — system identity key access
- `com.apple.private.accounts.allaccounts` — all account data
- `com.apple.private.aps-connection-initiate` — push notification connections
- `com.apple.private.managedclient.configurationprofiles` — profile management
- `com.apple.mobileactivationd.device-identifiers` — device identity data
- `com.apple.private.AuthorizationServices` — trust-settings.admin + user
- `com.apple.private.applecredentialmanager.allow` — credential manager access

### 8. Attack Scenario

**Pre-conditions:**
1. Device must be MDM-enrolled (or FileConduit feature flag enabled)
2. Attacker has local unprivileged access (UID 501)

**Attack:**
1. Create `/private/tmp/rmd_test` as symlink to attacker-controlled directory
2. Wait for MDM sync cycle (daily periodic, on-reboot, or push-triggered)
3. Daemon writes DDM status reports (device info, serial, compliance state) to symlink target
4. Daemon reads DDM declarations from symlink target — attacker provides malicious declarations
5. Declarations could install profiles, modify settings, or exfiltrate data

**Impact if exploitable:**
- **Information disclosure:** DDM status contains device identity, compliance state, installed profiles
- **Configuration injection:** Attacker-supplied declarations could be processed as legitimate MDM commands
- **Privilege escalation:** The daemon has keychain, credential manager, and trust-settings access
- **No symlink protection observed:** Binary does not reference `O_NOFOLLOW`, `realpath`, or `lstat`

### 9. Limitations

- **Cannot trigger on unenrolled device:** Without MDM enrollment, the file conduit code path is dormant
- **Feature-flagged:** `isFileConduitEnabled` gates the entire code path
- **SIP protection:** Cannot restart the daemon or modify its binary
- **Purpose unclear:** The file conduit may be Apple-internal tooling (Apple Configurator, testing)
- The `rmd_test` name itself suggests this is a test/debug feature

## Recommendations

1. **Report to Apple:** The sandbox rule grants broad `subpath` access to a world-writable location without symlink protection — this is a design flaw regardless of current activation state
2. **Monitor feature flag changes:** Future macOS updates may enable FileConduit by default
3. **Test on MDM-enrolled device:** Verify if enrollment activates the file conduit
4. **Check Apple Configurator:** The file conduit may be used by Configurator for local device management

## Files

- Sandbox profile: `/System/Library/Sandbox/Profiles/com.apple.remotemanagementd.sb`
- Daemon binary: `/System/Library/PrivateFrameworks/RemoteManagement.framework/remotemanagementd`
- Agent binary: `/System/Library/PrivateFrameworks/RemoteManagement.framework/RemoteManagementAgent`
- Launchd plist: `/System/Library/LaunchDaemons/com.apple.remotemanagementd.plist`
- Inspect tool: `/System/Library/PrivateFrameworks/RemoteManagement.framework/rmdinspect`
