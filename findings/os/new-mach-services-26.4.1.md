# New Mach/XPC Service Characterization — macOS 26.4.1 (A18 Pro)

**Date:** 2026-04-15
**System:** MacBook Neo (Mac17,5), A18 Pro (t8140), macOS 26.4.1
**Scope:** Four services identified as reachable from unprivileged processes in prior scan.
**Method:** launchctl print, codesign entitlement dump, sandbox profile inspection, string analysis, sandbox_check via libsystem_sandbox.dylib

---

## 1. toolkitd (`com.apple.toolkitd.xpc`)

### Host Binary
- **Path:** `/usr/libexec/toolkitd`
- **Size:** 825,136 bytes (825 KB)
- **Architectures:** Mach-O universal (x86_64, arm64e)
- **Build date:** 2026-04-06

### Service Registration
- **LaunchAgent plist:** `/System/Library/LaunchAgents/com.apple.toolkitd.plist`
- **Domain:** `gui/501` (per-user LaunchAgent, GUI session)
- **Mach endpoint:** `com.apple.toolkitd.xpc`
- **Process type:** Adaptive
- **State at time of scan:** Not running (on-demand, demand-activated)
- **RunAtLoad:** false
- **Runs count:** 0 (never executed this session)
- **MallocStackLoggingDirectory:** `/private/var/tmp/com.apple.toolkitd`

### Purpose
toolkitd is the Shortcuts/AppIntents indexing and orchestration daemon. It manages:
- AppIntents extension hosting (`com.apple.private.appintents.extension-host`)
- Shortcuts automation launch (`com.apple.frontboard.launchapplications`)
- linkd transcript and registry access (private Shortcuts backend services)
- RunningBoard process lifecycle for Siri integration

Strings analysis shows it exports `WFToolKitIndexingService` and `com.apple.shortcuts.ToolKitIndexingService` protocols via its XPC listener.

### Entitlements
```
com.apple.frontboard.launchapplications = true
com.apple.linkd.registry = true
com.apple.linkd.transcript.privileged = true
com.apple.private.appintents.extension-host = true
com.apple.private.appleevents.allowedtosend = {
    com.apple.private.appleevents.allowed.INec.INei = true
    com.apple.private.appleevents.allowed.aevt.quit = true
}
com.apple.private.tcc.allow = [kTCCServiceAppleEvents]
com.apple.rootless.storage.shortcuts = true
com.apple.runningboard.assertions.siri = true
com.apple.runningboard.launchprocess = true
com.apple.runningboard.process-state = true
com.apple.security.automation.apple-events = true
com.apple.security.temporary-exception.files.home-relative-path.read-write = [/Library/Shortcuts/]
com.apple.security.temporary-exception.mach-lookup.global-name = [
    com.apple.linkd.autoShortcut, com.apple.linkd.extension,
    com.apple.linkd.mediator, com.apple.linkd.registry, com.apple.linkd.transcript
]
com.apple.security.temporary-exception.sbpl = [
    (allow appleevent-send)
    (allow distributed-notification-post)
]
com.apple.shortcuts.toolkitd = true
```

### Sandbox Status
- **CodeDirectory flags:** `0x0 (none)` — no hardened runtime flag, no `app-sandbox` entitlement
- **No sandbox profile** found in `/System/Library/Sandbox/Profiles/` for toolkitd
- **Assessment:** toolkitd is **NOT sandboxed**. Runs in gui/501 context (as user `dmaynor`) without a sandbox container. The `com.apple.security.temporary-exception.sbpl` entries are outgoing exception grants from its own entitlements, not an indicator of sandbox confinement.

### Caller Validation
Strings analysis shows no SecTask entitlement checking patterns in the binary itself. The WorkflowKit framework (linked dependency) may perform caller validation. The `com.apple.shortcuts.toolkitd` entitlement on the daemon side is a self-identifier, not a client gate.

**Access control assessment:** Unknown — no caller entitlement check strings found in toolkitd binary. WorkflowKit framework performs the actual XPC connection handling. Further investigation required.

### Attack Surface Notes
- `com.apple.frontboard.launchapplications` allows toolkitd to launch apps via Frontboard — if an unprivileged caller can trigger arbitrary AppIntents through toolkitd, this is a potential privilege escalation / unauthorized app launch vector.
- `com.apple.runningboard.launchprocess` similarly allows process launch.
- `com.apple.rootless.storage.shortcuts` grants write access to the Shortcuts library — if caller-controlled writes are possible, this could enable Shortcuts manipulation.
- **Research priority: MEDIUM** — not sandboxed, powerful entitlements, caller validation uncertain.

---

## 2. icloudwebd (`com.apple.icloudwebd`)

### Host Binary
- **Path:** `/usr/libexec/icloudwebd`
- **Size:** 1,563,680 bytes (1.5 MB)
- **Architectures:** Mach-O universal (x86_64, arm64e)
- **Build date:** 2026-04-06

### Service Registration
- **LaunchAgent plist:** `/System/Library/LaunchAgents/com.apple.icloudwebd.plist`
- **Domain:** `gui/501` (per-user LaunchAgent, Aqua session — `LimitLoadToSessionType = Aqua`)
- **Mach endpoints (3):**
  - `com.apple.icloudwebd` (primary service endpoint, port `0xb811b`, active)
  - `com.apple.usernotifications.delegate.com.apple.icloudwebd` (port `0xc571b`, active)
  - `com.apple.private.alloy.icloudweb-idswake` (IDS wake endpoint, port `0x554ab`, active)
- **Process type:** Adaptive
- **State:** **Running** (PID 26639, activated via `ipc (mach)` — demand-started by first connection)
- **Parent PID:** 1 (launchd)
- **Running as:** `dmaynor` (user, confirmed via `ps`)
- **LaunchEvent triggers:** `com.apple.authkit.shared-key-change` notification

### Purpose
icloudwebd is the iCloud Web search integration daemon, bridging iCloud Drive / web content into Spotlight and Apple Intelligence. It manages:
- iCloud Drive file enumeration for Spotlight (`com.apple.fileprovider.enumerate`)
- Apple Intelligence entity resolution and view access
- Photos indexing for Spotlight (`kTCCServicePhotos`, `kTCCServiceFileProviderDomain`)
- IDS messaging for icloudweb topic
- Session token management (SessionIDTokenManager protocol found in strings)

### Entitlements (selected high-value)
```
aps-connection-initiate = true
com.apple.assistant.cdm.client = true
com.apple.authkit.client.private = true
com.apple.cdp.walrus = true
com.apple.developer.hardened-process = true
com.apple.developer.ubiquity-kvstore-identifier = com.apple.icloudweb
com.apple.fileprovider.enumerate = true
com.apple.intelligenceplatform.EntityResolution = true
com.apple.intelligenceplatform.View = true
com.apple.private.accounts.allaccounts = true
com.apple.private.aps-connection-initiate = true
com.apple.private.clouddocs.can-get-ckrecordid = true
com.apple.private.corespotlight.internal = true
com.apple.private.corespotlight.search.internal = true
com.apple.private.ids.messaging = [com.apple.private.alloy.icloudweb]
com.apple.private.intelligenceplatform.views.read-only = [
    visualIdentifier, entityAliasECR, inferenceFeaturesECR, entitySubgraph,
    entitySummary, peopleSubgraph, appEntityRelevanceRanking,
    personEntityRelevanceRanking, loiEntityRelevanceRanking
]
com.apple.private.network.socket-delegate = true
com.apple.private.photos.managedspotlightindex.read-write = true
com.apple.private.tcc.allow = [kTCCServicePhotos, kTCCServiceFileProviderDomain, kTCCServiceUbiquity]
com.apple.security.exception.files.home-relative-path.read-write = [
    /Containers/Shared/AppGroup/, /Library/Mobile Documents/,
    /Library/Application Support/, /Library/Photos/, /Pictures/
]
com.apple.security.network.client = true
com.apple.springboard.CFUserNotification = true
```

### Sandbox Status
- **Process sandbox check (pid 26639):** `sandbox_check(26639, NULL, SANDBOX_CHECK_NO_REPORT)` returned 1 — **process IS sandboxed**
- **Sandbox profile:** `/System/Library/Sandbox/Profiles/com.apple.icloudwebd.sb` (confirmed present)
- **Profile characteristics:** `(deny default)`, imports `system.sb` and `com.apple.corefoundation.sb`, restricts to specific preference domains, `deny mach-priv-host-port`, `deny dynamic-code-generation`.

### Caller Validation
Strings analysis reveals a robust session token verification system:
- `XPCVerifySessionIDTokenSteps`, `SessionIDTokenManagerProtocol`
- `%s copy entitlement value failed` — uses `SecTaskCopyValueForEntitlement` with audit token
- `checkSenderIsSameAccount`, `checkBeforeFirstUnlockMode`, `checkWebSearchEnabled`
- `Rate limit check: limitReached=%{bool}d`
- `clearSearchHistory failed account check`

**Access control assessment:** icloudwebd performs explicit entitlement checking on callers via SecTask/audit token. It also validates that the sender is the same iCloud account and checks web search enablement state. This is a well-defended service; unprivileged access to sensitive operations is unlikely without the correct entitlements and session token.

### Attack Surface Notes
- The primary Mach endpoint `com.apple.icloudwebd` can be looked up without entitlements (it's in gui/501, same user). However, sensitive operations behind the XPC interface require verified session tokens.
- The rate-limiting mechanism could be probed for bypass.
- `com.apple.springboard.CFUserNotification` entitlement is atypical for a background daemon — may allow prompting user dialogs.
- The IDS wake endpoint (`com.apple.private.alloy.icloudweb-idswake`) is private-named but present in the same user domain.
- **Research priority: LOW** — sandboxed, caller validation confirmed, well-defended.

---

## 3. StorageDEHelper (`com.apple.storagede.helper`)

### Host Binary
- **Path:** `/usr/libexec/StorageDEHelper`
- **Size:** 153,744 bytes (154 KB)
- **Architectures:** Mach-O universal (x86_64, arm64e)
- **Build date:** 2026-04-06

### Service Registration
- **LaunchDaemon plist:** `/System/Library/LaunchDaemons/com.apple.storagede.helper.plist`
- **Domain:** `system` (system-level LaunchDaemon)
- **Mach endpoint:** `com.apple.storagede.helper` (port `0xfa39b`, inactive — service not running)
- **Process type:** Adaptive (`POSIXSpawnType = Adaptive`)
- **Running as:** root (LaunchDaemon default, no `UserName` key in plist)
- **State:** Not running (on-demand, `RunAtLoad = false`)
- **Runs count:** 0 (never executed this session)
- **Jetsam limits:** 15 MB active/inactive (very constrained)
- **Minimum runtime:** 10 seconds

### Purpose
StorageDEHelper is a diagnostic extension helper for storage subsystems. It handles:
- SDXC (external storage) diagnostics: `runSDXCDiagnosticWithDestinationDir:sandboxExtension:replyURL:`
- SSD diagnostics: `runSSDDiagnosticWithDestinationDir:sandboxExtension:replyURL:`
- Runs `applessdstatistics` binary on behalf of callers
- Combines IORegistry tree dumps with statistics output

The `DEPingDaemonProtocol` and `AppleStorageDEHelperProtocol` are the two XPC protocols exported.

### Entitlements
**None** — `codesign -d --entitlements -` returned only the executable path with no entitlement dictionary. This is a platform-signed binary with no declared entitlements.

### Sandbox Status
- **No sandbox profile** found in `/System/Library/Sandbox/Profiles/` for storagede (no `storagede` or `StorageDEHelper` match).
- **CodeDirectory flags:** `0x0 (none)` — no hardened runtime
- **Assessment:** StorageDEHelper is **NOT sandboxed** and runs as **root** with no entitlements declared. However, it is a system domain service and access to system domain Mach ports is controlled by bootstrap_look_up permissions.

### Caller Validation
The binary exports `accessWithSandboxExtension:inBlock:` and requires a sandbox extension token in both diagnostic methods:
- `runSDXCDiagnosticWithDestinationDir:sandboxExtension:replyURL:`
- `runSSDDiagnosticWithDestinationDir:sandboxExtension:replyURL:`

This pattern (caller provides sandbox extension token, daemon consumes it) suggests:
1. The caller must already hold a sandbox extension for the destination directory.
2. The daemon acts as a privileged executor on behalf of a caller who has already obtained authorization.

No `XPC_ERROR_CONNECTION_INTERRUPTED` handling was observed — the connection invalidation handler is minimal.

### Attack Surface Notes
- StorageDEHelper runs as **root** with no sandbox and no entitlements. If a connection can be established from an unprivileged process (system domain port lookup may be restricted), the diagnostic methods execute `applessdstatistics` as root.
- The `runSDXCDiagnosticWithDestinationDir:sandboxExtension:replyURL:` method writes output to a caller-specified destination directory. If the destination path is not validated, this is a potential path traversal / file write as root.
- The `replyURL:` parameter could be a file URL — improper URL handling could enable writes to arbitrary locations.
- The `DEPingDaemonProtocol` ping method may be callable without sandbox extension.
- **CRITICAL NOTE:** System domain Mach ports require `bootstrap_look_up` access, which is controlled by launchd. An unprivileged process may still be able to look up `com.apple.storagede.helper` since it has no explicit access controls listed in its plist (no `MachServices` dictionary with `{ Name = ...; PrivilegedExecutablePath = ... }` form).
- **Research priority: HIGH** — root process, no sandbox, no entitlements, potential path traversal in diagnostic write path. Warrants deeper analysis of the `destinationDir` parameter handling.

---

## 4. ScreenTimeAgent (`com.apple.ScreenTimeAgent`)

### Host Binary
- **Path:** `/System/Library/PrivateFrameworks/ScreenTimeCore.framework/Versions/A/ScreenTimeAgent`
- **Size:** 4,656,400 bytes (4.4 MB)
- **Architectures:** Mach-O universal (x86_64, arm64e)
- **Build date:** 2026-04-06

### Service Registration
- **LaunchAgent plist:** `/System/Library/LaunchAgents/com.apple.ScreenTimeAgent.plist`
- **Domain:** `gui/501` (per-user LaunchAgent, GUI session)
- **State:** **Running** (PID 989, activated via `ipc (mach)`)
- **Active count:** 26 (heavily used service)
- **Runs:** 1 this session

### Mach Endpoints (22 registered)
All endpoints are registered in `gui/501` domain. Active status as of scan:

| Endpoint | Port | Active |
|---|---|---|
| `com.apple.ScreenTimeAgent` | 0x... | - |
| `com.apple.ScreenTimeAgent.accessrequestor` | 0x49f03 | Yes |
| `com.apple.ScreenTimeAgent.accessresponder` | - | - |
| `com.apple.ScreenTimeAgent.ask` | - | Yes |
| `com.apple.ScreenTimeAgent.ask-for-time` | 0x4a337 | Yes |
| `com.apple.ScreenTimeAgent.command-line-tool` | 0x4a103 | Yes |
| `com.apple.ScreenTimeAgent.communication` | - | Yes |
| `com.apple.ScreenTimeAgent.Contacts` | 0x49d03 | Yes |
| `com.apple.ScreenTimeAgent.diagnostics-service` | 0x49e03 | No |
| `com.apple.ScreenTimeAgent.downtime` | 0x49703 | Yes |
| `com.apple.ScreenTimeAgent.organization-status` | - | Yes |
| `com.apple.ScreenTimeAgent.persistence` | 0x49803 | Yes |
| `com.apple.ScreenTimeAgent.private` | - | Yes |
| `com.apple.ScreenTimeAgent.reactor-tool` | 0x49a03 | Yes |
| `com.apple.ScreenTimeAgent.settings` | 0x4a003 | No |
| `com.apple.ScreenTimeAgent.setup` | 0x49b03 | Yes |
| `com.apple.aps.ScreenTime` | 0x55903 | Yes |
| `com.apple.legacyagent.usersettingsprovider` | 0x49603 | Yes |
| `com.apple.legacyagent.usersettingsstore` | 0x49903 | Yes |
| `com.apple.private.alloy.digitalhealth-idswake` | - | - |
| `com.apple.private.alloy.screentime-idswake` | 0x4a53b | Yes |
| `com.apple.usernotifications.delegate.com.apple.ScreenTimeNotifications` | - | - |

### Purpose
ScreenTimeAgent manages all Screen Time functionality for the user session:
- Usage tracking (app, web, notification) via DuetActivityScheduler and Biome
- Parental controls: downtime enforcement, app limits, content restrictions
- Family Sharing integration (ask-for-more-time requests, checkins)
- iCloud/CloudKit sync of ScreenTime data
- MDM/DMD organization policy application
- Contacts integration for communication limits
- Anonymous passcode management

LaunchEvents include: Biome tombstone events, iCloud account changes, family updates, XPC activity maintenance tasks, alarm events.

### Entitlements (selected — extensive list)
```
com.apple.security.app-sandbox = true              ← SANDBOXED
com.apple.developer.hardened-process = true
com.apple.FamilyControls.private-client = true
com.apple.private.screen-time-settings = true
com.apple.private.managed-settings.apply = true
com.apple.private.managed-settings.effective-read = true
com.apple.private.accounts.allaccounts = true
com.apple.private.biome.read-write = [App.MediaUsage, App.WebUsage, Family.ScreenTime.ChildState, ScreenTimeRequest]
com.apple.private.biome.read-only = [App.InFocus, Device.Display.Backlight, Media.NowPlaying, Notification.Usage, ScreenTime.AppUsage]
com.apple.private.ids.messaging = [com.apple.private.alloy.digitalhealth, com.apple.private.alloy.screentime]
com.apple.private.cloudkit.systemService = true
com.apple.private.cloudkit.buddyAccess = true
com.apple.private.familycircle = true
com.apple.private.system-keychain = true
com.apple.private.tcc.allow = [kTCCServiceAddressBook, kTCCServiceLiverpool]
com.apple.rootless.critical = true
com.apple.rootless.storage.remotemanagementd = true
com.apple.keystore.sik.access = true
com.apple.dmd-access = true
com.apple.dmd.operation.* (create-configuration-organization, set-declarations, etc.)
com.apple.security.iokit-user-client-class = [IOSurfaceRootUserClient, AGXDeviceUserClient]  ← for UI rendering
adi-client = 2463478364
fairplay-client = 511712240
keychain-access-groups = [apple, com.apple.certificates, com.apple.identities, lockdown-identities, InternetAccounts]
```

### Sandbox Status
- **`com.apple.security.app-sandbox = true`** — ScreenTimeAgent IS sandboxed
- **Process sandbox check (pid 989):** `sandbox_check(989, NULL, SANDBOX_CHECK_NO_REPORT)` returned 1 — **confirmed sandboxed at runtime**
- **No standalone `.sb` profile** in `/System/Library/Sandbox/Profiles/` for ScreenTimeAgent itself (the ScreenTimeSettingsAgent has one, but not this daemon)
- Sandbox exceptions granted via entitlements: temporary SBPL `(allow file-read* file-write* (subpath (param "application_darwin_user_dir")))`, and many `mach-lookup.global-name` exceptions

### Caller Validation
Strings analysis shows explicit entitlement-based access control per endpoint:
- `Client %{public}@ does not have required %{public}@ entitlement`
- `Client %{public}@ does not have a required entitlement: any of %{public}@, %{public}@, %{public}@`
- `Rejecting connection: Missing entitlement: %{private}@.`
- `connection does not have required entitlement: %{public}s`
- `_initWithServiceName:serviceEntitlement:exportedInterface:type:` — each XPC service binds a required entitlement
- Format string: `<%@ { ServiceName: %@, Entitlement: %@, Type: %@ }>` — per-service entitlement mapping

This is a structured entitlement gate: each of the 22 Mach endpoints has an associated required entitlement. Connecting processes that lack the matching entitlement have their connections rejected with logged diagnostics.

**Access control assessment:** ScreenTimeAgent is strongly defended — sandboxed, hardened runtime, and per-endpoint entitlement gating. An unprivileged process can look up the port (same user domain) but will be rejected at connection acceptance for any sensitive endpoint.

### Attack Surface Notes
- **`com.apple.ScreenTimeAgent.command-line-tool`** endpoint is currently active and by name suggests it may be intended for CLI tools (`screentimetool`). The entitlement required for this endpoint is unknown — if it's a low-bar entitlement or if the `command-line-tool` endpoint has a weaker gate, it could be reachable.
- **`com.apple.ScreenTimeAgent.diagnostics-service`** — currently inactive but registered. Diagnostic services often have relaxed access controls.
- **`com.apple.legacyagent.usersettingsprovider`** and **`com.apple.legacyagent.usersettingsstore`** — "legacy" prefix suggests older interface; legacy code paths may have weaker validation.
- The anonymous passcode feature (`com.apple.ScreenTimeAgent.anonymous.passcode` found in strings) is worth investigating — passcode bypass is a classic ScreenTime research target.
- The `com.apple.ScreenTimeAgent.ask-for-time` endpoint (active, port `0x4a337`) handles parental approval requests — a confused deputy attack here could enable a child process to approve its own time requests.
- **Research priority: MEDIUM** — sandboxed and entitlement-gated, but the `command-line-tool`, `ask-for-time`, and legacy endpoints warrant entitlement mapping.

---

## Summary Table

| Service | Binary | Domain | Running | Sandboxed | Root | Entitlement Checks | Priority |
|---|---|---|---|---|---|---|---|
| toolkitd | `/usr/libexec/toolkitd` | gui/501 | No | No | No (user) | Unknown | MEDIUM |
| icloudwebd | `/usr/libexec/icloudwebd` | gui/501 | Yes (PID 26639) | Yes | No (user) | Yes (SecTask + session token) | LOW |
| StorageDEHelper | `/usr/libexec/StorageDEHelper` | system | No | No | Yes (root) | Partial (sandboxExtension param) | HIGH |
| ScreenTimeAgent | `.../ScreenTimeCore.framework/ScreenTimeAgent` | gui/501 | Yes (PID 989) | Yes | No (user) | Yes (per-endpoint entitlement) | MEDIUM |

---

## Key Findings

1. **StorageDEHelper is the highest-priority target**: runs as root, no sandbox, no entitlements, executes `applessdstatistics` and writes output to caller-specified paths. The `destinationDir` parameter in both diagnostic methods warrants path traversal testing. The `DEPingDaemonProtocol` ping method may be callable without a sandbox extension token. Unprivileged access to system domain Mach ports is gated by launchd but no explicit `PrivilegedExecutablePath` ACL is declared in the plist.

2. **toolkitd warrants deeper analysis**: unsandboxed, runs as user, holds `com.apple.frontboard.launchapplications` and `com.apple.runningboard.launchprocess` — if the XPC interface accepts caller-supplied data to launch processes or send Apple Events, this is a meaningful attack surface. WorkflowKit framework (not toolkitd binary itself) handles XPC connection acceptance.

3. **icloudwebd is well-defended**: sandboxed, session token validation, same-account checks. Rate-limit bypass and `com.apple.springboard.CFUserNotification` entitlement are the only notable items.

4. **ScreenTimeAgent has 22 active Mach ports**: the `command-line-tool` and `ask-for-time` endpoints are highest priority for entitlement mapping. The parental approval confused deputy scenario on `ask-for-time` is worth a proof-of-concept attempt.

---

## Recommended Next Steps

1. **StorageDEHelper path traversal**: Write a test client that calls `runSSDDiagnosticWithDestinationDir:sandboxExtension:replyURL:` with a path-traversal destination (e.g., `/../../tmp/evil`). Determine if system domain bootstrap_look_up permits unprivileged connection.

2. **toolkitd WorkflowKit analysis**: Reverse WorkflowKit's `XPCListener` / `shouldAcceptNewConnection:` implementation to identify the actual entitlement gate (if any) for the `com.apple.toolkitd.xpc` endpoint.

3. **ScreenTimeAgent endpoint mapping**: For each of the 22 Mach ports, determine the required entitlement string. Focus on `command-line-tool`, `diagnostics-service`, and `ask-for-time`.

4. **StorageDEHelper DEPingDaemonProtocol**: Test if the `ping:` method is callable without a sandbox extension token as a no-auth entry point into a root process.
