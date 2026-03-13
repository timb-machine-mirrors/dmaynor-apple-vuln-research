# DebugExfiltration.framework in Production ExclaveOS

**Date:** 2026-03-12
**Device:** MacBook Air M5 (T8142)
**ExclaveOS Status:** Active (`kern.exclaves_status: 1`)
**Severity:** High (debug infrastructure in production secure enclave OS)

---

## Summary

The `DebugExfiltration.framework` (bundle ID: `com.apple.DebugExfiltration`) ships in the
production ExclaveOS shared cache on retail hardware. This framework provides a Tightbeam IPC
service for exfiltrating data out of the Exclave secure environment. Its presence in a
production build represents debug infrastructure that should have been stripped, and it
exposes an attack surface reachable from conclave-host daemons running as root on macOS.

## Location

```
/System/Volumes/Preboot/Cryptexes/ExclaveOS/System/ExclaveKit/System/Library/PrivateFrameworks/DebugExfiltration.framework/
```

- **Bundle ID:** com.apple.DebugExfiltration
- **Platform:** ExclaveKit.MacOSX (exclavekit.macosx26.3.internal)
- **Project:** DebugExclave_exclavekit (BuildVersion 16768, SourceVersion 84000000000000)
- **SDK:** exclavekit.macosx26.3.internal (note: `.internal` SDK tag on production binary)
- **Build artifact path:** `@(#)PROGRAM:DebugExfiltration  PROJECT:debug-1`
- **Binary embedded in:** dyld_shared_cache_arm64e (linked into cache, not standalone)

## Framework Architecture

### Classes and Services

| Symbol | Type |
|--------|------|
| `DebugExfiltrationService` | Main service class |
| `DebugExfiltrationService.Server` | Server-side handler |
| `DebugExfiltrationService.Service` | Service interface |
| `DebugExfiltrationServiceWrapper` | Tightbeam IPC wrapper |
| `DebugExfiltrationServiceHandler` | Protocol for handling requests |
| `ExfilExclaveShmem` | Shared memory exfiltration channel |

### Tightbeam IPC Methods

The `DebugExfiltrationServiceWrapper` exposes these Tightbeam endpoints:

- `ExfiltrationRead(id, buffer, length)` -- read data from exclave
- `ExfiltrationReadNonBlocking(id, buffer, length)` -- non-blocking variant
- `ExfiltrationData(id, buffer, length)` -- send data via exfiltration
- `NewChannelWithSegment(name, shmemID)` -- create new shared memory exfiltration channel
- Initialized via `from(Tightbeam.Endpoint)` -- accepts Tightbeam endpoint connections

### ExfiltrationCommand Enum

The service processes these command types (from `sec::ExfiltrationCommand` namespace):

- `CreateClient` -- register a new exfiltration client
- `DestroyClient` -- tear down a client
- `ProcessPCMAudioData` -- exfiltrate raw PCM audio data
- `ProcessFilterCoefficients` -- exfiltrate filter coefficients
- `ProcessImpulseResponses` -- exfiltrate impulse response data
- `QueryPreference` -- query preference data

### C++ Backend

- `acs::Exfiltrator` / `acs::ExfiltratorImpl` -- core exfiltration engine
- `acs::ExfiltrationServiceProxy` / `acs::ExfiltrationServiceProxyImpl` -- proxy for service calls
- `acs::ExfiltrationServiceConnection` -- connection management
- `acs::ExfiltrationInitData` -- initialization data structure
- Source files: `acsExfiltrationServiceProxy.cpp`, `acsExfiltrator.cpp`

### Key Log Strings

```
"Exfiltrating serialized data for client identifier %llu"
"Incoming Tightbeam call to connect to the exfiltration service."
"Incoming Tightbeam call to complete exfiltration service connection. status: %hhu."
"Unable to exfiltrate data for client identifier %llu. Result: %hhu."
"[EXFIL LIB] Failed to allocate new exfiltration channel"
"[EXFIL LIB] Legacy exfiltration channel API is not supported!"
"Exfiltration Service is created with ID: "
```

## Integration with AudioCaptureServer

The exfiltration service is deeply integrated with the AudioCaptureServer exclave component:

```
"Initializing AudioCaptureServerComponent with SharedMemory segment and Exfiltration service"
"Initializing AudioCaptureServerComponent with SharedMemory segment, Exfiltration service and Exfiltration segment"
```

Tightbeam stubs reference:
- `audiocaptureserver_userspaceclient_connecttoexfiltrationservice`
- `audiocaptureserver_userspaceclient_exfiltrationserviceconnectioncomplete`

`ExclaveISPFiltrationService` (in `ShareLibCommon_EK`) takes `DebugExfiltrationServiceWrapper`
as a constructor parameter, linking the ISP camera pipeline to the exfiltration service.

## ECDebugService

A separate `ECDebugService` exists in the shared cache with a notable string:

```
ECDebugService not available in release Variant
```

This suggests the build system intends to gate debug services by variant, but
`DebugExfiltration.framework` itself has no such guard and ships in the cache regardless.

## Additional Debug Artifacts in Production ExclaveOS

| File | Purpose |
|------|---------|
| `libsystem_malloc_debug.dylib` | Debug malloc instrumentation |
| `libsystem_blocks_debug.dylib` | Debug blocks runtime |
| `libdispatch_debug.dylib` | Debug dispatch library |
| `CodeCoverageDelegate.framework` | Code coverage instrumentation (152KB binary!) |
| `StackshotDelegateComponent.framework` | Stackshot (crash/debug data collection) |
| `fdPPtestCfg.bin` / `fdPPtestCfg_with_crc.bin` | Test configuration files in ISP models |

The `CodeCoverageDelegate.framework` ships with a 152KB production binary -- this is not a
stub but a fully compiled code coverage framework inside the secure enclave OS.

## Attack Surface Analysis

### Conclave-Host Daemons

Two macOS daemons hold the `com.apple.private.exclaves.conclave-host` entitlement:

#### 1. alwaysonexclavesd

- **Path:** `/usr/libexec/alwaysonexclavesd`
- **Entitlements:** `com.apple.private.exclaves.conclave-host: true` (ONLY entitlement)
- **Conclave:** `com.apple.conclave.AlwaysOnExclaves`
- **Sandbox:** NO sandbox profile found
- **Runs as:** root
- **Mach service:** `com.apple.alwaysonexclaves`
- **KeepAlive:** AfterInitialDemand + Crashed restart
- **Contains strings:** `com.apple.private.exclaves.conclave-host`, `failed to launch conclave`, `Task Conclave Name`, `kern.task_conclave`

#### 2. audiomxd

- **Path:** `/usr/libexec/audiomxd`
- **Entitlements:** `com.apple.private.exclaves.conclave-host: true`, `com.apple.private.exclaves.kernel-domain: true`
- **Conclave:** `com.apple.audiomxd.conclave`
- **Sandbox:** Has sandbox profile (`com.apple.audiomxd.sb`)
- **Runs as:** `_audiomxd` user
- **Additional:** Can read `kern.exclaves_status` and `kern.task_conclave` sysctls
- **Note:** `kernel-domain` entitlement grants elevated exclave access

### Attack Path: alwaysonexclavesd -> DebugExfiltration

1. `alwaysonexclavesd` runs as **root with no sandbox** and only a single entitlement
2. It hosts conclave `com.apple.conclave.AlwaysOnExclaves`
3. As a conclave-host, it bridges Tightbeam IPC between macOS userspace and ExclaveOS
4. `DebugExfiltrationService` accepts connections via Tightbeam endpoints
5. Compromising `alwaysonexclavesd` (unsandboxed root daemon) could allow:
   - Connecting to `DebugExfiltrationService` within the exclave
   - Calling `ExfiltrationRead` to extract data from the secure enclave
   - Creating exfiltration channels via `NewChannelWithSegment`
   - Extracting PCM audio data, filter coefficients, ISP data

### Attack Path: audiomxd -> AudioCaptureServer -> DebugExfiltration

1. `audiomxd` has `kernel-domain` access (elevated exclave privileges)
2. AudioCaptureServer initializes with an Exfiltration service parameter
3. The `connecttoexfiltrationservice` Tightbeam call bridges from userspace client to exclave
4. Despite having a sandbox, `audiomxd` has legitimate IPC paths to the exfiltration service
5. A sandbox escape + audiomxd compromise could reach `DebugExfiltration` through the
   AudioCaptureServer Tightbeam interface

## Security Assessment

### Critical Findings

1. **Debug framework in production secure enclave:** `DebugExfiltration.framework` is
   compiled from project `debug-1` using an `.internal` SDK, linked into the production
   dyld shared cache, and provides data exfiltration primitives from the Exclave.

2. **No variant gating:** While `ECDebugService` checks "not available in release Variant",
   `DebugExfiltration` has no such check. Its Tightbeam endpoints appear unconditionally
   available.

3. **Unsandboxed root conclave-host:** `alwaysonexclavesd` is an unsandboxed root daemon
   that can bridge into ExclaveOS. This is the weakest link in the conclave boundary.

4. **Data exfiltration primitives:** The framework provides read, write, and channel-creation
   operations over shared memory -- exactly the primitives an attacker needs to extract
   secrets from the secure enclave.

5. **Audio/ISP integration:** The exfiltration service is integrated into camera (ISP) and
   audio capture pipelines, meaning it can access raw sensor data from within the exclave.

6. **Code coverage in production:** `CodeCoverageDelegate.framework` (152KB binary)
   provides code coverage instrumentation inside ExclaveOS, another indicator of
   insufficient build stripping.

### Can DebugExfiltration be reached from userspace?

**Yes, with high confidence.** The attack chain is:

```
macOS userspace
    -> Mach service: com.apple.alwaysonexclaves (or audiomxd Mach services)
    -> alwaysonexclavesd (root, no sandbox, conclave-host entitlement)
    -> Tightbeam IPC bridge to ExclaveOS
    -> DebugExfiltrationService (accepts Tightbeam endpoint connections)
    -> ExfiltrationRead / NewChannelWithSegment / ProcessPCMAudioData
```

The conclave-host daemon is the trust boundary. If compromised, the attacker inherits the
daemon's ability to establish Tightbeam connections to any ExclaveOS service within its
conclave, including `DebugExfiltration`.

### Recommendations

1. Strip `DebugExfiltration.framework` from production ExclaveOS builds
2. Strip `CodeCoverageDelegate.framework` from production builds
3. Remove `*_debug.dylib` variants from production ExclaveOS
4. Sandbox `alwaysonexclavesd` -- it currently runs as unsandboxed root
5. Implement exclave-side access control for debug services (not just host-side entitlement checks)
6. Audit the Tightbeam service connection flow for authentication/authorization gaps
7. Remove test configuration files (`fdPPtestCfg*.bin`) from ISP model bundles

---

## Raw Evidence

### DebugExfiltration Info.plist
```xml
<key>CFBundleIdentifier</key>
<string>com.apple.DebugExfiltration</string>
<key>DTPlatformName</key>
<string>exclavekit.macosx</string>
<key>DTSDKName</key>
<string>exclavekit.macosx26.3.internal</string>
```

### DebugExfiltration version.plist
```xml
<key>BuildAliasOf</key>
<string>DebugExclave</string>
<key>ProjectName</key>
<string>DebugExclave_exclavekit</string>
<key>SourceVersion</key>
<string>84000000000000</string>
```

### alwaysonexclavesd entitlements
```
com.apple.private.exclaves.conclave-host: true
```

### alwaysonexclavesd launchd
```
_Conclave: com.apple.conclave.AlwaysOnExclaves
Program: /usr/libexec/alwaysonexclavesd
MachServices: com.apple.alwaysonexclaves
```

### audiomxd exclave entitlements
```
com.apple.private.exclaves.conclave-host: true
com.apple.private.exclaves.kernel-domain: true
```

### Build paths leaked in shared cache
```
/AppleInternal/Library/BuildRoots/.../DebugExclave_exclavekit/debug/DebugExfiltration/ExfiltrationServiceEK.swift
/AppleInternal/Library/BuildRoots/.../DebugExclave_exclavekit/debug/dbgexclave_message.c
/AppleInternal/Library/BuildRoots/.../ExclaveSISP_exclavekit/Exclave/SharedLib/Service/ExFiltrationService.swift
```
