# Apple Intelligence Data Flow: User Input to LLM Inference

**Date:** 2026-03-12
**Target:** MacBook Neo (Mac17,5) -- Apple A18 Pro (t8140), macOS 26 Tahoe (25D2140)
**Classification:** Trust boundary analysis with serialization and interception points

## Executive Summary

Apple Intelligence processes user queries through a 7-stage pipeline spanning 5+ processes, 4 trust boundary crossings, and 3 serialization format transitions. The pipeline uses Mach IPC (XPC) between all components. Key findings: intelligenceflowd has extraordinarily broad entitlements (ANE access, Pasteboard background access, Spotlight unsandboxed access, HealthKit, HomeKit, contacts, calendar, photos, location, mail, payments), the context gathering phase reads 15+ Biome streams and on-screen UI text, and the planner uses protobuf-serialized transcripts internally. The safety inference provider runs as a separate ExtensionKit extension hosted by modelmanagerd.

---

## Complete Data Flow Diagram

```
User Input (voice/text)
    |
    v
[1] Siri.app / Type to Siri UI
    | (in-process framework call)
    v
[2] assistantd (LaunchAgent)
    | --- Mach IPC (XPC) ---> com.apple.intelligenceflow.orchestrator
    v
[3] intelligenceflowd (LaunchAgent)
    |
    |--- Mach IPC ---> com.apple.intelligenceflow.context ---> [4] intelligencecontextd
    |                   com.apple.intelligenceflow.uiContext        (context gathering)
    |<-- context response (StructuredContext + RetrievedContext) ---|
    |
    |--- Mach IPC ---> com.apple.intelligenceflow.querydecoration (self, decorates query)
    |
    |--- [Planner: StandardPlanner or AgenticPlanner] (in-process)
    |    Uses IntelligenceFlowPlannerRuntime + IntelligenceFlowPlannerSupport
    |    Protobuf-serialized session transcripts
    |
    |--- Mach IPC ---> com.apple.modelmanager ---> [5] modelmanagerd (LaunchDaemon)
    |                                                   |
    |                                                   |--- ExtensionKit host --->
    |                                                   |    [6] HostInferenceProviderService.appex
    |                                                   |    (token generation, ANE/GPU execution)
    |                                                   |
    |                                                   |--- ExtensionKit host --->
    |                                                   |    [7] GenerativeExperiencesSafetyInferenceProvider.appex
    |                                                   |    (safety/guardrail classification)
    |                                                   |
    |<-- streaming token response (XPC) ---------------|
    |
    |--- com.apple.intelligenceflow.snippet-streaming ---> assistantd ---> UI
    v
Response displayed to user
```

---

## Stage 1: User Input Entry (Siri.app / Type to Siri)

**Process:** Siri.app (GUI) calls into AssistantServices.framework
**Binary:** `/System/Library/PrivateFrameworks/AssistantServices.framework/Versions/A/Support/assistantd`

### Key Components
- `ADSessionManager` manages Siri sessions and orchestration mode selection
- `orchestrationMode` determines routing: legacy Siri vs Apple Intelligence pipeline
- Orchestration mode selection logged via AIR (Apple Intelligence Reporting) events

### Orchestration Mode Decision
assistantd evaluates device capabilities at startup:
- `siriFullUODSupported` (full understanding on device)
- `siriHybridUODSupported` (hybrid on-device/server)
- `siriSAESupported` (System Assistant Experience)
- Emits: `orchestrationModeDesired` vs `orchestrationModeChosen` (may differ based on availability)

### Trust Boundary: User -> assistantd
- **IPC:** In-process (Siri.app loads AssistantServices.framework, which communicates to assistantd LaunchAgent)
- **Authentication:** User session scope (LaunchAgent per-user)
- **Data format:** Objective-C/Swift method calls, NSString-based query text

---

## Stage 2: assistantd -> intelligenceflowd Handoff

**Trust Boundary Crossing #1**

### Source: assistantd
**Entitlements (Intelligence-relevant):**
- `com.apple.intelligenceflow.orchestrator` -- connect to orchestrator service
- `com.apple.intelligenceflow.orchestrator.features` -- feature flag access
- `com.apple.intelligenceflow.context` -- connect to context service
- `com.apple.intelligenceflow.querydecoration` -- connect to query decoration
- `com.apple.intelligenceflow.transcript-entity-querying` -- transcript entity queries
- `com.apple.intelligenceflow.transcript-entity-querying.query-all-groups`
- `com.apple.intelligenceflow.uiContext` -- UI context access
- `com.apple.intelligenceplatform.EntityResolution`
- `com.apple.intelligenceplatform.Knosis` -- knowledge graph
- `com.apple.intelligenceplatform.View`
- `com.apple.generativeexperiences.availability.internal`
- `com.apple.generativeexperiences.availabilityService`

### Destination: intelligenceflowd
**Mach services registered:**
| Service Name | Purpose |
|---|---|
| `com.apple.intelligenceflow.orchestrator` | Main orchestration entry point |
| `com.apple.intelligenceflow.querydecoration` | Query decoration/enrichment |
| `com.apple.intelligenceflow.snippet-streaming` | Response snippet streaming back |
| `com.apple.intelligenceflow.toolbox` | Tool/action management |
| `com.apple.intelligenceflow.internal` | Internal diagnostics |

**IPC Mechanism:** Mach port / XPC
**Serialization:** XPC dictionary (Swift Codable over XPC)
**Authentication:** Entitlement-gated (`com.apple.intelligenceflow.orchestrator` required)

### Interception Point Analysis
- XPC messages between assistantd and intelligenceflowd carry the raw user query
- No encryption at IPC layer (relies on process isolation + entitlement checks)
- A process with `com.apple.intelligenceflow.orchestrator` entitlement can connect directly

---

## Stage 3: Context Gathering (intelligencecontextd)

**Trust Boundary Crossing #2**

### Source: intelligenceflowd
Connects to context services via Mach IPC.

### Destination: intelligencecontextd
**Binary:** `/System/Library/PrivateFrameworks/IntelligenceFlowContextRuntime.framework/Versions/A/intelligencecontextd`
**Sandbox:** `/System/Library/Sandbox/Profiles/com.apple.intelligenceflow.intelligencecontextd.sb`

**Mach services registered:**
| Service Name | Purpose |
|---|---|
| `com.apple.intelligenceflow.context` | Primary context retrieval |
| `com.apple.intelligenceflow.contextIntelligence` | Intelligence-specific context |
| `com.apple.intelligenceflow.uiContext` | On-screen UI context |
| `com.apple.uiintelligencesupport.agent` | UI intelligence support (non-launching) |

### Context Types Collected (from IntelligenceFlowShared.ContextType)
| Context Type | Data Source | Sensitivity |
|---|---|---|
| `appInFocusBundleId` | FrontBoard | Low |
| `calendarEvents` | Calendar.framework | High |
| `currentLocation` | CoreLocation | High |
| `motionState` | CoreMotion | Medium |
| `pointOfInterest` | CoreLocation | Medium |
| `recentTranscript` | Previous conversation | High |
| `semanticLocation` | CoreLocation | High |
| `onScreenApp` | Accessibility/FrontBoard | Medium |
| `onScreenPerson` | Screen capture + ML | High |
| `onScreenUIText` | Screen capture + Accessibility | High |
| `onScreenDateTime` | Screen content analysis | Low |
| `onScreenHome` | HomeKit state | Medium |
| `onScreenContentUriLink` | Screen content | Medium |
| `onScreenContentAppEntity` | Screen content | Medium |
| `onScreenContentPhoneNumber` | Screen content | High |
| `onScreenContentEmailAddress` | Screen content | High |
| `onScreenContentPostalAddress` | Screen content | High |
| `onScreenContentDocumentImage` | Screen capture | High |
| `onScreenNotification` | NotificationCenter | High |
| `nowPlayingMediaItem` | MediaRemote | Low |
| `nowPlayingPlaybackState` | MediaRemote | Low |
| `hasFocusedOnScreenImage` | Screen capture | Medium |
| `hasFocusedOnScreenDocument` | Screen capture | High |
| `liveCall` | CallKit | High |
| `intelligenceCommand` | Internal routing | Low |
| `siriRequestContext` | Siri session data | Medium |
| `bluetoothDeviceContext` | CoreBluetooth | Low |
| `conversationalAlarm` | Clock/Alarms | Low |
| `conversationalTimer` | Clock/Timers | Low |
| `conversationalPeople` | Contacts | High |
| `conversationalPlaces` | Maps/Location | Medium |
| `conversationalReminder` | Reminders | Medium |
| `conversationalCalendarEvent` | Calendar | High |

### Biome Streams Read (from entitlements)
intelligencecontextd reads these Biome data streams:
- `Location.PointOfInterest.Category`
- `Motion.ObservedBehavior`
- `App.InFocus`
- `Motion.TripSegment`
- `Media.NowPlaying`
- `Device.Wireless.Bluetooth`
- `POICategory`
- `NowPlaying`
- `Workout`
- `Location.HashedCoordinates`
- `Motion.Activity`
- `Location.Semantic`
- `Notification.Usage`
- `Siri.Orchestration.RequestContext`
- `Siri.ContextRefreshTriggers`

Writes to: `GenerativeModels.GenerativeFunctions.Instrumentation`

### Key Entitlements (Security-Relevant)
- `com.apple.private.screencapturekit.noprompt` -- **Silent screen capture without user prompt**
- `com.apple.private.contacts` -- Full contacts access
- `com.apple.private.calendar.allow-suggestions` -- Calendar access
- `com.apple.private.contextkit.request-external-content` -- External content requests
- `com.apple.intelligenceplatform.knosis.indexes.read-only` -- Knowledge graph indexes:
  - `liveGlobalKnowledgeIndex`
  - `staticGlobalKnowledgeIndex`
  - `stableGraphIndex`
  - `eventGraphIndex`
  - `ontologyIndex`
- `com.apple.shortcuts.variable-injection` -- Shortcuts variable injection
- `com.apple.shortcuts.stepwise-execution` -- Shortcuts execution
- `com.apple.siri.VoiceShortcuts.xpc`
- `com.apple.modelmanager.inference` -- Can request model inference directly

### Context Retrieval API (from IntelligenceFlowContext framework)
```
ContextRetrieval.retrieveContextValues(contextTypes:timeoutInSecs:)
ContextRetrieval.refreshAndRetrieve(contextTypes:)
ContextRetrieval.retrieveAndRankContextValues(query:)
ContextRetrieval.onScreenTextDocuments(from:requestParameters:)
ContextRetrieval.dumpUIContextFromCache()
```

**Serialization:** Swift Codable structs over XPC (StructuredContext, RetrievedContext types)
**Interception Point:** Context data includes screen text, contacts, calendar, location -- extremely sensitive aggregate

---

## Stage 4: Query Decoration

**In-process within intelligenceflowd** (though exposed as Mach service for external callers)

### Pipeline Stages (from FeatureFlag analysis)
The query decoration pipeline has these feature-flagged stages:
1. `queryDecorationRanker` -- Ranks decoration candidates
2. `queryDecorationAppPreLaunch` -- Pre-launch app context attachment
3. `queryDecorationBackgroundHydration` -- Background data hydration
4. `queryDecorationBackgroundToolRetrieval` -- Background tool discovery
5. `queryDecorationOnScreenContentRetrieval` -- On-screen content attachment
6. `disableQueryDecorationHydration` -- Kill switch for hydration

### Data Attached to Query
- Retrieved context values (from Stage 3)
- Span-matched entities (NLP entity extraction from query text)
- Retrieved tools (available actions/app intents)
- App entities from foreground app
- On-screen content entities

### Entity Grounding
`contextualEntityGrounding` resolves ambiguous references ("this", "that photo", etc.) against:
- On-screen content
- Recent conversation transcript
- App entities
- Contacts/calendar matches

**Serialization:** Internal Swift structs; protobuf for planner transcript format

---

## Stage 5: Planner Invocation

**In-process within intelligenceflowd**

### Planner Types
Two planner implementations found in IntelligenceFlowRuntime:

1. **StandardPlanner** (`StandardPlannerC`)
   - `makePlan(sessionState:)` -> `[Session.Event]`
   - Standard single-turn query handling

2. **AgenticPlanner** (`AgenticPlannerC`)
   - `makePlan(sessionState:)` -> `[Session.Event]`
   - Multi-step agentic planning with tool routing
   - Takes `router` (PlannerRouting), `services` ([FlowService]), `instrumentationSender`

### Planning Infrastructure
- **TurnManager** -- Manages conversation turns
- **SpeechHandler** -- Handles speech input/output
- **ToolboxManager** -- Maps planner types to toolbox delegates
- **FeedbackLearning** -- Learns from user feedback on actions
- **JointResolver** -- Resolves entities across multiple sources with location signal
- **ResponseGenerationValidator** -- Validates generated responses against rules
- **ResponseGenerationModelCompletion** -- Constructs model completions

### Session Events and Transcripts
The planner operates on `Session.State` and produces `Session.Event` arrays.
Transcript format uses **InternalSwiftProtobuf** (protobuf serialization):
- `TranscriptBidirectionalConvertibleProtocol`
- `TranscriptHandwrittenBidirectionalConvertibleProtocol`
- `ProtoBytesConvertible`

### Feature Flags (Planner-related)
- `ifOrchestration` -- Master Intelligence Flow orchestration
- `planOverrides` -- Plan override support (overrides loaded from `com.apple.MobileAsset.UAF.Sage.IFPlannerOverrides`)
- `plannerSpanMatcher` -- Entity span matching in planner
- `fullPlannerStrongPreheat` -- Pre-warm planner for latency
- `fullPlannerEntityReferencePruning` -- Prune entity references
- `fullPlannerUnredactedLogging` -- **Unredacted logging of planner data (internal/debug)**
- `generativeAssistantRerouting` -- Reroute to generative assistant
- `disableAllActions` -- Kill switch for all actions

---

## Stage 6: Model Inference Request

**Trust Boundary Crossing #3**

### Source: intelligenceflowd
Constructs inference request using:
- **PromptKit** -- Prompt construction framework (`CompletionPrompt`, `ChatMessagesPrompt`)
- **GenerativeModels** -- Model session management (`GenerativeModelSessionConfiguration`)
- **GenerativeFunctionsFoundation** -- Chat/completion language model interfaces
- **TokenGeneration** -- Token generator configuration

### Prompt Construction (from PromptKit)
- `CompletionPrompt` -- Raw text completion prompts
- `ChatMessagesPrompt` -- Structured chat messages (system/user/assistant roles)
- `PromptRequest` -- Compiled prompt request
- Supports `SamplingParameters` for temperature, top-k, etc.
- `PromptVariant` -- Either `.completion(CompletionPrompt)` or `.chat(ChatMessagesPrompt)`

### Model Loading Path
```
GenerativeModels.TokenGenerator
    -> ModelCatalog.ResourceBundleIdentifier (LLMBundle / AssetBackedLLMBundle)
    -> ModelCatalog.catalog (XPC to com.apple.modelcatalog.catalog)
    -> modelmanagerd (XPC to com.apple.modelmanager)
    -> HostInferenceProviderService.appex (ExtensionKit)
```

### Destination: modelmanagerd
**Binary:** `/usr/libexec/modelmanagerd`
**Type:** LaunchDaemon (system-wide, runs as `_modelmanagerd` user)
**Sandbox:** `/System/Library/Sandbox/Profiles/modelmanagerd.sb`

**Mach services:**
| Service Name | Purpose |
|---|---|
| `com.apple.modelmanager` | Primary model management |
| `com.apple.modelmanager.simulator` | Simulator support (feature-flagged) |
| `com.apple.modelmanager.remote` | Remote/virtualized inference (feature-flagged, internal only) |

### ModelManagerServices XPC Protocol
- `ModelXPCRequest` -- Codable enum-based XPC request protocol
- Request types: `fetchModelInstance`, `fetchAssets`, `fetchPolicy`, `cancelRequest`
- `IPCCachedSession` -- Session-based IPC with retry
- `IPCRequestProtocol` -- Base protocol for all XPC requests
- Sessions identified by `UUIDIdentifier<Session>`

**IPC:** Mach port / XPC (Codable serialization over XPC)
**Authentication:** `com.apple.modelmanager.inference` entitlement required
**IOKit Access (modelmanagerd):**
- `H11ANEInDirectPathClient` -- Direct ANE access
- `AGXDeviceUserClient` -- GPU access
- `IOSurfaceRootUserClient` -- Shared memory surfaces
- `AppleVirtIONeuralEngineDeviceUserClient` -- Virtualized ANE

---

## Stage 7: Token Generation and Response

### HostInferenceProviderService.appex
**Binary:** `/System/Library/ExtensionKit/Extensions/HostInferenceProviderService.appex/Contents/MacOS/HostInferenceProviderService`
**Type:** ExtensionKit extension hosted by modelmanagerd

**Interface:**
- `requestOneShot(clientData:configuration:)` -- Single inference request
- `requestStream(clientData:configuration:)` -- Streaming inference request
- `transitionAsset(to:)` -- Model loading/unloading state transitions
- `isVersionSupported(requestVersion:)` -- Version negotiation

**Configuration:** `HostInferenceProviderRequestConfiguration`

### Safety Layer
**GenerativeExperiencesSafetyInferenceProvider.appex**
**Binary:** `/System/Library/ExtensionKit/Extensions/GenerativeExperiencesSafetyInferenceProvider.appex`
**Extension point:** `com.apple.modelmanager.inferenceprovider.safety`

- Separate from main inference provider
- Has its own model catalog access (`com.apple.modelcatalog.full-access`)
- Loads safety models from `com.apple.MobileAsset.UAF.FM.GenerativeModels`
- Reports safety overrides to Biome: `AppleIntelligence.Reporting.SafetyOverrides`
- Also a separate guardrail asset: `com.apple.MobileAsset.CN.Guardrail`

### Response Streaming
- intelligenceflowd exposes `com.apple.intelligenceflow.snippet-streaming` Mach service
- `SnippetStreamingContextProviding` protocol in IntelligenceFlowRuntime
- `ResponseGenerationModelCompletion` handles model output
- `ResponseGenerationEventValidator` validates responses against rules before delivery

### Response Validation
`ResponseGenerationEventValidator` in IntelligenceFlowPlannerRuntime:
- `validation(text:context:)` -> `[ResponseValidationResult]`
- Loads validation rules per locale
- Applied before response reaches user

---

## Trust Boundary Summary

| # | Boundary | Source | Dest | IPC | Serialization | Auth |
|---|---|---|---|---|---|---|
| 1 | User -> Siri | User input | Siri.app/assistantd | In-process | NSString/Swift String | User session |
| 2 | assistantd -> intelligenceflowd | assistantd | intelligenceflowd | Mach/XPC | Swift Codable/XPC | Entitlement: `com.apple.intelligenceflow.orchestrator` |
| 3 | intelligenceflowd -> intelligencecontextd | intelligenceflowd | intelligencecontextd | Mach/XPC | Swift Codable/XPC | Entitlement: `com.apple.intelligenceflow.context` |
| 4 | intelligenceflowd -> modelmanagerd | intelligenceflowd | modelmanagerd | Mach/XPC | Swift Codable/XPC | Entitlement: `com.apple.modelmanager.inference` |
| 5 | modelmanagerd -> InferenceProvider | modelmanagerd | HostInferenceProviderService.appex | ExtensionKit | XPCCodableObject | ExtensionKit hosting |
| 6 | modelmanagerd -> SafetyProvider | modelmanagerd | SafetyInferenceProvider.appex | ExtensionKit | XPCCodableObject | Extension point: `inferenceprovider.safety` |

---

## Attack Surface Analysis

### High-Value Interception Points

1. **assistantd -> intelligenceflowd XPC (Boundary 2)**
   - Raw user query in transit
   - Only entitlement check gates access
   - A process with `com.apple.intelligenceflow.orchestrator` entitlement can inject queries

2. **Context Gathering (Boundary 3)**
   - intelligencecontextd has `com.apple.private.screencapturekit.noprompt` -- silent screen capture
   - Aggregates contacts, calendar, location, on-screen text, notifications
   - Context data flows unencrypted over XPC
   - `com.apple.intelligenceflow.context` entitlement is the only gate

3. **Query Decoration (In-process, intelligenceflowd)**
   - Decorated query contains full user context + available tools
   - `fullPlannerUnredactedLogging` feature flag can enable unredacted logging
   - Plan overrides loaded from MobileAsset (`UAF.Sage.IFPlannerOverrides`) -- asset poisoning vector

4. **Model Inference (Boundary 4)**
   - Prompt (with all context) sent to modelmanagerd
   - modelmanagerd runs as system daemon (not per-user) -- privilege boundary
   - Model assets from MobileAsset framework -- asset integrity critical

5. **Safety Bypass**
   - Safety inference provider is a separate extension -- can be independently targeted
   - Reports to Biome stream `AppleIntelligence.Reporting.SafetyOverrides`
   - Guardrail model loaded as separate asset (`com.apple.MobileAsset.CN.Guardrail`)

### Serialization Format Transitions
1. **User input:** NSString/Swift String (plain text)
2. **XPC transit:** Swift Codable -> XPC dictionary representation
3. **Planner internal:** InternalSwiftProtobuf (binary protobuf)
4. **Model inference:** PromptKit PromptRequest -> TokenGeneration XPCCodableObject
5. **Response streaming:** Token stream over XPC -> snippet assembly

### intelligenceflowd Broad Access (Notable Entitlements)
This daemon has remarkably broad system access:
- `com.apple.aned.private.ANEAccess.allow` -- Direct ANE hardware access
- `com.apple.Pasteboard.background-access` -- Background clipboard reading
- `com.apple.corespotlight.privateindex.unsandboxed` -- Unsandboxed Spotlight
- `com.apple.developer.healthkit` -- HealthKit data
- `com.apple.developer.homekit` + `background-mode` -- HomeKit control
- `com.apple.private.appintents.extension-host` -- Can host AppIntents extensions
- `com.apple.mobilemail.mailservices` -- Mail access
- `com.apple.passd.library` + `com.apple.payment.all-access` -- Wallet/payment access
- `com.apple.mediaanalysisd.client` -- Media analysis
- `com.apple.private.accounts.allaccounts` -- All user accounts
- `com.apple.frontboard.launchapplications` -- Can launch applications
- `com.apple.linkd.transcript.privileged` -- Privileged transcript access
- `com.apple.cards.all-access` -- Cards/contact cards

### Mach Services intelligenceflowd Can Connect To
(from sandbox profile `com.apple.intelligenceflow.intelligenceflowd.sb`):
- `com.apple.appleneuralengine` (ANE)
- `com.apple.modelmanager` (model inference)
- `com.apple.modelcatalog.catalog` (model catalog)
- `com.apple.intelligenceflow.context` (context retrieval)
- `com.apple.intelligenceflow.uiContext` (UI context)
- `com.apple.intelligenceflow.querydecoration` (query decoration)
- `com.apple.intelligenceplatform.View` (knowledge platform)
- `com.apple.generativeexperiences.availabilityService` (availability)
- `com.apple.biome.access.user` / `.system` (Biome data)
- `com.apple.linkd.transcript` / `.registry` (transcript/link)
- `com.apple.searchd` (search)
- `com.apple.spotlight.SearchAgent` / `.IndexAgent` (Spotlight)
- `com.apple.photos.service` (Photos)
- `com.apple.coreduetd.people` (people/contacts)
- `com.apple.remindd` (Reminders)
- `com.apple.routined.registration` / `com.apple.locationd.registration` (location)
- `com.apple.siri.location` (Siri location)
- `com.apple.parsecd` (Parsec)
- `com.apple.managedcorespotlightd` (managed Spotlight)
- `com.apple.TextInput.rdt` (text input)
- GPU/IOKit: AGXDeviceUserClient, IOSurfaceRootUserClient (for direct CoreML inference)

---

## Key Findings for Vulnerability Research

1. **intelligenceflowd is the highest-value target** -- single process with access to nearly all user data, model inference, and response delivery. Compromise = full pipeline control.

2. **No encryption between IPC stages** -- all data flows as XPC dictionaries. Process isolation is the only protection. Any process that can inject itself into the XPC communication path has access to raw user data + context.

3. **Context aggregation is extremely broad** -- screen capture without prompt, contacts, calendar, location, health, home, mail, payments, clipboard. This aggregated context is the most sensitive data in the pipeline.

4. **Plan overrides via MobileAsset** -- `com.apple.MobileAsset.UAF.Sage.IFPlannerOverrides` allows asset-based plan overrides. Asset poisoning could modify planner behavior.

5. **Safety layer is architecturally separate** -- the safety inference provider is a distinct ExtensionKit extension. If modelmanagerd is compromised, safety checks could be bypassed.

6. **Protobuf serialization in planner** -- internal transcript format uses SwiftProtobuf. Deserialization bugs in protobuf handling could affect planner integrity.

7. **modelmanagerd crosses privilege boundary** -- runs as system daemon (`_modelmanagerd` user) with direct ANE/GPU IOKit access. Intelligence queries from per-user agents cross into system context.

8. **Feature flags control security-relevant behavior** -- `fullPlannerUnredactedLogging`, `disableAllActions`, etc. are controlled by Trial/feature flags that could potentially be manipulated.
