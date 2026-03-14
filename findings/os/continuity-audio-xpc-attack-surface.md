# Continuity Capture Audio XPC Attack Surface

## Summary
Continuity Capture Audio helpers (`receiverhelper.xpc`, `providerhelper.xpc`) are hosted within `registerassistantservice` via `CMContinuityCaptureAudioXPCHelper`. All 5 related XPC endpoints accept connections from unprivileged. Key framework classes instantiate and several methods execute successfully, including device publishing paths that reach `CMContinuityCaptureAudioInputProvider` before failing on nil parameters.

## Key Findings

### XPC Endpoints — All Accept Connections
| Service | Result |
|---------|--------|
| com.apple.continuitycaptureaudio.receiverhelper.xpc | CONNECTED |
| com.apple.continuitycaptureaudio.providerhelper.xpc | CONNECTED |
| com.apple.cmio.ContinuityCaptureAgent | CONNECTED |
| com.apple.cmio.ContinuityCaptureAgent.notifications | CONNECTED |
| com.apple.continuitycaptureagent.xpc | CONNECTED |

### Framework Class Instantiation
All key classes instantiate from unprivileged:

**CMContinuityCaptureAudioXPCHelper** (XPC listener delegate):
- `listener:shouldAcceptNewConnection:` — XPC connection acceptance
- `receiverConnected` — dispatch-queue-gated (SIGTRAP if wrong queue)
- `providerConnectedWithListenerEndpoint:` — provider connection handler
- `_updateRemoteReceiver:` — remote receiver update

**CMContinuityCaptureAudioDevice** (37 methods):
- `publishDevice` — **REACHABLE**: called successfully, reached `CMContinuityCaptureAudioInputProvider.publishDeviceForClientDeviceUID:audioDeviceUID:name:deviceModel:voiceAmplificationModeSupported:` before crashing on nil key
- `createAVCAudioStream` — AVC audio stream creation
- `startAVConferenceStack:` — AV conference stack control
- `forceDeviceRemoval` — device removal
- `dispatchFrame:entity:completion:` — frame dispatch
- `updateAudioDeviceMode:audioBlockSize:` — mode update
- `synchronizeAudioClockWithSampleTime:networkTime:clockGrandMasterIdentifier:` — clock sync

**CMContinuityCaptureAudioInputReceiver** (21 methods):
- `updateAvailableAudioDeviceUIDs:` — **SUCCEEDED** with fake UID array
- `_bringUpXPCConnectionToHelper` — **SUCCEEDED** — establishes XPC connection to receiverhelper
- `enqueueSampleBuffer:` — sample buffer injection
- `enqueueAudioData:numSamples:startingSampleTime:forAudioDeviceUID:` — raw audio injection
- `startStreamingForAudioDeviceUID:options:` — stream start
- `updateNetworkClockWithSynchronizedNetworkTime:forSampleTime:networkClockIdentifier:transportTypeIsUSB:forAudioDeviceUID:` — clock sync
- `updateUSBActive:forAudioDeviceUID:` — USB status update

### publishDevice Crash Analysis
```
*** -[__NSDictionaryM setObject:forKeyedSubscript:]: key cannot be nil
    at CMContinuityCaptureAudioInputProvider.publishDeviceForClientDeviceUID:
       audioDeviceUID:name:deviceModel:voiceAmplificationModeSupported:
```
The crash is a **nil key dictionary insertion** — the publish codepath was reached but the default-initialized device has nil audioDeviceUID. With proper initialization via `initWithCapabilities:publishDevice:compositeDelegate:`, the publish call might succeed.

### CoreAudio Enumeration (No TCC)
- 2 built-in devices: MacBook Neo Microphone (BuiltInMicrophoneDevice) + MacBook Neo Speakers (BuiltInSpeakerDevice)
- Both transport type 'bltn' (0x626c746e)
- 13 HAL plugins loaded and enumerable, including ContinuityCaptureAudioPlugin (plugin 39)
- No Continuity devices present (no iPhone/iPad connected)

### Architecture
```
ContinuityCaptureAudioPlugin (HAL, in-process)
    ↕ XPC
CMContinuityCaptureAudioInputReceiver (client-side)
    ↕ XPC (receiverhelper.xpc)
registerassistantservice (CMContinuityCaptureAudioXPCHelper)
    ↕ XPC (providerhelper.xpc)
ContinuityCaptureAgent (agent daemon)
    ↕ CompanionLink / RemoteDisplay
iPhone/iPad (audio source)
```

### Security Assessment
**MEDIUM-HIGH**: Several concerning patterns:
1. `updateAvailableAudioDeviceUIDs:` accepts arbitrary UIDs from unprivileged
2. `_bringUpXPCConnectionToHelper` establishes XPC connection to daemon without auth
3. `publishDevice` reaches provider codepath before nil parameter check
4. `enqueueAudioData:` and `enqueueSampleBuffer:` available for audio injection
5. No entitlement check observed in class instantiation or initial method calls

**Potential attack vectors:**
- Audio device spoofing (if `initWithCapabilities:` succeeds with crafted params)
- Audio data injection via `enqueueSampleBuffer:`/`enqueueAudioData:`
- Device UID manipulation via `updateAvailableAudioDeviceUIDs:`
- Clock sync manipulation via `synchronizeAudioClockWithSampleTime:`

## Tools
- `continuity_audio_probe.m` — XPC endpoint scan, CoreAudio enumeration, class discovery
- `continuity_audio_deep.m` — Deep class instantiation, method testing, publish path analysis
