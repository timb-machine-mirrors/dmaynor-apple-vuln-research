# siriactionsd Confused Deputy Analysis

**Date:** 2026-03-12
**Target:** MacBook Air M5 (T8142), macOS 26.3.1
**Service:** com.apple.siriactionsd (PID 815, LaunchAgent)
**Binary:** /System/Library/PrivateFrameworks/VoiceShortcuts.framework/Versions/A/Support/siriactionsd
**Probe Tool:** tools/custom/air-m5-fuzzing/siriactionsd_probe.c

---

## Executive Summary

siriactionsd is a per-user LaunchAgent that serves as the backend for Siri Shortcuts, VoiceShortcuts, and automation triggers. It holds extensive TCC entitlements (address book, calendar, photos) and powerful sandbox capabilities (unrestricted AppleEvent sending, lsopen, job-creation). It exposes **5 XPC endpoints**, with the primary endpoint `com.apple.siriactionsd.xpc` accepting connections from unprivileged processes. While the service does reject unauthenticated XPC messages at the protocol level (NSCocoaErrorDomain Code 4101), the connection itself is established and the 79-method `VCVoiceShortcutManagerXPCInterface` protocol is accessible in the ObjC runtime, making this a high-value target for confused deputy attacks if the entitlement check can be bypassed.

---

## XPC Endpoints

| # | Endpoint | Access | Behavior |
|---|----------|--------|----------|
| 1 | `com.apple.siriactionsd.xpc` | **Open** - any process can connect | Connection accepted; messages rejected with code 4101 (protocol mismatch or entitlement check) |
| 2 | `com.apple.siri.VoiceShortcuts.xpc` | **Open** - any process can connect | Connection refused entirely (code 4097) |
| 3 | `com.apple.aps.siriactionsd` | Push notification channel | Not probed (requires APS entitlement) |
| 4 | `com.apple.private.alloy.shortcuts-idswake` | IDS wake channel | Likely requires com.apple.private.alloy entitlement |
| 5 | `com.apple.usernotifications.delegate.com.apple.shortcuts` | Notification delegate | Not probed |

### Connection Behavior Analysis

- **Endpoint 1 (siriactionsd.xpc):** NSXPCConnection succeeds. A proxy object is returned. `respondsToSelector:` returns YES for `obliterateShortcuts:` when using the full VCVoiceShortcutManagerXPCInterface protocol. However, actual method invocations are rejected with error 4101, which indicates the server-side `listener:shouldAcceptNewConnection:` performs validation (likely audit token or entitlement checking) at the message dispatch level rather than at connection acceptance time.

- **Endpoint 2 (VoiceShortcuts.xpc):** Connection is immediately interrupted with error 4097. This endpoint appears to have stricter connection-level filtering.

- **Error 4101 significance:** This error code means "connection to service with pid N named X" -- the NSXPC layer successfully connected to the mach port, but the remote end invalidated the connection when a message was sent. This is a server-side rejection, not a client-side failure. The interesting question is whether the rejection is based on the caller's code signature/entitlements or on the message content.

---

## Entitlements (Full Inventory)

### TCC-Relevant
- `com.apple.security.personal-information.addressbook` -- Full Contacts access
- `com.apple.security.personal-information.calendars` -- Full Calendar access
- `com.apple.security.personal-information.photos-library` -- Full Photos access

### Execution Capabilities
- `com.apple.frontboard.launchapplications` -- Can launch arbitrary applications
- `com.apple.shortcuts.background-running` -- Background shortcut execution
- `com.apple.shortcuts.stepwise-execution` -- Step-by-step shortcut execution
- `com.apple.shortcuts.variable-injection` -- Variable injection into shortcuts
- `com.apple.shortcuts.daemon` -- Daemon-level shortcut privileges

### IPC Capabilities
- `com.apple.developer.siri` -- Siri integration
- `com.apple.siri.client_lite` -- Siri client
- `com.apple.developer.homekit` + `background-mode` -- Full HomeKit access
- `com.apple.coreduetd.allow` + `context` -- CoreDuet access
- `com.apple.intents.extension.discovery` -- Intent extension discovery
- `com.apple.CommCenter.fine-grained` -- Cellular data control
- `com.apple.linkd.transcript.privileged` -- Privileged transcript access

### Network & Cloud
- `com.apple.security.network.client` + `server` -- Unrestricted networking
- `com.apple.developer.icloud-container-identifiers` -- iCloud access (iCloud.is.workflow.my.workflows)

### File System
- `com.apple.fileprovider.acl-write` -- File provider ACL writes
- `com.apple.fileprovider.fetch-url` -- File provider URL fetch
- `com.apple.security.files.bookmarks.app-scope` -- App-scoped bookmarks
- `com.apple.private.MobileContainerManager.allowed` -- Container management

---

## Sandbox Profile Analysis

**File:** /System/Library/Sandbox/Profiles/com.apple.siriactionsd.sb (240 lines)

### Critical Allows
```scheme
(allow appleevent-send)       ;; UNRESTRICTED - can send AppleEvents to any app
(allow lsopen)                ;; Can open URLs / launch apps
(allow job-creation)          ;; Can create launchd jobs
```

### Mach Service Access (Security-Relevant)
| Service | Capability |
|---------|-----------|
| `com.apple.contactsd` | Address Book database access |
| `com.apple.calaccessd` | Calendar database access |
| `com.apple.photos.service` | Photos library access |
| `com.apple.medialibraryd.xpc` | Media library access |
| `com.apple.coreservices.appleevents` | AppleEvent dispatch |
| `com.apple.coreservices.launchservicesd` | App launch services |
| `com.apple.homed.xpc` | HomeKit device control |
| `com.apple.remindd` | Reminders access |
| `com.apple.tccd.system` | TCC daemon (for permission checks) |
| `com.apple.commcenter.xpc` | Cellular/comm access |
| `com.apple.locationd.registration/spi/synchronous` | Location services |

### File System Access
- Read/write to `~/Library/Shortcuts/` (all shortcut data)
- Read/write to `~/Library/VoiceShortcuts/`
- Read/write to `~/Media/iTunes_Control/iTunes/`
- Read/write to HomeKit caches
- Generic issue-extension for `com.apple.shortcuts.access.*` classes

---

## VCVoiceShortcutManagerXPCInterface Protocol

The protocol exposes **79 required methods**. Below are categorized by risk level.

### CRITICAL -- Confused Deputy Vectors

| Method | Risk | Description |
|--------|------|-------------|
| `sendAceCommandDictionary:completion:` | **Siri Command Injection** | Accepts arbitrary Ace command dictionaries. If reachable, could inject Siri commands that access contacts, calendar, send messages, or execute AppleScript. |
| `fireTriggerWithIdentifier:force:completion:` | **Arbitrary Trigger Execution** | Fires automation triggers by identifier with force flag. Could execute any configured automation with siriactionsd's TCC privileges. |
| `obliterateShortcuts:` | **Denial of Service** | Deletes all user shortcuts. Destructive operation with no undo. Proxy reports `respondsToSelector:` = YES. |
| `requestSandboxExtensionForAccessResources:completion:` | **Sandbox Escape** | Requests sandbox extensions for file paths. If granted to caller, provides access to otherwise-inaccessible files. |
| `generateSingleUseTokenForWorkflowIdentifier:completion:` | **Auth Bypass** | Generates single-use execution tokens. Could allow unauthorized shortcut execution. |
| `prepareLNActionForDropletExecutionWithSerializedLNAction:bundleIdentifier:actionIdentifier:fileURLs:completion:` | **Arbitrary Code Prep** | Prepares serialized LNAction payloads for execution. Could stage malicious actions. |
| `addDropletToDockForLNAction:dropletTitle:iconData:bundleIdentifier:completion:` | **Persistence/Social Engineering** | Adds executable items to the Dock. Could add trojanized shortcuts. |

### HIGH -- Data Exfiltration Vectors

| Method | Risk | Description |
|--------|------|-------------|
| `getVoiceShortcutsWithCompletion:` | **User Behavior Enumeration** | Returns all configured voice shortcuts. Reveals user habits, apps used, workflows. |
| `getSuggestedShortcutsWithLimit:completion:` | **Behavioral Profiling** | Returns AI-suggested shortcuts based on usage patterns. |
| `getOnScreenContentWithOptions:completionHandler:` | **Screen Content Access** | May return current screen content (Screen Capture TCC). |
| `getStingWorkflowsWithCompletion:` | **Security Workflow Enumeration** | Returns Sting anti-scam workflows. Reveals security measures. |
| `serializedParametersForAppEntityIdentifier:completion:` | **App Data Leakage** | Returns serialized parameters for app entities. |
| `getSiriPodcastsDatabaseURLWithCompletion:` | **File Path Disclosure** | Reveals file system paths. |
| `getVoiceShortcutsForAppWithBundleIdentifier:completion:` | **Per-App Shortcut Enumeration** | Returns shortcuts for specific apps. |
| `triggerFullContextualActionReindexWithCompletion:` | **Forced TCC Access** | Forces reindexing, which accesses contacts/calendar data. |

### MEDIUM -- Manipulation Vectors

| Method | Risk | Description |
|--------|------|-------------|
| `createShortcutWithRecordData:name:shortcutSource:completion:` | **Shortcut Injection** | Creates new shortcuts from serialized data. |
| `setShortcutSuggestions:forAppWithBundleIdentifier:` | **Suggestion Manipulation** | Overrides shortcut suggestions for apps. |
| `setInteger:forKey:inDomain:completionHandler:` | **Preference Manipulation** | Sets arbitrary integer preferences in domains. |
| `resetAutomationConfirmationStatusWithCompletion:` | **Security Bypass** | Resets automation confirmation state, potentially removing "ask before running" protections. |
| `userHasAutomationsWithCompletion:` | **Automation Enumeration** | Reveals if user has configured automations. |

---

## Probe Results Summary

### What Works
1. **NSXPCConnection to com.apple.siriactionsd.xpc succeeds** -- any process can establish a connection
2. **Protocol is fully visible** in the ObjC runtime with all 79 methods and type encodings
3. **`respondsToSelector:` returns YES** for destructive methods like `obliterateShortcuts:` when using the proper protocol interface
4. **No connection-level entitlement gate** -- the connection is accepted before messages are checked

### What Is Blocked
1. **Message dispatch is rejected** with error 4101 -- the server validates the caller's audit token or entitlements when processing each XPC message
2. **VoiceShortcuts.xpc endpoint** refuses connections entirely (error 4097)

### Attack Surface Assessment

The current protection model relies on **server-side message validation** rather than connection-level filtering. This creates several risks:

1. **Race conditions:** If the entitlement check occurs after message deserialization, malformed messages could trigger parsing bugs before rejection.

2. **Confused deputy via entitled clients:** Any process with the `com.apple.siri.VoiceShortcuts.xpc` entitlement (Shortcuts.app, Siri, etc.) can invoke ALL 79 methods. A compromised or instrumented entitled process becomes a confused deputy with access to contacts, calendar, photos, AppleEvents, and app launching.

3. **Entitlement check bypass potential:** The error 4101 pattern suggests per-message checking. If the checking logic has edge cases (e.g., for certain message types or when the `force:` flag is set), individual methods could be accessible.

4. **Unrestricted AppleEvent-send in sandbox:** Once code execution is achieved within siriactionsd's context (e.g., via a memory corruption bug in message parsing), the attacker gains unrestricted AppleEvent sending -- this is equivalent to full GUI scripting capability.

---

## Confused Deputy Risk Assessment

### Risk Rating: HIGH

**Scenario 1: Entitled Client Exploitation**
If an attacker compromises any process with the VoiceShortcuts XPC entitlement (Shortcuts.app, SiriUI, any Siri extension), they can:
- Call `sendAceCommandDictionary:` to inject Siri commands that access contacts/calendar
- Call `fireTriggerWithIdentifier:force:` to execute any user automation
- Call `obliterateShortcuts:` to destroy all user shortcuts
- Call `requestSandboxExtensionForAccessResources:` to gain file access
- Call `getOnScreenContentWithOptions:` to capture screen content

**Scenario 2: XPC Message Parsing Bugs**
The 79-method interface accepts complex types: NSData (serialized LNActions, INIntents), NSDictionary (Ace commands), NSArray (extension matching dictionaries), and completion blocks. Each is a deserialization surface. Even if the entitlement check fires, the message may be partially processed.

**Scenario 3: Shortcut-Driven TCC Abuse**
A malicious shortcut (installed via `createShortcutWithRecordData:`) could:
- Access contacts via the Get Contacts action
- Access calendar via the Get Calendar Events action
- Send AppleEvents via Run AppleScript action
- Open arbitrary URLs via Open URL action
All running under siriactionsd's TCC entitlements.

---

## Recommendations for Further Research

1. **Fuzz the XPC interface** with malformed NSCoding archives to test deserialization robustness before the entitlement check fires.

2. **Identify all entitled clients** that can communicate with siriactionsd -- these are the confused deputy candidates:
   ```
   grep -r "VoiceShortcuts" /System/Library/ --include="*.entitlements" 2>/dev/null
   ```

3. **Test `sendAceCommandDictionary:`** from an entitled context (e.g., via Shortcuts.app automation) to determine if Ace command injection can trigger TCC-protected operations.

4. **Test `fireTriggerWithIdentifier:force:`** -- the `force:` boolean parameter suggests it may override confirmation dialogs.

5. **Monitor TCC access** during `triggerFullContextualActionReindexWithCompletion:` to confirm it accesses contacts/calendar databases.

6. **Investigate `resetAutomationConfirmationStatusWithCompletion:`** -- this could disable "ask before running" for automations, enabling silent execution.

7. **Test sandbox extension granting** via `requestSandboxExtensionForAccessResources:` -- determine what validation is performed on the resource paths.
