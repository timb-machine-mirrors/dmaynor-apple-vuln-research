# registerassistantservice File Oracle / File Read Probe Results

**Date:** 2026-03-14
**Target:** com.apple.cmio.registerassistantservice (PID 390, root)
**Binary:** /System/Library/Frameworks/CoreMediaIO.framework/Versions/A/Resources/com.apple.cmio.registerassistantservice

## Executive Summary

The registerassistantservice daemon has `(allow file-read*)` unfiltered in its sandbox, making it a high-value target for file read primitives. After comprehensive probing of all 6 MachServices, **no exploitable file read primitive was found from UID 501**. The daemon enforces multiple layers of access control that prevent unprivileged file read exploitation.

## Task 1: XPC Endpoint Probe Results

### Connection Status (all 6 services)

| Service | NSXPCConnection | Raw XPC |
|---------|----------------|---------|
| com.apple.cmio.registerassistantservice | CONNECTED+reply | errorReturn: -1 |
| com.apple.cmio.registerassistantservice.system-extensions | CONNECTED+reply | INTERRUPTED |
| com.apple.cmio.registerassistantservice.usernotification | CONNECTED+reply | REPLY (empty dict) |
| com.apple.cmio.system-extensions | CONNECTED+reply | INTERRUPTED |
| com.apple.continuitycaptureaudio.providerhelper.xpc | CONNECTED+reply | INTERRUPTED |
| com.apple.continuitycaptureaudio.receiverhelper.xpc | CONNECTED+reply | INTERRUPTED |

### Key Findings
- **Main endpoint** (`registerassistantservice`): Accepts raw XPC, routes to `addRegisterAssistantConnection:`. Requires bundle_id from code signing info. Returns `errorReturn: -1` for all message types without valid token.
- **System-extensions endpoint**: Accepts connections, creates `RegisterAssistantConnection` via `initWithConnection:`, performs container query for sandbox token. Messages reach the handler but `xpc_messageGetCFString(msg, "MessageType")` returns NULL — messages are rejected with "unexpected message type (null)".
- **Usernotification endpoint**: Accepts connections. `notifications-msgtype-create` succeeded — daemon created a CFUserNotification (response=3, meaning user closed/timeout). The endpoint is accessible from UID 501.
- **Continuity audio endpoints**: Both reject connections immediately (INTERRUPTED). The daemon rejects with "Peer connection was rejected by the listener".

## Task 2: Binary Analysis — File-Reading Operations

### Critical File Read Methods
1. **`_createPixelBufferForURL:fillWidth:fillHeight:`** — Called by `get-preference-image` handler. Uses `CIImage imageWithContentsOfURL:` to read image data from a URL, then creates CVPixelBuffer + IOSurface. **This is the file read primitive** — if reachable, it reads any file the daemon can access as an image.

2. **`_preferenceValueForKey:pid:userDefaults:`** — Reads preference values per-PID. Uses NSUserDefaults with container-scoped paths. Logs: "returning <key> : <value>". Confirmed active — daemon reads 3 preference keys on every extension connection.

3. **`_urlForContainer:`** — Resolves container URLs using `container_query_create` / `container_get_path`. Used to set up per-user preference domains.

4. **`URLByResolvingBookmarkData:options:relativeToURL:bookmarkDataIsStale:error:`** — Bookmark resolution, potentially for file access.

### XPC Protocol Methods That Take Path Arguments
From strings analysis:
- `get-preference-image` + `preference-image-url` — URL to read as image
- `get-preference-domain` — Returns container path (info leak)
- `set-preference-value` / `get-preference-value` — Preference key/value operations
- `publish-frame-sender-endpoint` — Endpoint publishing (requires `com.apple.private.cmcapture.frame-receiver`)
- `get-wildcard-preference-value` — Requires `com.apple.private.cmio.pd-wildcards` entitlement

### Entitlement Requirements
- `com.apple.private.cmio.pd-wildcards` — Required for wildcard preference operations
- `com.apple.private.cmcapture.frame-receiver` — Required for frame sender endpoint observation
- `com.apple.private.cmio.extension.configuration` — Required for extension configuration
- `com.apple.private.tcc.manager.get-identity-for-credential` — TCC identity lookup
- `device-camera` — Required for certain operations (checked via entitlement dict)

### Code Signing Validation
The main endpoint (`addRegisterAssistantConnection:`) performs:
1. `xpc_connection_get_audit_token` on the peer
2. `SecCodeCopyGuestWithAttributes` with the audit token
3. `SecCodeCopySigningInformation` → extracts `kSecCodeInfoEntitlementsDict` and `kSecCodeInfoUnique` (CD hash)
4. Validates the bundle ID against the entitlements
5. Checks for specific entitlements like `com.apple.private.cmio.extension.configuration`

This means unsigned tools cannot pass the main endpoint validation.

## Task 3: CMIO Preference-Triggered File Reads

### Preference Writing
Confirmed from UID 501:
- `com.apple.cmio` preferences are writable via `CFPreferencesSetValue`
- All test keys synced successfully: `camera-override-history-set-override`, `CameraOverrideHistoryEnabled`, etc.
- Values containing file paths (e.g., `/etc/passwd`) were accepted and stored

### Daemon Response
- All `get-preference-value` XPC messages returned `errorReturn: -1`
- The daemon **does** read preferences on connection (3 reads per extension connection, visible in logs)
- `update-camera-history-key`, `update-camera-override-history-key` — all returned `errorReturn: -1`

### Why Preference Reads Don't Help
The daemon reads preferences from a **container-scoped NSUserDefaults**, not from the user's global preference domain. When our tool connects, the daemon:
1. Calls `container_query_t` for our PID
2. Gets a container path (NOPERSONA container, class 7)
3. Creates NSUserDefaults at that container path
4. Reads preferences FROM that container path

Our `CFPreferencesSetValue` writes to `~/Library/Preferences/com.apple.cmio.plist`, but the daemon reads from the container path. The preferences don't intersect.

## Task 4: Continuity Audio XPC

Both endpoints immediately reject connections:
- `com.apple.continuitycaptureaudio.providerhelper.xpc` — INTERRUPTED
- `com.apple.continuitycaptureaudio.receiverhelper.xpc` — INTERRUPTED

The daemon logs: "Peer connection was rejected by the listener (xpc_connection_cancel())". These endpoints likely require the connection to come from specific processes (e.g., ContinuityCaptureAgent).

## Task 5: Extension Registration Path Processing

### System-Extensions Endpoint
- Connection accepted, container query performed
- All messages returned NULL (connection interrupted before reply)
- The daemon logs "unexpected message type (null)" for our messages
- The message format issue persists even with CF-encoded XPC messages
- The handler uses `xpc_messageGetCFString()` which calls `_CFXPCCreateCFObjectFromXPCObject`
- Local testing confirmed both raw XPC strings and CF-encoded strings decode correctly via `_CFXPCCreateCFObjectFromXPCObject`

### Likely Cause of Null Message Type
The extension endpoint's event handler processes connection lifecycle events (INTERRUPTED, INVALID) alongside actual messages. The "unexpected message type (null)" may come from processing these lifecycle events rather than our actual messages. The connection is being interrupted server-side before our messages are processed.

### UserNotification Endpoint — Partial Success
The usernotification endpoint (`notifications-msgtype-create`) successfully created a notification:
- CFUserNotificationCreate succeeded
- CFUserNotificationReceiveResponse returned 3 (user closed/timeout)
- No file path parameters were observed to trigger file reads through this endpoint

## Timing Oracle Analysis

No measurable timing difference between existing and non-existing files:
```
file:///etc/passwd [EXISTS]       avg=58.17ms
file:///etc/hosts [EXISTS]        avg=58.53ms
file:///etc/shadow [NOEXIST]      avg=58.03ms
file:///tmp/NONEXISTENT.png [NOEXIST] avg=58.49ms
file:///SystemVersion.plist [EXISTS]  avg=58.24ms
file:///root.plist [EXISTS]       avg=58.26ms
file:///FAKE_USER.plist [NOEXIST] avg=58.30ms
```
All responses within 0.5ms of each other. No timing oracle.

## Remaining Attack Vectors (Not Yet Exploited)

1. **Signed binary proxy**: Use a legitimately signed Apple binary (e.g., FaceTime, Photo Booth) to connect to the extension endpoint, then hijack its XPC connection. Requires DYLIB injection or similar.

2. **CMIOExtensionProvider registration**: A properly code-signed system extension could register with the daemon and trigger `get-preference-image` with controlled URLs. Requires a valid developer certificate.

3. **UserNotification abuse**: The usernotification endpoint accepts our connections and creates notifications. Could potentially be used for:
   - UI spoofing (create fake dialogs)
   - DoS (create many notifications)
   - No file read capability observed

4. **Preference race condition**: The daemon reads container-scoped preferences. If we could write to the container's preference path before the daemon reads, we might inject values. Requires knowing the exact container path.

5. **Process group records backup**: The daemon calls `_backUpProcessGroupRecords` on connection teardown, writing to its container. If the records contain our injected data, it persists across restarts.

## Tools Created
- `/Users/dmaynor/code/apple-vuln-research/tools/custom/cmio-probe/register_xpc_probe.m` — Full 6-endpoint XPC probe
- `/Users/dmaynor/code/apple-vuln-research/tools/custom/cmio-probe/cmio_extension_probe.m` — Targeted extension endpoint probe
- `/Users/dmaynor/code/apple-vuln-research/tools/custom/cmio-probe/cmio_cfxpc_probe.m` — CF-XPC bridge format probe
- `/Users/dmaynor/code/apple-vuln-research/tools/custom/cmio-probe/cfxpc_debug.m` — CF-XPC bridge encoding debug tool
