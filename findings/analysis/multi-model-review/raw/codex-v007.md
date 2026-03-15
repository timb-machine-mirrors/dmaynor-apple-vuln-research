OpenAI Codex v0.114.0 (research preview)
--------
workdir: /Users/dmaynor/code/apple-vuln-research
model: gpt-5.4
provider: openai
approval: never
sandbox: read-only
reasoning effort: none
reasoning summaries: none
session id: 019cf2a4-9fdd-7211-856c-1310ad974c7a
--------
user
You are reviewing an Apple Silicon vulnerability finding for a security research campaign. For this finding, answer:
1. Is the severity rating correct? If not, what should it be and why?
2. Is the PoC sufficient for a vendor (Apple) report? What's missing?
3. What is missing from the analysis?
4. Would you report this to Apple? Why or why not?
Be specific and actionable. Keep response under 500 words.

FINDING:
# mediaremoted XPC Interface Analysis

**Date:** 2026-03-14
**Target:** mediaremoted (PID 324, root, report-only sandbox)
**Binary:** `/System/Library/PrivateFrameworks/MediaRemote.framework/Support/mediaremoted`
**Framework:** `/System/Library/PrivateFrameworks/MediaRemote.framework/MediaRemote` (in dyld shared cache)

## Executive Summary

mediaremoted runs as **root** with a **REPORT-ONLY sandbox** (`(allow (with report) default)`), meaning sandbox violations are logged but not enforced. It exposes two XPC Mach services:
- `com.apple.mediaremoted.xpc`
- `com.apple.mediacontrol.xpc`

**Key findings:**
1. Raw XPC connections are rejected -- the daemon uses NSXPCConnection with `listener:shouldAcceptNewConnection:` validation
2. The MediaRemote.framework C API bypasses this by handling the NSXPCConnection internally
3. **From unprivileged (UID 501), we can:** query playback state, send media commands (play/pause/like/dislike), register as a now-playing app, and register for passive notification monitoring
4. Some operations are gated by entitlements (e.g., `com.apple.nowplaying.entitlement`, restrict command clients, modify output context)
5. No crashes observed from fuzz testing (daemon stayed at PID 324 throughout)

## Architecture

### XPC Services
| Service | Type | Notes |
|---------|------|-------|
| `com.apple.mediaremoted.xpc` | NSXPCConnection | Main service, protocol-based |
| `com.apple.mediacontrol.xpc` | NSXPCConnection | Media control subset |
| `com.apple.mediacontrol.client` | Internal | Client-side identifier |

### XPC Protocols (extracted from binary strings)
| Protocol | Direction |
|----------|-----------|
| `MRUIServerXPCProtocol` | Server-side |
| `MRUIClientXPCProtocol` | Client-side |
| `MRUIContextServerXPCProtocol` | Context server |
| `MRGroupSessionServerXPCProtocol` | Group session server |
| `MRGroupSessionClientXPCProtocol` | Group session client |
| `MRGroupSessionUIServerXPCProtocol` | Group session UI server |
| `MRGroupSessionUIClientXPCProtocol` | Group session UI client |
| `MRGroupSessionDiscoveryServerXPCProtocol` | Discovery server |
| `MRGroupSessionDiscoveryClientXPCProtocol` | Discovery client |
| `MRGroupSessionSubscriberServerXPCProtocol` | Subscriber server |
| `MRGroupSessionSubscriberClientXPCProtocol` | Subscriber client |
| `MRLockScreenUIServerXPCProtocol` | Lock screen UI server |
| `MRLockScreenUIClientXPCProtocol` | Lock screen UI client |
| `MRBannerUIClientXPCProtocol` | Banner UI client |
| `MRQuickControlsUIServerXPCProtocol` | Quick controls server |
| `MRQuickControlsUIClientXPCProtocol` | Quick controls client |
| `MRScreenMirroringQuickControlsUIServerXPCProtocol` | Screen mirroring |
| `MRVolumeUIServerXPCProtocol` | Volume UI server |
| `MRNowPlayingActivityUIServerXPCProtocol` | Now playing activity |
| `MRRouteRecommendationUIServerXPCProtocol` | Route recommendation |

### Message Types (MRXPCMessage classes)
Over 150 distinct message types identified. Key categories:

**Information Queries:**
- `MRXPCMessageGetNowPlayingClient/Clients/Player/Players`
- `MRXPCMessageGetPlaybackState`, `GetNowPlayingState`
- `MRXPCMessageGetSystemVolume`, `GetSystemIsMuted`
- `MRXPCMessageGetDeviceInfo`
- `MRXPCMessageGetPickableRoutes`, `GetRecentAVOutputDeviceUIDs`
- `MRXPCMessageGetAirPlaySecuritySettings`, `GetAirplayStatus`
- `MRXPCMessageGetActiveOrigin`, `GetAvailableOrigins`
- `MRXPCMessageGetElectedPlayerPath`
- `MRXPCMessageGetExternalDevice`, `GetExternalScreenType`
- `MRXPCMessageGetUserIdentityForDSID`
- `MRXPCMessageCollectDiagnostic`, `CollectClientDiagnostics`

**Control Actions:**
- `MRXPCMessageSendCommand` -- send remote control commands
- `MRXPCMessageSetSystemVolume`, `AdjustSystemVolume`, `AdjustSystemVolumeByStep`
- `MRXPCMessageSetSystemIsMuted`
- `MRXPCMessageSetPlaybackState`
- `MRXPCMessageSetPickedRoute`, `SetRouteDiscoveryMode`
- `MRXPCMessageBroadcastCommand`
- `MRXPCMessageWakeMediaApp`, `WakePlayerServiceProcess`
- `MRXPCMessagePostNotification`

**Now Playing Session:**
- `MRXPCMessageStartNowPlayingSession/Stop/Resume`
- `MRXPCMessageSetCanBeNowPlayingApp/Player`
- `MRXPCMessageSetNowPlayingAppOverride`

**Application Connection:**
- `MRXPCMessageCreateApplicationConnection/Close/Send`
- `MRXPCMessageHandleApplicationConnectionProtocolMessage`

**External Device/Pairing:**
- `MRXPCMessageRegisterPairingHandler/Unregister/Complete`
- `MRXPCMessageDeleteExternalDevicePairingIdentity`
- `MRXPCMessageSendExternalDeviceCustomData`

**Group Sessions:**
- `MRXPCMessageRequestGroupSession`, `GroupSessionEvent`
- `MRXPCMessageSystemGroupSessionStart/Stop`
- `MRXPCMessageJoinGroupSession`, `LeaveGroupSession`

**Voice:**
- `MRXPCMessageVoiceDataReceived/InputDeviceConnected/Disconnected`
- `MRXPCMessageVoiceRecordingStateChanged`

### MRXPC Key Constants
```
MRXPC_MESSAGE_ID_KEY, MRXPC_COMMAND_KEY, MRXPC_COMMAND_OPTIONS_KEY,
MRXPC_BUNDLE_ID_KEY, MRXPC_VOLUME_VALUE_KEY, MRXPC_PLAYBACK_STATE_KEY,
MRXPC_BOOL_RESULT_KEY, MRXPC_ERROR_CODE_KEY, MRXPC_NOTIFICATION_NAME_KEY,
MRXPC_ROUTE_UID_KEY, MRXPC_ENDPOINT_UID_KEY, MRXPC_CUSTOM_DATA_KEY,
MRXPC_NOWPLAYING_DISPLAYID_KEY, MRXPC_ROUTE_DISCOVERY_MODE_KEY,
MRXPC_ARTWORK_DATA_KEY, MRXPC_DSID_KEY, MRXPC_USER_IDENTITY_KEY,
MRXPC_GROUP_SESSION_TOKEN_KEY, MRXPC_VOICE_INPUT_DEVICE_ID_KEY,
MRXPC_CRITICAL_SECTION_IDENTIFIER_KEY, MRXPC_AIRPLAY_LEADER_TYPE,
MRXPC_AIRPLAY_SEC_SETTINGS_DATA_KEY
```

## Entitlement Checks (from binary strings)

The following entitlement-gated operations were identified:
1. `com.apple.nowplaying.entitlement` -- required for some now-playing operations
2. Restricting command clients requires entitlement (logged: "Tried to restrict command clients without entitlement. Ignoring.")
3. Setting now-playing app requires entitlement ("Tried to set now playing app without entitlement. Ignoring.")
4. Critical section transitions require entitlement
5. Waking now-playing notifications requires entitlement
6. Modifying output context requires entitlement ("Missing entitlement needed to modify output context")
7. Sending commands to arbitrary apps (vs NowPlayingApp) requires entitlement

## Probe Results

### Raw XPC Connection Test
**Result:** All raw xpc_connection messages to both services get INTERRUPTED immediately.
The daemon uses NSXPCListener with `shouldAcceptNewConnection:` and rejects connections that don't use the expected NSXPCConnection protocol interface. This is an effective defense against raw XPC fuzzing.

### MediaRemote.framework C API Probe (UID 501, no entitlements)

| API | Result | Finding |
|-----|--------|---------|
| `MRMediaRemoteGetNowPlayingInfo` | Empty (no music playing) | Would return track info when playing |
| `MRMediaRemoteGetNowPlayingApplicationPID` | 0 (no app) | Would return PID when playing |
| `MRMediaRemoteGetNowPlayingApplicationIsPlaying` | **NO** (boolean returned) | **Info leak: playback state queryable** |
| `MRMediaRemoteGetNowPlayingClient` | nil | Would return client when playing |
| `MRMediaRemoteGetSupportedCommands` | Empty array | Returns commands when app active |
| `MRMediaRemoteCopyPickableRoutes` | nil | Would return AirPlay targets |
| `MRMediaRemoteGetLocalOrigin` | **"LOCL (Mac)"** | **Info leak: device type revealed** |
| `MRMediaRemoteSendCommand(RateTrack)` | **ACCEPTED** | **Command dispatch works unprivileged** |
| `MRMediaRemoteSendCommand(LikeTrack)` | **ACCEPTED** | **Command dispatch works unprivileged** |
| `MRMediaRemoteSendCommand(DislikeTrack)` | **ACCEPTED** | **Command dispatch works unprivileged** |
| `MRMediaRemoteSendCommand(BookmarkTrack)` | **ACCEPTED** | **Command dispatch works unprivileged** |
| `MRMediaRemoteSetCanBeNowPlayingApplication` | Executed | **Can register as now-playing app** |
| `MRMediaRemoteRegisterForNowPlayingNotifications` | Registered | **Passive monitoring enabled** |

### Fuzz Test Results
All 14 fuzz cases (negative type, INT64_MAX, NaN volume, format strings, 1MB payloads, etc.) resulted in INTERRUPTED -- same as clean messages. The daemon's NSXPCConnection validation rejects all raw XPC before message parsing, so traditional XPC fuzzing is ineffective. Daemon stayed at PID 324 (no crashes).

## Security Assessment

### Confirmed Vulnerabilities / Weaknesses

**1. Unprivileged Media Command Dispatch (Medium)**
Any process running as UID 501 can send media remote commands (like, dislike, rate, bookmark) via `MRMediaRemoteSendCommand`. While playback-affecting commands (play/pause/next) may be further gated by the daemon, metadata commands are accepted. This could be used by malware to manipulate user's music library ratings.

**2. Passive Monitoring Capability (Medium)**
Any process can register for now-playing notifications via `MRMediaRemoteRegisterForNowPlayingNotifications`. When music is playing, this exposes track title, artist, album, artwork, and playback state changes -- revealing the user's listening habits in real time. No TCC prompt is required.

**3. Now-Playing App Registration (Low-Medium)**
`MRMediaRemoteSetCanBeNowPlayingApplication` succeeds from unprivileged. This could allow a malicious app to inject fake now-playing metadata (e.g., phishing or social engineering via the Now Playing widget).

**4. Report-Only Sandbox (Informational)**
The daemon's sandbox profile is `(allow (with report) default)`, which logs violations but does not enforce them. If any code execution vulnerability were found in mediaremoted, the attacker would have unrestricted root access to the filesystem, network, and IPC.

### Mitigations Observed
- Raw XPC connections are rejected (NSXPCConnection protocol validation)
- Some operations require `com.apple.nowplaying.entitlement`
- Command routing to arbitrary apps (vs NowPlayingApp) requires entitlement
- Critical section and output context modifications require entitlements

### Attack Surface Summary
- **Handler methods:** 240+ `_handle*Message:fromClient:` methods identified
- **Remote control services:** AirPlay, Bonjour, IDS, Rapport, Bluetooth
- **External device pairing:** Registration, completion, custom data exchange
- **Group sessions:** Create, join, leave with authentication/tokens
- **Voice input:** Recording state, device connections
- **Application connections:** Create/manage/send through mediaremoted

## Files

### Tools
- `/Users/dmaynor/code/apple-vuln-research/tools/custom/mediaremote-probe/mediaremote_xpc_probe.m` -- Raw XPC probe (tests direct Mach service connections)
- `/Users/dmaynor/code/apple-vuln-research/tools/custom/mediaremote-probe/mediaremote_api_probe.m` -- Framework API probe (tests C API access)
- `/Users/dmaynor/code/apple-vuln-research/tools/custom/mediaremote-probe/mediaremote_deep_probe.m` -- Deep probe (launches Music, tests with active media)

### Results
- `/Users/dmaynor/code/apple-vuln-research/artifacts/mediaremote-probe/probe_results.log` -- Raw XPC scan results
- `/Users/dmaynor/code/apple-vuln-research/artifacts/mediaremote-probe/api_probe_results.log` -- API probe results
- `/Users/dmaynor/code/apple-vuln-research/artifacts/mediaremote-probe/deep_probe_results.log` -- Deep probe results

## Next Steps
1. Test with music actively playing to confirm now-playing info leak
2. Investigate `MRMediaRemoteSendCommand` with playback commands (2=TogglePlayPause, 4=NextTrack)
3. Explore external device pairing attack surface via framework API
4. Test `MRMediaRemoteCopyPickableRoutes` with AirPlay devices on network
5. Investigate Group Session token/authentication for potential bypass
6. Reverse the NSXPCConnection protocol methods for targeted protocol-level fuzzing
mcp startup: no servers
codex
Reviewing the finding against the local probe artifacts first so the assessment is grounded in what was actually demonstrated. After that I’ll give a vendor-report view: severity, PoC quality, analysis gaps, and whether it is Apple-reportable.
exec
/bin/zsh -lc "sed -n '1,220p' artifacts/mediaremote-probe/api_probe_results.log" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
================================================================
mediaremoted API Probe Tool (via MediaRemote.framework)
Date: 2026-03-14 23:48:09 +0000
PID: 14466  UID: 501  EUID: 501
================================================================

--- Loading MediaRemote.framework symbols ---
  MRMediaRemoteGetNowPlayingInfo                          OK
  MRMediaRemoteGetNowPlayingApplicationPID                OK
  MRMediaRemoteGetNowPlayingApplicationIsPlaying          OK
  MRMediaRemoteGetNowPlayingApplicationDisplayName        OK
  MRMediaRemoteSendCommand                                OK
  MRMediaRemoteRegisterForNowPlayingNotifications         OK
  MRMediaRemoteGetSupportedCommands                       OK
  MRMediaRemoteCopyPickableRoutes                         OK
  MRMediaRemoteGetLocalOrigin                             OK
  MRMediaRemoteGetNowPlayingClient                        OK
  MRNowPlayingClientGetBundleIdentifier                   OK
  MRNowPlayingClientGetDisplayName                        OK
  MRMediaRemoteSetCanBeNowPlayingApplication              OK
exec
/bin/zsh -lc "sed -n '1,220p' artifacts/mediaremote-probe/deep_probe_results.log" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
================================================================
mediaremoted Deep Probe
Date: 2026-03-14 23:49:21 +0000
PID: 14542  UID: 501
================================================================

--- Registering for notifications ---
  Registered for NowPlaying notifications

--- Step 1: Opening Music app to trigger now-playing state ---
  Launched Music.app, waiting 3s...

--- Step 2: Querying all info ---

[QUERY] Now Playing Info:
  (empty or nil)

[QUERY] Now Playing App PID:
  PID = 0

exec
/bin/zsh -lc "sed -n '1,220p' artifacts/mediaremote-probe/probe_results.log" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
================================================================
mediaremoted XPC Probe Tool
Date: 2026-03-14 23:49:40 +0000
PID: 14573  UID: 501  EUID: 501
================================================================

=== Testing connectivity to com.apple.mediaremoted.xpc ===

[TEST] Empty dictionary message
  Result: ERROR - <dictionary: 0x1f67dc570> { count = 1, transaction: 0, voucher = 0x0, contents =
	"XPCErrorDescription" => <string: 0x1f67dc6f0> { string cache = 0x0, length = 22, contents = "Connection interrupted" }
}

[TEST] Ping message (messageType=67)
  Result: ERROR - <dictionary: 0x1f67dc570> { count = 1, transaction: 0, voucher = 0x0, contents =
	"XPCErrorDescription" => <string: 0x1f67dc6f0> { string cache = 0x0, length = 22, contents = "Connection interrupted" }
}

=== Testing connectivity to com.apple.mediacontrol.xpc ===
  [EVENT] Connection invalid
codex
1. The stated severities are too high. Based on the evidence shown, this is mostly `Informational` to at most `Low`, not `Medium`.

- `MRMediaRemoteSendCommand`: you proved the API call is accepted, not that it causes an unauthorized state change in another app. On macOS, media control from the logged-in user session may be intended behavior.
- Passive monitoring: currently unproven. Your logs show registration succeeds, but `0 notifications` and no track metadata was captured.
- `SetCanBeNowPlayingApplication`: also unproven. You showed the setter returns, not that fake metadata was surfaced to the user or crossed a trust boundary.
- Report-only sandbox: not a vulnerability by itself. It only matters if you also have code execution in `mediaremoted`.

A more defensible rating today:
- Unauthorized media commands: `Low` if you can prove effect against another app in the same user session.
- Now-playing info leak: `Low` only if you can actually capture metadata without consent/TCC.
- Everything else: `Informational`.

2. The PoC is not yet sufficient for an Apple report.

What is missing:
- A concrete reproducer with environment details: macOS build, Apple Silicon model, SIP state, user type, exact app tested.
- Proof of impact, not just API acceptance:
  - show `Like/Dislike/Bookmark` actually changes state in Music or another target app
  - show `play/pause/next` works if claimed
  - show notification callbacks delivering title/artist/artwork from an unprivileged process
  - show fake now-playing registration causes visible UI spoofing
- Boundary definition: explain why this is unauthorized rather than expected media-remote behavior for the active console user.
- Minimal standalone PoC Apple can run in a few steps.

3. Missing analysis:

- Threat model: same-user, same-session behavior vs cross-user / background / sandboxed-app / no-FDA / no-TCC.
- Security boundary: what policy is bypassed? entitlement gate, TCC, app isolation, lock-screen/session isolation?
- Causality: async “accepted” is not evidence of action. You need post-condition verification.
- Target specificity: does it affect only the active now-playing app, or arbitrary apps?
- Version scope: one build vs multiple macOS versions.
- Whether the framework API is intentionally exposed to third-party apps or only private-but-available.

4. I would not report this to Apple yet.

Reason: the current package does not show a clear security boundary bypass or a completed exploit path. It shows reachable functionality in a root daemon, but Apple will likely classify this as expected platform behavior unless you demonstrate one of these:
- unauthorized metadata disclosure from another app/session
- unauthorized command execution with verified side effects
- UI spoofing that reaches a trusted surface
- entitlement/TCC/session bypass

If you can prove one of those with a tight reproducer, then it becomes worth reporting.
tokens used
8,776
1. The stated severities are too high. Based on the evidence shown, this is mostly `Informational` to at most `Low`, not `Medium`.

- `MRMediaRemoteSendCommand`: you proved the API call is accepted, not that it causes an unauthorized state change in another app. On macOS, media control from the logged-in user session may be intended behavior.
- Passive monitoring: currently unproven. Your logs show registration succeeds, but `0 notifications` and no track metadata was captured.
- `SetCanBeNowPlayingApplication`: also unproven. You showed the setter returns, not that fake metadata was surfaced to the user or crossed a trust boundary.
- Report-only sandbox: not a vulnerability by itself. It only matters if you also have code execution in `mediaremoted`.

A more defensible rating today:
- Unauthorized media commands: `Low` if you can prove effect against another app in the same user session.
- Now-playing info leak: `Low` only if you can actually capture metadata without consent/TCC.
- Everything else: `Informational`.

2. The PoC is not yet sufficient for an Apple report.

What is missing:
- A concrete reproducer with environment details: macOS build, Apple Silicon model, SIP state, user type, exact app tested.
- Proof of impact, not just API acceptance:
  - show `Like/Dislike/Bookmark` actually changes state in Music or another target app
  - show `play/pause/next` works if claimed
  - show notification callbacks delivering title/artist/artwork from an unprivileged process
  - show fake now-playing registration causes visible UI spoofing
- Boundary definition: explain why this is unauthorized rather than expected media-remote behavior for the active console user.
- Minimal standalone PoC Apple can run in a few steps.

3. Missing analysis:

- Threat model: same-user, same-session behavior vs cross-user / background / sandboxed-app / no-FDA / no-TCC.
- Security boundary: what policy is bypassed? entitlement gate, TCC, app isolation, lock-screen/session isolation?
- Causality: async “accepted” is not evidence of action. You need post-condition verification.
- Target specificity: does it affect only the active now-playing app, or arbitrary apps?
- Version scope: one build vs multiple macOS versions.
- Whether the framework API is intentionally exposed to third-party apps or only private-but-available.

4. I would not report this to Apple yet.

Reason: the current package does not show a clear security boundary bypass or a completed exploit path. It shows reachable functionality in a root daemon, but Apple will likely classify this as expected platform behavior unless you demonstrate one of these:
- unauthorized metadata disclosure from another app/session
- unauthorized command execution with verified side effects
- UI spoofing that reaches a trusted surface
- entitlement/TCC/session bypass

If you can prove one of those with a tight reproducer, then it becomes worth reporting.
