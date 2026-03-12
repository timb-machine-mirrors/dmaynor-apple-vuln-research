# ANE Private API Attack Surface — A18 Pro (t8140), macOS 26 Tahoe

**Date:** 2026-03-12
**Target:** MacBook Neo (Mac17,5), A18 Pro, macOS 26 Tahoe (25D2140)
**Frameworks analyzed:**
- `/System/Library/PrivateFrameworks/AppleNeuralEngine.framework`
- `/System/Library/PrivateFrameworks/ANECompiler.framework`
- `/System/Library/PrivateFrameworks/ANEServices.framework`

---

## 1. Architecture Overview

```
  Client Process
       |
  _ANEClient (AppleNeuralEngine.framework)
       |  XPC via _ANEDaemonConnection
       v
  aned / aneuserd (LaunchDaemons)
       |  ANEServices.framework (kernel-facing)
       v
  ANEHWDevice -> IOKit UserClient -> AppleH16ANE.kext
       |
  ANE Hardware (16-core Neural Engine)
```

**XPC Service Names:**
- `com.apple.aned` — privileged daemon (root)
- `com.apple.aned.read-only` — read-only interface
- `com.apple.aneuserd` — user-level daemon
- `com.apple.aneuserd.read-only` — user-level read-only
- `com.apple.ANECompilerService` — XPC service for model compilation (bundled in framework)

**Key Entitlements (aned):**
- `com.apple.ane.iokit-user-access` — direct IOKit ANE access
- `com.apple.ANECompilerService.allow` — compiler service access
- `com.apple.rootless.storage.ane_model_cache` — model cache storage
- `com.apple.private.ANEStorageMaintainer.allow` — storage maintenance

**Swift:** None. All three frameworks are pure Objective-C / C / C++.

---

## 2. _ANEClient — Primary Client API (46 instance methods, 4 class methods)

### Singletons / Constructors
| Method | Notes |
|--------|-------|
| `+sharedConnection` | Singleton, default access |
| `+sharedPrivateConnection` | Singleton, restricted access |
| `-init` | Creates new client |
| `-initWithRestrictedAccessAllowed:(BOOL)` | Creates client with restricted flag |

### Model Lifecycle (compile -> load -> evaluate -> unload)
| Method | Signature | Notes |
|--------|-----------|-------|
| `-compileModel:options:qos:error:` | `(id, id, uint, NSError**)` | Compile model for ANE |
| `-loadModel:options:qos:error:` | `(id, id, uint, NSError**)` | Load compiled model |
| `-loadModelNewInstance:options:modelInstParams:qos:error:` | `(id, id, id, uint, NSError**)` | Load with instance params |
| `-evaluateWithModel:options:request:qos:error:` | `(id, id, id, uint, NSError**)` | Run inference |
| `-unloadModel:options:qos:error:` | `(id, id, uint, NSError**)` | Unload model |

### Real-Time API (Priority Path)
| Method | Notes |
|--------|-------|
| `-beginRealTimeTask` | Returns BOOL |
| `-endRealTimeTask` | Returns BOOL |
| `-loadRealTimeModel:options:qos:error:` | Priority model load |
| `-unloadRealTimeModel:options:qos:error:` | Priority unload |
| `-evaluateRealTimeWithModel:options:request:error:` | Priority inference (no QoS param) |

### IOSurface Memory Management
| Method | Notes |
|--------|-------|
| `-mapIOSurfacesWithModel:request:cacheInference:error:` | Map IOSurfaces for DMA |
| `-unmapIOSurfacesWithModel:request:` | Unmap IOSurfaces |

### Internal / Direct Kernel Path (do* methods)
| Method | Notes |
|--------|-------|
| `-doLoadModel:options:qos:error:` | Direct load (bypasses XPC?) |
| `-doLoadModelNewInstance:options:modelInstParams:qos:error:` | Direct load new instance |
| `-doUnloadModel:options:qos:error:` | Direct unload |
| `-doEvaluateDirectWithModel:options:request:qos:error:` | Direct evaluation |
| `-doBuffersReadyWithModel:inputBuffers:options:qos:error:` | Signal input buffers ready |
| `-doEnqueueSetsWithModel:outputSet:options:qos:error:` | Enqueue output sets |
| `-doPrepareChainingWithModel:options:chainingReq:qos:error:` | Prepare model chaining |

### Model Cache
| Method | Notes |
|--------|-------|
| `-compiledModelExistsFor:(id)` | Check if compiled model exists |
| `-compiledModelExistsMatchingHash:(id)` | Check by hash |
| `-purgeCompiledModel:(id)` | Delete compiled model |
| `-purgeCompiledModelMatchingHash:(id)` | Delete by hash |

### Session / Chaining
| Method | Notes |
|--------|-------|
| `-sessionHintWithModel:hint:options:report:error:` | Session management hints |
| `-prepareChainingWithModel:options:chainingReq:qos:error:` | Pipeline chaining |
| `-enqueueSetsWithModel:outputSet:options:qos:error:` | Output set enqueue |
| `-buffersReadyWithModel:inputBuffers:options:qos:error:` | Signal buffers ready |

### Properties
| Property | Type | Notes |
|----------|------|-------|
| `conn` | `_ANEDaemonConnection` (readonly) | Primary XPC connection |
| `fastConn` | `_ANEDaemonConnection` (readonly) | Fast-path connection |
| `connections` | `NSMutableDictionary` (readonly) | All connections |
| `virtualClient` | `_ANEVirtualClient` (readonly) | Virtual client wrapper |
| `allowRestrictedAccess` | `BOOL` (readonly) | Access level |
| `isRootDaemon` | `BOOL` (readonly) | Running as root? |
| `priorityQ` | `NSArray` (readonly) | Priority queue array |

---

## 3. _ANEDaemonConnection — XPC Interface to aned (19 instance methods)

Conforms to: `<_ANEDaemonProtocol>`

### Constructors
| Method | Notes |
|--------|-------|
| `+daemonConnection` | Default connection |
| `+daemonConnectionRestricted` | Restricted connection |
| `+userDaemonConnection` | User-level daemon connection |
| `-initWithMachServiceName:restricted:` | Custom mach service |

### XPC Methods (all async with reply blocks)
| Method | Signature | Notes |
|--------|-----------|-------|
| `-compileModel:sandboxExtension:options:qos:withReply:` | `(id, id, id, uint, block)` | **sandboxExtension param** — passes sandbox token |
| `-loadModel:sandboxExtension:options:qos:withReply:` | `(id, id, id, uint, block)` | Load with sandbox ext |
| `-loadModelNewInstance:options:modelInstParams:qos:withReply:` | `(id, id, id, uint, block)` | New instance load |
| `-unloadModel:options:qos:withReply:` | `(id, id, uint, block)` | Unload |
| `-compiledModelExistsFor:withReply:` | `(id, block)` | Cache check |
| `-compiledModelExistsMatchingHash:withReply:` | `(id, block)` | Hash check |
| `-purgeCompiledModel:withReply:` | `(id, block)` | Cache purge |
| `-purgeCompiledModelMatchingHash:withReply:` | `(id, block)` | Hash purge |
| `-prepareChainingWithModel:options:chainingReq:qos:withReply:` | `(id, id, id, uint, block)` | Chaining prepare |
| `-reportTelemetryToPPS:playload:` | `(id, id)` | Telemetry (note: "playload" typo in Apple code) |

### Private Protocol Methods (via `_ANEDaemonProtocol_Private`)
| Method | Notes |
|--------|-------|
| `-echo:withReply:` | Echo/ping test |
| `-beginRealTimeTaskWithReply:` | Real-time task begin |
| `-endRealTimeTaskWithReply:` | Real-time task end |

**Properties:**
- `daemonConnection` (`NSXPCConnection`, readonly) — underlying XPC connection
- `restricted` (`BOOL`, readonly) — restricted access mode

---

## 4. XPC Protocol Definitions

### `_ANEDaemonProtocol` (10 required methods)
```
@required:
  -compileModel:sandboxExtension:options:qos:withReply:
  -compiledModelExistsFor:withReply:
  -compiledModelExistsMatchingHash:withReply:
  -loadModel:sandboxExtension:options:qos:withReply:
  -loadModelNewInstance:options:modelInstParams:qos:withReply:
  -prepareChainingWithModel:options:chainingReq:qos:withReply:
  -purgeCompiledModel:withReply:
  -purgeCompiledModelMatchingHash:withReply:
  -reportTelemetryToPPS:playload:
  -unloadModel:options:qos:withReply:
```

### `_ANEDaemonProtocol_Private` (extends _ANEDaemonProtocol, 3 additional)
```
@required:
  -echo:withReply:
  -beginRealTimeTaskWithReply:
  -endRealTimeTaskWithReply:
```

**No other ANE-related protocols were found in the runtime.**

### XPC Interface Factory Functions (exported from AppleNeuralEngine.framework)
- `_ANEDaemonInterface` — creates NSXPCInterface for `_ANEDaemonProtocol`
- `_ANEDaemonInterfacePrivate` — creates NSXPCInterface for `_ANEDaemonProtocol_Private`

---

## 5. ANECompiler API — Model Compilation Pipeline (149 exports)

### Core Compilation Functions
| Function | Purpose |
|----------|---------|
| `ANECCompile` | Main compilation entry point |
| `ANECCompileOnline` | Online (on-device, at load time) compilation |
| `ANECCompileOffline` | Offline (ahead-of-time) compilation |
| `ANECCompileJIT` | JIT compilation path |

### Compiler Input/Output Management
| Function | Purpose |
|----------|---------|
| `ANECCreateCompilerInputCFString` | Create input string |
| `ANECCreateCompilerInputDictionary` | Create input dict with model data |
| `ANECCreateCompilerInputsCFString` | Create inputs string |
| `ANECCreateCompilerOptionDictionary` | Create compiler options |
| `ANECCreateCompilerOptionsCFString` | Create options string |
| `ANECCreateDeviceProperty` | Create device property descriptor |
| `ANECCreateModelDictionary` | Create model descriptor dictionary |
| `ANECGetDeviceProperty` | Query device properties |
| `ANECGetCompilerFileFormat` | Get compiled file format version |

### MPS (Metal Performance Shaders) Integration
| Function | Purpose |
|----------|---------|
| `ANECGetMPSDialectSupportedVersion` | MPS dialect version |
| `ANECGetMPSSPIDialectSupportedVersion` | MPS SPI version |
| `ANECValidateMPSModule` | Validate MPS module |
| `ANECValidateMPSModuleCreate` | Create MPS validation context |

### Mutable Procedure/Operation Access
| Function | Purpose |
|----------|---------|
| `ANECGetMutableOperationInfo` | Get mutable operation info (post-compile modification) |
| `ANECGetMutableOperationInfoSize` | Size of operation info |
| `ANECGetMutableProcedureInfoSize` | Size of procedure info |
| `ANECGetMutableWeight` | Get mutable weight data |
| `ANECGetMutableWeightInfo` | Get weight info |
| `ANECValidateMutableProcedureInfo` | Validate modified procedure |

### Network Validation
| Function | Purpose |
|----------|---------|
| `ANECValidate` | Top-level model validation |
| `ANECGetValidateNetworkSupportedVersion` | Supported validation version |
| `ANECValidateNetworkCreate` | Create network validation context |
| `ANECRegisterTunnelingMILOpsets` | Register MIL operation sets |

### Unit Validation
| Function | Purpose |
|----------|---------|
| `ANECUnitValidatorCreate` | Create unit validator |
| `ANECUnitValidatorCreateWithParams` | Create with parameters |
| `ANECUnitValidatorDelete` | Delete validator |

### Layer Descriptor Initializers (37 types)
All follow the pattern `ANEC<LayerType>LayerDescInitialize`:
```
AffineTransform, BatchToSpace, ChannelToSpace, Concat, Conv, CropResize,
CrossCorrelation, Dropout, DynamicGOC, DynamicSlice, Flatten, GOC, Gather,
InputView, InstanceNorm, L2Norm, LRN, LayerNorm, Linear, MatrixMult,
MinMaxNorm, NMS, Neuron, Pad, PixelShuffle, PixelUnshuffle, Pool, Random,
Reduction, Resample, Reshape, ResizeAs, Resize, RingBufferWriter, SDPA,
ScaledElementWise, Shape, Softmax, Sort, SpaceToBatch, SpaceToChannel,
Tile, TopK, Transpose, Unflatten
```

### Per-Layer Validators (37 types)
All follow the pattern `ANECValidate<LayerType>Layer`:
```
(Same 37 layer types as above)
```

### Compilation Pipeline Sequence
```
1. ANECCreateCompilerOptionDictionary()  -- configure compilation
2. ANECCreateCompilerInputDictionary()   -- prepare model input
3. ANECCreateModelDictionary()           -- create model descriptor
4. ANECValidate()                        -- validate model structure
5. ANECCompile() / ANECCompileOnline() / ANECCompileOffline()  -- compile
6. ANECGetMutableOperationInfo()         -- post-compile modification (optional)
```

### Analytics / Performance
| Function | Purpose |
|----------|---------|
| `ANECGetAnalyticsBufferSize` | Get analytics buffer size |
| `ANECPreferredInterleaveFactors` | Get preferred interleave factors |

### Low-Level Helpers
| Function | Purpose |
|----------|---------|
| `ANECDimensionMapInitialize` | Initialize dimension mapping |
| `ANECDimensionMappingInitialize` | Initialize dimension mapping (variant) |
| `ANECExpansionFactorInitialize` | Initialize expansion factor |
| `ANECKernelDilationRateInitialize` | Initialize kernel dilation rate |
| `ANECKernelSizeInitialize` | Initialize kernel size |
| `ANECPaddingInitialize` | Initialize padding |
| `ANECStepInitialize` | Initialize step |
| `ANECTensorDescInitialize` | Initialize tensor descriptor |
| `ANECTensorDimsInitialize` | Initialize tensor dimensions |
| `ANECTensorValueDescInitialize` | Initialize tensor value descriptor |

---

## 6. ANEServices API — Kernel-Facing Layer (24 C exports + C++ classes)

### Device Management
| Function | Purpose |
|----------|---------|
| `ANEServicesDeviceOpen` | Open ANE device handle |
| `ANEServicesDeviceClose` | Close device handle |
| `ANEServicesDeviceUpdateParameters` | Update device parameters |
| `ANEServicesHandleDeviceOpen` | Handle device open event |
| `ANEServicesLocateAndOpenHintedDevice` | Locate device by hint |
| `ANEServicesInitializePlatformServices` | Initialize platform services |
| `ANEServicesCheckPrivilegedVMAccess` | Check VM privilege level |
| `ANEServicesSessionHintRequest` | Session hint request |

### Program Lifecycle (kernel-level)
| Function | Purpose |
|----------|---------|
| `ANEServicesProgramCreate` | Create program in kernel |
| `ANEServicesProgramCreateNewInstance` | Create new program instance |
| `ANEServicesProgramPrepare` | Prepare program for execution |
| `ANEServicesProgramDestroy` | Destroy program |
| `ANEServicesProgramStop` | Stop program |

### Program Execution
| Function | Purpose |
|----------|---------|
| `ANEServicesProgramProcessRequestDirect` | Direct kernel request processing |
| `ANEServicesProgramInputsReady` | Signal inputs ready for processing |
| `ANEServicesProgramOutputSetEnqueue` | Enqueue output sets |
| `ANEServicesProgramCancelAllRequests` | Cancel all pending requests |
| `ANEServicesProgramCompleteAllRequests` | Wait for all requests to complete |

### Memory Management
| Function | Purpose |
|----------|---------|
| `ANEServicesProgramMemoryMapRequest` | Map memory for DMA (IOSurface -> DART) |
| `ANEServicesProgramMemoryUnmapRequest` | Unmap DMA memory |

### Model Chaining
| Function | Purpose |
|----------|---------|
| `ANEServicesProgramChainingPrepare` | Prepare model chain |
| `ANEServicesProgramChainingSetActiveProcedure` | Set active procedure in chain |

### C++ Classes (ANEServices internal)

#### `ANE::ANEHWDevice` — Direct Hardware Interface (44 methods)
Critical methods for security research:
| Method | Purpose |
|--------|---------|
| `ANEHWDeviceOpen` | Open hardware device |
| `ANEHWDeviceClose` | Close hardware device |
| `ANE_PowerOn/Off` | Power control |
| `ANE_LoadFirmware` | **Load firmware to ANE** |
| `ANE_ForgetFirmware` | Remove firmware |
| `ANE_SendCommand` | **Send raw command** `(uint8_t*, uint, uint, uint)` |
| `ANE_ReadANERegister` | **Read hardware register** `(uint, uint*)` |
| `ANE_WriteANERegister` | **Write hardware register** `(uint, uint)` |
| `ANE_SetDARTCacheTTL` | Set DART cache TTL |
| `ANE_UnmapDartBuffers` | Unmap DART buffers |
| `ANE_FlushInactiveDARTMappings` | Flush inactive DART mappings |
| `ANE_MPMMemoryMapRequest` | **Memory map request** `(uint64, uint64)` |
| `ANE_MPMMemoryUnmapRequest` | Memory unmap |
| `ANE_SetFirmwareBootArg` | **Set firmware boot args** `(uint, uint)` |
| `ANE_SetPowerManagement` | Power management control |
| `ANE_SetDynamicPowerGating` | Dynamic power gating |
| `ANE_SetThrottlingPercentage` | Throttling control |
| `ANE_ExclaveLoad/Unload/Evaluate/Cycle` | **Exclave operations** |
| `ANE_ExclaveReadPropertyValue` | Read exclave property |
| `ANE_ExclaveWritePropertyValue` | **Write exclave property** |
| `ANE_FWSharedEventDoorbellRing` | Firmware shared event doorbell |
| `ANE_AddPersistentClient` | Add persistent client |
| `ANE_GetDriverProperty/SetDriverProperty` | Driver property access |
| `ANE_CreateClientLoggingSession` | Create logging session |
| `ReadPropertyValue/WritePropertyValue` | Raw property access |

#### `ANE::ANEServicesDevice` — Service-Level Device (22 methods)
| Method | Purpose |
|--------|---------|
| `ANEDeviceOpen/Close` | Service-level open/close |
| `ANE_ProgramCreate` | Create program |
| `ANE_ProgramCreateInstance` | Create program instance |
| `ANE_ProgramPrepare/Unprepare` | Prepare/unprepare program |
| `ANE_ProgramSendRequest` | **Send request with callback** |
| `ANE_ProgramInputsReady` | Signal inputs ready |
| `ANE_ProgramOutputSetEnqueue` | Enqueue output set |
| `ANE_ProgramChainingPrepare` | Chaining prepare |
| `ANE_ProgramChainingSetActiveProcedure` | Set active procedure |
| `ANE_ProgramMemoryMapRequest/UnMap` | Memory map/unmap |
| `ANE_ProgramDestroy` | Destroy program |
| `ANE_CancelAllRequests` | Cancel all requests |
| `ANE_SessionHintRequest` | Session hint |
| `ANE_RegisterDebugWorkProcessor` | **Register debug work processor** |
| `ANE_UnregisterDebugWorkProcessor` | Unregister debug |
| `ANE_GetDebugWorkProcessorItem` | Get debug item |
| `ANE_CompleteDebugWorkProcessorItem` | Complete debug item |
| `ANE_ReleaseDebugWorkProcessorBuffers` | Release debug buffers |

### ZinComputeProgram Functions (binary format parsing)
| Function | Purpose |
|----------|---------|
| `ZinComputeProgramFindFvmlib` | Find fvm library in binary |
| `ZinComputeProgramFindSectionByIndex` | Find section in binary |
| `ZinComputeProgramGetInitSection` | Get init section |
| `ZinComputeProgramMakeInitInfo` | Make init info |
| `ZinComputeProgramDestroyInitInfo` | Destroy init info |
| `ZinComputeProgramAlign` | Align program |
| `ZinComputeProgramCollectOperationScheduleInfo` | Collect scheduling info |
| `ZinComputeProgramCompareCompilerVersion` | Version comparison |
| `ZinComputeProgramCompareLinkerVersion` | Linker version comparison |
| `ZinComputeProgramGetMutableKernelSectionForProcedure` | **Get mutable kernel section** |
| `ZinComputeProgramIsMutableKernelSection` | Check if section is mutable |
| `ZinComputeProgramProcedureGetAneOperations` | Get ANE operations for procedure |
| `ZinIsOutsideBounds` | **Bounds checking** |
| `ZinIsStringOutsideBounds` | **String bounds checking** |

---

## 7. Key Supporting Classes

### _ANEModel (52 instance methods, 12 class methods)
Core model representation with NSSecureCoding support.
- **State machine:** tracks model state (compiled, loaded, running)
- **Identifiers:** URL, UUID, key, cacheURLIdentifier, string_id
- **Handles:** programHandle (uint64), intermediateBufferHandle (uint64)
- **Procedures:** per-procedure info via `procedureInfoForProcedureIndex:`
- **Symbols:** input/output symbol indices per procedure

### _ANEBuffer (9 instance methods)
Wrapper around `_ANEIOSurfaceObject` with symbol index and source.

### _ANEIOSurfaceObject (9 instance methods, 7 class methods)
IOSurface wrapper with factory methods:
- `+createIOSurfaceWithWidth:pixel_size:height:` — raw IOSurface creation
- `+createIOSurfaceWithWidth:pixel_size:height:bytesPerElement:` — with element size
- `initWithIOSurface:startOffset:shouldRetain:` — wrap existing IOSurface with offset

### _ANEProgramForEvaluation (19 instance methods)
Evaluation context wrapping `_ANEDeviceController`:
- `processRequest:model:qos:qIndex:modelStringID:options:returnValue:error:` — main request processing
- `processInputBuffers:model:options:error:` — process input buffers
- `processOutputSet:model:options:error:` — process output set
- `processSessionHint:options:report:error:` — session hints
- `programInferenceOtherErrorForMessage:model:methodName:` — error handling (takes `ANENotificationMessageStruct*`)

### _ANEDeviceController (11 instance methods, 5 class methods)
Low-level device controller:
- Wraps `ANEDeviceStruct` (opaque struct with 7 fields)
- `initWithProgramHandle:priviledged:` — note "priviledged" typo
- `controllerWithPrivilegedVM:` — privileged VM access
- `sharedPrivilegedConnection` — singleton privileged access

### _ANERequest (21 instance methods, 6 class methods)
Evaluation request with:
- Input/output arrays of `_ANEIOSurfaceObject`
- Input/output index arrays (symbol indices)
- Weights buffer (`_ANEIOSurfaceObject`)
- Shared events (`_ANESharedEvents` with signal/wait events)
- Performance stats
- Transaction handle
- `-validate` method (returns BOOL)

### _ANEVirtualClient (66 instance methods)
Local (in-process) ANE client that calls IOKit UserClient directly:
- `callIOUserClient:inParams:outParams:` — **Direct IOKit external method call** with `VirtANEModel` struct
- `callIOUserClientWithDictionary:inDictionary:error:` — Dictionary-based IOKit call
- `validateNetworkCreate:uuid:function:directoryPath:scratchPadPath:milTextData:` — Network validation
- `validateNetworkCreateMLIR:validation_params:` — MLIR validation
- `checkKernReturnValue:selector:outParams:` — Error checking
- Manages IOSurface lifecycle for model/options/weights data transfer

### _ANEChainingRequest (15 instance methods)
Model chaining request with validate method. Properties:
- inputBuffer, outputSets, procedureIndex
- loopbackInputSymbolIndex, loopbackOutputSymbolIndex
- signalEvents, transactionHandle
- fwEnqueueDelay, memoryPoolId

### _ANEModelToken (8 instance methods)
Security token for model access:
- `initWithAuditToken:modelIdentifier:processIdentifier:` — uses audit token
- Properties: csIdentity, teamIdentity, modelIdentifier, processIdentifier

### _ANEProgramIOSurfacesMapper (11 instance methods)
Memory mapping manager:
- `prepareANEMemoryMappingParams:request:` — prepares `ANEMemoryMappingParamsStruct` (128 buffers max)
- `validateRequest:model:` — **validates request against model**
- `mapIOSurfacesWithModel:request:cacheInference:error:` — map for DMA
- `unmapIOSurfacesWithModel:request:error:` — unmap

---

## 8. Input Validation Functions

### In ANECompiler (37 per-layer validators + top-level)
- `ANECValidate` — top-level model validation
- 37 `ANECValidate<LayerType>Layer` functions (one per supported layer type)
- `ANECUnitValidatorCreate/CreateWithParams/Delete` — unit validation framework
- `ANECValidateMutableProcedureInfo` — validates modified procedure info
- `ANECValidateMPSModule` — validates MPS modules
- `ANECValidateNetworkCreate` — validates network creation

### In ANEServices (bounds checking)
- `ZinIsOutsideBounds` — generic bounds check
- `ZinIsStringOutsideBounds` — string bounds check
- `ANEServicesCheckPrivilegedVMAccess` — privilege check
- `ZinComputeProgramSupportsLiveinParamValidRange` — parameter range validation

### In AppleNeuralEngine (network validation)
- `ANEValidateMILNetworkOnHost` — MIL network validation
- `ANEValidateMLIRNetworkOnHost` — MLIR network validation
- `ANEValidateNetworkCreate` — network creation validation
- `ANEValidateNetworkCreateVMHost` — VM host validation
- `ANEValidateNetworkCreateGenerateFailedGlobalIdentifier` — error tracking

### Per-Class Validation Methods
- `_ANERequest.validate` — validates request structure
- `_ANEChainingRequest.validate` — validates chaining request
- `_ANEInputBuffersReady.validate` — validates buffer readiness
- `_ANEProgramIOSurfacesMapper.validateRequest:model:` — validates request vs model

---

## 9. Complete ANE Class Inventory (42 classes)

From AppleNeuralEngine.framework:
```
_ANEClient                    _ANEDaemonConnection
_ANEModel                     _ANEBuffer
_ANEIOSurfaceObject           _ANEProgramForEvaluation
_ANEDeviceController          _ANERequest
_ANEQoSMapper                 _ANEDeviceInfo
_ANEProgramIOSurfacesMapper   _ANEChainingRequest
_ANEPerformanceStats          _ANEVirtualClient
_ANEInputBuffersReady         _ANEIOSurfaceOutputSets
_ANEOutputSetEnqueue          _ANEInMemoryModel
_ANEInMemoryModelDescriptor   _ANEModelInstanceParameters
_ANEWeight                    _ANEProcedureData
_ANEHashEncoding              _ANEErrors
_ANESandboxingHelper          _ANEModelToken
_ANEDataReporter              _ANESharedEvents
_ANESharedWaitEvent           _ANESharedSignalEvent
_ANEPerformanceStatsIOSurface _ANELog
_ANEStrings                   _ANECloneHelper
```

From ANEServices.framework:
```
ANEServicesLog
```

From ANECompiler.framework (loaded by ANECompilerService):
*(No ObjC classes — pure C/C++ API)*

---

## 10. Key Attack Surface Observations

### High-Priority Targets

1. **_ANEDaemonConnection XPC Interface:** 10 required protocol methods accessible via XPC. The `sandboxExtension` parameter in `compileModel:` and `loadModel:` is a sandbox extension token — if these can be forged or reused, it enables cross-sandbox model loading.

2. **_ANEVirtualClient direct IOKit path:** The `callIOUserClient:inParams:outParams:` method passes a large `VirtANEModel` struct directly to the IOKit UserClient. This struct contains:
   - 32 input IOSurface pointers, 32 output IOSurface pointers
   - Multiple uint64/uint32 fields for handles, sizes, indices
   - This is a **direct kernel attack surface** from userspace

3. **ANEMemoryMappingParamsStruct:** Contains 128 `ANEBufferStruct` entries (each with IOSurface pointer + metadata). Buffer overflow or index confusion in this 128-element array could corrupt kernel memory.

4. **Model compilation pipeline:** The `ANECCompile`/`ANECCompileJIT`/`ANECCompileOnline` functions process untrusted model data. The compiler runs in the ANECompilerService XPC service (sandboxed but with `ane_model_cache` and `MobileAssetGenerativeModels` access).

5. **Firmware loading:** `ANE_LoadFirmware`, `ANE_SetFirmwareBootArg`, and `ANE_SendCommand` in `ANEHWDevice` are kernel-level firmware operations. Access is gated by the `com.apple.ane.iokit-user-access` entitlement (held by aned).

6. **Exclave operations:** `ANE_ExclaveLoad/Unload/Evaluate/Cycle` and `ANE_ExclaveRead/WritePropertyValue` suggest ANE has exclave (Secure Enclave coprocessor) integration. Writing exclave properties could affect SEP-level security.

7. **Debug work processor:** `ANE_RegisterDebugWorkProcessor` and related methods provide a debug interface that includes file I/O (`ANEDebugWork::RPCFileRead/Write/Info`). If accessible, this enables firmware-level file operations.

8. **Bounds checking is minimal:** Only `ZinIsOutsideBounds` and `ZinIsStringOutsideBounds` in ANEServices. The 37 per-layer validators in ANECompiler validate layer structure but may not catch all edge cases in tensor dimensions, padding, strides, etc.

9. **IOSurface handling:** `_ANEIOSurfaceObject.createIOSurfaceWithWidth:pixel_size:height:` takes integer parameters for dimensions — integer overflow in size calculations could lead to undersized allocations.

10. **Typos suggest rapid development:** "playload" (payload), "priviledged" (privileged), "Desctiptor" (Descriptor) — suggests less mature code review processes.

### Access Control Summary
| Layer | Protection |
|-------|------------|
| XPC to aned | Open to any process (no entitlement check for basic operations) |
| XPC to aneuserd | Open to any process |
| IOKit UserClient | Requires `com.apple.ane.iokit-user-access` (only aned has it) |
| Firmware operations | Behind IOKit + aned entitlement |
| Exclave operations | Behind IOKit + aned entitlement |
| ANECompilerService | Requires `com.apple.ANECompilerService.allow` |

### Recommended Next Steps
1. Fuzz the XPC interface to aned with malformed `_ANEModel` and `_ANERequest` objects
2. Test IOSurface dimension integer overflows in `_ANEIOSurfaceObject`
3. Analyze the `VirtANEModel` struct layout for type confusion in IOKit external methods
4. Test model compilation with crafted malicious model files (MIL/MLIR format)
5. Investigate `sandboxExtension` token handling in `compileModel:` and `loadModel:`
6. Check if `_ANEDaemonProtocol_Private` methods (`echo:`, real-time task) are accessible without additional entitlements
