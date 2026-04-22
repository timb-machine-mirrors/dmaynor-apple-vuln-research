# ISP ExclaveKit Channel Analysis

**Date:** 2026-04-22
**Target:** MacBook Neo (A18 Pro), macOS 26.4.1
**Comparison:** MacBook Air (M5), macOS 26.4.1
**Framework:** ISPExclaveKitServices.framework (195 exports, both platforms identical)

## Architecture Overview

ISPExclaveKitServices is the userspace command marshaling layer for the ISP exclave. It does NOT run inside the exclave itself -- it constructs command headers (`sExclaveKitIspCmdHdr*`) that are sent across the exclave boundary via **Tightbeam IPC** to `com.apple.service.ISPEngine` and `com.apple.service.ISPEngine_EDK` running inside the exclave.

### Dependency Chain
```
cameracaptured (conclave-host)
  -> CMCapture.framework
       -> [indirect/dlopen] ISPExclaveKitServices.framework
            -> Tightbeam.framework (exclave IPC)
            -> libMobileGestalt.dylib (device identification)
            -> CoreFoundation (preferences)
```

ISPExclaveKitServices does NOT appear as a direct link dependency of CMCapture. It is loaded dynamically, likely by the H16ISPServices or the kext-side AppleH16CameraInterface driver via IOExclaveProxy.

### Exclave Services (from IORegistry)
- `com.apple.service.ISPEngine` -- primary ISP compute service
- `com.apple.service.ISPEngine_EDK` -- ISP Exclave Development Kit service
- Node: `isp-exclave-proxy` (IOExclaveProxy class)
- Hardware: 67MB MMIO, 7 DARTs, 5 exclave stream IDs

## Channel Command Analysis

All channel commands take a single `sExclaveKitIspCmdHdr*` argument -- a command header struct that encodes the operation, channel index, and parameters. This is the exclave's command protocol.

### Channel Lifecycle
```
ChOn -> ChStart -> [ChRun* commands] -> ChStop -> ChOff
```

### ISP Pipeline Stages (ChRun* commands)

| Export | Stage | Function |
|--------|-------|----------|
| ChRunIsp | ISP core | Main image signal processing pipeline |
| ChRunAe | AE | Auto-exposure computation |
| ChRunAd / ChRunAdv2 | AD | Auto-detection / scene analysis (v2 = enhanced) |
| ChRunFd | FD | Face detection |
| ChRunMd | MD | Motion detection |
| ChRunEr | ER | Error recovery / exposure recovery |
| ChRunFid | FID | Face ID infrared processing |
| ChRunPce | PCE | Pre-capture evaluation |
| ChRunAndk | ANDK | ANE dark frame processing |
| ChRunAnst | ANST | ANE still processing |
| ChRunFacekitFirstPassV2 | Facekit | Face detection first pass |
| ChRunFacekitSecondPassV2 | Facekit | Face detection refinement |
| ChRunMLGlobalToneMapping | ML GTM | ML-based global tone mapping |
| ChRunAeBracketCapture | AE Bracket | Bracketed exposure capture |
| ChRunPostProcess | PostProc | Post-processing pipeline |
| ChRunStats | Stats | Statistics collection |

## Critical Channels: Exfiltration/Infiltration

### ispExclaveKitCommandChExfiltration(sExclaveKitIspCmdHdr*)
**Direction: Exclave -> Host (data OUT of exclave)**

This is the channel for extracting processed data FROM the ISP exclave back to the host. In ISP context, "exfiltration" means the exclave has completed processing a frame or buffer and is releasing it to the host-side memory region.

The name is notable because Apple chose surveillance/intelligence terminology for what is essentially a DMA readback path. The function at offset 0xD040 constructs a command header that triggers the exclave to release processed buffer contents into the `MemoryWriteOnly` shared region (write-only from exclave's perspective = readable by host).

### ispExclaveKitCommandChInfiltration(sExclaveKitIspCmdHdr*)
**Direction: Host -> Exclave (data INTO exclave)**

The counterpart -- sends data INTO the ISP exclave. Used for providing raw sensor data, configuration parameters, or calibration data to the exclave-side ISP engine. Data flows into the `MemoryReadOnly` shared region (read-only from exclave's perspective = writable by host).

### Shared Memory Regions

| Export | Direction | Purpose |
|--------|-----------|---------|
| `MemoryReadOnlyRegionName/Size` | Host -> Exclave | Infiltration buffer (host writes, exclave reads) |
| `MemoryWriteOnlyRegionName/Size` | Exclave -> Host | Exfiltration buffer (exclave writes, host reads) |
| `FileServiceBufferName` | Exclave -> Host | File dump service buffer names |
| `MemoryWriteOnlyRegionTypeIndex` | Index | Region type selection for write-only buffers |
| `MemoryReadOnlyRegionTypeIndex` | Index | Region type selection for read-only buffers |

The naming convention is from the **exclave's perspective**: ReadOnly = exclave can only read (host infiltrates), WriteOnly = exclave can only write (exclave exfiltrates).

### Buffer Translation Layer

Critical conversion functions bridge between framework-level buffer descriptors and Tightbeam wire format:

- `frameworkBufferInfoToExclaveBufferInfo(FileServiceBufferInfo)` -- host -> exclave buffer conversion
- `exclaveBufferInfoToFrameworkBufferInfo(ispexclavekitdebugmodule_debugbufferdescriptor_s)` -- exclave -> host buffer conversion
- `frameworkBufferNameToTightbeamBufferName(FileServiceBufferNameIndex)` -- name translation to Tightbeam
- `tightbeamBufferNameToFrameworkBufferName(ispexclavekitdebugmodule_debugbufferdescriptorbuffername_s)` -- reverse

Note: The exclave-side buffer descriptor type is `ispexclavekitdebugmodule_debugbufferdescriptor_s` -- it comes from a **debug module**, suggesting the buffer inspection/dump path may be a debug feature left in production.

## Debug Capability Analysis

### ispExclaveKitCommandChDebugCapability(sExclaveKitIspCmdHdr*)

At offset 0xD284. This command negotiates or queries debug capabilities of the ISP exclave channel. The existence of this as an exported function in a production framework means the ISP exclave has a debug mode that can be queried/activated through the standard command channel.

### ISPExclaveKitFileDumpService

A full file dump service for extracting exclave buffers to disk:

| Method | Purpose |
|--------|---------|
| `_dumpBuffer(FileServiceBufferInfo*)` | Core buffer dump |
| `_copyoutBuffer(FileServiceBufferInfo*)` | Copy buffer out of exclave |
| `dumpOneBufferSync(FileServiceBufferInfo*)` | Synchronous single buffer dump |
| `dumpOneBufferAsync(FileServiceBufferInfo*)` | Async dump with thread spawning |
| `_spawnDumpThread()` | Background dump thread |
| `stop()` | Stop dump service |

Constructor: `ISPExclaveKitFileDumpService(bool, bool)` -- two boolean flags, likely (sync_mode, skip_copy).

### Dump Control Defaults

Controlled via `ISPExclaveKitDefaults` preference system:

| Default | Purpose |
|---------|---------|
| `isDataCollectionBufferDumpEnabled` | Master enable for buffer dumping |
| `isDataCollectionBufferDumpSkipCopyEnabled` | Skip copy optimization (zero-copy dump) |
| `isNewSharedMemoryReplayEnabled` | Shared memory replay mode |
| `isNewSharedMemoryReplayBufferDumpEnabled` | Replay + dump combination |
| `isNewSharedMemoryReplaySkipCopyEnabled` | Replay with skip-copy |
| `isNewSharedMemoryReplayBufferDumpSkipCopyEnabled` | All optimizations enabled |

These defaults are read via `exclaveKitReadDefault(CFString, CFString, int)` -- standard CFPreferences. **If these can be set via `defaults write` for the appropriate domain, buffer dumping from the ISP exclave could potentially be enabled.**

### Data Collection Buffer Pipeline

```
DataCollectionBufferType
  -> _dataCollectionBufferTypeToFileServiceBufferName()
    -> ispExclaveKitCommandChDataCollectionBufferInfoGet()
      -> ispExclaveKitCommandChDataCollectionBufferGet()
        -> ISPExclaveKitFileDumpService._copyoutBuffer()
          -> ISPExclaveKitFileDumpService._dumpBuffer()
```

## SEAR Interface Switcher

### isUsingSearApprovedInterface(unsigned int)
Checks whether a given interface index is using the SEAR (Secure Enclave Application Runtime) approved path.

### searApprovedInterfaceSwitcherUpdate(bool)
**Takes a single boolean.** This toggles between the SEAR-approved interface and an alternative path. The global `_usingSearApprovedHandler` tracks state.

SEAR is Apple's runtime environment for secure exclave code. The "approved interface" is the production-hardened path. The switcher suggests there is a **non-approved interface** -- likely a development/debug path that bypasses SEAR validation. If the switcher can be called with `false`, it would switch the ISP exclave communication to the non-approved (debug) path.

### algorithmTypeToConclaveName

Global table mapping ISP algorithm types to conclave service names. This confirms the ISP algorithms run inside a conclave (the same conclave model used by `cameracaptured` with its `com.apple.private.exclaves.conclave-host` entitlement).

### algorithmTypeAvailablePerDevice

Per-device algorithm availability table. May differ between A18 Pro and M5 despite identical framework binaries -- the runtime checks `_getDeviceType()` via MobileGestalt to determine which algorithms are available.

## FaceID Exclave Session

Complete FaceID lifecycle managed through the ISP exclave:

```
ChFidSessionEnter -> ChFidSessionStart -> ChRunFid -> 
  ChFidBracketCapture -> ChFidBufferRelease -> 
  ChFidSessionStop -> ChFidSessionExit
```

With `ChFidGetState` for status queries. FaceID infrared capture runs entirely in the ISP exclave, never exposing raw IR data to the host. The bracket capture suggests multi-exposure IR for depth mapping.

## Neo vs Air Comparison

**Identical.** Both platforms ship the same ISPExclaveKitServices binary with 195 exports, same dependencies (Tightbeam, MobileGestalt, CoreFoundation, libc++, libSystem), same symbol set. The differentiation happens at runtime via `_getDeviceType()` and `algorithmTypeAvailablePerDevice`.

Same dependencies on Air:
- Tightbeam, libMobileGestalt, CoreFoundation, libc++, libSystem

This means the ISP exclave attack surface is uniform across A18 Pro and M5 platforms. Any vulnerability in this framework would affect both.

## Security Assessment

### High-Value Targets

1. **Buffer dump defaults** -- If `isDataCollectionBufferDumpEnabled` can be set via CFPreferences from a process with appropriate sandbox access, it would enable extracting ISP exclave frame data. The dump service writes to disk paths constructed by `_buildFilePath(MemoryWriteOnlyRegionTypeIndex, FileServiceBufferNameIndex, unsigned long)`.

2. **SEAR interface switcher** -- `searApprovedInterfaceSwitcherUpdate(false)` could theoretically switch to a debug/development ISP interface. This would require calling into the framework from a context with ISP access (cameracaptured or equivalent).

3. **Debug capability channel** -- `ChDebugCapability` is a production-exposed debug negotiation path. If it enables additional debug commands or relaxes validation, it expands the exclave attack surface.

4. **Infiltration channel** -- `ChInfiltration` pushes data into the exclave. If buffer size or format validation is weak, malformed infiltration data could trigger memory corruption in the exclave-side ISP engine.

5. **Property read/write** -- `ChPropertyRead` and `ChPropertyWrite` with `_configureEkPropertyWriteInternal(sExclaveKitIspCmdHdr*, unsigned int, unsigned int)` taking two uint32 parameters (property ID and value). This is a direct property manipulation interface into the exclave.

### Attack Chain

```
Compromise cameracaptured (conclave-host, TCC camera, IOKit ISP access)
  -> Load ISPExclaveKitServices
    -> searApprovedInterfaceSwitcherUpdate(false) [switch to debug path]
    -> ChDebugCapability [negotiate debug features]
    -> Enable buffer dump defaults
    -> ChInfiltration with crafted data [target exclave memory corruption]
    -> ChExfiltration to extract exclave memory contents
```

### Key Question
Can `exclaveKitReadDefault()` preferences be set from outside cameracaptured? If so, buffer dumping might be enableable without compromising the daemon first -- just the preference domain.

## Artifacts

- `/Users/dmaynor/code/apple-vuln-research/artifacts/framework-comparison/isp-exclave-exports-full.txt` -- full demangled export list
- `/Users/dmaynor/code/apple-vuln-research/artifacts/framework-comparison/isp-exclave-deps.txt` -- dependency list
- `/Users/dmaynor/code/apple-vuln-research/artifacts/framework-comparison/ISPExclaveKitServices-exports.txt` -- raw exports (existing)
