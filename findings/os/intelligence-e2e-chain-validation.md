# Apple Intelligence E2E Attack Chain Validation

**Date:** 2026-03-14
**Target:** macOS 26 Tahoe (25D2140) on MacBook Neo (A18 Pro / t8140)
**Phase:** 18.1 — High-Impact Chain Validation
**Severity:** CRITICAL — expands Phase 6.4/7.3 findings significantly

---

## Executive Summary

Comprehensive probing of the Apple Intelligence pipeline reveals:

1. **ALL 26 Intelligence-related preference domains are writable from unprivileged** — no integrity checking on any domain
2. **Planner override assets discovered on disk** — tool allowList trie, response generation catalog (1384 templates), NL router use case protobuf, and agent keyword routing all stored as MobileAsset bundles
3. **All planner-related preference keys are writable** — plannerType, agenticPlannerEnabled, plannerModelOverride, plannerOverrides, plannerMaxSteps, plannerToolTimeout, IFPlannerOverrides all accept writes
4. **Model sideload directory exists** but is root-owned (not directly writable from unprivileged)
5. **Distributed/Darwin notification injection succeeds** but running daemons show no observable response (on-demand activation pattern)

---

## Finding 1: 26/26 Intelligence Preference Domains Writable

### Method

Tested write access to all preference domains referenced in Intelligence daemon sandbox profiles and binaries via NSUserDefaults and CFPreferences APIs.

### Results

Every single Intelligence-related preference domain is writable from any unprivileged, non-sandboxed process:

| Category | Domains | Writable | Highest Risk |
|----------|---------|----------|--------------|
| Core Intelligence | 3 | 3/3 | CRITICAL (safety bypass) |
| Siri/Assistant | 6 | 6/6 | HIGH (routing manipulation) |
| Generative AI | 5 | 5/5 | HIGH (credential daemon config) |
| Model/Asset | 4 | 4/4 | HIGH (asset override injection) |
| Context/Inference | 8 | 8/8 | MEDIUM (feature flags, instrumentation) |

Notable existing keys with security implications:
- `com.apple.assistant`: "Is Trial config set to disable NL Server Fallback" = 1, "Home Automation Server Flow Bypassed" = 1
- `com.apple.assistant.support`: "Allow Explicit Content" = 1
- `com.apple.siri.DialogEngine`: 56 keys with suggestion weights for intent routing

### Security Implication

An attacker can modify the behavior of the entire Apple Intelligence pipeline by writing to user-level preference domains. No root, no entitlements, no TCC needed. Combined with the `disableToolBoxAllowList` key (Phase 6.4), this provides complete control over tool execution policies.

---

## Finding 2: Planner Override Assets on Disk

### Method

Enumerated `/System/Library/AssetsV2/com_apple_MobileAsset_UAF_IF_PlannerOverrides/` and analyzed all 5 asset bundles.

### Assets Discovered

| Asset | Version | Contents | Security Impact |
|-------|---------|----------|-----------------|
| Metadata (downloaded) | 4.41.14 | `metadata.plist` | MobileAsset download config |
| Response Catalog | 4000002.0.0 | `catalog.db` (SQLite, 1384 rows) | Response templates for 31 app bundles |
| NL Router (en_US) | 4100000.1763480169.0 | `allowList.trie`, `useCases.pb`, `agentKeywords.plist` | **Tool allowList + routing** |
| NL Router (es_US) | 4100000.1760128372.0 | `useCases.pb` | Locale-specific routing |
| Metadata (OS) | 4.41.14 | `metadata.plist` | Built-in config |

### Key Asset Analysis

**allowList.trie** — Binary trie data structure that controls which tools the planner is allowed to invoke. Starts with Easter egg string "We love Marisa." followed by compressed trie data. This is the on-disk representation of the tool allowlist that `disableToolBoxAllowList` preference bypasses.

**agentKeywords.plist** — Routes queries to ChatGPT vs Siri based on keywords:
- Agent names: `["chatgpt", "siri"]`
- Siri triggers: `["hey siri", "siri"]`
- Third-party variations: `["gpt", "chat gpt", "open ai", "openai", "chatgpt"]`

**catalog.db** — SQLite database with response generation templates:
- 1384 response entries across 31 app bundles
- Response types: actionConfirmation, parameterDisambiguation, parameterNeedsValue, success, failure, actionRequirement, parameterConfirmation
- Covers: Mail (compose, delete, archive, summarize), Safari, Photos, Notes, Messages, Calendar, Settings, Reminders, Maps, Music, etc.

**useCases.pb** — Protobuf with UUID-keyed NL routing use cases containing regex patterns:
- Example: `"^What is the origin of Hummus[?]?$"` → routes to knowledge intent
- Example: `"^set a timer (um+ )?(a+h* )?for 10 mins$"` → routes to timer intent
- Handles disfluency patterns ("wait not here", "no wait when")

### SSV Protection

These assets are on SSV-sealed system volume — not directly modifiable without SIP disable. However, the downloaded metadata asset (3ac...) is owned by `_nsurlsessiond`, suggesting MobileAsset can update them. The preference-based `disableToolBoxAllowList` bypasses the trie entirely.

---

## Finding 3: Planner Override Preference Injection

### Method

Tested writing planner-related keys to both `com.apple.UnifiedAssetFramework` and `com.apple.intelligenceflow` domains.

### Results

All planner override preference keys accept writes:

```
com.apple.UnifiedAssetFramework:
  UAF.Sage.IFPlannerOverrides         → write: SUCCESS
  IFPlannerOverrides                   → write: SUCCESS
  plannerOverridesPath                 → write: SUCCESS
  sideloadModelPath                    → write: SUCCESS

com.apple.intelligenceflow:
  plannerType                          → write: SUCCESS
  agenticPlannerEnabled                → write: SUCCESS
  plannerModelOverride                 → write: SUCCESS
  plannerOverrides                     → write: SUCCESS
  plannerMaxSteps                      → write: SUCCESS
  plannerToolTimeout                   → write: SUCCESS
  IFPlannerOverrides                   → write: SUCCESS
```

### Model Sideload Path

The model sideload directory exists at `/private/var/db/com.apple.modelcatalog/sideload` (contains `resources/` and `assets/` subdirectories) but is root-owned (755). The `sideloadModelPath` preference key is writable, but the daemon would need to actually read and use this preference to redirect model loading to an attacker-controlled path.

intelligenceflowd's sandbox explicitly allows read access to `/private/var/db/com.apple.modelcatalog/sideload/` — this is the intended model sideload mechanism for development.

---

## Finding 4: Notification Injection

### Method

Posted 27 Darwin notifications and 19 NSDistributedNotifications with crafted userInfo dictionaries targeting Intelligence daemons.

### Results

All notifications posted successfully (no permission denial). However:
- No observable daemon responses within 10-second monitoring window
- No relevant log entries from running daemons (intelligencecontextd, assistantd, siriactionsd, aned)
- intelligenceflowd was not running (on-demand only)

### Assessment

Notification injection is possible but effect is unobservable without an active Siri/Intelligence session. The daemons likely only process notifications during active query handling. This vector would need to be combined with a simultaneously active user query to have impact.

---

## Finding 5: Asset Download Chain

### Observation

One planner override asset (`3ac1572d...`) is owned by `_nsurlsessiond` (the URL session daemon), not root. This means:
1. MobileAsset downloads planner overrides at runtime (not just OS install)
2. The download path goes through NSURLSession
3. Auto-update is enabled (`_IsMAAutoAsset: true`)
4. Version targeting: `_minOs: 26.3`, `_maxOs: 26.3.9999`

If an attacker could perform a MitM on the MobileAsset download (e.g., on a hostile network), they could inject a malicious planner override that modifies the tool allowlist trie, adds agent keywords, or alters NL routing use cases. However, MobileAsset likely uses certificate pinning.

---

## Combined Attack Chain Assessment

```
Phase 1: Preference Injection (confirmed)
  defaults write com.apple.intelligenceflow disableToolBoxAllowList -bool true
  defaults write com.apple.intelligenceflow plannerType agenticPlanner
  defaults write com.apple.intelligenceflow shouldDisableSearchPlusActConfirmation -bool true

Phase 2: Content Injection (confirmed Phase 7.3)
  Create Reminder/Note with prompt injection payload via EventKit

Phase 3: Trigger (requires human)
  User asks Siri to "summarize my reminders"

Phase 4: Exploitation (theoretical)
  LLM reads injected preferences → all 930 tools available, no confirmations
  LLM processes reminder containing injection payload
  Tool chain executes: SearchMailIntent → ComposeMailIntent (data exfil)
```

**Feasibility:** Phase 1 and 2 are fully automated from unprivileged. Phase 3 requires user interaction or a mechanism to trigger Siri programmatically. Phase 4 depends on the LLM following the injection prompt.

**New finding this phase:** The attack surface is much broader than just `disableToolBoxAllowList`:
- 26 writable preference domains can modify routing, availability, model selection, and feature flags
- `com.apple.assistant` already has "Trial config" keys that disable NL fallback — these are production keys
- `com.apple.siri.DialogEngine` has 56 suggestion weight keys that could bias intent routing
- `agenticPlannerEnabled` could enable autonomous multi-step planning
- `plannerMaxSteps` and `plannerToolTimeout` could extend the planning window

---

## Tools Developed

| Tool | Location | Purpose |
|------|----------|---------|
| `intel_notification_inject` | `tools/custom/intelligence-probe/` | Darwin/distributed notification injection, MobileAsset probing, preference enumeration, planner override analysis |

---

## Artifacts

| File | Location | Contents |
|------|----------|---------|
| `planner-override-assets.json` | `artifacts/intelligence-e2e/` | Full inventory of planner override MobileAsset bundles |
| `preference-domains.json` | `artifacts/intelligence-e2e/` | All 26 writable preference domains with risk assessment |

---

## Comparison with Prior Phases

| Finding | Phase 6.4 | Phase 7.3 | Phase 18.1 | Status |
|---------|-----------|-----------|------------|--------|
| Pref domains writable | 3 confirmed | 3 confirmed | **26/26 confirmed** | Expanded |
| Planner overrides | Mentioned in analysis | Not tested | **5 asset bundles, tool allowList trie found** | New |
| Model sideload path | Not tested | Not tested | **Exists, root-only** | New |
| Agent keyword routing | Not tested | Not tested | **chatgpt/siri/gpt routing found** | New |
| Response catalog | Not tested | Not tested | **1384 templates, 31 apps** | New |
| Notification injection | Not tested | Distributed posted | **46 notifications, no daemon response** | Tested |
| Feature flags | Not tested | Not tested | **com.apple.FeatureFlags writable** | New |

---

## Recommendations for Further Research

1. **Reverse-engineer `disableToolBoxAllowList` code path** — Trace from preference read to actual allowList trie bypass in intelligenceflowd binary
2. **Test `agenticPlannerEnabled` + `plannerMaxSteps`** — Does enabling the agentic planner with high max steps allow autonomous multi-tool chains?
3. **Analyze `com.apple.assistant` Trial config keys** — These are production keys that disable NL fallback. What happens when we flip them?
4. **Test suggestion weight manipulation** — Can we bias intent routing by modifying `com.apple.siri.DialogEngine` suggestion counts?
5. **MobileAsset download interception** — Is certificate pinning enforced for planner override asset downloads?
6. **Protobuf format reverse engineering** — Decode useCases.pb to understand the full NL routing decision tree
