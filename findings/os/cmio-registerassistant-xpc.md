# CMIO registerassistantservice XPC Attack Surface

## Summary
The CoreMediaIO `registerassistantservice` daemon manages camera device registration, system extensions, and continuity audio on macOS 26. All 6 XPC endpoints accept connections from unprivileged processes. Camera device metadata is fully enumerable. CMIOObjectCreate is blocked (kCMIOHardwareIllegalOperationError) but the rich CMIOExtensionProvider API is accessible. Preferences writable from unprivileged.

## Key Findings

### XPC Endpoints — All Accept Connections
| Service | Result |
|---------|--------|
| com.apple.cmio.registerassistantservice | CONNECTED |
| com.apple.cmio.registerassistantservice.system-extensions | CONNECTED |
| com.apple.cmio.registerassistantservice.usernotification | CONNECTED |
| com.apple.cmio.system-extensions | CONNECTED |
| com.apple.continuitycaptureaudio.receiverhelper.xpc | CONNECTED |
| com.apple.continuitycaptureaudio.providerhelper.xpc | CONNECTED |

### Camera Device Enumeration (No TCC)
From unprivileged process via CMIO C API:
- **1 device found** (ID: 35)
- **UID**: `6C707041-05AC-0011-0005-000000000001`
- **Model**: "MacBook Neo Camera"
- CMIOObjectShow(1) dumps full system object tree
- CMIOObjectGetPropertyData retrieves device properties

This supplements the Phase 17.2 finding where AVFoundation leaked camera serial (DNMHNH003V20000VE9) and IR projector serial — CMIO C API provides a different set of device metadata.

### CMIOObjectCreate — Blocked
- `CMIOObjectCreate(0, 1)` returns error 0x6E6F7465 ('note' = kCMIOHardwareIllegalOperationError)
- Cannot create arbitrary CMIO objects from unprivileged
- CMIOObjectsPublishedAndDied symbol exists but requires valid object IDs

### CMIOExtensionProvider API (55 methods)
Rich API surface for virtual camera management:
- `registerDevice:error:` / `unregisterDevice:error:` — device registration
- `addDevice:error:` / `removeDevice:error:` — device add/remove
- `registerStream:withDeviceID:error:` — stream registration
- `startServiceWithProvider:` / `stopServiceWithProvider:` — service lifecycle
- `startStreamForClientID:streamID:reply:` — stream control
- `beginProviderContextRegistration:` / `finishProviderContextRegistration:` — context setup
- `authorizationStatusForClient:mediaType:` — TCC query on behalf of client
- `requestAccessForClient:mediaType:completionHandler:` — TCC request delegation

**Critical**: `startExtensionProviderWithSource:machServiceName:` class method exists — this is how System Extension camera providers register. Requires System Extension entitlement + notarization + user approval.

### CMIOExtensionClient — Audit Token Access
The CMIOExtensionClient class exposes:
- `auditToken` — client's audit token
- `pid` — client's PID
- `signingID` — code signing identifier
- `cameraAuthorizationStatus` / `microphoneAuthorizationStatus` — TCC state
- `hasPendingCameraAuthorizationRequest` / `hasPendingMicrophoneAuthorizationRequest`
- `isFromProxyExtensionManager` — proxy detection
- `authorizationStatusForMediaType:` — per-media-type TCC query

### Preference Injection
- **com.apple.cmio**: writable from UID 501 (write + readback confirmed)
- **com.apple.cmio.registerassistantservice**: writable from UID 501
- **group.com.apple.secure-control-center-preferences.av**: 0 keys (empty)
- Daemon reads preferences for camera history, override lists, eligibility

### Continuity Audio XPC
Both continuity audio helpers accept unprivileged connections:
- `com.apple.continuitycaptureaudio.receiverhelper.xpc` — audio from iPhone/iPad
- `com.apple.continuitycaptureaudio.providerhelper.xpc` — audio to iPhone/iPad

### Service Architecture
```
registerassistantservice (root, sandboxed)
├── Mach services: 4 primary + 2 continuity audio
├── IOKit: IOSurfaceRootUserClient + AGXDeviceUserClient
├── Entitlements: TCC manager, launchd job control, sandbox extensions
├── Controls: cameracaptured (enable/disable via launchd)
└── XPC handlers:
    ├── RegisterAssistantConnection (client/extension/notification)
    ├── publishRegistration: / completeRegistration:
    ├── registerProviderEventToken:forProvider:expectedCDHash:
    ├── camera history management (5+ history commands)
    └── observePreferenceKey: / observeFrameSenderEndpoints
```

### Daemon Entitlements (Privilege Escalation Value)
If compromised, registerassistantservice has:
- `com.apple.private.tcc.manager.check-by-audit-token` — query TCC on behalf of any process
- `com.apple.private.xpc.launchd.job-manager` — start/stop launchd jobs
- `com.apple.private.xpc.launchd.enable-disable-system-services` — enable/disable cameracaptured
- `com.apple.private.cmcapture.frame-sender-server-broker` — frame sender control
- `com.apple.private.cmio.proxy-extension-manager` — extension proxy management

### Security Assessment
**MEDIUM**: The service is designed to be unprivileged-accessible (it's the broker for camera access). The security model relies on:
1. System Extension approval flow (user must approve camera extensions)
2. TCC checks via audit tokens (service queries TCC on client's behalf)
3. CDHash validation for provider registration

**Potential weaknesses:**
1. Preference injection — can modify camera history, override lists, eligibility without auth
2. CMIOObjectShow leaks camera device tree structure
3. Device UID + model enumerable without TCC
4. Continuity audio endpoints untested for protocol abuse
5. 6 XPC endpoints all accept initial connection — each needs per-message validation

## Tools
- `cmio_register_probe.m` — XPC endpoint scanner, CMIO C API probe, class enumeration, preference test
