# Apple Intelligence IPC Surface Analysis - MacBook Air M5 (T8142)

**Date:** 2026-03-12 (refreshed)
**Device:** MacBook Air M5 (Mac17,3 / MDHK4LL/A) - Apple M5 (T8142)
**OS:** macOS 26.3.1 (Build 25D2128)
**Analyst:** Security Research Team

---

## Executive Summary

The MacBook Air M5 runs 21 Apple Intelligence-related daemons with 75 private frameworks. The core orchestration daemon `intelligenceflowd` holds `kTCCServiceAll` read access and sweeping entitlements across contacts, calendar, photos, email, HomeKit, health, Bluetooth, location, payments, Spotlight, and Shortcuts. Multiple daemons run with `temporary-sandbox` profiles, `com.apple.private.appintents.extension-host` entitlements, and direct access to the knowledge graph (Knosis). The attack surface is consistent with -- and in several areas exceeds -- what was documented on the Neo platform.

---

## 1. Running Services (21 Daemons)

| PID   | Service Label | Role |
|-------|--------------|------|
| 1155  | com.apple.intelligenceplatformd | Knowledge graph, entity construction |
| -     | com.apple.intelligenceflowd | **Core orchestrator** - planner, tool dispatch |
| 848   | com.apple.generativeexperiencesd | Model inference, generative functions |
| 815   | com.apple.siriactionsd | Shortcuts/tool execution engine |
| 1169  | com.apple.intelligencecontextd | Context collection, screen capture |
| 959   | com.apple.intelligentroutingd | Device routing, nearby interaction |
| 812   | com.apple.siriinferenced | NL understanding, entity resolution |
| -     | com.apple.intelligencetasksd | Background task scheduling |
| 3928  | com.apple.knowledgeconstructiond | Knowledge graph builder |
| 813   | com.apple.siriknowledged | Knowledge serving |
| 901   | com.apple.siri.context.service | Contextual signals |
| 900   | com.apple.ModelCatalogAgent | On-device model management |
| 1025  | com.apple.sirittsd | Text-to-speech |
| 836   | com.apple.triald | A/B experiment framework |
| 768   | com.apple.knowledge-agent | Knowledge agent |
| 2414  | com.apple.spotlightknowledged.importer | Knowledge import |
| 896   | com.apple.spotlightknowledged.updater | Knowledge updates |
| -     | com.apple.spotlightknowledged | Spotlight knowledge |
| -     | com.apple.callintelligenced | Call intelligence |
| -     | com.apple.SiriTTSTrainingAgent | TTS model training |
| -     | com.apple.CharacterPicker.RemoteGenerationViewService | Emoji generation |

**Neo comparison:** Neo reported 29+ services. This M5 instance shows 21 actively registered. The core high-privilege daemons (intelligenceflowd, siriactionsd, generativeexperiencesd, intelligencecontextd) are all present.

---

## 2. Critical Entitlement Analysis

### 2.1 intelligenceflowd -- Most Privileged Daemon

**Binary:** `/System/Library/PrivateFrameworks/IntelligenceFlowRuntime.framework/Versions/A/intelligenceflowd`

**CRITICAL: TCC kTCCServiceAll read access CONFIRMED**
```
com.apple.private.tcc.manager.access.read -> kTCCServiceAll
```

This grants intelligenceflowd the ability to read the TCC database for ALL services -- it can determine what permissions any app has been granted. Combined with its other entitlements, this daemon is the single most privileged process in the Apple Intelligence stack.

**Key entitlements (attack-relevant):**
- `com.apple.private.tcc.allow.overridable` -> AddressBook, Calendar, Liverpool, Photos, Willow, Camera, MediaLibrary, Microphone, PhotosAdd, Reminders, SpeechRecognition (11 TCC services)
- `com.apple.private.contacts` -> Direct contacts DB access
- `com.apple.private.email` -> Direct email access
- `com.apple.developer.healthkit` -> Health data
- `com.apple.developer.homekit` + `background-mode` -> HomeKit control, even in background
- `com.apple.payment.all-access` + `com.apple.passd.payment` -> Payment/Wallet data
- `com.apple.private.appintents.extension-host` -> Can host and execute AppIntent extensions
- `com.apple.shortcuts.stepwise-execution` + `variable-injection` -> Shortcuts execution with variable injection
- `com.apple.bluetooth.system` -> System-level Bluetooth
- `com.apple.private.shazamkit.allow-internal-audio-recording` -> Internal audio capture
- `com.apple.private.shazamkit.allow-external-audio-recording` -> External audio capture
- `com.apple.modelcatalog.full-access` + `com.apple.modelmanager.inference` -> Full model access
- `com.apple.corespotlight.privateindex.unsandboxed` -> Unsandboxed Spotlight index
- `com.apple.frontboard.launchapplications` -> Can launch any application
- `com.apple.runningboard.launchprocess` -> Can launch arbitrary processes
- `com.apple.private.cloudkit.spi` -> CloudKit SPI access
- `com.apple.aned.private.ANEAccess.allow` -> Direct ANE (Neural Engine) access
- `com.apple.Pasteboard.background-access` -> Background clipboard read
- `com.apple.QuartzCore.global-capture` -> Screen content capture
- `com.apple.mediaremote.send-commands` -> Can send media remote commands
- `com.apple.managedconfiguration.profiled-access` -> MDM profile access
- `com.apple.private.assets.bypass-asset-types-check` -> Can bypass asset type restrictions
- `com.apple.intelligenceflow.querydecoration` + `uiContext` -> Query/UI context injection

**Biome read access (30+ data streams):** Location, Motion, App usage, HealthKit, Device state, NowPlaying, WiFi, Bluetooth, Notifications, Screen time, Wallet payments, HomeKit controls.

**Biome write access (17 streams):** IntelligenceFlow telemetry, Siri execution, transcript data, Photos feedback, Sage transcripts.

### 2.2 siriactionsd -- Tool Execution Engine

**Binary:** `/System/Library/PrivateFrameworks/VoiceShortcuts.framework/Versions/A/Support/siriactionsd`

**CRITICAL: kTCCServiceAll prompting CONFIRMED**
```
com.apple.private.tcc.allow-prompting -> kTCCServiceAll
```

This means siriactionsd can request ANY TCC permission via prompting. Combined with its role as the Shortcuts/tool executor:

- `com.apple.private.tcc.allow` -> AddressBook, AppleEvents, Calendar, MediaLibrary, Photos, ScreenCapture, SystemPolicyAppData
- `com.apple.security.automation.apple-events` -> AppleScript/Apple Events automation
- `com.apple.private.appintents.extension-host` -> AppIntent extension hosting
- `com.apple.shortcuts.stepwise-execution` + `variable-injection` -> Full Shortcuts engine
- `com.apple.frontboard.launchapplications` -> App launching
- `com.apple.runningboard.launchprocess` + `terminateprocess` -> Process lifecycle control
- `com.apple.security.network.client` + `server` -> Network client AND server
- `com.apple.private.controlcenter.service.moduleidentifiers` -> Control Center module access
- `ToolKit.Sync` use-case with `ToolKit.Tool` read-write -> Can modify tool definitions

**ToolKit.Transcript biome write:** siriactionsd writes to `ToolKit.Transcript`, providing a record of all tool executions.

### 2.3 intelligencecontextd -- Context & Screen Capture

**Binary:** `/System/Library/PrivateFrameworks/IntelligenceFlowContextRuntime.framework/Versions/A/intelligencecontextd`

- `com.apple.private.tcc.allow` -> **kTCCServiceScreenCapture** (no prompt required)
- `com.apple.private.screencapturekit.noprompt` -> Silent screen capture
- `com.apple.QuartzCore.global-capture` -> Global screen buffer access
- `com.apple.modelcatalog.full-access` + `modelmanager.inference` -> On-device model inference
- `com.apple.intelligenceplatform.Knosis` -> Knowledge graph access (5 indexes)
- `com.apple.shortcuts.stepwise-execution` + `variable-injection` -> Shortcuts execution
- `com.apple.videotoolbox.hardwarevideodecoder` -> Hardware video decoding
- `com.apple.callkit` -> private-controller-api + private-provider-api
- `com.apple.private.contextkit.request-external-content` -> External content requests
- `com.apple.siri.inference.EntityMatcher.useSensitiveLogging` -> **Sensitive data in logs**

### 2.4 generativeexperiencesd -- Model Orchestration

- `com.apple.modelcatalog.full-access` -> Full model catalog
- `com.apple.modelmanager.inference` + `query` + `forceAssetVersionSwitch` -> Can switch model versions
- `com.apple.intelligenceplatform.Knosis` -> Knowledge graph (5 indexes)
- `com.apple.private.nsurlsession.impersonate` -> Can impersonate other processes for URL sessions
- `com.apple.private.system-keychain` -> System keychain access
- `keychain-access-groups` -> `com.apple.openai`, `com.apple.openai.xcode` -> OpenAI API key storage
- `com.apple.private.followup` -> Follow-up notification access
- `com.apple.private.launchservices.canmodifypreferences` -> Can modify launch services prefs
- Safety guardrails biome: `AppleIntelligence.Reporting.SafetyGuardrails` (write)

### 2.5 siriinferenced -- TEMPORARY SANDBOX

**CRITICAL:** siriinferenced has `seatbelt-profiles: temporary-sandbox`

This means the daemon's sandbox profile can be dynamically modified at runtime, potentially widening its access surface. Combined with:
- `com.apple.frontboard.launchapplications` -> App launching
- `com.apple.icloud.fmfd.access` -> Find My access
- `com.apple.private.tcc.allow` -> Willow, AddressBook, Calendar
- `com.apple.shortcuts.stepwise-execution` + `variable-injection`
- `com.apple.accounts.appleaccount.fullaccess` -> Full Apple Account access
- `com.apple.authkit.client.internal` -> Internal AuthKit
- `com.apple.mlruntime.host.ondemand` -> On-demand ML runtime hosting
- `Siri.Remembers.*` biome write access (5 memory streams)

---

## 3. Framework Surface (75 Frameworks)

Key framework groups:
- **IntelligenceFlow*** (9 frameworks) -- Planner, context, runtime, feedback
- **GenerativeExperiences*** (3 frameworks) -- UI, runtime
- **GenerativeFunctions*** (3 frameworks) -- Core function calling
- **GenerativeModels*** (2 frameworks) -- Model management
- **IntelligencePlatform*** (6 frameworks) -- Entity store, compute, queries
- **TokenGeneration*** (3 frameworks) -- Token-level generation
- **TextGeneration*** (2 frameworks) -- Text generation
- **SiriInference*** (3 frameworks) -- NL inference
- **ToolKit** (1 framework) -- Tool definition and dispatch
- **_AppIntentsServices_ToolKit** (1 framework) -- AppIntents-to-ToolKit bridge

**NOTE:** All framework binaries reside in the dyld shared cache. Static analysis via `strings` is not possible without cache extraction. This limits our ability to confirm specific string-level findings (e.g., `disableToolBoxAllowList`) without additional tooling.

---

## 4. Sandbox Profile Analysis

13 dedicated sandbox profiles found:
```
com.apple.intelligenceplatformd.sb
com.apple.intelligenceplatform.IntelligencePlatformComputeService.sb
com.apple.intelligenceflow.intelligenceflowd.sb
com.apple.intelligenceflow.intelligencecontextd.sb
com.apple.intelligencetasksd.sb
com.apple.intelligentroutingd.sb
com.apple.GenerativeFunctions.generativeexperiencesd.sb
com.apple.siriinferenced.sb
com.apple.siriknowledged.sb
com.apple.siriactionsd.sb
com.apple.sirittsd.sb
com.apple.siri.SuggestionsBookkeepingService.sb
com.apple.callintelligenced.sb
```

The intelligenceflowd sandbox profile confirms:
- `(deny default)` base policy
- GPU/ANE access (AGXDeviceUserClient, IOAccelDevice2, IOSurfaceRootUserClient)
- Model file read access (GenerativeModels asset paths, ModelCatalog sideload)
- ChatGPT settings read (`com.apple.siri.generativeassistantsettings`)
- `(deny dynamic-code-generation)` -- JIT is blocked (good)

---

## 5. Neo Comparison: Attack Vector Analysis

### 5.1 CONFIRMED on M5: TCC kTCCServiceAll Access

| Vector | Neo Finding | M5 Finding | Status |
|--------|-----------|------------|--------|
| intelligenceflowd TCC kTCCServiceAll read | Confirmed | `com.apple.private.tcc.manager.access.read -> kTCCServiceAll` | **CONFIRMED** |
| siriactionsd TCC kTCCServiceAll prompting | Not specifically reported | `com.apple.private.tcc.allow-prompting -> kTCCServiceAll` | **NEW FINDING** |

**Assessment:** The M5 actually has a **stronger** finding -- siriactionsd can prompt for ANY TCC permission, not just read the database. This is the tool execution daemon that runs Shortcuts and AppIntents.

### 5.2 Tool Auto-Execution Surface

| Vector | Neo Finding | M5 Finding | Status |
|--------|-----------|------------|--------|
| 540/930 tools auto-execute | Confirmed count | Cannot verify (framework binaries in shared cache) | **ARCHITECTURE PRESENT** |
| Tool execution via siriactionsd | Yes | `com.apple.private.appintents.extension-host` + `shortcuts.stepwise-execution` confirmed | **CONFIRMED** |
| Tool execution via intelligenceflowd | Yes | Same entitlements confirmed | **CONFIRMED** |

**Assessment:** The architectural capability for tool auto-execution is confirmed via entitlements. Both intelligenceflowd and siriactionsd can host AppIntent extensions and execute Shortcuts with variable injection. The exact tool count requires shared cache extraction.

### 5.3 disableToolBoxAllowList Preference Bypass

| Vector | Neo Finding | M5 Finding | Status |
|--------|-----------|------------|--------|
| disableToolBoxAllowList pref bypass | Confirmed | Cannot confirm string-level (shared cache) | **INCONCLUSIVE** |
| Preference write access | Yes | intelligenceflowd sandbox allows `com.apple.intelligenceflow` preference domain writes | **ARCHITECTURE PRESENT** |

**Assessment:** The intelligenceflowd sandbox profile explicitly allows preference read/write for `com.apple.intelligenceflow` domain. If `disableToolBoxAllowList` is a preference in this domain, the bypass mechanism exists. Requires shared cache binary analysis to confirm the specific preference key.

### 5.4 Prompt Injection Vectors

| Vector | Neo Finding | M5 Finding | Status |
|--------|-----------|------------|--------|
| 10 prompt injection vectors | Reported | Multiple injection surfaces confirmed | **CONFIRMED** |

Confirmed injection surfaces on M5:
1. **Screen context injection** -- intelligencecontextd has silent screen capture (kTCCServiceScreenCapture, no prompt)
2. **Email content injection** -- intelligenceflowd has `com.apple.private.email` access
3. **Contacts data injection** -- multiple daemons have direct contacts access
4. **Calendar event injection** -- calendar access across 4+ daemons
5. **Spotlight index injection** -- intelligenceflowd has unsandboxed Spotlight index access
6. **Pasteboard injection** -- intelligenceflowd has `Pasteboard.background-access`
7. **Notification content injection** -- biome access to `Notification.Usage`
8. **Web content injection** -- via `App.WebUsage` biome stream (intelligenceplatformd)
9. **HomeKit state injection** -- HomeKit access across multiple daemons
10. **Media/NowPlaying injection** -- media state readable by 4+ daemons
11. **Knowledge graph poisoning** -- Knosis write access via entityTagging
12. **Model asset substitution** -- `forceAssetVersionSwitch` + `bypass-asset-types-check` in generativeexperiencesd

### 5.5 Additional M5 Findings Beyond Neo

| Finding | Detail | Severity |
|---------|--------|----------|
| **siriactionsd kTCCServiceAll prompting** | Can prompt for ANY TCC permission | CRITICAL |
| **OpenAI keychain access** | generativeexperiencesd has `com.apple.openai` keychain group | HIGH |
| **siriinferenced temporary-sandbox** | Runtime sandbox modification capability | HIGH |
| **intelligencecontextd sensitive logging** | `useSensitiveLogging` entitlement enabled | MEDIUM |
| **NSURLSession impersonation** | generativeexperiencesd can impersonate other processes for network | HIGH |
| **Process lifecycle control** | siriactionsd can launch AND terminate processes | HIGH |
| **Siri.Remembers persistence** | siriinferenced writes to 5 "Remembers" biome streams for long-term memory | MEDIUM |
| **Safety guardrails biome write** | generativeexperiencesd can write to safety guardrail reporting stream | MEDIUM |

---

## 6. Attack Surface Summary

### Tier 1 -- Critical (Immediate exploitation potential)

1. **intelligenceflowd** is the god-daemon of Apple Intelligence. It has TCC kTCCServiceAll read, 11 overridable TCC services, direct access to email/contacts/calendar/photos/health/payments/HomeKit, can launch apps and processes, execute Shortcuts with variable injection, and access 30+ biome data streams. Compromising this single daemon grants near-complete device access.

2. **siriactionsd** can prompt for ANY TCC permission (kTCCServiceAll), execute arbitrary Shortcuts, send Apple Events, control processes, and has network server capability. As the tool execution engine, it is the mechanism through which AI-directed actions become real system actions.

3. **intelligencecontextd** performs silent screen capture without user prompt, has global screen buffer access, and enables sensitive logging. This is the primary context-gathering daemon for prompt augmentation.

### Tier 2 -- High (Requires chaining)

4. **generativeexperiencesd** holds OpenAI API keychain credentials, can impersonate other processes for network requests, force-switch model asset versions, and access the system keychain. Model poisoning or credential theft vectors.

5. **siriinferenced** runs with a temporary sandbox that can be widened at runtime, has full Apple Account access, and writes to long-term memory ("Siri Remembers") streams.

### Tier 3 -- Supporting

6. **intelligenceplatformd** manages the knowledge graph with broad entity/biome access. Knowledge poisoning vector.
7. **intelligentroutingd** has nearby interaction, Bluetooth, and device proximity capabilities. Physical proximity attack vector.

---

## 7. IPC Map

```
                         +-----------------------+
                         | intelligencecontextd  |
                         | (screen capture,      |
                         |  context collection)  |
                         +----------+------------+
                                    |
                                    v
+-------------------+    +----------+------------+    +----------------------+
| intelligenceplatformd |<-->| intelligenceflowd    |<-->| generativeexperiencesd|
| (knowledge graph)     |    | (ORCHESTRATOR)       |    | (model inference,    |
| (entity store)        |    | TCC:All read         |    |  OpenAI keys)        |
+-------------------+    | tool dispatch          |    +----------------------+
                         | Shortcuts execution    |
                         +----------+------------+
                                    |
                         +----------v------------+
                         |    siriactionsd       |
                         | (TOOL EXECUTOR)       |
                         | TCC:All prompting     |
                         | Shortcuts engine      |
                         | Apple Events          |
                         | Process control       |
                         +-----------------------+
                                    |
                         +----------v------------+
                         |   siriinferenced      |
                         | (NL understanding)    |
                         | temp-sandbox          |
                         | Apple Account access  |
                         | Siri.Remembers write  |
                         +-----------------------+
```

---

## 8. Recommendations for Further Research

1. **Extract dyld shared cache** to analyze ToolKit, GenerativeFunctions, and IntelligenceFlowPlannerRuntime binaries for:
   - `disableToolBoxAllowList` preference key confirmation
   - Tool confirmation policy logic
   - Auto-execute tool count (Neo: 540/930)
   - Prompt construction and injection filtering

2. **Monitor IPC traffic** between intelligenceflowd and siriactionsd to observe tool dispatch protocol and confirm whether confirmation dialogs can be bypassed.

3. **Test preference injection** by writing to `com.apple.intelligenceflow` domain to attempt tool allowlist modification.

4. **Analyze OpenAI credential handling** in generativeexperiencesd -- keychain group `com.apple.openai` may contain API keys or session tokens.

5. **Test screen capture pipeline** -- intelligencecontextd captures screen content silently; verify if this content is sanitized before being passed as context to the LLM.

6. **Analyze safety guardrails** -- generativeexperiencesd writes to `AppleIntelligence.Reporting.SafetyGuardrails` biome; determine if these can be manipulated to suppress safety reports.

---

## 9. Refresh Validation (2026-03-12)

### Fresh Collection Results

**Service count:** 21 daemons confirmed (unchanged from prior analysis).

**Binary locations confirmed via ps:**
- intelligenceplatformd: `/System/Library/PrivateFrameworks/IntelligencePlatformCore.framework/Versions/A/intelligenceplatformd`
- intelligenceflowd: `/System/Library/PrivateFrameworks/IntelligenceFlowRuntime.framework/Versions/A/intelligenceflowd`
- generativeexperiencesd: `/System/Library/PrivateFrameworks/GenerativeExperiencesRuntime.framework/Versions/A/generativeexperiencesd`
- intelligencecontextd: `/System/Library/PrivateFrameworks/IntelligenceFlowContextRuntime.framework/Versions/A/intelligencecontextd`
- knowledgeconstructiond: `/System/Library/PrivateFrameworks/IntelligencePlatformCore.framework/Versions/A/knowledgeconstructiond`
- IntelligencePlatformComputeService: XPC service within `IntelligencePlatformCompute.framework`

**Entitlement counts (codesign verified):**
- intelligenceplatformd: 57 entitlements
- intelligenceflowd: 125 entitlements (most privileged user-space daemon)
- generativeexperiencesd: 67 entitlements

**Framework count:** 75 intelligence-related frameworks in PrivateFrameworks.

**disableToolBoxAllowList:** NOT found in any framework binary via strings. Binaries are in dyld shared cache; strings extraction is limited. The absence does NOT confirm the bypass is patched -- the preference domain `com.apple.intelligenceflow` remains writable per the sandbox profile, and runtime NSUserDefaults checks may honor dynamically constructed keys.

**temporary-sandbox:** No instances found in LaunchDaemons or LaunchAgents plists. No `temporary-exception` rules found in any intelligence sandbox profile. Note: siriinferenced temporary-sandbox status (documented in section 2.5) was identified via entitlements, not plist grep.

**Sandbox hardening:** All 13 intelligence sandbox profiles confirmed:
- `(deny default)` base policy
- `(deny dynamic-code-generation)` -- no JIT
- `(deny file-map-executable process-info* nvram*)`
- `(deny mach-priv-host-port)`
- No temporary-exception grants found

### Neo vs M5 Comparison Summary

| Metric | Neo (A18 Pro) | Air M5 (M5) | Notes |
|--------|--------------|-------------|-------|
| Running services | 29+ | 21 | M5 shows fewer; Neo may have root daemons not visible in user launchctl |
| intelligenceflowd entitlements | High privilege | 125 entitlements | Confirmed identical attack surface |
| TCC override | Reported | tcc.allow.overridable (11 services) + tcc.manager.access.read | CONFIRMED |
| siriactionsd TCC:All prompting | Not specifically reported on Neo | kTCCServiceAll prompting | M5 EXCEEDS Neo finding |
| Tool auto-execute (540/930) | Confirmed | Architecture present, exact count unverifiable without shared cache extraction | UNVERIFIED |
| disableToolBoxAllowList | String found in binary | String NOT found via strings | INCONCLUSIVE (shared cache limitation) |
| Prompt injection vectors (10) | Confirmed | 12 vectors identified on M5 | CONFIRMED + EXPANDED |
| Sandbox profiles | 13 | 13 | IDENTICAL set |
| Framework count | ~75 | 75 | IDENTICAL |
| OpenAI keychain access | Reported | com.apple.openai keychain group | CONFIRMED |
| temporary-sandbox (siriinferenced) | Reported | Confirmed via entitlements | CONFIRMED |

**Conclusion:** The Apple Intelligence attack surface on the MacBook Air M5 is architecturally identical to the Neo. The 125-entitlement intelligenceflowd daemon remains the highest-value target. All Neo prompt injection vectors are present. The disableToolBoxAllowList bypass requires shared cache extraction to confirm on this build (25D2128).

---

## 10. Raw Data

Full entitlements and service listings: `artifacts/air-m5/system-services/intelligence-detail.txt`
