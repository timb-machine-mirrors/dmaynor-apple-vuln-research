# Apple Intelligence Tool-Calling Framework Analysis

**Date:** 2026-03-12
**Target:** MacBook Neo (A18 Pro / t8140), macOS 26 Tahoe (25D2140)
**Build:** IntelligenceFlow-3505.5.1, ToolKit framework

## Executive Summary

Apple Intelligence uses a multi-layered tool-calling architecture where `intelligenceflowd` orchestrates LLM-driven planning, `linkd` manages the tool/intent registry, and `siriactionsd` executes shortcuts. The architecture has several security-relevant design decisions:

1. **Tool AllowList is configurable and bypassable** via preferences (`disableToolBoxAllowList`, `selectedToolBoxAllowList`)
2. **Third-party app intents run as extensions** hosted by privileged system daemons with `com.apple.private.appintents.extension-host`
3. **Confirmation flow exists but has a disable preference** (`shouldDisableSearchPlusActConfirmation`)
4. **Safety inference is a separate sandboxed extension** with access to GPU/ANE
5. **intelligenceflowd has extraordinary entitlement breadth** - TCC override for nearly all services

## Architecture Overview

### Framework Hierarchy

```
User Input (Siri / Type to Siri / Spotlight)
    |
    v
intelligenceflowd (IntelligenceFlowRuntime)
    |-- IntelligenceFlow.framework (core session/config)
    |-- IntelligenceFlowPlannerSupport.framework (plan generation)
    |-- ToolKit.framework (tool definitions, execution pool)
    |-- GenerativeAssistantActions.framework (GA-specific actions)
    |
    v
Plan Generation (PlannerType: standard | cdm | agenticPlanner | testing | dummy)
    |
    v
Tool Selection & Retrieval (ToolboxClient -> linkd registry)
    |
    v
Action Execution (ToolExecutorPool -> ToolExecutionSession)
    |-- Direct execution (system tools)
    |-- AppIntents extension dispatch (via linkd/siriactionsd)
    |-- Shortcut execution (via siriactionsd)
    |
    v
Response Generation
```

### Key Daemons and Roles

| Daemon | Role | Sandbox | Key Entitlements |
|--------|------|---------|-----------------|
| `intelligenceflowd` | Orchestrator, planner, tool dispatch | Yes (deny default) | ANE access, GPU, TCC override (ALL read), appintents.extension-host, network client, contacts, photos, mail, homekit |
| `linkd` | Tool/intent registry, extension host | Yes (deny default) | appintents.extension-host, TCC (AppleEvents, Desktop/Documents/Downloads), launchapplications |
| `siriactionsd` | Shortcut/action execution | Yes (deny default) | appintents.extension-host, appintents.update-app-shortcut-apps |
| `generativeexperiencesd` | Generative model orchestration, safety | Yes (deny default) | Model catalog access, intelligence platform |

### Key Frameworks

| Framework | Function |
|-----------|----------|
| `ToolKit.framework` | Core tool definitions (ToolDefinition, ToolInvocation, ToolExecutorPool, AssistantSchemaProvider) |
| `IntelligenceFlow.framework` | Session management, planner config, toolbox allow/deny lists, action outcomes |
| `IntelligenceFlowRuntime.framework` | Runtime hosting for intelligenceflowd: ToolboxManager, ConfirmResolution, ExecuteResolution |
| `IntelligenceFlowPlannerSupport.framework` | Plan generation, ToolboxPlanGenerationDelegate, transcript conversion |
| `IntelligenceFlowAppIntentsPreviewToolSupport.framework` | Preview/testing of tool invocations |
| `GenerativeAssistantActions.framework` | Generative assistant specific use cases and progress tracking |
| `AppIntentsServices.framework` | Remote intent dispatch, PerformAppIntentDelegate, confirmation protocol |
| `_AppIntentsServices_ToolKit.framework` | Bridge: AppIntentRegistry supports checks for ToolKit compatibility |
| `GenerativeExperiencesRuntime.framework` | Safety inference provider, regulatory domain management |

## Tool Definition Structure (ToolKit.ToolDefinition)

From demangled symbols, the `ToolDefinition` init has these security-relevant fields:

```
ToolDefinition.init(
    id: String,
    name: String,
    toolType: ToolTypeDefinition,
    parameters: [ParameterDefinition],
    hiddenParameters: [ParameterDefinition],     // <-- hidden from user/LLM?
    outputType: TypeInstance,
    outputResultName: String?,
    sourceContainer: ContainerDefinition,         // <-- which app/bundle owns it
    attributionContainer: ContainerDefinition?,   // <-- attribution display
    description: ToolDescription,
    customIcon: ToolIcon?,
    categories: [ToolCategory],
    searchKeywords: [String],
    deprecationDefinition: ToolDeprecationDefinition?,
    requirements: [RuntimeRequirement],           // <-- runtime conditions
    flags: ToolFlag,
    systemProtocols: [SystemToolProtocol],        // <-- system-level protocols
    authenticationPolicy: ToolAuthenticationPolicy, // <-- auth requirements
    sourceActionProvider: String?,
    visibilityFlags: ToolVisibilityFlag,          // <-- who can see/invoke
    backingLinkActionIdentifiers: [String],
    overriddenSampleInvocations: [SampleInvocationDefinition]?
)
```

### ToolAuthenticationPolicy Enum
- `.none` - No authentication required
- `.requiresAuthenticationOnOrigin` - Requires auth on the device
- `.requiresAuthenticationOnOriginAndRemote` - Requires auth on device AND remote
- `.undefined` - Undefined policy

### ToolVisibilityFlag (OptionSet)
- `.shortcuts` - Visible in Shortcuts
- `.assistant` - Visible to Siri/Apple Intelligence
- `.spotlight` - Visible in Spotlight
- `.approved` - Approved for use
- `.visibleForAssistant` - Explicitly visible for assistant
- `.visibleForShortcuts` - Explicitly visible for shortcuts

### ToolEffect Enum
- `.query` - Read-only data retrieval
- `.action` - Mutating action (creates/modifies/deletes)

## Trust Boundaries and Security Controls

### 1. ToolBox AllowList System

The `IntelligenceFlow.IntelligenceFlowPreferences` struct contains:

```
disableToolBoxAllowList: Bool              // Can disable the entire allowlist!
selectedToolBoxAllowList: String?          // Which allowlist to use
toolBoxAllowedLocalTools: [String]         // Local tool IDs allowed
toolBoxAllowedGlobalTools: [String]        // Global tool IDs allowed
shouldShuffleTools: Bool                   // Randomize tool presentation
```

**Security concern:** `disableToolBoxAllowList` preference can bypass the tool filtering. If this preference domain (`com.apple.intelligenceflow`) is writable by an attacker with the right sandbox extensions, it could enable access to all tools.

The ToolboxClient has an `enableAllowList` parameter:
```swift
ToolboxClient.metadata(plannerType: PlannerType, enableAllowList: Bool) -> ToolboxIndexedTools
```

### 2. Confirmation Flow

Actions go through a multi-stage confirmation:
- `ActionOutcome.actionConfirmation(ActionConfirmation)` - Confirm the action
- `ActionOutcome.parameterConfirmation(ParameterConfirmation)` - Confirm parameters
- `ActionOutcome.actionRequirement(ActionRequirement)` - Check requirements

`AppRequirement` enum includes:
- `.signInRequired`
- `.accountSetupRequired`
- `.userConfirmationRequired`

**Security concern:** `shouldDisableSearchPlusActConfirmation` preference can disable confirmation for search+act flows.

`RecommendedAction` enum in IntelligenceFlowRuntime:
- `.confirm(ConfirmResolution)` - Needs user confirmation
- `.execute(ExecuteResolution)` - Ready to execute
- `.disambiguate(DisambiguateResolution)` - Needs disambiguation
- `.noValidCandidates(NoValidCandidates)` - No valid options

`ConfirmationPromptResult`:
- `.confirmed` - User approved
- `.rejected` - User denied
- `.abandoned` - User left

### 3. Planner Types

`SessionConfiguration.PlannerType` enum:
- `.standard` - Normal planning
- `.cdm` - CDM (Conversational Dialog Manager?)
- `.agenticPlanner` - Agentic multi-step planning
- `.testing` - Test mode
- `.dummy` - Dummy/no-op

**Security concern:** The `agenticPlanner` type likely allows multi-step autonomous tool calling, which expands the attack surface for prompt injection.

### 4. Safety Inference

`GenerativeExperiencesSafetyInferenceProvider` exists in GenerativeExperiencesRuntime. It has a dedicated sandbox profile (`safety-inference-extension-macos.sb`) with:
- Access to `RegionalSafetyAnalysis` model data
- ANE and GPU access for on-device inference
- Access to `com.apple.MobileAsset.CN_GuardrailFramework`

The safety model runs as a sandboxed extension separate from the main flow.

### 5. Tool Retrieval and Denylist

`IntelligenceFlow.IntelligenceEngineAsset` includes:
- `.toolRetrieval` - The tool retrieval model/asset
- `.toolRetrievalDenylist` - A denylist for tool retrieval

Tool retrieval has a match threshold: `uiControlToolRetrievalMatchThreshold: Double?`

### 6. Transcript Redaction

`bypassTranscriptWriteRedaction: Bool` - Can bypass redaction when writing transcripts. This is a preference that controls whether PII/sensitive data is redacted from stored transcripts.

## Third-Party Tool Integration Path

### Discovery Flow
1. Third-party apps declare `AppIntent` types in their app/extension bundles
2. `linkd` watches for app install/update via LaunchServices notifications
3. `linkd` maintains a registry of available intents (`com.apple.linkd.registry`)
4. `_AppIntentsServices_ToolKit` bridges AppIntent representations to ToolKit ToolDefinitions
5. Tools are indexed in the ToolKit database with visibility flags

### Execution Flow
1. intelligenceflowd receives user query
2. Planner generates a plan selecting tools (via ToolboxClient.query)
3. Tool invocation is created (`ToolInvocation` with `toolIdentifier`)
4. For system tools: direct execution via `ToolExecutorPool`
5. For third-party intents:
   - `linkd` hosts the app extension via `com.apple.private.appintents.extension-host`
   - Extension runs in `com.apple.extensionkitservice` sandbox
   - `AppIntentsServices.RemoteAppIntentDispatching` handles XPC dispatch
   - `PerformAppIntentDelegate` protocol handles confirmation/disambiguation
6. Results flow back through the transcript

### Extension Hosting Security
Both `intelligenceflowd`, `linkd`, and `siriactionsd` have `com.apple.private.appintents.extension-host`, meaning all three can host app intent extensions. The extensions run in:
- `com.apple.extensionkitservice` sandbox (deny default, read-only filesystem)
- `com.apple.pluginkit.plugin-service` Mach extension class

## Sandbox Analysis

### intelligenceflowd Sandbox (Key Points)
- `(deny default)` with `(deny dynamic-code-generation)`
- ANE and GPU access (AGXDeviceUserClient, H11ANEIn)
- Full network outbound (`remote tcp`)
- Reads `com.apple.siri.generativeassistantsettings` (ChatGPT settings)
- Access to `com.apple.intelligenceflow.context`, `.uiContext`, `.querydecoration` XPC services
- Can issue sandbox extensions (`com.apple.app-sandbox.read`)
- Contacts access imported
- Read/write to `~/Library/IntelligenceFlow`, `~/Library/Shortcuts`

### intelligenceflowd Entitlements (Key Highlights)
- `com.apple.private.tcc.manager.access.read` with `kTCCServiceAll` - **Can read ALL TCC decisions**
- `com.apple.private.tcc.allow.overridable` - Can override TCC for AddressBook, Calendar, Photos, Camera, Microphone, etc.
- `com.apple.private.appintents.extension-host` - Hosts app extensions
- `com.apple.intents.extension.discovery` - Discovers intent extensions
- `com.apple.private.contacts`, `com.apple.private.email`, `com.apple.private.homekit`
- `com.apple.shortcuts.variable-injection` - **Can inject variables into shortcuts**
- `com.apple.modelcatalog.full-access` - Full model catalog access
- `com.apple.Pasteboard.background-access` - Background pasteboard read
- Network access, Bluetooth system access
- `com.apple.aned.private.ANEAccess.allow` - ANE access
- `com.apple.linkd.transcript.privileged` - Privileged transcript access

## Potential Attack Vectors

### 1. Prompt/Tool Injection via Third-Party Content
If attacker-controlled text is processed by the planner (e.g., email content, web content, message content), the LLM could be manipulated into selecting and invoking tools with attacker-chosen parameters.

**intelligenceflowd reads from:**
- Contacts, Calendar, Photos, Mail, Reminders
- Spotlight search results
- On-screen content (`OnScreenContentSources`)
- Pasteboard (background access)

### 2. AllowList Bypass via Preferences
The `disableToolBoxAllowList` preference in `com.apple.intelligenceflow` domain could be set by:
- A process with `user-preference-write` for that domain
- intelligenceflowd's own sandbox allows write to this domain

### 3. Confirmation Bypass
`shouldDisableSearchPlusActConfirmation` could allow search+act without user approval. Combined with an `agenticPlanner` session, multi-step actions could execute without per-step confirmation.

### 4. Extension Escape
Third-party AppIntent extensions are hosted in-process by `linkd`/`intelligenceflowd`/`siriactionsd`. While extensions run sandboxed, the hosting daemons have extensive privileges. A memory corruption bug in extension hosting could escalate to daemon privileges.

### 5. Variable Injection in Shortcuts
`intelligenceflowd` has `com.apple.shortcuts.variable-injection` entitlement, meaning it can inject variables into shortcut execution. If the injected values come from LLM output (which could be influenced by attacker content), this creates a data-flow injection path.

### 6. TCC Override Breadth
intelligenceflowd can read ALL TCC decisions and override TCC for a wide range of services. If a tool invocation can be manipulated, it could access data that the user has not explicitly consented to share with Apple Intelligence.

### 7. Transcript Data Exposure
The `bypassTranscriptWriteRedaction` preference controls whether sensitive data is redacted. If bypassed, full user data flows through transcripts stored in Biome data streams.

## Key Files

- `/System/Library/PrivateFrameworks/IntelligenceFlowRuntime.framework/Versions/A/intelligenceflowd`
- `/System/Library/PrivateFrameworks/ToolKit.framework/ToolKit`
- `/System/Library/PrivateFrameworks/IntelligenceFlow.framework/IntelligenceFlow`
- `/System/Library/PrivateFrameworks/IntelligenceFlowPlannerSupport.framework/IntelligenceFlowPlannerSupport`
- `/System/Library/PrivateFrameworks/GenerativeAssistantActions.framework/GenerativeAssistantActions`
- `/System/Library/PrivateFrameworks/AppIntentsServices.framework/AppIntentsServices`
- `/System/Library/PrivateFrameworks/_AppIntentsServices_ToolKit.framework/_AppIntentsServices_ToolKit`
- `/System/Library/PrivateFrameworks/GenerativeExperiencesRuntime.framework/Versions/A/generativeexperiencesd`
- `/usr/libexec/linkd`
- `/System/Library/PrivateFrameworks/VoiceShortcuts.framework/Versions/A/Support/siriactionsd`
- `/System/Library/Sandbox/Profiles/com.apple.intelligenceflow.intelligenceflowd.sb`
- `/System/Library/Sandbox/Profiles/com.apple.linkd.sb`
- `/System/Library/Sandbox/Profiles/com.apple.siriactionsd.sb`
- `/System/Library/Sandbox/Profiles/com.apple.extensionkitservice.sb`
- `/System/Library/Sandbox/Profiles/safety-inference-extension-macos.sb`
- `/System/Library/Sandbox/Profiles/com.apple.GenerativeFunctions.generativeexperiencesd.sb`
