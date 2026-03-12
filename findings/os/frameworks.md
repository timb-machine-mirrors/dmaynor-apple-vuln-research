# Phase 2.5: Frameworks — Private Framework Inventory & M-Series Comparison

## Summary

| Metric | Count |
|--------|-------|
| Public frameworks on disk | 302 |
| Private frameworks on disk | 2,152 |
| **Total frameworks** | **2,454** |
| New public in macOS 26 | 26 |
| Removed public | 1 (AGL.framework) |
| New private in macOS 26 | 234 |
| Removed private | 29 |
| On-disk only (not in SDK) | 34 |

## Method

1. **SDK diff**: Compared macOS 15.4 SDK vs macOS 26.2 SDK framework directories
2. **On-disk inventory**: Listed all frameworks in `/System/Library/Frameworks/` and `/System/Library/PrivateFrameworks/`
3. **Export analysis**: Used `dyld_info -exports` on key new frameworks to understand their API surface
4. **Cross-reference**: Mapped new frameworks to new entitlements and daemons from Phase 2.4

## New Public Frameworks (Security-Relevant)

### FoundationModels.framework
Developer-facing API for on-device model inference. Exports include:
- `Transcript.ToolOutput` — tool-calling API with tool name, segments, ID
- `Transcript.TextSegment` — text generation segments
- This is the public surface for Apple Intelligence on-device inference

**Security implication:** Third-party apps can invoke on-device models. Tool output injection, prompt manipulation, and model abuse are new attack vectors.

### IdentityDocumentServices.framework / IdentityDocumentServicesUI.framework
Identity document scanning and verification API.

### WiFiAware.framework
WiFi Aware (NAN-based device discovery) — new proximity protocol surface.

### PermissionKit.framework
New permission management framework — may change how TCC permissions are requested.

### MetalPerformancePrimitives.framework
Low-level Metal compute primitives — potential for GPU-side computation attacks.

## New Private Framework Categories

### 1. Centauri Coprocessor Ecosystem — 9 frameworks

**On disk (7):** Centauri, CentauriAlphaPatchBay, CentauriBetaPatchBay, CentauriBooter, CentauriController, CentauriDiagnostic, AirshipCentauriHelper

**In SDK (2):** CentauriAlphaPatchBay, CentauriBetaPatchBay (the rest are too private for SDK)

**Key exports from Centauri.framework:**
- `CENGetSiKPublicKey` — retrieves cryptographic identity of the Centauri coprocessor
- `CENRebootIntoLowPowerMode` / `CENRebootIntoLowPowerModeAsync` — power state transitions
- `CENGetPMUFaultInfo` — PMU fault information
- `CENGetPowerStats` — power statistics
- `CENCollectLogs` — log collection
- `CENCheckForNewPowerTables` / `CENPowerTableEvaluation*` — dynamic power table management
- `CENPreflightQuery` — preflight checks

**Security analysis:**
- Centauri appears to be an always-on sensing/power coprocessor with its own cryptographic identity (SiK = Secure iK?)
- Alpha/Beta PatchBay suggests two communication channels to the coprocessor
- CentauriBooter handles booting — potential for boot-time attacks
- CentauriDiagnostic has diagnostic/debug capabilities
- `CENRebootIntoLowPowerMode` — could be abused for DoS or state manipulation
- 5 Centauri frameworks are NOT in the SDK — extremely private, intended only for Apple daemons

### 2. Intelligence/AI Stack — 18 frameworks

**Inference Engine:**
- **ODIE.framework** (On-Device Inference Engine) — supports float8 formats (e5m2, e4m3fn) for quantized inference. This is the low-level ML runtime.
- **CoreMLOdie.framework** — CoreML bridge to ODIE
- **PriMLETL.framework** — ML ETL (Extract, Transform, Load) pipeline

**Platform Orchestration:**
- **IntelligencePlatformDataActions.framework** — data actions for intelligence
- **IntelligencePlatformQuery.framework** — query interface
- **IntelligenceTasksEngine.framework** — task execution engine
- **IntelligenceSimulation.framework** — simulation/testing environment

**Text/Language:**
- **TextUnderstanding.framework** + Foundation + Runtime — NLP stack with message flags, date parsing
- **UIIntelligenceInteraction.framework** — UI integration

**Third-party Integration:**
- **GenerativePartnerService.framework** — third-party AI provider integration (exports reference `AdvancedCapabilityModifierUISupport`, `FacialHair`, `Accessories` — generative image capabilities)
- **GenerativePartnerServiceUI.framework** — UI for partner services

**Domain-Specific:**
- **CallIntelligence** — call analysis/transcription
- **MapsIntelligence** — location/maps AI
- **VideoIntelligence** — video analysis
- **AppleIntelligenceReporting** + Processing — telemetry/analytics

**Security implications:**
- ODIE's float8 support means quantized models run natively — model extraction and adversarial attacks against quantized models are relevant
- GenerativePartnerService integrates third-party providers — API key management, data exfiltration via partner channels
- IntelligenceSimulation could be abused for testing attack payloads against the AI stack
- TextUnderstanding processes untrusted text input — classic parsing attack surface

### 3. Security/Crypto — 9 frameworks

- **SwiftCRLite.framework** — New Swift certificate revocation checking (CRLite algorithm). Replaces/supplements OCSP for faster revocation checking.
- **SwiftTLS.framework** — Swift TLS implementation
- **CodesignKit.framework** — Code signing API exposed to frameworks
- **CommunicationTrust.framework** — Trust evaluation for communications
- **SecureMessaging.framework** + AgentCore — Secure messaging infrastructure
- **LocalAuthenticationCredentialServices.framework** — Credential management
- **UnblockClient/Service.framework** — Account unblocking (2FA recovery?)

**Security implications:**
- SwiftCRLite is a reimplementation — new code = new bugs. CRLite filter bypass could allow use of revoked certificates.
- CodesignKit in framework form means code signing operations are now accessible from more contexts.

### 4. Identity Verification — 6 frameworks

CoreIDV stack: CoreIDCred, CoreIDCredBuilder, CoreIDV, CoreIDVRGBLiveness, CoreIDVShared, CoreIDVUI

Full identity verification pipeline including RGB-based liveness detection for document scanning (driver's license, passport, government ID).

**Security implications:** Liveness detection bypass, document forgery acceptance, biometric data extraction.

### 5. Network/Protocol — 10 frameworks

- **gRPC stack (4 frameworks)** — Full gRPC support is new. Likely used for Apple Intelligence cloud backend (Private Cloud Compute). gRPC parsing bugs could be exploitable.
- **XPCDistributed.framework** — Distributed XPC across devices. New IPC surface for cross-device attacks.
- **BluetoothFirmware.framework** — BT firmware management extracted to framework. On A18 Pro this manages MediaTek MT7932 firmware.
- **NetworkQuality/NetworkScore.framework** — Network quality assessment

### 6. IoT/Accessory — 8 frameworks

- **AliroReader.framework** — NFC/UWB digital key reader with cryptographic operations. New CSMA (Car Connectivity Consortium) compatible.
- **UARPKit/UARPAssetManager** — Universal Accessory Restore Protocol for accessory firmware updates
- **Airship.framework** — IoT ecosystem management
- **AccessorySensorManager** (Private + Services) — sensor data from accessories

### 7. Hardware Access (On-Disk Only)

- **AppleGPIOUser.framework** — Direct GPIO access from userspace. NOT in SDK. Extremely privileged.
- **GraphCompute.framework** — Graph computation on hardware
- **CVAMatrix.framework** — Matrix operations (likely Centauri-related)

## Removed Frameworks

29 private frameworks removed from macOS 15 to 26:

Notable removals:
- **VisualIntelligence.framework** → Replaced by VideoIntelligence + UIIntelligenceInteraction
- **core80211DriverKit.framework** → Likely replaced by MediaTek-specific WiFi stack
- **SentencePiece.framework** → Tokenizer likely integrated into ODIE
- **HDAInterface.framework** → HDA audio interface removed (hardware change?)
- **ZhuGeSupport.framework** → Diagnostic framework removed (referenced in entitlements but framework gone)
- **DendriteIngest.framework** → Data ingestion replaced by IntelligencePlatformDataActions

## Framework Dependency Highlights

Key dependency chains for security analysis:

1. **Intelligence inference path**: App → FoundationModels → CoreMLOdie → ODIE → ANE (hardware)
2. **Exclave communication**: aonsensed → Centauri → CentauriController → AppleCentauriControl (DriverKit)
3. **Identity verification**: App → IdentityDocumentServices → CoreIDV → CoreIDVRGBLiveness (camera)
4. **Certificate validation**: Network → SwiftTLS → SwiftCRLite → Trust evaluation
5. **Partner AI**: App → FoundationModels → GenerativePartnerService → External API

## Attack Surface Summary

### Largest New Framework Surfaces
1. **Intelligence stack (18 frameworks)** — on-device inference, tool-calling, third-party integration, text/video/call processing
2. **Centauri ecosystem (9 frameworks)** — always-on coprocessor with crypto identity and power management
3. **Security/Crypto reimplementations (9 frameworks)** — SwiftCRLite, SwiftTLS, CodesignKit — new code with security-critical functions
4. **Identity verification (6 frameworks)** — biometric liveness, document scanning
5. **gRPC stack (4 frameworks)** — new protocol parser for cloud AI communication

### Key Observations
- **234 new private frameworks** is an enormous delta — macOS 26 is one of the largest framework expansions in macOS history
- The Intelligence stack alone adds 18 frameworks — more than most entire subsystems
- Centauri frameworks being absent from SDK suggests the coprocessor API is still unstable
- gRPC integration is new and suggests Apple Intelligence uses gRPC for Private Cloud Compute
- `ZhuGeSupport` was removed but its entitlements still exist — potential dead code paths

## Artifacts
- `artifacts/frameworks/framework_inventory.json` — structured inventory with all counts and categorizations
- `artifacts/frameworks/intelligence_deps.json` — Intelligence stack dependency analysis
- `artifacts/frameworks/centauri_security_deps.json` — Centauri + Security/Crypto dependency analysis
- `artifacts/frameworks/dependency_graph_stats.json` — system-wide fan-in/fan-out statistics
- Dependency analysis: see `findings/os/framework-dependencies.md`
- SDK diff available via: `diff <(ls .../MacOSX15.4.sdk/.../PrivateFrameworks/ | sort) <(ls .../MacOSX26.2.sdk/.../PrivateFrameworks/ | sort)`
