# ANE (Apple Neural Engine) Frameworks & Software Inventory

**Target:** MacBook Neo (A18 Pro / t8140), macOS 26 Tahoe (25D2140)
**Date:** 2026-03-12

## Executive Summary

The ANE software stack comprises 2 public frameworks, 12+ private frameworks, 2 system daemons, 2 XPC services, 2 loaded kexts (+ 11 on disk), and 3 sandbox profiles. The architecture uses a two-daemon model (aned as root, aneuserd as _neuralengine) with both indirect (via daemon) and direct (IOKit DirectPathClient) access paths. The internal ANE compute program format is codenamed **"Zin"** and uses a Mach-O based format.

---

## Public Frameworks (2)

### CoreML.framework
- **Path:** `/System/Library/Frameworks/CoreML.framework`
- **192 ObjC classes**, key ANE classes:
  - `MLNeuralEngineComputeDevice` — represents ANE as compute target
  - `MLNeuralNetworkEngine`, `MLNeuralNetworkCompiler`, `MLNeuralNetworkContainer`
  - `MLE5Engine`, `MLModelEngine`, `MLMultiFunctionProgramEngine`
- **ANE priority globals:** `MLANEExecutionPriority_2` through `_7`, `_Unspecified`

### MLCompute.framework
- **Path:** `/System/Library/Frameworks/MLCompute.framework`
- **159 ObjC classes**, key ANE classes:
  - `MLCANEDeviceOps` — ANE device operations backend
  - `MLCDeviceANE` — ANE device abstraction
- **93 `ANE_` C functions** for layer compilation (convolution, matmul, SDPA/attention, pooling, softmax, normalization, transpose, etc.)

---

## Private Frameworks (12+)

### AppleNeuralEngine.framework (primary ANE client library)
- **Path:** `/System/Library/PrivateFrameworks/AppleNeuralEngine.framework`
- **34 ObjC classes** including:
  - `_ANEClient` — main client interface to aned
  - `_ANEDaemonConnection` — XPC connection management
  - `_ANEModel`, `_ANEInMemoryModel`, `_ANEBuffer`, `_ANEIOSurfaceObject`
  - `_ANEDeviceController`, `_ANEDeviceInfo`
  - `_ANEProgramForEvaluation`, `_ANEProgramIOSurfacesMapper`
  - `_ANESandboxingHelper`, `_ANEQoSMapper`
  - `_ANEVirtualClient`, `_ANECloneHelper`
- **Key C functions:** `ANEValidateNetworkCreate`, `ANEValidateMILNetworkOnHost`, `ANEValidateMLIRNetworkOnHost`
- **Contains 2 XPC services** (see below)

### ANECompiler.framework
- **Path:** `/System/Library/PrivateFrameworks/ANECompiler.framework`
- **140 exported symbols** — the model-to-ANE compiler
- **Key functions:**
  - `ANECCompile`, `ANECCompileJIT`, `ANECCompileOffline`, `ANECCompileOnline`
  - ~70+ layer descriptor initializers (Conv, Pool, Softmax, MatMul, SDPA, etc.)
  - `ANECCreateCompilerInputDictionary`, `ANECCreateCompilerOptionDictionary`
  - `ANECGetMPSDialectSupportedVersion` — MPS interop

### ANEServices.framework
- **Path:** `/System/Library/PrivateFrameworks/ANEServices.framework`
- **Kernel-facing API:**
  - `ANEServicesDeviceOpen/Close/UpdateParameters`
  - `ANEServicesProgramCreate/Prepare/Stop/Destroy`
  - `ANEServicesProgramInputsReady/OutputSetEnqueue`
  - `ANEServicesProgramMemoryMapRequest/UnmapRequest`
  - `ANEServicesCheckPrivilegedVMAccess` — privilege check
- **"Zin" functions:** 30+ `ZinComputeProgram*` functions for parsing ANE Mach-O compute programs
- **ANEMetrics** C++ class for performance monitoring

### MilAneflow.framework
- **Path:** `/System/Library/PrivateFrameworks/MilAneflow.framework`
- MIL (Model Intermediate Language) to ANE compilation bridge
- **Key functions:** `make_milaneflow_context`, `milaneflow_try_program_from_file/string`, `register_aneflow_opsets`

### ParavirtualizedANE.framework
- **Path:** `/System/Library/PrivateFrameworks/ParavirtualizedANE.framework`
- ANE access for VMs (Virtualization.framework)
- **Classes:** `_ANEVirtualModel`, `_ANEVirtualPlatformClient`

### ANEClientSignals.framework
- **Path:** `/System/Library/PrivateFrameworks/ANEClientSignals.framework`
- Telemetry: `sendAneSignal`, `sendAneSessionSignal`

### Additional Frameworks
- **NeuralNetworks.framework** — Swift-based training framework (shared cache only)
- **CoreMLOdie.framework** — 122 exports, internal CoreML helper
- **RemoteCoreML.framework** — remote/networked inference (`_MLRemoteConnection`, `_MLServer`)
- **MLModelSpecification.framework** — protobuf model spec definitions
- **CoreMLTestFramework.framework** — testing support
- **Lighthouse CoreML Frameworks** (3) — Photos feature extraction, model analysis, model storage

---

## Daemons (2)

| Daemon | Path | User | Mach Services | Sandbox |
|--------|------|------|---------------|---------|
| aned | /usr/libexec/aned (578KB) | root | com.apple.appleneuralengine, com.apple.appleneuralengine.private | com.apple.aned.sb |
| aneuserd | /usr/libexec/aneuserd (577KB) | _neuralengine (296) | com.apple.aneuserd | com.apple.aneuserd.sb |

Both are universal (x86_64+arm64e) and link ANECompiler + AppleNeuralEngine.

---

## XPC Services (2)

| Service | Bundle ID | Size | Sandbox |
|---------|-----------|------|---------|
| ANECompilerService | com.apple.ANECompilerService | 202KB | com.apple.ANECompilerService.sb |
| ANEStorageMaintainer | com.apple.private.ANEStorageMaintainer | 107KB | (within aned) |

Both embedded in AppleNeuralEngine.framework/XPCServices/.

---

## Kernel Extensions

### Loaded on A18 Pro
| Kext | Version | Size | IOClass |
|------|---------|------|---------|
| com.apple.driver.AppleH16ANEInterface | 9.300.0 | 287KB | H11ANEIn |
| com.apple.driver.AppleT8140ANEHAL | 9.300.3 | 5KB | AppleT8140ANEHAL |

### On disk (not loaded)
- AppleANELoadBalancer.kext (H1xANELoadBalancer)
- AppleH11ANEInterface.kext (legacy)
- HAL shims: T6030 (M2 Pro), T6031 (M2 Max), T6041 (M2 Ultra), T6050 (M4), T8132 (M4 Pro/Max), T8142, T8310
- AppleVirtIONeuralEngineDevice.kext (VM paravirtualization)

---

## Model Cache
- `/private/var/db/neuralengine/` — owned by `_neuralengine:_neuralengine`

---

## Notable Security Observations

1. **Espresso.framework absent** — historically the low-level inference engine, not present on disk or in shared cache. Replaced by direct ANE path.
2. **93 ANE layer compile functions** in MLCompute expose the full compilable operation set — useful for understanding what model structures reach hardware.
3. **"Zin" compute program format** (Mach-O based) parsed in ANEServices — model parsing is an attack vector.
4. **ParavirtualizedANE** enables VM ANE access — additional attack surface if VM isolation is imperfect.
5. **ANEServicesCheckPrivilegedVMAccess** suggests a privilege check exists for certain VM operations — worth investigating what it actually checks.
6. **Two-daemon split** (root aned vs _neuralengine aneuserd) — unclear why both exist; may be a privilege separation attempt.
7. **Future chip HALs on disk** (T8142, T8310) — reveals upcoming chip identifiers.
