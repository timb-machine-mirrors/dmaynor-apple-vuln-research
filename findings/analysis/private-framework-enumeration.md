# Private Framework Enumeration: Neo (A18 Pro) vs Air (M5)

**Date:** 2026-04-22
**Target:** MacBook Neo (A18 Pro) running macOS 26.4.1
**Comparison:** MacBook Air (M5) at 10.10.10.11 running macOS 26.4.1

## Executive Summary

Both machines have **identical framework sets** (2223 private frameworks each, zero unique to either platform). The frameworks are the same macOS 26 build. However, deep export analysis reveals significant attack surface in Apple Intelligence, Exclave/Secure Enclave communication, and silicon management frameworks.

## Key Findings

### 1. CRITICAL: IntelligenceFlow Preferences - Bypass & Debug Controls

The `IntelligenceFlow` framework exports several highly interesting preference controls:

- **`bypassTranscriptWriteRedaction`** (Bool) - Can bypass transcript redaction in Apple Intelligence flows
- **`customModelAPIKey`** (String?) - Custom model API key override for Intelligence flows
- **`skimmerDebugFlows`** (Dict) - Debug flow configuration
- **`overridenTestValue`** - Test value override mechanism
- **`leakInternallyRetainedReverseServer`** - Leaks internal XPC client protocol reference
- **`ToolboxClient.sandbox(injectionId:plannerType:)`** - Sandbox with injection parameter
- **`SiriXResponse.OutputCommand.settingShowPassword`** - Password display command in Siri responses
- **`InternalClient`** class - Full internal client with XPC connection delegate

**Attack potential:** These preferences may be settable via defaults write or entitlement-gated APIs. The bypass/debug paths could disable privacy protections in Apple Intelligence.

### 2. Centauri Framework Family - Silicon Power/Firmware Interface

Centauri is the **MediaTek coprocessor interface** (WiFi/BT chip management). Small but powerful C API:

| Framework | Exports | Role |
|-----------|---------|------|
| Centauri | 21 | Core API: raw commands, shell commands, power tables, SiK public key, reboot to low-power mode |
| CentauriController | 43 | IOKit-level: chip power, state, crashlogs, memory allocation/mapping, firmware boot |
| CentauriBooter | 6 | Boot/certify chip, preflight, firmware presence check |
| CentauriDiagnostic | 16 | Alpha/Beta diagnostics, subsystem log collection, platform detection |
| CentauriAlphaPatchBay | 4 | Alpha radio patchbay |
| CentauriBetaPatchBay | 4 | Beta radio patchbay |

**Notable exports:**
- `CENSendRawCommand` - Send raw commands to MediaTek chip
- `CENSendShellCommand` - Shell command interface to chip
- `CENGetSiKPublicKey` - Silicon key extraction
- `CENRebootIntoLowPowerMode` - Force chip mode transition
- `CentauriControllerAllocateSecondaryMemory` / `MapSecondaryMemory` - Shared memory with chip
- `CentauriControllerSetMemSwapRegions` - Memory swap region control
- `CentauriControllerGetCrashlogs` - Crash log extraction
- `kCentauriControllerPropertyFirmwareBootArgs` - Firmware boot arguments
- `kCentauriControllerPropertyFusingConfig` - Fusing configuration access
- `isCentauriPlatform` - Platform detection
- `collectClientLogsWithSizeAndOverride` - Log collection with override

**Attack potential:** Direct firmware command interface. Raw/shell commands to MediaTek chip. Shared memory mapping. Boot argument control. Fusing config read.

### 3. Exclave Frameworks - Secure Enclave Communication

| Framework | Exports | Role |
|-----------|---------|------|
| AlwaysOnExclavesDaemon | 16 | XPC daemon for always-on exclave services via Tightbeam |
| AlwaysOnExclavesServices | 48 | Connection management, error handling (missingEntitlement, disallowed) |
| CoreSpeechExclave | 4 | CSSecureSiriAudioProvidingProxy - secure audio path |
| ISPExclaveKitServices | 195 | **Largest exclave framework** - ISP command processing, buffer management, debug capabilities |
| MobileAssetExclaveServices | 2 | SecureMobileAssetExclaveManager |
| ExclaveSISPTestServices | 2 | Test services (version only) |
| ExclaveFDRDecode | 0 | Factory data record decode (no exports - embedded?) |
| ASMExclaveSupport | 2 | Sensor manager exclave support |
| libmalloc_exclaves_introspector | 5 | Heap introspection for exclave memory |

**ISPExclaveKitServices highlights (195 exports):**
- `ispExclaveKitCommandChExfiltration` / `ChInfiltration` - Data movement in/out of exclave
- `ispExclaveKitCommandChDebugCapability` - Debug capability control
- `ispExclaveKitCommandChPropertyRead` / `PropertyWrite` - Property manipulation
- `isDataCollectionBufferDumpEnabled` - Buffer dump controls
- `ISPExclaveKitFileDumpService` - File dump from exclave
- `ispExclaveKitCommandChFidSessionEnter/Start/Stop/Exit` - FaceID session lifecycle in exclave
- `isUsingSearApprovedInterface` / `searApprovedInterfaceSwitcherUpdate` - SEAR (Secure Enclave Application Runtime) interface gating

**Attack potential:** ISPExclaveKitServices is the richest exclave interface. Debug capabilities, buffer dumping, and exfiltration/infiltration commands are particularly interesting. The SEAR interface switcher suggests a runtime toggle between approved and debug paths.

### 4. Tightbeam - Exclave IPC Framework

796 exports. This is the **inter-process communication layer for exclaves**. Used by AlwaysOnExclavesServices, CoreSpeechExclave, and other exclave-facing frameworks.

Key: `TightbeamServiceProxy.send(bytes:replyCapabilities:)` - Core message passing primitive.

### 5. AppleMobileFileIntegrity (AMFI) - Code Signing Enforcement

Notable exports:
- `AMFIDemoModeSetState` - Demo mode state control
- `AMFIDeveloperModeCommit` - Developer mode commit
- `AMFIGetSecurityBootMode` / `ArmSecurityBootMode` / `CompleteSecurityBootMode` - Boot mode manipulation
- `AMFIShowOverridePath` - Override path exposure
- `AMFIProfileScheduleTrust` / `SetTrust` / `SetTeamIDTrust` - Trust profile manipulation
- `AMFIMDMModeEnroll` / `Remove` - MDM enrollment control
- `AMFISupervisedModeSetState` - Supervised mode control

### 6. AppleKeyStore - Key Management with Exclave Support

Notable: `AKSRefKeyAccessDomain` has both `.sep` and `.exclave` domains, confirming keys can be stored in exclave processors as well as SEP. `testFlags` parameter exists on ref key params.

### 7. Neural Engine / ANE Stack

| Framework | Exports | Role |
|-----------|---------|------|
| AppleNeuralEngine | 136 | Core ANE with _ANESandboxingHelper, model caching, in-memory models |
| ANECompiler | 140 | Model compilation |
| ANEServices | 325 | Service layer |
| NeuralNetworks | 3884 | Full neural network runtime (debug value locators) |
| ParavirtualizedANE | 12 | VM passthrough for ANE (links ParavirtualizedGraphics + AppleNeuralEngine) |
| MilAneflow | 35 | Military/ML ANE flow |

**ParavirtualizedANE** is notable - it enables ANE passthrough to VMs, linking both ParavirtualizedGraphics and AppleNeuralEngine. Attack surface for VM escape via ANE.

### 8. Private Cloud Compute / Cloud Attestation

- `PrivateCloudCompute`: TrustedCloudComputeError types reveal blocking mechanisms (tenant, software, workload, featureId)
- `CloudAttestation`: 4856 exports. SEP attestation bundles, sealed hash ledgers, SFR manifests, local policy verification. This is the client-side verification for Apple's Private Cloud Compute.

### 9. IntelligencePlatformLibrary - Content Bypass States

Exports reveal `SensitiveContentAnalysis` interaction flow states:
- `bypassedShield`
- `bypassedHideOrShow`
- `bypassedWithPasscode`
- `bypassedWithoutPasscode`

These are the states for bypassing CSAM/sensitive content detection UI.

### 10. SecureMessaging

10,388 exports. KDS (Key Distribution System) registration, participant key management, encrypted RCS phone authentication. Heavy crypto key management for iMessage/RCS encryption.

### 11. CryptexKit / CryptexServer

- `CryptexKit` (3039 exports): `checkEntitlement` on install, built-in cryptex installation
- `CryptexServer` (586 exports): `ResponseTestError`, `VirtualEnvConfig`, `BootstrapVirtualEnv` - test/virtual environment support

## Framework Size Comparison (Direct Binaries Only)

16 frameworks have on-disk binaries (not in dyld shared cache). Both machines show identical sizes - same build.

## Top Frameworks by Export Count (Attack Surface Proxy)

| Rank | Framework | Exports |
|------|-----------|---------|
| 1 | IntelligenceFlowPlannerSupport | 39,030 |
| 2 | IntelligencePlatformLibrary | 33,502 |
| 3 | IntelligencePlatform | 14,815 |
| 4 | PhotosIntelligence | 12,679 |
| 5 | IntelligenceFlow | 11,775 |
| 6 | SecureMessaging | 10,388 |
| 7 | BiomeLibrary | 8,703 |
| 8 | MLModelSpecification | 6,112 |
| 9 | IntelligencePlatformCore | 6,018 |
| 10 | CloudAttestation | 4,856 |
| 11 | NeuralNetworks | 3,884 |
| 12 | CryptexKit | 3,039 |

## Recommended Next Steps

1. **IntelligenceFlow bypass preferences**: Determine if `bypassTranscriptWriteRedaction` and `customModelAPIKey` are settable without entitlements. Check `defaults read/write` for the IntelligenceFlow domain.

2. **Centauri raw command interface**: Map `CENSendRawCommand` and `CENSendShellCommand` parameter formats. These could allow arbitrary MediaTek firmware interaction.

3. **ISPExclaveKit debug/exfiltration**: The debug capability and exfiltration commands in ISPExclaveKitServices need deeper analysis. The SEAR interface switcher is a toggle worth investigating.

4. **ParavirtualizedANE**: VM escape via ANE passthrough - analyze the shared surface between host ANE driver and VM guest.

5. **Tightbeam IPC fuzzing**: As the core exclave IPC mechanism, message format fuzzing could reveal parsing bugs in exclave-resident code.

6. **AMFI override paths**: `AMFIShowOverridePath` and the demo/developer/supervised mode APIs could weaken code signing enforcement.

## Raw Data

- Framework lists: `artifacts/framework-comparison/neo-frameworks.txt`, `air-frameworks.txt`
- Export counts: `artifacts/framework-comparison/neo-export-counts.txt`
- Full exports for key frameworks: `artifacts/framework-comparison/*-exports.txt`
- Dependency chains: `artifacts/framework-comparison/*-dependents.txt`
