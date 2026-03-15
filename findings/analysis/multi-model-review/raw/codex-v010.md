OpenAI Codex v0.114.0 (research preview)
--------
workdir: /Users/dmaynor/code/apple-vuln-research
model: gpt-5.4
provider: openai
approval: never
sandbox: read-only
reasoning effort: none
reasoning summaries: none
session id: 019cf2a4-9f32-7c12-ba75-e94f6e398be3
--------
user
You are reviewing an Apple Silicon vulnerability finding for a security research campaign. For this finding, answer:
1. Is the severity rating correct? If not, what should it be and why?
2. Is the PoC sufficient for a vendor (Apple) report? What's missing?
3. What is missing from the analysis?
4. Would you report this to Apple? Why or why not?
Be specific and actionable. Keep response under 500 words.

FINDING:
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
mcp startup: no servers
codex
1. The `MEDIUM` rating is not justified from the current evidence. I would rate this `INFO` or at most `LOW`.

Why:
- “XPC service accepts connection” is not a vulnerability by itself. Many broker daemons intentionally accept unprivileged clients and enforce checks per selector/message.
- Camera metadata enumeration without TCC may be privacy-relevant, but the disclosed fields here are weak impact unless you show sensitive identifiers, cross-user leakage, or a bypass of an existing privacy boundary.
- `CMIOObjectCreate` is blocked, which undercuts the strongest obvious exploitation path.
- The extension/provider methods listed are API surface, not proof they are reachable or usable by an unprivileged caller.
- Preference writes are only interesting if you prove the privileged daemon consumes attacker-controlled values in a security-relevant way.

2. The PoC is not sufficient for an Apple vendor report yet.

What is missing:
- A reproducible unauthorized action, not just connection success and method enumeration.
- Exact call path: which XPC interface, selector, arguments, and result from an unprivileged client.
- Evidence of impact: privilege gain, TCC bypass, unauthorized registration, persistence, DoS, or privacy exposure beyond expected behavior.
- Version/build details: exact macOS build, Apple Silicon model, SIP state, user type, TCC state.
- Logs and artifacts: daemon logs, `launchctl print`, unified log snippets, return codes, screenshots or output showing the state change.
- A minimal PoC that Apple can run end-to-end in a fresh environment.

3. Missing analysis:
- Per-method authorization analysis for each XPC endpoint. “Connected” is only pre-auth reachability.
- NSXPC interface/selector mapping and which methods are actually exported to unprivileged clients.
- Whether audit tokens are validated correctly on sensitive operations.
- Whether writable preferences are user-scoped, cached, ignored, sanitized, or security-relevant.
- Whether any preference key influences privileged behavior in a way an attacker can control.
- Whether device metadata exposure is new, expected, or already obtainable via documented APIs.
- Basic negative testing: malformed messages, type confusion, logic abuse, race conditions, state machine abuse.

4. I would not report this to Apple in its current form.

Reason:
- As written, it is mostly attack surface inventory plus hypotheses. Apple security triage will likely classify it as expected behavior or insufficient impact.
- I would report it only after converting one hypothesis into a concrete issue, for example:
  - unprivileged modification of a preference key causing privileged behavior;
  - an exported XPC method missing auth checks;
  - unauthorized virtual device registration;
  - meaningful privacy leakage not available through normal APIs.

Best next step: pick one claim, build a minimal exploit-quality PoC, and tie it to a concrete security boundary.
tokens used
3,096
1. The `MEDIUM` rating is not justified from the current evidence. I would rate this `INFO` or at most `LOW`.

Why:
- “XPC service accepts connection” is not a vulnerability by itself. Many broker daemons intentionally accept unprivileged clients and enforce checks per selector/message.
- Camera metadata enumeration without TCC may be privacy-relevant, but the disclosed fields here are weak impact unless you show sensitive identifiers, cross-user leakage, or a bypass of an existing privacy boundary.
- `CMIOObjectCreate` is blocked, which undercuts the strongest obvious exploitation path.
- The extension/provider methods listed are API surface, not proof they are reachable or usable by an unprivileged caller.
- Preference writes are only interesting if you prove the privileged daemon consumes attacker-controlled values in a security-relevant way.

2. The PoC is not sufficient for an Apple vendor report yet.

What is missing:
- A reproducible unauthorized action, not just connection success and method enumeration.
- Exact call path: which XPC interface, selector, arguments, and result from an unprivileged client.
- Evidence of impact: privilege gain, TCC bypass, unauthorized registration, persistence, DoS, or privacy exposure beyond expected behavior.
- Version/build details: exact macOS build, Apple Silicon model, SIP state, user type, TCC state.
- Logs and artifacts: daemon logs, `launchctl print`, unified log snippets, return codes, screenshots or output showing the state change.
- A minimal PoC that Apple can run end-to-end in a fresh environment.

3. Missing analysis:
- Per-method authorization analysis for each XPC endpoint. “Connected” is only pre-auth reachability.
- NSXPC interface/selector mapping and which methods are actually exported to unprivileged clients.
- Whether audit tokens are validated correctly on sensitive operations.
- Whether writable preferences are user-scoped, cached, ignored, sanitized, or security-relevant.
- Whether any preference key influences privileged behavior in a way an attacker can control.
- Whether device metadata exposure is new, expected, or already obtainable via documented APIs.
- Basic negative testing: malformed messages, type confusion, logic abuse, race conditions, state machine abuse.

4. I would not report this to Apple in its current form.

Reason:
- As written, it is mostly attack surface inventory plus hypotheses. Apple security triage will likely classify it as expected behavior or insufficient impact.
- I would report it only after converting one hypothesis into a concrete issue, for example:
  - unprivileged modification of a preference key causing privileged behavior;
  - an exported XPC method missing auth checks;
  - unauthorized virtual device registration;
  - meaningful privacy leakage not available through normal APIs.

Best next step: pick one claim, build a minimal exploit-quality PoC, and tie it to a concrete security boundary.
