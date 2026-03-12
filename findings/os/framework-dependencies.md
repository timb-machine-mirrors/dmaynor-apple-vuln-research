# Phase 2.5: Framework Dependency Analysis

## Summary

| Metric | Count |
|--------|-------|
| Frameworks analyzed (new macOS 26) | 55 |
| Intelligence stack frameworks | 19 (+ ~16 substrate) |
| Total unique deps in Intelligence stack | 181 |
| Critical chokepoint frameworks | 4 |
| Centauri frameworks with direct IOKit | 6 of 7 |
| Cross-group deps (Centauri ↔ Security) | 0 (fully isolated) |

## Method

- `otool -L` and `dyld_info -dependents` on all new macOS 26 frameworks
- Fan-in analysis (most-depended-upon) across all public frameworks
- Fan-out analysis (most dependencies) across all private frameworks
- Trust boundary mapping per framework group

## Top System-Wide Dependency Chokepoints (Fan-In)

| Rank | Library | Dependents | Notes |
|------|---------|-----------|-------|
| 1 | libSystem.B.dylib | 290 | Everything |
| 2 | Foundation | 248 | ObjC substrate |
| 3 | CoreFoundation | 234 | C substrate |
| 4 | libswiftCore | 147 | Swift runtime |
| 5 | Security | 103 | Crypto/auth |
| 6 | **SoftLinking** (private) | 66 | Lazy loading — bug affects 66+ FWs |
| 7 | IOKit | 60 | Kernel interface |
| 8 | **CoreAnalytics** (private) | 44 | Telemetry — data from 44+ FWs |
| 9 | IOSurface | 34 | Kernel shared memory |

**SoftLinking** and **CoreAnalytics** are private frameworks in the global top 20. A vulnerability in CoreAnalytics means telemetry data from 44+ frameworks is compromisable.

## New Framework Chokepoints (Within macOS 26 Additions)

| Library | New FW Dependents | Risk |
|---------|-------------------|------|
| **ModelCatalog** | 12 | ML model loading — malicious model compromises entire Intelligence stack |
| **BiomeStreams** | 12 | Telemetry pipeline — data exfiltration if compromised |
| **ToolKit** | 10 | Siri tool-calling dispatch — arbitrary action execution |
| **InternalSwiftProtobuf** | 9 | Protobuf deserialization — memory corruption vector |
| **TokenGenerationCore** | 8 | Core LLM token generation — affects all on-device AI |
| **GenerativeFunctionsFoundation** | 11 | Base layer for generative features |
| **IntelligenceFlowShared** | 7 | Root dependency for all 7 Flow frameworks |

## Highest Fan-Out Frameworks (Largest Transitive Trust)

| Rank | Framework | Deps | New? |
|------|-----------|------|------|
| 1 | HomeKitDaemonLegacy | 218 | No |
| **8** | **IntelligencePlatformCore** | **86** | **Yes** |
| **13** | **IntelligenceFlowPlannerRuntime** | **76** | **Yes** |
| - | TextUnderstandingRuntime | 67 | Yes |
| - | CallIntelligence | 64 | Yes |
| - | GenerativeExperiencesRuntime | 57 | Yes |
| - | GenerativePartnerServiceUI | 53 | Yes |
| - | FoundationModels (public) | 50 | Yes |

Two new macOS 26 frameworks are already in the system-wide **top 15** for dependency count.

---

## Intelligence Stack Dependency Analysis

### Internal Dependency Graph

```
FoundationModels -----------> AppleIntelligenceReporting
CoreMLOdie -----------------> ODIE
IntelligencePlatformDataActions -> IntelligencePlatformQuery
TextUnderstanding -----------> TextUnderstandingFoundation
TextUnderstandingRuntime ----> TextUnderstanding + TextUnderstandingFoundation
GenerativePartnerServiceUI --> GenerativePartnerService
AppleIntelligenceReportingProcessing -> AppleIntelligenceReporting
```

Frameworks are **loosely coupled** — they share common substrate (`GenerativeModels`, `TokenGeneration`, `ModelCatalog`, `PromptKit`, `GenerativeFunctions`) rather than depending on each other directly.

### Trust Boundary Map

```
UNTRUSTED (app / web content)
  │
  ▼  [GenerativeFunctions, PromptKit] — app prompts enter system
  │
═══ APP BOUNDARY ═══
  │
  ▼  [XPC to daemons — all 19 frameworks use XPC]
  │
═══ IPC BOUNDARY ═══
  │
  ▼  [GenerativeModels, ModelCatalog, IntelligencePlatform*]
  │
SYSTEM DAEMON CONTEXT
  │
  ├──→ [CoreML, Espresso, Metal, TokenGeneration] → ANE/GPU COPROCESSOR
  │
  ├──→ [MobileKeyBag] → SEP COPROCESSOR
  │
  ├──→ [IOSurface, IOKit] → KERNEL
  │
  ├──→ [GeoServices, PrivateFederatedLearning, MobileAsset] → NETWORK
  │
  ├──→ [Contacts, Email, EventKit, FinanceKit, HealthKit] → LOCAL PII
  │
  └──→ [WebKit] → UNTRUSTED WEB CONTENT (loop back!)
```

### Critical Security Findings — Intelligence

**1. WebKit Loop in AI Stack (HIGH)**
`GenerativePartnerServiceUI` links **WebKit** and **SafariServices**. Third-party AI partner integrations (ChatGPT, etc.) render web content. A WebKit exploit in a partner response could gain execution within a process that accesses `GenerativeModels`, `ModelCatalog`, and `Security.framework`. The SafariServices link suggests OAuth flows — credential theft vector.

**2. PriMLETL Bridges PII, SEP, and Network (HIGH)**
The ML ETL pipeline links `MobileKeyBag` (SEP), `PrivateFederatedLearning` (network), `Email.framework`, and `EmailCore.framework`. This single framework bridges all three trust domains: personal data sources, cryptographic key storage, and network exfiltration capability.

**3. TextUnderstandingRuntime — Broadest PII Access (HIGH)**
Direct links to: `Contacts`, `EventKit`, `FinanceKit`, `EmailCore`, `PersonalizationPortrait` (user profiling), `GeoServices` (location). This framework feeds PII into ML inference via `CoreML` and `GenerativeModels`. Total: 67 dependencies, 6 trust boundary crossings.

**4. IntelligencePlatformCore — Health and Motion Data (MEDIUM)**
Direct links to `HealthKit`, `CoreMotion`, and `Speech`. The Intelligence platform has access to health data and device motion sensors.

**5. GenerativeAssistantActions — PDF + Keychain (MEDIUM)**
The AI tool-calling framework links `PDFKit` (parser bugs) and `MobileKeyBag` (credential access). PDF parsing vulnerabilities could be triggered by AI tool responses.

**6. VideoIntelligence — Kernel Memory Surfaces (MEDIUM)**
Links `IOSurface` (kernel shared memory), `Espresso` (ANE inference), `VideoToolbox` (hardware codecs). Path from video content through ML inference to kernel memory.

---

## Centauri Coprocessor Dependency Analysis

### Architecture

```
App
 └→ Centauri.framework (no IOKit — high-level facade)
     └→ CentauriController (IOKit — hardware controller)
         ├→ CentauriAlphaPatchBay (IOKit — data channel A)
         ├→ CentauriBetaPatchBay (IOKit — data channel B)
         └→ kernel UserClient → DART → coprocessor

CentauriBooter (IOKit + AppleConvergedFirmwareUpdater + MSUDataAccessor)
 └→ Firmware loading path — persistence vector

CentauriDiagnostic (IOKit + Centauri)
 └→ Debug interface — ships in production (!)

AirshipCentauriHelper (IOKit + Airship)
 └→ Reveals Centauri role: wireless proximity features
```

### Key Findings — Centauri

**1. CentauriDiagnostic in Production (HIGH)**
A debug/diagnostic framework with direct IOKit access ships in release builds. If entitlement gates are weak, this is a diagnostic backdoor to the Centauri coprocessor.

**2. 6 of 7 Frameworks Link IOKit Directly**
Only the top-level `Centauri.framework` is abstracted. Everything else goes straight to kernel. This is an unusually flat architecture with minimal isolation layers.

**3. Dual Data Channels (Alpha + Beta PatchBay)**
Both are identical in profile — direct IOKit, C/CoreFoundation only. Suggests high-throughput bidirectional data transfer to the coprocessor.

**4. Centauri = Wireless Proximity**
`AirshipCentauriHelper` bridges `Airship` (AirDrop ecosystem) to the Centauri coprocessor. Centauri handles wireless proximity features, not just generic coprocessor duties.

**5. Firmware Update Path**
`CentauriBooter` → `AppleConvergedFirmwareUpdater` → firmware on coprocessor. This is the persistence vector — a compromised firmware update means persistent coprocessor compromise.

---

## Security/Crypto Framework Dependencies

| Framework | Security.fw | CryptoKit | Key Private Deps | Notes |
|-----------|:---------:|:---------:|-------------------|-------|
| SwiftCRLite | Yes | — | CascadingFilters | New cert revocation engine |
| SwiftTLS | — | Yes | CryptoKitPrivate, **FeatureFlags** | Feature-flagged TLS (!) |
| CodesignKit | — | — | ExtensionFoundation | No Security.framework link |
| CommunicationTrust | — | — | 12+ private FWs incl. SwiftData, Contacts | Policy engine, not crypto |
| SecureMessaging | Yes | Yes | **SwiftMLS**, IDSFoundation | Message Layer Security |
| SecureMessagingAgentCore | — | Yes | SecureMessaging, sqlite3, SwiftASN1 | MLS agent |
| LocalAuthCredentialSvcs | — | — | SoftLinking only | Fully lazy-resolved |
| UnblockClient | Yes | — | **MobileKeyBag** (SEP) | Account unlock via SEP |
| UnblockService | — | — | UnblockClient, SampleAnalysis, OSAnalytics | Crash analytics in unlock path |

### Key Findings — Security/Crypto

**1. SwiftTLS is Feature-Flagged (HIGH)**
Links `FeatureFlags` framework — TLS behavior is toggleable at runtime. Also uses `CryptoKitPrivate`. A feature flag misconfiguration could downgrade TLS.

**2. CommunicationTrust is a Policy Engine, Not Crypto (MEDIUM)**
19 dependencies including SwiftData, SensitiveContentAnalysis, Contacts, PeopleSuggester. Despite the name, this is a communication safety policy framework. Each dependency adds attack surface to trust decisions.

**3. CodesignKit Has No Security.framework Link (MEDIUM)**
Links `ExtensionFoundation` instead. Weak-links Metal and Accelerate. May delegate signing to extension points.

**4. UnblockService Leaks Timing Data (LOW)**
SampleAnalysis + OSAnalytics in the unlock path could leak timing information about unlock attempts.

**5. LocalAuthCredentialServices is Fully Lazy (LOW)**
All symbols resolved via SoftLinking at runtime. Static analysis misses the real dependency chain.

---

## Additional Framework Findings

| Framework | Deps | Key Observation |
|-----------|------|----------------|
| AliroReader | 42 | Links NearField + SEService + CryptoKit + CryptoTokenKit — full NFC/SE hardware access |
| XPCDistributed | 8 | Uses libswiftDistributed — novel IPC serialization surface |
| BluetoothFirmware | 1 | Only libSystem — firmware blob container, likely uses raw mach ports |
| AppleGPIOUser | ~5 | Direct GPIO from userspace via IOKit — extremely privileged |
| CoreIDVShared | 46 | Links NearField + SEService + Vision + LocalAuth — full ID verification pipeline to hardware |

---

## Cross-Group Isolation

Centauri and Security/Crypto stacks have **zero cross-dependencies**. They are fully isolated trust domains. This is good design — compromising one doesn't transitively affect the other.

The Intelligence stack, however, bridges nearly every trust domain: PII storage, SEP, kernel, network, and even untrusted web content (via WebKit).

## Attack Surface Priority (Updated)

Based on dependency analysis, recommended deep-dive order:

1. **ModelCatalog / TokenGenerationCore** — 12+ and 8+ dependents respectively. Single point of failure for all on-device AI.
2. **GenerativePartnerServiceUI** — WebKit loop creates untrusted→trusted→untrusted chain.
3. **PriMLETL** — Bridges PII, SEP, and network in a single framework.
4. **CentauriDiagnostic** — Production debug interface with direct IOKit.
5. **SwiftTLS (feature-flagged)** — Runtime-toggleable TLS behavior.
6. **InternalSwiftProtobuf** — 9 dependents, deserialization bugs affect wide surface.
7. **TextUnderstandingRuntime** — 67 deps, 4 PII sources, feeds into ML inference.

## Artifacts

- `artifacts/frameworks/intelligence_deps.json` — per-framework Intelligence dependency lists with trust boundary classifications
- `artifacts/frameworks/centauri_security_deps.json` — Centauri and Security/Crypto dependency analysis
- `artifacts/frameworks/dependency_graph_stats.json` — system-wide fan-in/fan-out statistics
