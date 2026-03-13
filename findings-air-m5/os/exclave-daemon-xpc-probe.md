# Exclave Conclave-Host Daemon XPC Probe

**Date:** 2026-03-13
**Target:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Phase:** 16.1
**Probe Tools:** tools/custom/air-m5-exclave-probe/exclave_daemon_xpc_probe.m, exclave_crash_verify.m, exclave_probe.c

---

## Executive Summary

All 9 conclave-host daemons (the macOS processes that bridge into the ExclaveOS hardware isolation domain) were probed for XPC accessibility from an unprivileged user process. **9 of 10 Mach service ports are accessible without any entitlement.** Of those 9:

- **4 daemons CRASH on any XPC message** — 100% reproducible, no launchd throttling, infinite restart loop
- **4 daemons BLOCK** — accept connection but hang on XPC reply (processing or waiting for state)
- **1 daemon REPLIES with data** — leaks error message containing PID and entitlement requirement info
- **1 denied** — WindowServer's `backboard.hid-services.xpc` requires privilege (kr=1102)

The 4 crashing daemons hold significant security entitlements including TCC access to Microphone, Camera, Bluetooth, SensorKit, mic indicator suppression, ANE access, keystore access, and exclave filesystem registration. Their crash-on-any-message behavior represents a DoS surface against the Exclave subsystem itself.

---

## System Status

```
kern.exclaves_boot_stage: 100    (fully booted)
kern.exclaves_status: 1          (active)
kern.exclaves_relaxed_requirements: 0  (strict/production)
```

---

## Probe Results

### Summary Table

| # | Daemon | Service | Mach Port | XPC Result | Conclave |
|---|--------|---------|-----------|------------|----------|
| 1 | alwaysonexclavesd | com.apple.alwaysonexclaves | **ACCESSIBLE** | TIMEOUT (8s) | AlwaysOnExclaves |
| 2 | micactivityd | com.apple.audio.isolated.micacticty.client.service | **ACCESSIBLE** | TIMEOUT (8s) | micactivityd |
| 3 | audiomxd | com.apple.audio.orchestrator.registrar.service | **ACCESSIBLE** | **REPLY (148B)** | audiomxd |
| 4 | audiomxd | com.apple.audio.voicetrigger.xpc | **ACCESSIBLE** | **CRASH** | audiomxd |
| 5 | historicalaudiod | com.apple.audio.isolated.historicalaudio.client.service | **ACCESSIBLE** | **CRASH** | historicalaudiod |
| 6 | cameracaptured | com.apple.cameracaptured | **ACCESSIBLE** | TIMEOUT (8s) | cameracaptured |
| 7 | corespeechd | com.apple.corespeech_launchagent.xpc | **ACCESSIBLE** | **CRASH** | corespeechd |
| 8 | aonsensed | com.apple.aonsensed.ipc | **ACCESSIBLE** | TIMEOUT (8s) | aonsensed |
| 9 | mobileassetd | com.apple.aps.mobileassetd | **ACCESSIBLE** | **CRASH** | mobileassetd |
| 10 | WindowServer | com.apple.backboard.hid-services.xpc | DENIED | N/A | backboardd |

### Crash Verification (10 rapid-fire attempts each)

| Daemon | Crashes | Avg Time | Launchd Throttle | Post-Crash Port |
|--------|---------|----------|------------------|-----------------|
| audiomxd-voicetrigger | **10/10** | 0.4ms | NONE | ACCESSIBLE |
| historicalaudiod | **10/10** | 0.3ms | NONE | ACCESSIBLE |
| corespeechd | **10/10** | 0.3ms | NONE | ACCESSIBLE |
| mobileassetd | **10/10** | 0.1ms | NONE | ACCESSIBLE |

All 4 crashers are:
- 100% reproducible with an empty XPC dictionary
- Sub-millisecond crash time (0.1-0.4ms)
- No launchd rate limiting — restart infinitely
- Still accessible after 10 rapid crashes

---

## Security-Critical Entitlements on Crashing Daemons

### corespeechd (HIGHEST VALUE)
- `com.apple.private.exclaves.conclave-host` — Exclave management
- `com.apple.private.tcc.allow` → **kTCCServiceMicrophone**, **kTCCServiceCamera**, **kTCCServiceBluetoothAlways**
- `com.apple.private.tcc.manager.access.read` → **kTCCServiceAll** (can read ALL TCC decisions)
- `com.apple.private.tcc.manager.check-by-audit-token` → kTCCServiceMicrophone
- `com.apple.private.mediaexperience.microphoneattribution.allow`
- `com.apple.private.mediaexperience.preferredminimummicrophoneindicatorlightontime.allow`
- `com.apple.sensorkit.writer.allow` → speechMetrics.siri, speechEmotion.siri, soundDetection.siri
- `com.apple.aned.private.ANEAccess.allow` — Neural Engine access
- `com.apple.assistant.client` + `.dictation` + `.analytics` — Full Siri integration
- `com.apple.authkit.client.private` — Authentication services

### historicalaudiod
- `com.apple.private.exclaves.conclave-host`
- `com.apple.private.tcc.allow` → **kTCCServiceMicrophone**
- `com.apple.private.audio.suppress-mic-indicator` — **Can record without mic indicator light**
- `com.apple.coreaudio.CanRecordPastData` — Can access past audio data
- `com.apple.private.audio.dark-wake-audio` — Audio during dark wake (lid closed)
- `com.apple.private.audio.notification-wake-audio`
- `com.apple.private.audio.hal.speaker-tap.user-access` — Speaker tap access

### mobileassetd
- `com.apple.private.exclaves.conclave-host`
- `com.apple.private.vfs.exclave-fs-register` — **Exclave filesystem registration**
- `com.apple.keystore.dsme_access` + `.lockassertion` + `.sik.access` — Keystore access
- `com.apple.private.InstallCoordination.OSModuleOperations` — OS module installation
- `com.apple.mobileactivationd.device-identifiers` + `.spi` — Device identification

### audiomxd (voicetrigger endpoint crashes; same binary)
- `com.apple.private.exclaves.conclave-host`
- `com.apple.private.exclaves.kernel-domain` — **Kernel-domain exclave access**
- `com.apple.BluetoothServices` — Bluetooth
- `com.apple.private.audio.hal.aop-audio.user-access` — AOP audio hardware

---

## audiomxd Orchestrator Data Leakage

The `com.apple.audio.orchestrator.registrar.service` endpoint returns a `_CodableBody` (148 bytes) in response to ANY XPC message (empty dict, keyed dict, any format). The response is identical regardless of message content.

### Decoded CodableBody

```
TLV format: type 0x13=struct, 0x03=string, 0x14=uint
Fields:
  "failure" => (struct wrapper)
  "_0" => 1 (uint)
  "errorMessage" => "Could not connect to service without required entitlements - pid: 510"
```

**Information leaked:**
- Confirms entitlement checking occurs at the service layer (not Mach port)
- Leaks the daemon's PID (510 in this case)
- Reveals the CodableBody binary encoding format (TLV with type tags)
- All 5 different message key variations produce identical response — no differential behavior

### Additional audiomxd Mach Services (all ACCESSIBLE)
- `com.apple.audio.SystemSoundServer-OSX`
- `com.apple.airplay.agent.services`
- `com.apple.audio.AudioSession`
- `com.apple.coremedia.endpointuiagent.xpc`
- `com.apple.coremedia.routediscoverer.xpc`

---

## Blocking Daemons Analysis

4 daemons accept Mach port connections and XPC messages but hang waiting for reply:

| Daemon | Why It Likely Blocks | Security Concern |
|--------|---------------------|-----------------|
| alwaysonexclavesd | Waiting for exclave hardware response | Unsandboxed root, conclave-host |
| micactivityd | Waiting for mic activity state | Mic indicator daemon |
| cameracaptured | Waiting for camera state | Camera indicator daemon |
| aonsensed | Waiting for always-on sensor data | Sensor data processing |

The blocking behavior means these daemons **accept and process the XPC connection** before entering a wait state. This is distinct from rejection — the message reaches the daemon's event loop. If any of these daemons have parsing bugs triggered during connection setup (before the blocking wait), they could be exploitable.

---

## _exclaves_ctl_trap Direct Probe (Phase 16.3 combined)

All 13 wrapper functions are present in libsystem_kernel:
- exclaves_endpoint_call, exclaves_outbound_buffer_create, exclaves_inbound_buffer_create
- exclaves_boot, exclaves_named_buffer_{create,copyin,copyout}
- exclaves_sensor_{create,start,stop,status}
- exclaves_launch_conclave, exclaves_notification_create

### Opcode Results

| Scope | Opcodes 0-20 | Return Value | Meaning |
|-------|-------------|--------------|---------|
| 0 | All | 53 (ECONNABORTED) | Task not assigned to any conclave |
| 1 | All | 4 (EINTR) | Different error — scope 1 reaches different code path |

**Scope 0 (ECONNABORTED):** Matches Neo Phase 5.5 — the kernel checks `task->conclave` and rejects if NULL. Only processes launched by launchd with `_Conclave` key have a non-NULL conclave assignment.

**Scope 1 (EINTR):** Returns a different error code (4 vs 53), indicating scope 1 reaches a different kernel code path. This may be the "kernel domain" scope (vs "task domain" for scope 0). EINTR suggests the trap attempted to enter exclave code but was interrupted — possibly because the calling task lacks the `exclaves.kernel-domain` entitlement.

**No direct exclave access is possible from unprivileged.** The conclave-host daemons are the only viable bridge.

---

## Speculative Exclave Services (all DENIED)

Tested Mach port lookup for:
- com.apple.exclaved, com.apple.exclave.service, com.apple.exclavekextclient
- com.apple.exclave.{audio,sensor,isp,debug}
- com.apple.{DebugExfiltration,exclaves.debug,exclave.debugexfiltration}

**All DENIED** — no direct exclave debug services are registered in the bootstrap namespace.

---

## Cross-Reference with Neo

| Finding | Neo (A18 Pro) | M5 Air | Match |
|---------|--------------|--------|-------|
| _exclaves_ctl_trap scope=0 | ECONNABORTED | ECONNABORTED | YES |
| _exclaves_ctl_trap scope=1 | Not tested | EINTR (4) | NEW |
| Wrapper functions | 13 found | 13 found | YES |
| alwaysonexclavesd unsandboxed | Yes | Yes | YES |
| Conclave-host count | 9 | 9 | YES |
| Daemon crash bugs | Not tested | 4 crashers found | NEW |

**New M5 findings not present in Neo research:**
1. All 9 conclave-host daemon Mach ports probed — 9/10 accessible
2. 4 conclave-host daemons crash on empty XPC — new DoS vectors
3. scope=1 returns EINTR (different from scope=0's ECONNABORTED)
4. audiomxd orchestrator leaks PID and entitlement error in CodableBody

---

## Security Assessment

### CVSS Ratings

| Finding | CVSS | Vector |
|---------|------|--------|
| corespeechd crash (TCC:All reader) | 5.3 | AV:L/AC:L/PR:N/UI:N/S:U/C:N/I:N/A:L — DoS of voice trigger with TCC:ReadAll |
| historicalaudiod crash (mic suppress) | 5.3 | AV:L/AC:L/PR:N/UI:N/S:U/C:N/I:N/A:L — DoS of historical audio with mic indicator suppression |
| mobileassetd crash (exclave-fs) | 5.3 | AV:L/AC:L/PR:N/UI:N/S:U/C:N/I:N/A:L — DoS of asset management with exclave FS access |
| audiomxd voicetrigger crash | 4.0 | AV:L/AC:L/PR:N/UI:N/S:U/C:N/I:N/A:L — DoS of voice trigger subsystem |
| audiomxd PID leak | 3.3 | AV:L/AC:L/PR:L/UI:N/S:U/C:L/I:N/A:N — Info disclosure |

### Attack Chains

1. **Exclave subsystem disruption:** Crash all 4 crashable conclave-host daemons simultaneously → Exclave audio, speech, and asset management are all disrupted. Combined with the 4 blocking daemons absorbing connections, 8 of 9 reachable conclave-host services can be degraded.

2. **Siri/voice trigger denial:** corespeechd crash → "Hey Siri" stops working. launchd restarts it, but rapid crashes keep it offline. Combined with audiomxd voicetrigger crash → double disruption of voice input.

3. **Audio surveillance detection bypass:** historicalaudiod crash → historical audio recording service goes down. This daemon has `suppress-mic-indicator` and `CanRecordPastData`. Crashing it during an active recording session could potentially disrupt recording-in-progress or indicator state.

4. **Software update/asset delivery disruption:** mobileassetd crash → OTA updates, asset downloads, and exclave filesystem operations are disrupted. The `exclave-fs-register` entitlement means this daemon can register filesystem content into the exclave domain.

### Why These Crashes Matter Beyond DoS

While the immediate impact is denial of service, the crash pattern reveals that these daemons:
1. **Accept connections from any process** without entitlement checking at the Mach port level
2. **Process XPC messages before validating the sender** — the crash occurs during message handling, not during connection rejection
3. **Have no launchd crash throttling** — unlimited restart rate

This combination means a more sophisticated XPC message (not just an empty dict) could potentially:
- Trigger a different code path before the crash point
- Exploit a memory corruption bug in message deserialization
- Abuse the daemon's entitlements if a message is partially processed before crash

---

## Phase 16.4: Structured XPC Fuzzing Results

### corespeechd — 18 Message Format Test

All 18 structured XPC message formats crash corespeechd identically (0.2-0.4ms):

| # | Format | Result |
|---|--------|--------|
| 1 | Empty dict (baseline) | CRASH |
| 2 | NSXPC skeleton (f=0x21, interface, selector) | CRASH |
| 3 | Start command | CRASH |
| 4 | voiceTriggerStatus request | CRASH |
| 5 | startDictation operation | CRASH |
| 6 | version+type status | CRASH |
| 7 | audioSessionInterruption event | CRASH |
| 8 | CodableBody format (matching audiomxd) | CRASH |
| 9 | NSXPC flags=0x1 (handshake) | CRASH |
| 10 | NSXPC proxy protocol (f=0x201) | CRASH |
| 11 | Audit token / root flag | CRASH |
| 12 | SiriRequest status | CRASH |
| 13 | audioSession query | CRASH |
| 14 | conclave query | CRASH |
| 15 | exclave query | CRASH |
| 16 | Tightbeam init | CRASH |
| 17 | Client registration | CRASH |
| 18 | Hey Siri trigger config | CRASH |

### CodableBody Format on All 4 Crashers

| Daemon | CodableBody Result | Timing |
|--------|--------------------|--------|
| audiomxd-voicetrigger | CRASH | 0.5ms |
| historicalaudiod | CRASH | 0.2ms |
| corespeechd | CRASH | 0.3ms |
| mobileassetd | CRASH | 0.2ms |

### Bug Classification

The crash occurs **before any message content is examined**. This is a connection-receipt-layer bug — the daemon crashes during XPC message receipt/dispatch, not during content parsing. This matches the Phase 9.1 pattern found in Siri daemons (siriinferenced, siri.context.service, siriknowledged), suggesting a common anti-pattern in Apple's XPC service initialization code.

**Implication for exploitation:** Since the crash is pre-content, there is no message format that can bypass the crash to reach functionality behind it. The crash is not exploitable for confused-deputy attacks — it's a pure DoS. However, it reveals that these daemons perform no connection-level validation and don't handle unexpected XPC connections gracefully.

---

## Recommendations for Further Research

1. **Fuzz corespeechd XPC interface** with structured messages to find code paths that don't crash — the daemon has TCC:ReadAll which is the highest-value entitlement surface.

2. **Test crash state persistence** — do the blocking daemons (alwaysonexclavesd, micactivityd, cameracaptured, aonsensed) release their exclave resources when crashed peers restart? A zombie exclave resource could be exploitable.

3. **Investigate audiomxd kernel-domain** — the only daemon with `exclaves.kernel-domain` entitlement. Its voicetrigger endpoint crashes but its registrar endpoint returns data. Test whether the registrar can be coerced to perform kernel-domain exclave operations.

4. **Race condition testing** — send XPC messages concurrently to a crashing daemon. If the crash occurs after partial message processing, a race between two messages could leave shared state inconsistent.
