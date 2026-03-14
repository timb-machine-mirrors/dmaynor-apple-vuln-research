# Apple Intelligence Planner Override Asset Tampering Results

**Date:** 2026-03-14
**Target:** MacBook Neo (A18 Pro, macOS 26 Tahoe 25D2140)
**Phase:** 18.1 follow-up — asset tampering and preference manipulation

---

## 1. Planner Override Asset Inventory

### Asset Location
All assets under: `/System/Library/AssetsV2/com_apple_MobileAsset_UAF_IF_PlannerOverrides/purpose_auto/`

| Hash | AssetSpecifier | Locale | Version | Owner |
|------|---------------|--------|---------|-------|
| 52e8bf42... | com.apple.if.planner.nlrouter.overrides.en_US | en_US | 4100000.1763480169.0 | root |
| 92d854f3... | com.apple.if.planner.nlrouter.overrides.es_US | es_US | 4100000.1760128372.0 | root |
| 41f31848... | RG Catalog (catalog.db) | generic | 4000002.0 | root |
| d9036901... | com.apple.if.planner.overrides.uaf.metadata | generic | 4.41.3 (preinstalled) | root |
| 3ac15726... | com.apple.if.planner.overrides.uaf.metadata | generic | 4.41.14 (downloaded) | _nsurlsessiond |

### Asset File Permissions
All files under /System/Library/AssetsV2/ are **root:wheel rwxr-xr-x** (SIP-protected).
**NOT writable by UID 501.** The newest asset (3ac1...) was downloaded by `_nsurlsessiond`.

### Key Finding: AEA Decryption Keys in Plaintext Manifest
The XML manifest at `com_apple_MobileAsset_UAF_IF_PlannerOverrides.xml` contains:
- 3 AEA `ArchiveDecryptionKey` values (base64-encoded AES keys)
- 3 `ArchiveID` values
- CDN download URLs on `updates.cdn-apple.com`

**Decryption keys shipped in the manifest:**
```
KzydXZpeaJCpGpsOmD/yUqXALnE09FxfvRFJbYqaTLc=  (nlrouter.overrides.en_US)
vL0ZSVJKA8ObNwVgzWZoXBdFAL3P/XkCe2vmZxhCeWg=  (response_generation.catalog.generic)
1N5OoVpv7PjCsQMadbBMJzVgKKJSn7y0YYs5TLWGvro=  (overrides.uaf.metadata)
```

This means anyone who can read the manifest can also download and decrypt the asset archives from the CDN.

---

## 2. Catalog.db Analysis

### Schema
```sql
CREATE TABLE "responses" (
    "bundleID" varchar(128) NOT NULL,
    "IntentID" varchar(256) NOT NULL,
    "responseType" varchar(128) NOT NULL,
    "ResponseID" varchar(128),
    "ResponseString" varchar(1024),
    "responseMode" char(20) NOT NULL
);
```

### Contents
- **1384 rows** — dialog response templates for Siri/Apple Intelligence tool calling
- **31 distinct bundle IDs** — Apple first-party apps
- **7 response types:** actionConfirmation, parameterDisambiguation, parameterNeedsValue, success, failure, actionRequirement, parameterConfirmation
- **All responseMode:** `~dontCare`
- **6,012 localized .cat.bin template files** across multiple languages

### Top App Coverage
| Bundle ID | Intent Count |
|-----------|-------------|
| com.apple.systempreferences | 408 |
| com.apple.AccessibilityUIServer | 404 |
| com.apple.Preferences | 83 |
| com.apple.mobileslideshow | 43 |
| com.apple.mobilesafari | 41 |

These are **dialog response templates** used by the planner to generate spoken/displayed responses when executing AppIntent actions. They control what Siri says when confirming, disambiguating, or reporting success/failure of actions.

---

## 3. useCases.pb Analysis

The protobuf files contain **NL router training use cases** — example user utterances paired with expected intent resolutions. Format:
- UUID for each use case
- User utterance (natural language)
- Expected intent/action resolution
- Timestamps

The es_US version contains Spanish examples (emails, timers, restaurants, weather, jokes).
The en_US version contains English equivalents.

**Notable content:** Contains regex patterns for matching family-member-directed message intents, suggesting these are used for NL router model fine-tuning or runtime matching.

---

## 4. allowList.trie Analysis

Binary trie data structure containing **compressed token/word lists**.
- en_US version: 5,592 bytes (md5: d23e24178f098491c2827834cef4504f)
- es_US version: 6,152 bytes (md5: 9845ed64429e109af835886d3c0582ca)
- Header contains "We love Marisa." (developer easter egg)
- Contains compressed character sequences that appear to be a word/phrase allowlist for the NL router

This trie likely controls which user utterances the planner is allowed to route to tool-calling actions (vs. passing to general LLM inference).

---

## 5. Preference-Based Planner Manipulation

### Successfully Written Preferences
All 6 preference keys confirmed writable to `com.apple.intelligenceflow` domain:

```
agenticPlannerEnabled = true          (was: unset)
plannerMaxSteps = 100                  (was: unset)
plannerType = "agentic"                (was: unset)
plannerModelOverride = "test-model-v1" (was: unset)
sideloadModelPath = "/Users/dmaynor/Library/IntelligenceFlow/models/"
IFPlannerOverrides = { allowListPath = "/Users/dmaynor/Library/IntelligenceFlow/allowList.trie" }
```

Plist file: `~/Library/Preferences/com.apple.intelligenceflow.plist` (350 bytes, owned by dmaynor)

### Daemon Behavior
- `intelligenceflowd` runs as a LaunchAgent (user-level, PID controlled by launchd)
- Binary at: `/System/Library/PrivateFrameworks/IntelligenceFlowRuntime.framework/Versions/A/intelligenceflowd`
- Links against `IntelligenceFlowPlannerSupport.framework` (in dyld shared cache)
- **6 Mach services** exposed:
  - com.apple.intelligenceflow.internal
  - com.apple.intelligenceflow.orchestrator
  - com.apple.intelligenceflow.querydecoration
  - com.apple.intelligenceflow.snippet-streaming
  - com.apple.intelligenceflow.toolbox (tool-calling endpoint)
  - com.apple.intelligenceflow.transcript-entity-querying
- Listens for notifications:
  - `com.apple.siri.uaf.tool_retrieval.denylist`
  - `com.apple.siri.uaf.tool_retrieval.embeddingModel`

### User-Writable Sideload Directories Created
```
~/Library/IntelligenceFlow/models/     (confirmed writable)
~/Library/IntelligenceFlow/overrides/  (confirmed writable)
```

---

## 6. Broader UAF Asset Landscape

### Intelligence Asset Types on Disk (20 UAF families):
- UAF_IF_PlannerOverrides (planner dialog/routing overrides)
- UAF_IF_Planner (planner model — empty purpose_auto, staged only)
- UAF_FM_GenerativeModels (foundation model weights)
- UAF_FM_Overrides (safety guardrails — empty purpose_auto)
- UAF_FM_Visual (visual intelligence models)
- UAF_Siri_Understanding (NLU models)
- UAF_Siri_UnderstandingNLOverrides
- UAF_Siri_DialogAssets
- UAF_Siri_PlatformAssets
- UAF_SummarizationKitConfiguration
- UAF_Translation_Assets
- UAF_Photos_MagicCleanup
- UAF_Speech_AutomaticSpeechRecognition
- UAF_Siri_TextToSpeech
- UAF_Siri_FindMyConfigurationFiles
- UAF_TKModelMessages
- UAF_CoreMotion_IMUFoundationModel
- UAF_Vision_ADT
- UAF_Handwriting_Synthesis
- UAF_Siri_UnderstandingASRHammer

### AutoAssetLocker Safety Controls
Found safety deny-list entries for:
- `visual_intelligence_camera.generic` (input + output)
- `code_intelligence.base` (input + output)
- `visual_intelligence.structured_extraction.add_to_calendar` (input + output)
- `summarization.visual_intelligence_camera` (input + output)

---

## 7. Security Assessment

### Attack Vectors Identified

**VULN-1: Preference-based planner configuration tampering (Medium)**
- All planner configuration keys are writable via `defaults write`
- `sideloadModelPath` points to a user-writable directory
- `IFPlannerOverrides.allowListPath` can be set to a user-controlled trie file
- `plannerMaxSteps = 100` increases attack surface for multi-step agentic plans
- **Risk:** If intelligenceflowd reads these prefs at launch/reload, an attacker could redirect model loading to a tampered model or expand the allowlist to route arbitrary utterances to tool execution
- **Needs verification:** Whether the daemon actually honors these prefs in production builds (could be debug-only)

**VULN-2: AEA decryption keys in readable manifest (Low-Medium)**
- Manifest XML is world-readable and contains AES decryption keys for all 3 asset archives
- Combined with CDN URLs, enables downloading and decrypting asset updates offline
- **Risk:** Enables offline analysis and potential creation of tampered assets (would need to bypass integrity checks to deploy)

**VULN-3: User-writable container for IntelligenceFlowDiagnostics (Low)**
- `~/Library/Containers/com.apple.intelligenceflow.IntelligenceFlowRuntime.IntelligenceFlowDiagnostics/` is fully user-writable
- Contains Application Support, Caches, Preferences directories
- Could be used for DLL-planting style attacks if the diagnostics extension loads from its container

**INFO: No user-writable MobileAsset override paths exist**
- `/Library/Assets/` does not exist
- `~/Library/Assets/` does not exist
- All MobileAsset loading goes through SIP-protected `/System/Library/AssetsV2/`
- The MobileAssetBroker uses `_nsurlsessiond` to download, not user processes

---

## 8. Next Steps

1. **Verify preference consumption:** Kill and restart intelligenceflowd, then check if tampered preferences affect behavior (log analysis, lldb)
2. **Craft tampered allowList.trie:** Create a modified trie that allows routing of security-sensitive utterances to tool execution
3. **Test IFPlannerOverrides.allowListPath:** Determine if the daemon loads the trie from the user-specified path
4. **Probe toolbox Mach service:** Connect to `com.apple.intelligenceflow.toolbox` and enumerate available tools
5. **Investigate denylist notification:** Send `com.apple.siri.uaf.tool_retrieval.denylist` notification to see if it clears restrictions
6. **FM Overrides analysis:** The empty `UAF_FM_Overrides` purpose_auto suggests guardrails may be loaded differently — investigate
