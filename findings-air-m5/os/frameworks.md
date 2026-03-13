# Framework Inventory - MacBook Air M5 (T8142)

**Date:** 2026-03-12
**Device:** MacBook Air M5 (T8142)
**OS:** macOS 26.3.1 (Build 25D2128)
**Artifact Path:** `artifacts/air-m5/frameworks/`

---

## Summary Counts

| Category | Count |
|----------|-------|
| Public Frameworks (`/System/Library/Frameworks/`) | 302 |
| Private Frameworks (`/System/Library/PrivateFrameworks/`) | 2,152 |
| **Total** | **2,454** |

### Comparison to Neo (Reference Baseline)

| Metric | Neo | Air M5 | Delta |
|--------|-----|--------|-------|
| Public | 302 | 302 | 0 |
| Private | 2,152 | 2,152 | 0 |
| Total | 2,454 | 2,454 | 0 |

The Air M5 running macOS 26.3.1 has an identical framework count to the Neo reference baseline. This is expected as framework availability is determined by OS version, not hardware SKU. Both share the same macOS Tahoe release branch.

---

## Category Analysis

### 1. Apple Intelligence / AI Frameworks (209 matches)

The largest new framework surface area. Key subsystems:

**Generative Assistant (5 frameworks)**
- GenerativeAssistantActions, GenerativeAssistantCommon, GenerativeAssistantEnablementFlow, GenerativeAssistantSettings, GenerativeAssistantUI

**Generative Experiences (3 frameworks)**
- GenerativeExperiences, GenerativeExperiencesRuntime, GenerativeExperiencesUI

**Generative Functions (3 frameworks)**
- GenerativeFunctions, GenerativeFunctionsFoundation, GenerativeFunctionsInstrumentation

**Generative Models (2 frameworks)**
- GenerativeModels, GenerativeModelsFoundation

**Generative Partner Service (2 frameworks)**
- GenerativePartnerService, GenerativePartnerServiceUI

**Intelligence Platform (6 frameworks)**
- IntelligencePlatform, IntelligencePlatformCompute, IntelligencePlatformCore, IntelligencePlatformDataActions, IntelligencePlatformLibrary, IntelligencePlatformQuery

**Intelligence Flow (8 frameworks)**
- IntelligenceFlow, IntelligenceFlowAppIntentsPreviewToolSupport, IntelligenceFlowContext, IntelligenceFlowContextRuntime, IntelligenceFlowFeedbackDataCollector, IntelligenceFlowPlannerRuntime, IntelligenceFlowPlannerSupport, IntelligenceFlowRuntime, IntelligenceFlowShared

**Intelligence Engine / Tasks (3 frameworks)**
- IntelligenceEngine, IntelligenceSimulation, IntelligenceTasksEngine

**Token Generation Pipeline (3 frameworks)**
- TokenGeneration, TokenGenerationCore, TokenGenerationInference

**Text / Visual Generation (3 frameworks)**
- TextGeneration, TextGenerationInference, VisualGeneration

**Language Modeling (1 framework)**
- LanguageModeling

**Centauri (on-device model orchestration) (5 frameworks)**
- Centauri, CentauriAlphaPatchBay, CentauriBetaPatchBay, CentauriBooter, CentauriController, CentauriDiagnostic, AirshipCentauriHelper

**Lighthouse (CoreML model management) (5 frameworks)**
- lighthouse_runtime, LighthouseBackground, LighthouseBitacoraFramework, LighthouseCoreMLFeatureStore, LighthouseCoreMLModelAnalysis, LighthouseCoreMLModelStore, LighthouseDataProcessor, LighthouseModelMonitoring

**Zeolite (on-device LLM infrastructure) (2 frameworks)**
- ZeoliteFramework, ZeoliteLanguage

**LLM Infrastructure (3 frameworks)**
- LLMCache, PromptKit, UIGrounding

**Siri (80+ frameworks)**
- Massive surface area spanning SiriCore, SiriInference, SiriInferenceFlow, SiriKitRuntime, SiriOrchestration, SiriNaturalLanguageGeneration, SiriNaturalLanguageParsing, SiriPrivateLearningInference, SiriMASPFLTraining, and dozens more.

**Public API (1 framework)**
- FoundationModels.framework -- new public API for on-device foundation model access

### 2. Exclave / Secure Enclave Frameworks (9 frameworks)

Exclave is Apple's hardware-isolated secure processing architecture:

- AlwaysOnExclavesServices
- CoreSpeechExclave
- ExclaveFDRDecode
- ExclaveSISPTestServices
- ISPExclaveKitServices
- libmalloc_exclaves_introspector
- MobileAssetExclaveServices
- SensingPredictExclaveDaemon
- Tightbeam (IPC mechanism for exclave communication)

**Security Note:** `libmalloc_exclaves_introspector` is of particular interest -- a memory introspection framework for exclave processes. This could be a useful target for understanding exclave memory layout and potential attack surfaces.

### 3. Security / Crypto / Trust Frameworks (21 frameworks)

- AppleKeyStore
- CommunicationTrust
- CryptoKitCBridging, CryptoKitPrivate
- CSExattrCrypto
- DifferentialPrivacy
- EDPSecurity
- FindMyCrypto
- KeychainCircle
- MessageSecurity
- MobileKeyBag
- OctagonTrust
- SecurityTokend, SecurityUICore
- TrustedAccessory, TrustedPeers, TrustEvaluationAgent, TrustKit
- WebPrivacy
- KeyboardLayouts, KeyboardServices (matched on "Key" prefix)

### 4. Notable New Public Frameworks (24 entries)

Frameworks present on-disk that represent new or recently promoted APIs:

| Framework | Category |
|-----------|----------|
| FoundationModels | On-device LLM public API |
| ImagePlayground | AI image generation |
| SecureConfigDB | Secure configuration storage |
| SecurityUI | Security UI surfaces |
| PermissionKit (+AppKit, +SwiftUI) | Permission prompts |
| PaperKit | Document scanning / paper |
| WiFiAware | Neighbor Awareness Networking |
| StickerFoundation, StickerKit | Sticker creation |
| FinanceKit, FinanceKitUI | Financial data access |
| IdentityDocumentServices, IdentityDocumentServicesUI | ID document verification |
| TelephonyMessagingKit | Telephony messaging |
| GameSave | Game save sync |
| CLLogEntry | CoreLocation logging |
| ServiceExtensions, ServiceExtensionsCore | Service extension points |
| RelevanceKit | Content relevance scoring |
| GeoToolbox (+AppIntents) | Geo utilities |
| ImmersiveMediaSupport | Spatial/immersive media |

### 5. On-Disk-Only Frameworks (Not in SDK)

300 of 302 public frameworks lack a `Headers/` directory on disk. This is normal for macOS Tahoe -- Apple ships only stub libraries on disk and provides headers exclusively via Xcode SDK. All private frameworks (2,152) are by definition not in the public SDK.

Key frameworks that exist on disk but are undocumented or have no public headers:
- All `_Underscore_` prefixed bridge frameworks (32 entries, e.g., `_AppIntents_SwiftUI`)
- `SecureConfigDB.framework` -- secure configuration database, no public documentation
- `RelevanceKit.framework` -- content relevance/ranking, minimal public docs

---

## Attack Surface Observations

1. **Apple Intelligence is the dominant new surface area.** 209 frameworks touching AI/ML/inference represent the single largest expansion of the macOS framework set. The pipeline from PromptKit through IntelligenceFlow to TokenGeneration to FoundationModels is a complex multi-framework chain with IPC boundaries at each stage.

2. **Centauri + Zeolite + Lighthouse form the on-device model stack.** Centauri handles model orchestration, Zeolite provides LLM infrastructure, and Lighthouse manages CoreML model lifecycle. These are high-value targets for model extraction or inference manipulation.

3. **LLMCache is notable.** A dedicated caching layer for LLM operations could leak context across sessions or applications if not properly sandboxed.

4. **Exclave frameworks are expanding.** The 9 exclave-related frameworks indicate Apple is moving more security-critical workloads into hardware-isolated domains. The `libmalloc_exclaves_introspector` and `Tightbeam` IPC mechanism are natural audit targets.

5. **GenerativePartnerService** suggests a framework for third-party model integration (e.g., ChatGPT integration in Siri). The IPC boundary and data flow between partner services and on-device processing is a trust boundary worth examining.

6. **FoundationModels.framework** is the first public API for on-device foundation models. As a public API, it will be broadly adopted and any vulnerabilities will have wide impact.

---

## Raw Data

- Full public framework list: `artifacts/air-m5/frameworks/public-frameworks.txt`
- Full private framework list: `artifacts/air-m5/frameworks/private-frameworks.txt`
