# MediaRemote Passive Listener & AirPlay Enumeration Probe

**Date:** 2026-03-15
**Phase:** 28.2 (MediaRemote deep probe)
**Target:** MacBook Neo (A18 Pro), macOS 26 Tahoe (25D2140)
**Privilege:** UID 501, no entitlements, no TCC grants

## Summary

Built and executed three probe tools against MediaRemote.framework and AirPlay service discovery.
Confirmed multiple information leaks and a command injection capability from an unprivileged process.

## Tools Built

| Tool | Path | Purpose |
|------|------|---------|
| mediaremote_listener | `tools/custom/mediaremote-probe/mediaremote_listener.m` | Passive notification listener + state query + command injection test |
| airplay_enum | `tools/custom/mediaremote-probe/airplay_enum.m` | AirPlay device/route enumeration via MediaRemote, CoreAudio, AVFoundation |
| Bonjour scan | dns-sd command line | mDNS service discovery for AirPlay/RAOP/companion-link |

## Findings

### FINDING 1: Unprivileged AirPlay Device Enumeration (HIGH)

Any UID 501 process can enumerate all AirPlay devices on the local network via Bonjour (mDNS)
without any TCC permission or entitlement.

**Leaked data per device:**
- Device name (reveals user identity, e.g., "David's MacBook")
- Device model (e.g., AppleTV14,1)
- OS version (e.g., 26.3) — reveals patch level
- WiFi MAC address (from RAOP service name prefix)
- Bluetooth MAC address (from TXT record `btaddr`)
- IP address (via hostname resolution)
- Device ID / pairing identifier
- Public key (from TXT record `pk`)
- Group ID (from TXT record `gid`)
- Supported codecs, encryption types, feature flags

**Services discovered:**
- `_airplay._tcp.` — AirPlay video receivers
- `_raop._tcp.` — Remote Audio Output Protocol (AirPlay audio)
- `_companion-link._tcp.` — Apple companion device pairing

**Specific device found:** "Entertainment Room" — Apple TV (AppleTV14,1) at 192.168.0.46, BT addr 69:1F:7C:7C:4F:F7, WiFi MAC 82:0F:0F:78:35:7B

### FINDING 2: MediaRemote Audio Route Enumeration (MEDIUM)

`MRMediaRemoteCopyPickableRoutes()` returns all audio routes without entitlements:
- Built-in speaker/microphone with device UIDs
- Accessibility audio plugins (AXSpeech TTS)
- Hearing aid device UID placeholder
- Route selection state (which is "Picked")

5 routes returned including internal accessibility infrastructure.

### FINDING 3: CoreAudio Device Enumeration (LOW-MEDIUM)

Via CoreAudio HAL API, enumerated:
- MacBook Neo Microphone (BuiltInMicrophoneDevice)
- MacBook Neo Speakers (BuiltInSpeakerDevice)
- Device names, UIDs, model UIDs, manufacturers
- Transport types, channel counts, running state

### FINDING 4: Media Command Injection (MEDIUM)

Confirmed from Phase 28.1: unprivileged process can:
- Register as now-playing application (`SetCanBeNowPlayingApplication`)
- Inject fake now-playing metadata (title, artist, album, duration)
- Send media commands: RateTrack, LikeTrack, DislikeTrack, BookmarkTrack, WatchLater, AddToLibrary — all ACCEPTED

**Not tested (would affect playback):** TogglePlayPause, NextTrack, PreviousTrack

### FINDING 5: AVAudioSession Properties Accessible (LOW)

AVAudioSession on macOS exposes:
- Available categories (Ambient, SoloAmbient, Playback, Record, etc.)
- Available modes (VoiceChat, VideoRecording, etc.)
- Output channel count (2)
- Hardware sample rate
- Record permission state (value: 1970168948)
- Output muted state
- Echo cancellation availability

### FINDING 6: MediaRemote ObjC Class Inventory

19,052 ObjC classes loaded in process. MR-prefixed route/device classes found include:
- `MRVirtualVoiceInputDeviceDescriptor` — virtual audio device descriptors
- `MRGroupSessionHandoffDevice` — exposes `identifier` and `bluetoothAddress`
- `MRDeviceIdentifierSymbolProvider` — maps product IDs to symbols
- `MRAVOutputDeviceSymbolProvider` — output device symbols
- `MRNowPlayingOriginClientManager` — manages per-origin clients, exposes `activeSystemEndpointOutputDeviceUIDForType:`

## APIs Missing/Not Resolvable

The following symbols were not found in the framework:
- `MRMediaRemoteGetSystemVolume`
- `MRMediaRemoteGetSystemMute`
- `MRMediaRemoteGetOutputDevices`
- `MRMediaRemoteCopyOutputDevices`
- `MRMediaRemoteGetNowPlayingAllInfos`
- `MRMediaRemoteGetOutputDeviceUID`
- `MRMediaRemoteGetActiveOutputDevices`
- `MRMediaRemoteGetRouteDescription`
- `MRMediaRemoteGetActiveRoute`

These may have been removed or renamed in macOS 26.

## Notification Monitoring

Registered for 20+ notification channels across distributed, Darwin, and local notification centers.
No notifications fired during the 10-second monitoring period (no active media playback during test).

## Crash Notes

- `MRMediaRemoteCopyPickableRoutesForCategory(cat)` crashes for category values > 0 (segfault, not catchable)
- `MRMediaRemoteGetNowPlayingApplicationDisplayName` callback has ABI mismatch — causes segfault
- Async MediaRemote callbacks must use `dispatch_get_global_queue`, not `dispatch_get_main_queue` when the main runloop is not pumped

## Security Impact Assessment

| Finding | Severity | No Entitlement | No TCC | Exploitable |
|---------|----------|----------------|--------|-------------|
| AirPlay device enum (Bonjour) | HIGH | Yes | Yes | Device tracking, network recon |
| Audio route enum | MEDIUM | Yes | Yes | Internal device/accessibility info |
| Command injection | MEDIUM | Yes | Yes | Media control, fake now-playing |
| CoreAudio device enum | LOW-MEDIUM | Yes | Yes | Hardware inventory |
| AVAudioSession props | LOW | Yes | Yes | Configuration leak |

## Artifacts

- `artifacts/mediaremote-probe/listener_results.log` — Listener probe output
- `artifacts/mediaremote-probe/airplay_enum_results.log` — AirPlay enumeration output
- `artifacts/mediaremote-probe/bonjour_airplay_scan.log` — Bonjour scan results with analysis
