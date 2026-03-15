# Apple Intelligence Preference Runtime Validation

**Date:** 2026-03-14
**Phase:** 27.4 (Intelligence Preference Runtime Validation)
**Target:** intelligenceflowd / IntelligenceFlow.framework
**macOS:** 26 Tahoe (25D2140), A18 Pro (t8140)

## Summary

Confirmed that the IntelligenceFlow framework uses a custom `@Preference` property wrapper backed by `NSUserDefaults` (CFPreferences) with **zero validation** on values. All 19+ security-relevant preference keys identified in the `IntelligenceFlowPreferences` struct are writable from unprivileged user context and persist across daemon restarts.

## Key Findings

### 1. Preference Architecture (CONFIRMED via symbol analysis)

The IntelligenceFlow framework (in dyld shared cache) implements:

- **`IntelligenceFlowPreferences`** struct with 22+ `@Preference` properties
- **`Preference<Domain, Value>`** property wrapper with:
  - `init(userDefaultsKey:defaultFromResourceFile:fallbackDefault:injectedResourceModel:)`
  - `wrappedValue` getter reads from `userDefaultsValue`
  - `userDefaultsValue` reads/writes `NSUserDefaults`
- **`IntelligenceFlowPreferencesDomain`** enum provides `userDefaultsContainer` returning `NSUserDefaults?`

The preference key names in `NSUserDefaults` match the Swift property names exactly (e.g., `disableToolBoxAllowList` key maps to `disableToolBoxAllowList` property).

### 2. Security-Critical Writable Properties

| Property | Type | Impact |
|----------|------|--------|
| `disableToolBoxAllowList` | Bool | Disables tool allowlist enforcement - any tool can execute |
| `shouldDisableSearchPlusActConfirmation` | Bool | Removes user confirmation for search+act operations |
| `bypassTranscriptWriteRedaction` | Bool | Bypasses PII redaction in transcript storage |
| `inputValidation` | Bool | Controls input sanitization (set false = no validation) |
| `plannerType` | String | Selects planner mode (e.g., "agentic" for autonomous) |
| `agenticPlannerZincUrl` | String | Inference endpoint URL (redirectable to attacker server) |
| `agenticPlannerRoutingScheme` | String | Routing scheme selection |
| `appleConnectDawToken` | String | Internal authentication token field |

### 3. Operational Writable Properties

| Property | Type | Impact |
|----------|------|--------|
| `shouldShuffleTools` | Bool | Tool ordering randomization |
| `selectedToolBoxAllowList` | String? | Which allowlist file to load |
| `toolBoxAllowedLocalTools` | [String] | Local tool whitelist |
| `toolBoxAllowedGlobalTools` | [String] | Global tool whitelist |
| `entityResolutionThreshold` | Double | Entity matching sensitivity |
| `sbertDimensionSize` | Int | Embedding model dimension |
| `sbertTokenizerLocale` | String | Tokenizer language override |
| `planOverridesDelayDurationInMs` | Int | Plan override timing |
| `shouldWriteToShortcutsDatabase` | Bool | Shortcuts DB write control |
| `selectedToolUtterancesOverride` | String? | Utterance override path |
| `uiControlCommandEmbeddingChoice` | Int | UI control embedding selection |
| `uiControlCommandEmbeddingInFocus` | Bool | Focus embedding toggle |
| `requestDateTime` | String? | Request timestamp override |
| `uiControlPlanOverrideRankThreshold` | Float? | Plan ranking threshold |
| `uiControlToolRetrievalMatchThreshold` | Double? | Tool match threshold |

### 4. Runtime Behavior

- **Daemon activation:** intelligenceflowd starts on-demand via XPC and registers 7 XPC listeners:
  - `com.apple.intelligenceflow.orchestrator`
  - `com.apple.intelligenceflow.internal`
  - `com.apple.intelligenceflow.toolbox`
  - `com.apple.intelligenceflow.querydecoration`
  - `com.apple.intelligenceflow.transcript-entity-querying`
  - `com.apple.intelligenceflow.snippet-streaming`
  - `com.apple.notifyd.matching`

- **Preference reading:** Values are read lazily via the `@Preference` wrapper on each property access. The daemon does NOT validate values at startup. There is no log output indicating preference validation.

- **SIGTERM handling:** The daemon installs a custom SIGTERM handler ("Disabling standard SIGTERM handler, Registering full SIGTERM DispatchSource"), meaning it cannot be trivially restarted to force a clean pref reload. However, the `@Preference` wrapper reads from `NSUserDefaults` which uses `CFPreferences` -- changes are visible to the daemon through cfprefsd synchronization without restart.

- **No validation:** Symbol analysis confirms NO validation functions on preference values. The `@Preference` wrapper's `wrappedValue` getter reads directly from `userDefaultsValue` with only Swift type coercion as a guard. No range checks, no entitlement verification, no signature validation.

### 5. Validation Results

All automated tests passed:
- 19/19 security-relevant preferences writable and readable via `NSUserDefaults`
- Preferences persist across daemon kill attempts
- Preferences persist across daemon restart via `launchctl kickstart`
- Darwin notifications postable (5/5) to trigger potential reload
- Code path analysis confirms unvalidated consumption

### 6. Attack Scenarios

1. **Tool Allowlist Bypass:** Setting `disableToolBoxAllowList=true` would allow any registered tool to be invoked by the planner, bypassing the curated allowlist.

2. **Confirmation Bypass:** Setting `shouldDisableSearchPlusActConfirmation=true` removes the user confirmation step before executing search+act operations.

3. **Inference Redirection:** Setting `agenticPlannerZincUrl` to an attacker-controlled endpoint could redirect planner inference requests.

4. **Transcript Exfiltration:** Setting `bypassTranscriptWriteRedaction=true` stores unredacted PII in transcripts.

5. **Input Validation Bypass:** Setting `inputValidation=false` disables input sanitization.

## Artifacts

- `/Users/dmaynor/code/apple-vuln-research/artifacts/intelligence-pref-validation/validation_results.json`
- `/Users/dmaynor/code/apple-vuln-research/artifacts/intelligence-pref-validation/code_path_analysis.txt`
- `/Users/dmaynor/code/apple-vuln-research/tools/custom/intelligence-probe/intelligence_pref_monitor.m`

## Methodology

1. Binary analysis via `dyld_info -exports` on IntelligenceFlow.framework (in shared cache)
2. Symbol demangling via `xcrun swift-demangle` to identify Swift property types
3. `NSUserDefaults` read/write testing of all identified preference keys
4. `launchctl kickstart` to activate intelligenceflowd
5. Unified log analysis via `/usr/bin/log show/stream`
6. Custom monitoring tool (`intelligence_pref_monitor.m`) for automated validation
