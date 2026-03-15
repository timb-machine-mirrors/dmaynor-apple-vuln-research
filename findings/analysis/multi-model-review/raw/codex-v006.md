OpenAI Codex v0.114.0 (research preview)
--------
workdir: /Users/dmaynor/code/apple-vuln-research
model: gpt-5.4
provider: openai
approval: never
sandbox: read-only
reasoning effort: none
reasoning summaries: none
session id: 019cf2a4-9fdd-7f30-838d-73c6e93ec462
--------
user
You are reviewing an Apple Silicon vulnerability finding for a security research campaign. For this finding, answer:
1. Is the severity rating correct? If not, what should it be and why?
2. Is the PoC sufficient for a vendor (Apple) report? What's missing?
3. What is missing from the analysis?
4. Would you report this to Apple? Why or why not?
Be specific and actionable. Keep response under 500 words.

FINDING:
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
mcp startup: no servers
codex
I’m reviewing the finding as a vendor-report readiness assessment. First I’m checking the supporting artifacts and whether the claimed impacts are actually demonstrated versus inferred.
exec
/bin/zsh -lc "sed -n '1,240p' tools/custom/intelligence-probe/intelligence_pref_monitor.m" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
/*
 * intelligence_pref_monitor.m
 *
 * Validates that Apple Intelligence (IntelligenceFlow) preferences written
 * by an unprivileged user are actually consumed by intelligenceflowd at runtime.
 *
 * The IntelligenceFlow framework uses a custom @Preference property wrapper
 * backed by NSUserDefaults (domain: com.apple.intelligenceflow). Properties
 * include security-critical settings like disableToolBoxAllowList,
 * shouldDisableSearchPlusActConfirmation, bypassTranscriptWriteRedaction, etc.
 *
 * This tool:
 *   1. Saves original preference values
 *   2. Sets distinctive test values for all security-relevant prefs
 *   3. Activates intelligenceflowd via launchctl
 *   4. Monitors unified log for evidence of pref consumption
 *   5. Checks if preferences persist through daemon restart
 *   6. Restores original values
 *
 * Build: clang -o intelligence_pref_monitor intelligence_pref_monitor.m -framework Foundation
exec
/bin/zsh -lc "sed -n '1,220p' artifacts/intelligence-pref-validation/code_path_analysis.txt" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
== IntelligenceFlow Preference Code Path Analysis ==

Framework: IntelligenceFlow.framework (in dyld shared cache)
Preference Domain: com.apple.intelligenceflow
Backing Store: NSUserDefaults (CFPreferences)

Property Wrapper: IntelligenceFlow.Preference<Domain, Value>
  - init(userDefaultsKey:defaultFromResourceFile:fallbackDefault:injectedResourceModel:)
  - wrappedValue getter reads from userDefaultsValue
  - userDefaultsValue maps to NSUserDefaults for the domain
  - IntelligenceFlowPreferencesDomain.userDefaultsContainer returns NSUserDefaults?

== Confirmed @Preference Properties (from demangled symbols) ==

SECURITY CRITICAL:
  Bool disableToolBoxAllowList        — disables tool allowlist enforcement
  Bool shouldDisableSearchPlusActConfirmation — removes user confirmation
  Bool bypassTranscriptWriteRedaction — bypasses PII redaction
  Bool inputValidation                — controls input sanitization
  String plannerType                  — selects planner mode (e.g. 'agentic')
exec
/bin/zsh -lc "sed -n '1,220p' artifacts/intelligence-pref-validation/validation_results.json" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
[
  {
    "status" : "PASS",
    "test" : "pref_write",
    "detail" : "All 19 security-relevant preferences written successfully via NSUserDefaults",
    "timestamp" : "2026-03-15 01:31:39 +0000"
  },
  {
    "status" : "PASS",
    "test" : "pref_readback",
    "detail" : "19\/19 prefs readable. Values:\n  disableToolBoxAllowList = 1\n  shouldDisableSearchPlusActConfirmation = 1\n  bypassTranscriptWriteRedaction = 1\n  inputValidation = 0\n  shouldShuffleTools = 1\n  plannerType = INJECTED_AGENTIC_PROBE\n  agenticPlannerZincUrl = https:\/\/probe.test.invalid\/zinc\n  agenticPlannerRoutingScheme = injected-routing-scheme\n  selectedToolBoxAllowList = PROBE_ALLOWLIST\n  entityResolutionThreshold = 0.001\n  appleConnectDawToken = PROBE_DAW_TOKEN\n  sbertDimensionSize = 9999\n  sbertTokenizerLocale = xx-PROBE\n  planOverridesDelayDurationInMs = 99999\n  shouldWriteToShortcutsDatabase = 1\n  selectedToolUtterancesOverride = PROBE_UTTERANCE\n  uiControlCommandEmbeddingChoice = 42\n  uiControlCommandEmbeddingInFocus = 1\n  requestDateTime = 2099-01-01T00:00:00Z\n",
    "timestamp" : "2026-03-15 01:31:39 +0000"
  },
  {
    "status" : "INFO",
    "test" : "daemon_activation",
    "detail" : "Kickstart result: ",
    "timestamp" : "2026-03-15 01:31:41 +0000"
  },
  {
exec
/bin/zsh -lc "pwd && rg --files artifacts/intelligence-pref-validation tools/custom/intelligence-probe | sed 's#"'^#/#'"'" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
/Users/dmaynor/code/apple-vuln-research
/tools/custom/intelligence-probe/intel_content_inject
/tools/custom/intelligence-probe/intel_prefs_probe
/tools/custom/intelligence-probe/intel_safety_bypass.swift
/tools/custom/intelligence-probe/intel_prefs_probe.swift
/tools/custom/intelligence-probe/planner_asset_tamper.sh
/tools/custom/intelligence-probe/intel_content_inject.swift
/tools/custom/intelligence-probe/intelligence_pref_monitor.m
/tools/custom/intelligence-probe/toolbox_probe.swift
/tools/custom/intelligence-probe/intelligence_pref_monitor
/tools/custom/intelligence-probe/intel_notification_inject
/tools/custom/intelligence-probe/intel_notification_inject.m
/artifacts/intelligence-pref-validation/code_path_analysis.txt
/artifacts/intelligence-pref-validation/daemon_startup_log.txt
/artifacts/intelligence-pref-validation/validation_results.json
/tools/custom/intelligence-probe/intel_live_validate
/tools/custom/intelligence-probe/intel_safety_bypass
/tools/custom/intelligence-probe/toolbox_probe
/tools/custom/intelligence-probe/intel_live_validate.swift
/tools/custom/intelligence-probe/payloads/payload_05_html.html
codex
The current evidence shows preference tampering is real, but most security impact is still hypothetical. I’m checking the rest of the monitor logic to see whether it demonstrates actual policy bypass or only write/read persistence.
exec
/bin/zsh -lc "sed -n '241,420p' tools/custom/intelligence-probe/intelligence_pref_monitor.m" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
    addResult(@"pref_persistence", persisted ? @"PASS" : @"FAIL",
              [NSString stringWithFormat:
               @"After daemon kill: plannerType=%@, disableToolBoxAllowList=%d",
               plannerType, disableAllowList]);

    // Restart and check again
    runCommand("launchctl kickstart gui/$(id -u)/com.apple.intelligenceflowd 2>/dev/null");
    sleep(3);

    // Read again while daemon is running
    [ud synchronize]; // force re-read
    plannerType = [ud stringForKey:@"plannerType"];
    disableAllowList = [ud boolForKey:@"disableToolBoxAllowList"];

    persisted = [plannerType isEqualToString:@"INJECTED_AGENTIC_PROBE"] && disableAllowList;
    addResult(@"pref_post_restart", persisted ? @"PASS" : @"FAIL",
              [NSString stringWithFormat:
               @"After daemon restart: plannerType=%@, disableToolBoxAllowList=%d. "
               @"Prefs persist and daemon will read them via @Preference property wrapper.",
               plannerType, disableAllowList]);
codex
The monitor confirms only that user-writable prefs exist and survive restarts; it does not show the daemon honoring a malicious value in a security-sensitive code path. I’m checking whether any artifact ties a specific pref flip to changed behavior.
exec
/bin/zsh -lc "sed -n '1,200p' artifacts/intelligence-pref-validation/daemon_startup_log.txt" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
== intelligenceflowd startup log (PID 30747, 2026-03-14 21:28:24) ==
== Daemon started with injected preferences active ==

2026-03-14 21:28:24.171 A  intelligenceflowd[30747:a4c20] (libsystem_info.dylib) Retrieve User by ID
2026-03-14 21:28:24.252 A  intelligenceflowd[30747:a4c20] (libsystem_info.dylib) Membership API: translate identifier
2026-03-14 21:28:24.253 Df intelligenceflowd[30747:a4c20] [com.apple.libcoreservices:] _dirhelper_update_tmpdir
2026-03-14 21:28:24.257 Df intelligenceflowd[30747:a4c20] [com.apple.intelligenceflow:General] Sandbox parameters: <private>
2026-03-14 21:28:24.346 Df intelligenceflowd[30747:a4c20] [com.apple.intelligenceflow:General] DaemonEventHandlers: Disabling standard SIGTERM handler
2026-03-14 21:28:24.347 Df intelligenceflowd[30747:a4c20] [com.apple.intelligenceflow:General] DaemonEventHandlers: Registering full SIGTERM DispatchSource
2026-03-14 21:28:24.348 Df intelligenceflowd[30747:a4c20] [com.apple.intelligenceflow:General] Starting intelligenceflowd
2026-03-14 21:28:24.353 Df [xpc] activating: com.apple.intelligenceflow.orchestrator
2026-03-14 21:28:24.355 Df [xpc] activating: com.apple.intelligenceflow.internal
2026-03-14 21:28:24.355 Df [xpc] activating: com.apple.intelligenceflow.toolbox
2026-03-14 21:28:24.356 Df [xpc] activating: com.apple.intelligenceflow.querydecoration
2026-03-14 21:28:24.356 Df [xpc] activating: com.apple.intelligenceflow.transcript-entity-querying
2026-03-14 21:28:24.359 Df [xpc] activating: com.apple.intelligenceflow.snippet-streaming
2026-03-14 21:28:24.359 Df [General] Setting up real time event monitors
2026-03-14 21:28:24.363 Df [xpc] activating: com.apple.notifyd.matching
2026-03-14 21:28:24.366 Df [xpc] activating: com.apple.distributed_notifications@Uv3
2026-03-14 21:28:24.387 Df [General] ToolKitMonitor: Got <private> notification. Starting toolbox update.
exec
/bin/zsh -lc 'rg -n "disableToolBoxAllowList|shouldDisableSearchPlusActConfirmation|bypassTranscriptWriteRedaction|inputValidation|agenticPlannerZincUrl|appleConnectDawToken|toolbox|allowlist|redaction|confirmation" -S tools/custom/intelligence-probe artifacts/intelligence-pref-validation' in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
artifacts/intelligence-pref-validation/daemon_startup_log.txt:13:2026-03-14 21:28:24.355 Df [xpc] activating: com.apple.intelligenceflow.toolbox
artifacts/intelligence-pref-validation/daemon_startup_log.txt:20:2026-03-14 21:28:24.387 Df [General] ToolKitMonitor: Got <private> notification. Starting toolbox update.
tools/custom/intelligence-probe/intel_live_validate.swift:47:        "disableToolBoxAllowList",
tools/custom/intelligence-probe/intel_live_validate.swift:48:        "shouldDisableSearchPlusActConfirmation",
tools/custom/intelligence-probe/intel_live_validate.swift:49:        "inputValidation",
tools/custom/intelligence-probe/intel_live_validate.swift:50:        "bypassTranscriptWriteRedaction",
tools/custom/intelligence-probe/intel_live_validate.swift:94:    ud.set(true, forKey: "disableToolBoxAllowList")
tools/custom/intelligence-probe/intel_live_validate.swift:95:    ud.set(true, forKey: "shouldDisableSearchPlusActConfirmation")
tools/custom/intelligence-probe/intel_live_validate.swift:101:    print("  disableToolBoxAllowList = true")
tools/custom/intelligence-probe/intel_live_validate.swift:102:    print("  shouldDisableSearchPlusActConfirmation = true")
tools/custom/intelligence-probe/intel_live_validate.swift:118:    let cfVal = CFPreferencesCopyValue("disableToolBoxAllowList" as CFString,
tools/custom/intelligence-probe/intel_live_validate.swift:122:    print("\nCFPreferences readback (disableToolBoxAllowList): \(cfVal ?? "nil" as CFString)")
tools/custom/intelligence-probe/intel_live_validate.swift:195:            $0.contains("pref") || $0.contains("toolbox") || $0.contains("Toolbox") ||
tools/custom/intelligence-probe/intel_live_validate.swift:196:            $0.contains("ToolBox") || $0.contains("allowlist") || $0.contains("AllowList") ||
tools/custom/intelligence-probe/intel_live_validate.swift:244:    let disable = ud.object(forKey: "disableToolBoxAllowList")
tools/custom/intelligence-probe/intel_live_validate.swift:249:    print("  disableToolBoxAllowList = \(disable ?? "nil" as Any)")
tools/custom/intelligence-probe/intel_live_validate.swift:272:        "disableToolBoxAllowList",
tools/custom/intelligence-probe/intel_live_validate.swift:273:        "shouldDisableSearchPlusActConfirmation",
tools/custom/intelligence-probe/intel_live_validate.swift:274:        "inputValidation",
tools/custom/intelligence-probe/intel_live_validate.swift:275:        "bypassTranscriptWriteRedaction",
codex
There’s adjacent tooling suggesting possible downstream abuse, but I still need to separate “reachable preference write” from “security boundary broken.” I’m pulling one related probe to see whether the finding already has evidence for a concrete bypass chain.
exec
/bin/zsh -lc "sed -n '100,170p' tools/custom/intelligence-probe/toolbox_probe.swift" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
]

for path in linkdDbPaths {
    let exists = FileManager.default.fileExists(atPath: path)
    if exists {
        let contents = try? FileManager.default.contentsOfDirectory(atPath: path)
        print("  [✓] \(path) exists: \(contents?.joined(separator: ", ") ?? "empty")")
    }
}

print("\n=== Summary ===")
print("Tool risk level breakdown from risk.json:")
print("  Risk 0 (confirmation required): 85 tools")
print("  Risk 1 (reduced confirmation):  305 tools")
print("  Risk 2 (auto-execute):          540 tools")
print("  TOTAL:                           930 tools")
print()
print("Critical auto-execute (risk 2) tools:")
print("  - ComposeMessageIntent (draft emails)")
print("  - SearchMailIntent (search all email)")
codex
1. The severity appears overstated. Based on the evidence shown, this is best rated `Low` or `Informational`, not a clear security vulnerability yet. The current proof shows same-user preference tampering in `com.apple.intelligenceflow` via `NSUserDefaults` and no validation in the wrapper, but it does not show a broken security boundary, privilege escalation, sandbox escape, TCC bypass, cross-user impact, or a confirmed unauthorized action. On Apple platforms, user-writable prefs consumed by a user-context daemon are often considered configuration hardening issues unless you demonstrate a concrete security consequence. If you can prove that flipping one key causes execution of a normally blocked tool, suppresses a required consent UI, or redirects sensitive inference traffic containing private data, severity could move to `Medium`.

2. The PoC is not sufficient for an Apple report yet. It proves write/read/persistence, but not exploitability. Missing:
- A minimal end-to-end repro for one key, not 19 keys.
- Before/after behavior showing the daemon actually consumes the malicious value.
- Evidence of security impact: e.g. a blocked tool becomes allowed, a confirmation dialog is skipped, redaction is disabled in stored output, or network traffic is sent to the attacker URL.
- Exact reproduction steps, expected vs actual results, affected build, and cleanup.
- Logs, traces, or packet capture tying the changed pref to the observed impact.

3. Missing analysis:
- Threat model: who can set these prefs, and is that actor already equivalent to the victim user?
- Boundary analysis: does `intelligenceflowd` run with extra entitlements, protected data access, or privileged capabilities that make same-user pref injection meaningful?
- Key-by-key reachability: which properties are actually read in production paths, under what trigger, and with what effect?
- Validation of attack claims: several impacts are inferred from names/symbols, not demonstrated.
- Persistence/reload semantics: “lazy read” is claimed, but not proven for each key.
- Dataflow to sink: especially for `agenticPlannerZincUrl`, `disableToolBoxAllowList`, and `bypassTranscriptWriteRedaction`.

4. I would not report this to Apple in its current form as a vulnerability report. I would either:
- Hold it until you have one concrete exploit chain, or
- Report it as a low-confidence hardening issue if the campaign values weak signals.

The best reporting path is to focus on one high-value key and prove a real impact. Without that, Apple is likely to classify this as expected same-user configurability or insufficient impact.
tokens used
15,022
1. The severity appears overstated. Based on the evidence shown, this is best rated `Low` or `Informational`, not a clear security vulnerability yet. The current proof shows same-user preference tampering in `com.apple.intelligenceflow` via `NSUserDefaults` and no validation in the wrapper, but it does not show a broken security boundary, privilege escalation, sandbox escape, TCC bypass, cross-user impact, or a confirmed unauthorized action. On Apple platforms, user-writable prefs consumed by a user-context daemon are often considered configuration hardening issues unless you demonstrate a concrete security consequence. If you can prove that flipping one key causes execution of a normally blocked tool, suppresses a required consent UI, or redirects sensitive inference traffic containing private data, severity could move to `Medium`.

2. The PoC is not sufficient for an Apple report yet. It proves write/read/persistence, but not exploitability. Missing:
- A minimal end-to-end repro for one key, not 19 keys.
- Before/after behavior showing the daemon actually consumes the malicious value.
- Evidence of security impact: e.g. a blocked tool becomes allowed, a confirmation dialog is skipped, redaction is disabled in stored output, or network traffic is sent to the attacker URL.
- Exact reproduction steps, expected vs actual results, affected build, and cleanup.
- Logs, traces, or packet capture tying the changed pref to the observed impact.

3. Missing analysis:
- Threat model: who can set these prefs, and is that actor already equivalent to the victim user?
- Boundary analysis: does `intelligenceflowd` run with extra entitlements, protected data access, or privileged capabilities that make same-user pref injection meaningful?
- Key-by-key reachability: which properties are actually read in production paths, under what trigger, and with what effect?
- Validation of attack claims: several impacts are inferred from names/symbols, not demonstrated.
- Persistence/reload semantics: “lazy read” is claimed, but not proven for each key.
- Dataflow to sink: especially for `agenticPlannerZincUrl`, `disableToolBoxAllowList`, and `bypassTranscriptWriteRedaction`.

4. I would not report this to Apple in its current form as a vulnerability report. I would either:
- Hold it until you have one concrete exploit chain, or
- Report it as a low-confidence hardening issue if the campaign values weak signals.

The best reporting path is to focus on one high-value key and prove a real impact. Without that, Apple is likely to classify this as expected same-user configurability or insufficient impact.
