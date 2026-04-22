# AMFI Code Requirements Plist Analysis

**Date:** 2026-04-22
**Target:** `/Library/Preferences/com.apple.security.coderequirements.plist`
**Status:** READ-ONLY INVESTIGATION - plist NOT created

## Key Finding

AMFI's LaunchDaemon (`com.apple.MobileFileIntegrity.plist`) registers an **fsevents watcher** on a plist that does not exist on any observed system. When this file is created or modified, amfid is notified via `com.apple.MobileFileIntegrity.CodeRequirementPrefsChanged` and calls `AMFIRequirementsManager::checkCodeRequirementsPreference` to reload preferences.

## File Existence

| System | File Exists |
|--------|-------------|
| Mac Mini M4 Pro (local) | NO |
| M5 Air (10.10.10.11) | NO |

Neither `com.apple.security.coderequirements.plist` nor its companion `com.apple.security.libraryvalidation.plist` exists on either device.

## Directory Permissions

```
/Library/Preferences/  drwxr-xr-x  root:wheel  sunlnk
```

- **SIP status:** Enabled
- **Directory flags:** `sunlnk` (SIP prevents unlinking the directory itself, but does NOT prevent writing new files inside it)
- **NOT restricted:** The `restricted` flag is absent; this is NOT a SIP-protected path for file creation
- **Write test (UID 501):** Permission denied - requires root
- **Write test (sudo/root):** SUCCESS - root can create files here

**Conclusion:** Root (sudo) can create this plist. SIP does not block it.

## LaunchDaemon Mechanism

From `/System/Library/LaunchDaemons/com.apple.MobileFileIntegrity.plist`:

```xml
<key>com.apple.fsevents.matching</key>
<dict>
    <key>com.apple.MobileFileIntegrity.CodeRequirementPrefsChanged</key>
    <dict>
        <key>Path</key>
        <string>/Library/Preferences/com.apple.security.coderequirements.plist</string>
    </dict>
    <key>com.apple.MobileFileIntegrity.LibraryValidationPrefsChanged</key>
    <dict>
        <key>Path</key>
        <string>/Library/Preferences/com.apple.security.libraryvalidation.plist</string>
    </dict>
</dict>
```

This means amfid uses `com.apple.fsevents.matching` LaunchEvents to watch for changes to both plists. When the file appears or changes, launchd delivers the event to amfid.

## AMFIRequirementsManager Internals

The class has these ivars (from exports):

| Ivar | Type | Purpose |
|------|------|---------|
| `_queue` | dispatch_queue | Synchronization for requirement checks |
| `_basicRequirement` | SecRequirementRef | Base code requirement |
| `_developerRequirement` | SecRequirementRef | Developer-signed code |
| `_appleRequirement` | SecRequirementRef | Apple-signed code |
| `_restrictedRequirement` | SecRequirementRef | Restricted code requirement |
| `_legacyDebuggerRequirement` | SecRequirementRef | Legacy debugger compatibility |
| `_dyldSimRequirement` | SecRequirementRef | dyld simulator requirement |
| `_qaMacAppStoreRequirement` | SecRequirementRef | QA Mac App Store |
| `_allowUnsafeDynamicLinking` | BOOL | Controls dynamic linking validation |
| `_isRunningInternalBuild` | BOOL | Internal build detection |

Key methods:
- `checkCodeRequirementsPreference` - synchronized read of the plist
- `checkCodeRequirementsPreferenceUnsynchronized` - unsynchronized variant (race condition surface?)

The string `AllowUnsafeDynamicLinking` appears in the AMFI strings, strongly suggesting it is a **key** in the plist.

## Cross-Platform Comparison

- **Air (M5):** The same LaunchDaemon plist exists with identical fsevents watchers. However, `coderequirement` and `RequirementsManager` strings were NOT found in the Air's Centauri/AMFI strings. This suggests the code path may be macOS-specific or compiled out on the Air's firmware.
- **Both devices:** Neither plist exists, indicating this is a dormant/optional configuration mechanism.

## Likely Plist Schema (Inferred)

Based on the ivar names and string analysis, the plist likely accepts:

```xml
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" 
  "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>AllowUnsafeDynamicLinking</key>
    <true/>
    <!-- Possibly per-binary or per-team-ID requirement overrides -->
</dict>
</plist>
```

## Security Implications

1. **Root-writable config that modifies AMFI behavior:** A process with root can create this plist and potentially disable dynamic linking validation (`AllowUnsafeDynamicLinking`). This is a post-exploitation persistence/weakening vector.

2. **FSEvents-triggered reload:** amfid reloads the plist on filesystem events, meaning changes take effect without restarting the daemon. This is a live attack surface.

3. **Two methods - synchronized vs unsynchronized:** The existence of `checkCodeRequirementsPreferenceUnsynchronized` alongside the synchronized variant suggests potential TOCTOU or race condition if the unsynchronized path can be triggered.

4. **Companion plist:** `com.apple.security.libraryvalidation.plist` follows the same pattern and likely controls library validation policy. Both are attack-relevant.

5. **No integrity check apparent:** The plist is read from `/Library/Preferences/` which is root-writable but not SIP-restricted for file creation. There is no obvious signing or integrity validation of the plist contents themselves.

## Next Steps

- [ ] Reverse engineer `checkCodeRequirementsPreference` in Ghidra to determine exact plist keys and value handling
- [ ] Test creating plist with `AllowUnsafeDynamicLinking=true` and observe if AMFI behavior changes (on test device only)
- [ ] Investigate `libraryvalidation.plist` with the same methodology
- [ ] Check if creating the plist generates any unified log entries
- [ ] Determine if there is a TCC or other secondary check preventing the plist from being honored even when present
- [ ] Look for `SecRequirementCreateWithString` calls to determine what requirement strings the plist can override
