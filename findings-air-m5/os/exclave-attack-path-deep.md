# ExclaveOS DebugExfiltration Attack Path Deep Analysis

**Machine:** MacBook Air M5 (T8142), macOS 26.3.1
**Date:** 2026-03-12
**Exclave Status:** `kern.exclaves_status = 1` (active)

---

## 1. ExclaveOS Shared Cache

**Location:** `/System/Volumes/Preboot/Cryptexes/ExclaveOS/System/ExclaveKit/System/Library/dyld/`

| File | Size |
|------|------|
| dyld_shared_cache_arm64e | 100,974,592 bytes (~96 MB) |
| dyld_shared_cache_arm64e.symbols | 37,371,904 bytes (~36 MB) |
| dyld_shared_cache_arm64e.atlas | 46,370 bytes |

**Format:** `Dyld shared cache version 1 arm64e`

The DebugExfiltration.framework binary itself is NOT a standalone Mach-O on disk -- its code is embedded entirely within the shared cache. The framework directory only contains `Info.plist`, `version.plist`, and `_CodeSignature/`. Same for Tightbeam.framework inside ExclaveOS.

---

## 2. ExclaveOS Framework Inventory (82 frameworks total)

### Security-Relevant Frameworks
- **DebugExfiltration.framework** - Debug data exfiltration service (bundle ID: `com.apple.DebugExfiltration`, platform: `exclavekit.macosx`, SDK: `exclavekit.macosx26.3.internal`)
- **Tightbeam.framework** - IPC transport between host and ExclaveOS
- **SharedMemory.framework** - Shared memory segment management
- **ExclaveCredentialManager.framework** - Credential management inside exclave
- **ExclavesMessageQueueConsumer/Producer/Types.framework** - Message queue IPC primitives
- **XnuNotifications.framework** - Cross-domain notification system

### ISP/Camera Components (chip-specific, all contain DebugExfiltration references)
- **T8142_RGB_ISP_EK_Component.framework** - **This machine's ISP exclave component**
- **T8140_RGB_ISP_EK_Component.framework** - M4 ISP component
- **T6050_RGB_ISP_EK_Component.framework** - Older chip ISP component
- **Common_ISP_EK_TBModule.framework** - Shared ISP Tightbeam module
- **RGB_ISP_EK_TBModule.framework** - RGB ISP Tightbeam module

### Audio Components
- **AudioCaptureServer/Component.framework**
- **AudioDSP*.framework** (multiple)
- **IsolatedCoreAudioClientComponent.framework**
- **ExclavesAudioDrivers.framework**
- **CoreSpeechExclave/Component.framework**

---

## 3. DebugExfiltration Symbol Analysis

### Core Classes (from shared cache .symbols)

The `DebugExfiltration` module exposes these key types:

| Symbol (demangled) | Purpose |
|---|---|
| `DebugExfiltration.DebugExfiltrationServiceWrapper` | Main service wrapper class consumed by ISP components |
| `DebugExfiltration.ExfilExclaveShmem` | Shared memory buffer for exfiltration data |
| `DebugExfiltration.DebugExfiltrationServiceC.C` | The underlying Tightbeam service class |
| `DebugExfiltration.ExfilRingBufferState` | Ring buffer state for channel read/write |

### Key Methods on DebugExfiltrationServiceC.C

```
NewChannelWriteOnlyWithShmemId(name:, shmem_id:) -> UInt64  // Create write-only channel
Data(channel_id:, length:) -> UInt64                         // Get data from channel
Read(channel_id:, length:) -> ExfilRingBufferState           // Blocking read
ReadNonBlocking(channel_id:, length:) -> ExfilRingBufferState // Non-blocking read
```

### Critical: Tightbeam Service Init Protocol Witness

```
DebugExfiltration.DebugExfiltrationServiceC.C : Tightbeam.TightbeamServiceInitProtocol
    endpoint: TightbeamEndpoint -> init
```

This confirms DebugExfiltrationService is initialized via a **Tightbeam endpoint** -- it is a Tightbeam service that can receive connections.

### ExfilExclaveShmem Methods

```
fromSegment(caller:) -> ExfilExclaveShmem   // Create from SharedMemory.SegmentAccess
mapBuffer(length:) -> UnsafeMutableRawPointer?  // Map shared memory buffer
shmemdebugmsg(...)                              // Debug logging for shmem operations
```

---

## 4. T8142 ISP Component Call Chain (This Machine)

The T8142_RGB_ISP_EK_Component contains the exact call chain to DebugExfiltration:

### Constructor (accepts DebugExfiltrationServiceWrapper as optional parameter)
```swift
T8142_RGB_ISP_EK_Impl.init(
    exclavecoreispenginterface: ExclaveCoreIspEngineInterface,
    exclavecoreispengdebuginterface: ExclaveCoreIspEngineDebugInterface?,
    debugPropertyEnabled: Bool,
    aneservice: ANEExclaveService?,
    loader: EXOSAssetLoader,
    Exfile: EXFiles?,
    Filtration: DebugExfiltration.DebugExfiltrationServiceWrapper?,  // <-- HERE
    ...SharedMemory segments...
)
```

### Exfiltration Methods in T8142 Component
```swift
ExclaveHandler.channelExfiltration(cmd: EkChannelFiltrationCmd) async throws -> EkChannelFiltrationRslt
EKControllerBase.sendCmdExfiltration(cmd: EkChannelFiltrationCmd) async -> EkChannelFiltrationRslt
ExclaveKitFiltrationMgr.Exfiltration_process() async
ExclaveKitFiltrationMgr.Exfiltration_release()
```

### Global Variable
```swift
T8142_RGB_ISP_EK_Component.ExFiltration: DebugExfiltration.DebugExfiltrationServiceWrapper? // global optional
```

The `debugPropertyEnabled: Bool` parameter in the constructor controls whether the debug interface and exfiltration path is active.

---

## 5. Tightbeam Call Chain: Host to Exclave

### alwaysonexclavesd (host-side conclave-host)

**Binary:** `/usr/libexec/alwaysonexclavesd` (PROJECT: AlwaysOnExclaves-22.0.2)
**Linked Libraries:** Tightbeam.framework, AlwaysOnExclavesServices.framework, Foundation, Swift runtime, libswiftXPC

**Imported Tightbeam Symbols:**
- `Tightbeam.TightbeamEndpoint.machReceive(UInt32)` -- receive on Mach port
- `Tightbeam.TightbeamEndpoint.darwin(Int)` -- Darwin endpoint type
- `Tightbeam.ForwardingConnection.init(service_endpoint:, client_endpoint:)` -- **bridge between host and exclave**
- `Tightbeam.ForwardingConnection.begin()` -- start forwarding
- `Tightbeam.ForwardingConnection.forward` -- set forwarding protocol handler
- `Tightbeam.ForwardingProtocol.decode(ForwardingConnection, TightbeamDecoder)` -- decode forwarded messages

**Imported Exclave Functions:**
- `exclaves_launch_conclave` -- launch the conclave
- `exclaves_lookup_service` -- look up a service by name inside exclave
- `exclaves_aoe_setup` -- setup always-on exclave subsystem
- `exclaves_aoe_work_loop` -- run the work loop
- `exclaves_aoe_message_loop` -- run the message loop

**Key Strings:**
- `com.apple.private.exclaves.conclave-host` -- required entitlement (checked on XPC clients)
- `com.apple.alwaysonexclaves.xpc` -- XPC service name
- `kern.task_conclave` -- sysctl to get conclave name
- `[Forwarder] Sender does not have the required entitlement` -- entitlement check on incoming connections

### LaunchDaemon Configuration

`/System/Library/LaunchDaemons/com.apple.alwaysonexclavesd.plist`:
- Mach service: `com.apple.alwaysonexclaves`
- Conclave: `com.apple.conclave.AlwaysOnExclaves`
- Kept alive after initial demand; restarts on crash

---

## 6. All Daemons with Exclave Entitlements

| Daemon | Entitlement | Conclave |
|--------|------------|----------|
| `/usr/libexec/alwaysonexclavesd` | `conclave-host` | `com.apple.conclave.AlwaysOnExclaves` |
| `/usr/libexec/aonsensed` | `conclave-host` | (sensor-related) |
| `/usr/libexec/audiomxd` | `conclave-host`, `kernel-domain` | (audio exclave) |
| `/usr/libexec/cameracaptured` | `conclave-host` | `com.apple.cameracaptured.conclave` |
| `/usr/libexec/historicalaudiod` | `conclave-host` | (historical audio) |
| `/usr/libexec/micactivityd` | `conclave-host` | (microphone activity) |
| `/usr/libexec/mobileassetd` | `conclave-host` | (asset loading) |
| `/usr/libexec/init_exclavekit` | `boot` | (ExclaveKit bootstrap) |
| `/usr/libexec/logd` | `kernel-domain` | (log collection) |
| `/usr/libexec/xpcproxy` | `conclave-spawn` | (XPC proxy for spawning) |
| `/usr/sbin/coreaudiod` | `kernel-domain` | (core audio) |

### audiomxd Analysis

audiomxd has **both** `conclave-host` and `kernel-domain` entitlements, plus:
- `kern.exclaves_status` and `kern.task_conclave` sysctl read access
- Does NOT directly link Tightbeam (uses AudioToolbox, CoreAudio stack instead)
- No direct DebugExfiltration references in strings

### cameracaptured Analysis

cameracaptured is the **primary attack-relevant daemon**:
- `conclave-host` entitlement
- Conclave: `com.apple.cameracaptured.conclave`
- Links CMCapture.framework (which likely loads the T8142_RGB_ISP_EK_Component)
- Has camera IOKit access: `AppleH13CamInUserClient`
- Runs as user `_cmiodalassistants` (not root)
- Has `kern.task_conclave` sysctl access

---

## 7. Attack Path Analysis: Can We Reach DebugExfiltration from Userspace?

### The Call Chain

```
Userspace App
    |
    | (1) Camera API / AVCaptureSession
    v
cameracaptured (/usr/libexec/cameracaptured)
    |  entitlement: com.apple.private.exclaves.conclave-host
    |  conclave: com.apple.cameracaptured.conclave
    |
    | (2) CMCapture.framework -> loads ISP component
    v
T8142_RGB_ISP_EK_Component (inside ExclaveOS shared cache)
    |  init parameter: DebugExfiltrationServiceWrapper?
    |  gated by: debugPropertyEnabled: Bool
    |
    | (3) channelExfiltration(cmd:) / sendCmdExfiltration(cmd:)
    v
DebugExfiltration.DebugExfiltrationServiceWrapper
    |
    | (4) Tightbeam.TightbeamServiceInitProtocol
    v
DebugExfiltrationServiceC.C (Tightbeam Service)
    |
    | (5) SharedMemory.SegmentAccess -> ExfilExclaveShmem
    v
Shared Memory Ring Buffer (Read/ReadNonBlocking/Data/NewChannel)
```

### Barriers to Exploitation

1. **Entitlement Gate:** Only processes with `com.apple.private.exclaves.conclave-host` can host a conclave. This is restricted to ~7 Apple system daemons.

2. **Debug Property Gate:** The `debugPropertyEnabled: Bool` parameter controls whether DebugExfiltration is instantiated. On production builds, this is likely `false`, making `DebugExfiltrationServiceWrapper` nil.

3. **Tightbeam Channel Isolation:** Even if DebugExfiltration is active, channels use Tightbeam endpoints with typed serialization (TightbeamDecoder). You cannot send arbitrary data.

4. **XPC Entitlement Check:** alwaysonexclavesd explicitly checks `com.apple.private.exclaves.conclave-host` on incoming XPC connections: "[Forwarder] Sender does not have the required entitlement."

5. **Conclave Naming:** Each daemon maps to a specific named conclave. You cannot cross-access: cameracaptured can only access `com.apple.cameracaptured.conclave`, not `com.apple.conclave.AlwaysOnExclaves`.

### Potential Weaknesses

1. **debugPropertyEnabled Check:** If this boolean is derived from a sysctl, NVRAM variable, or boot-arg rather than being hardcoded, it could potentially be toggled. The shared cache symbol `__boot_debug_parse` suggests boot arguments may influence debug features.

2. **Shared Memory Mapping:** `ExfilExclaveShmem.mapBuffer(length:)` returns an `UnsafeMutableRawPointer?`. If a compromised conclave-host daemon can influence the length parameter or the segment access, this could lead to out-of-bounds access within shared memory.

3. **Ring Buffer State:** The `Read`/`ReadNonBlocking` methods return `ExfilRingBufferState`. Classic ring buffer implementations are prone to TOCTOU issues if producer/consumer indices are in shared memory.

4. **cameracaptured runs as `_cmiodalassistants`** (not root). If this daemon can be compromised (e.g., via a malicious camera extension registered through `CMIOExtensionBundleIdentifier`), the attacker gains conclave-host capability.

5. **NewChannelWriteOnlyWithShmemId:** The ability to create new write-only channels with arbitrary shmem IDs could allow data injection if the shmem ID space is predictable.

6. **Multiple ISP Component Variants:** The shared cache includes T6050, T8140, and T8142 ISP components, all with identical DebugExfiltration integration. A vulnerability in any one affects all platforms.

### Most Promising Attack Vector

```
Malicious Camera Extension (com.apple.cmio.extension)
    -> Triggers cameracaptured to load ISP component
    -> If debugPropertyEnabled can be influenced:
        -> DebugExfiltrationServiceWrapper is instantiated
        -> channelExfiltration commands can be issued
        -> Shared memory ring buffers become accessible
        -> Data exfiltration channel is established from Exclave to host
```

---

## 8. Key Files Referenced

- `/System/Volumes/Preboot/Cryptexes/ExclaveOS/System/ExclaveKit/System/Library/dyld/dyld_shared_cache_arm64e` (96 MB shared cache)
- `/System/Volumes/Preboot/Cryptexes/ExclaveOS/System/ExclaveKit/System/Library/dyld/dyld_shared_cache_arm64e.symbols` (36 MB symbol table)
- `/System/Volumes/Preboot/Cryptexes/ExclaveOS/System/ExclaveKit/System/Library/PrivateFrameworks/DebugExfiltration.framework/Info.plist`
- `/usr/libexec/alwaysonexclavesd`
- `/usr/libexec/cameracaptured`
- `/usr/libexec/audiomxd`
- `/System/Library/LaunchDaemons/com.apple.alwaysonexclavesd.plist`
- `/System/Library/LaunchDaemons/com.apple.cameracaptured.plist`

## 9. Next Steps

1. **Determine how `debugPropertyEnabled` is set** -- check boot-args, NVRAM, or if it is derived from `kern.exclaves_status` or the build type
2. **Analyze CMCapture.framework** on the host side to understand how it loads the T8142 ISP exclave component and what parameters it passes
3. **Investigate camera extension loading** in cameracaptured -- can a third-party camera extension influence ISP component initialization?
4. **Extract and analyze the E5RT TightBeam endpoint** symbol: `PrecompiledComputeOpCreateOptions.SetTightBeamEndPoint(UInt64)` -- this suggests ANE (Apple Neural Engine) compute ops can set Tightbeam endpoints
5. **Check if `ExclaveKitFiltrationMgr.Exfiltration_process()` is called on production builds** by attaching to cameracaptured under SIP-disabled conditions
