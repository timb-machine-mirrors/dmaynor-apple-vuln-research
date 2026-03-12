# Apple Intelligence Services Enumeration — macOS 26 Tahoe (A18 Pro)

**Date:** 2026-03-12
**Target:** MacBook Neo (Mac17,5, A18 Pro/t8140), macOS 26.0 Tahoe (25D2140)

## Summary

Apple Intelligence on macOS 26 consists of **29+ daemons/agents** and **100+ registered Mach services**. The architecture spans system-level LaunchDaemons (root), a dedicated `_modelmanagerd` user for inference, and per-user LaunchAgents.

---

## 1. LaunchDaemons (System-Level, Root)

### com.apple.modelcatalogd
- **Binary:** `/System/Library/PrivateFrameworks/ModelCatalogRuntime.framework/Versions/A/modelcatalogd`
- **PID:** 755 (root)
- **Sandbox:** `com.apple.ModelCatalog.modelcatalogd.sb`
- **KeepAlive:** No (EnablePressuredExit)
- **MachServices:**
  - `com.apple.modelcatalog.catalog`
  - `com.apple.modelcatalog.subscriptions`
- **Key Entitlements:**
  - `com.apple.private.assets.accessible-asset-types` (UAF.FM.GenerativeModels, UAF.IF.Planner, UAF.FM.Visual)
  - `com.apple.private.assets.bypass-asset-types-check`
  - `com.apple.private.biome.writer` (ModelCatalog.Subscriptions.Decisions, GenerativeExperiences.FailureTracking)
  - `com.apple.private.intelligenceplatform.use-cases` (AppleIntelligenceReporting, ModelCatalogSubscriptionEvaluation, RegionalSafetyAnalysisMetrics)
  - `com.apple.private.security.storage.AppleIntelligencePlatform`

### com.apple.modelmanagerd
- **Binary:** `/usr/libexec/modelmanagerd`
- **PID:** 1003 (runs as `_modelmanagerd` dedicated user)
- **Sandbox:** `modelmanagerd.sb`
- **UserName:** `_modelmanagerd` (dedicated low-privilege user)
- **MachServices:**
  - `com.apple.modelmanager`
  - `com.apple.modelmanager.simulator` (feature-flagged)
- **Key Entitlements:**
  - `com.apple.aned.private.allow` (direct ANE access)
  - `com.apple.developer.ane.increased-model-size-limit`
  - `com.apple.modelmanager.inferenceprovidermanager`
  - `com.apple.private.extensionkit.host.unsandboxed-extensions-for-extension-points` (com.apple.modelmanager.inferenceprovider, com.apple.modelmanager.inferenceprovider.safety)
  - `com.apple.private.security.storage.MobileAssetGenerativeModels`
  - `com.apple.runningboard.assertions.modelmanager`
  - `com.apple.private.sandbox.profile:embedded` = `temporary-sandbox` (NOTABLE: temporary sandbox)
- **Notes:** Hosts HostInferenceProviderService.appex. Has allowlist-based process checking. The `temporary-sandbox` profile is weaker than a dedicated profile.

### com.apple.ospredictiond
- **Binary:** `/usr/libexec/ospredictiond`
- **Role:** OS-level predictions
- **MachServices:** (in system domain as com.apple.OSIntelligence and related)

### OSIntelligence System Services (registered in system domain)
- `com.apple.OSIntelligence`
- `com.apple.OSIntelligence.lastlock`
- `com.apple.OSIntelligence.charging`
- `com.apple.OSIntelligence.battery`
- `com.apple.usernotifications.delegate.com.apple.osintelligence.notifications`

---

## 2. LaunchAgents (Per-User)

### com.apple.intelligenceplatformd (CENTRAL HUB)
- **Binary:** `/System/Library/PrivateFrameworks/IntelligencePlatformCore.framework/Versions/A/intelligenceplatformd`
- **PID:** 1617
- **Sandbox:** `com.apple.intelligenceplatformd.sb`
- **MachServices:**
  - `com.apple.intelligenceplatform.AssetRegistry`
  - `com.apple.intelligenceplatform.Coordination`
  - `com.apple.intelligenceplatform.EntityResolution`
  - `com.apple.intelligenceplatform.EventLog`
  - `com.apple.intelligenceplatform.Feedback`
  - `com.apple.intelligenceplatform.InferenceSupport`
  - `com.apple.intelligenceplatform.Internal`
  - `com.apple.intelligenceplatform.InternalBiome`
  - `com.apple.intelligenceplatform.KGSimulation`
  - `com.apple.intelligenceplatform.KnowledgeConstruction`
  - `com.apple.intelligenceplatform.Knosis`
  - `com.apple.intelligenceplatform.Lighthouse`
  - `com.apple.intelligenceplatform.Sysdiagnose`
  - `com.apple.intelligenceplatform.View`
  - `com.apple.private.appintents.delegate.com.apple.intelligenceplatformd`
- **Key Entitlements:**
  - `com.apple.aned.private.ANEAccess.allow` (direct ANE/Neural Engine access)
  - `com.apple.coreduetd.allow/context/people`
  - `com.apple.developer.homekit`
  - `com.apple.mediaanalysisd.client`
  - `com.apple.passd.library/payment`, `com.apple.payment.all-access`
  - `com.apple.private.accounts.allaccounts`
  - `com.apple.private.assetsd.xpcstore_restricted.access` (photos.scene, photos.person, photos.face)
  - `com.apple.locationd.activity/effective_bundle/place_inference`
- **Attack Surface Notes:** This daemon has broad system access -- contacts, calendar, location, photos, payments, HomeKit. It is the central coordinator for the Intelligence Platform knowledge graph.

### com.apple.intelligencecontextd
- **Binary:** `/System/Library/PrivateFrameworks/IntelligenceFlowContextRuntime.framework/Versions/A/intelligencecontextd`
- **PID:** 1588
- **Sandbox:** `com.apple.intelligenceflow.intelligencecontextd.sb`
- **MachServices:**
  - `com.apple.intelligenceflow.context`
  - `com.apple.intelligenceflow.contextIntelligence`
  - `com.apple.intelligenceflow.uiContext`
- **Key Entitlements:**
  - `com.apple.QuartzCore.global-capture` (screen content access)
  - `com.apple.callkit` (private-controller-api, private-provider-api)
  - `com.apple.intelligenceplatform.Knosis` (knowledge graph access)
  - `com.apple.modelcatalog.full-access`
  - `com.apple.modelmanager.inference`
  - `com.apple.private.contacts` (full contact access)
  - `com.apple.private.calendar.allow-suggestions`
  - `com.apple.private.contextkit.request-external-content`
  - Reads 14 Biome streams (Location, Motion, App.InFocus, NowPlaying, Bluetooth, WiFi, etc.)

### com.apple.intelligenceflowd (SIRI ORCHESTRATION ENGINE)
- **Binary:** `/System/Library/PrivateFrameworks/IntelligenceFlowRuntime.framework/Versions/A/intelligenceflowd`
- **Sandbox:** `com.apple.intelligenceflow.intelligenceflowd.sb`
- **Feature-flagged:** Disabled unless `IntelligenceFlow/IntelligenceFlow` enabled
- **MachServices:**
  - `com.apple.intelligenceflow.internal`
  - `com.apple.intelligenceflow.orchestrator`
  - `com.apple.intelligenceflow.querydecoration`
  - `com.apple.intelligenceflow.snippet-streaming`
  - `com.apple.intelligenceflow.toolbox`
  - `com.apple.intelligenceflow.transcript-entity-querying`
- **Key Entitlements (MASSIVE - most privileged Intelligence daemon):**
  - `com.apple.aned.private.ANEAccess.allow` (ANE)
  - `com.apple.bluetooth.system` (system BT access)
  - `com.apple.Pasteboard.background-access` (clipboard)
  - `com.apple.developer.healthkit`
  - `com.apple.developer.homekit`
  - `com.apple.private.tcc.allow.overridable` (AddressBook, Calendar, Photos, Camera, Microphone, SpeechRecognition, etc.)
  - `com.apple.private.tcc.manager.access.read` (kTCCServiceAll -- can READ ALL TCC grants)
  - `com.apple.private.contacts` (full contacts)
  - `com.apple.private.email` (email access)
  - `com.apple.private.photos.service.multilibrary`
  - `com.apple.private.shazamkit.allow-internal-audio-recording`
  - `com.apple.modelcatalog.full-access`
  - `com.apple.modelmanager.inference`
  - `com.apple.shortcuts.variable-injection`
  - `com.apple.rootless.storage.coreduet_knowledge_store`
  - `com.apple.rootless.storage.shortcuts`
  - Reads 37 Biome data streams
  - Writes 22 Biome data streams
  - Application groups: `group.com.apple.intelligenceflow`, `group.is.workflow.my.app`, `group.is.workflow.shortcuts`
- **CRITICAL SECURITY NOTE:** This daemon has `com.apple.private.tcc.manager.access.read` for `kTCCServiceAll`, meaning it can read the entire TCC database to know what permissions are granted. Combined with `com.apple.private.tcc.allow.overridable` for Camera, Microphone, Photos, etc., this daemon has near-unlimited data access.

### com.apple.generativeexperiencesd
- **Binary:** `/System/Library/PrivateFrameworks/GenerativeExperiencesRuntime.framework/Versions/A/generativeexperiencesd`
- **PID:** 1359
- **Sandbox:** `com.apple.GenerativeFunctions.generativeexperiencesd.sb`
- **MachServices:**
  - `com.apple.generativeexperiences.availability.internal`
  - `com.apple.generativeexperiences.availabilityService`
  - `com.apple.generativeexperiences.classification`
  - `com.apple.generativeexperiences.corefollowup`
  - `com.apple.generativeexperiences.ExternalPartnerCredentialStorage`
  - `com.apple.generativeexperiences.FailureTracking`
  - `com.apple.generativeexperiences.generativeexperiencessession`
  - `com.apple.generativeexperiences.retriever`
  - `com.apple.generativeexperiences.summarization`
  - `com.apple.generativeexperiences.sysdiagnose`
  - `com.apple.generativeexperiences.textcomposition` (feature-flagged)
  - `com.apple.generativeexperiences.externaltextcomposition` (feature-flagged)
- **Key Entitlements:**
  - `com.apple.TextUnderstanding.SmartReplies.Inference`
  - `com.apple.modelcatalog.full-access`
  - `com.apple.modelmanager.inference/query/forceAssetVersionSwitch`
  - `com.apple.private.accounts.allaccounts`
  - `com.apple.private.corespotlight.internal`
  - `com.apple.private.familycircle`
  - `com.apple.intelligenceplatform.EntityResolution/Knosis/View`
  - Biome write: `GenerativeModels.GenerativeFunctions.Instrumentation`, `GenerativeExperiences.FailureTracking`, `AppleIntelligence.Reporting.SafetyGuardrails`
- **Notes:** Contains `ExternalPartnerCredentialStorage` Mach service -- this stores credentials for external AI partners (likely for PCC/cloud inference). Also has `forceAssetVersionSwitch` which could be used to force-load specific model versions.

### com.apple.siriinferenced
- **Binary:** `/System/Library/PrivateFrameworks/SiriInference.framework/Versions/A/siriinferenced`
- **PID:** 1322
- **Sandbox:** `com.apple.siriinferenced.sb`
- **MachServices:**
  - `com.apple.siriinferenced`
  - `com.apple.siriinferenced.signals`
  - `com.apple.siriinferenced.remembers`
  - `com.apple.siri.inference.EntityMatcher.admin`
- **Key Entitlements:**
  - `com.apple.Contacts.database-allow` (direct DB access)
  - `com.apple.accounts.appleaccount.fullaccess`
  - `com.apple.developer.homekit`
  - `com.apple.frontboard.launchapplications`
  - `com.apple.icloud.fmfd.access` (Find My access)
  - `com.apple.intelligenceflow.context`
  - `com.apple.intelligenceplatform.EntityResolution/View`
  - `com.apple.linkd.registry/transcript.privileged`
  - `com.apple.mlruntime.host.ondemand/ondemandplugin`
  - `com.apple.internal.intelligenceplatform.use-cases` (SiriIntelligencePlatform, SiriSuggestions)

### com.apple.siriknowledged
- **Binary:** `/usr/libexec/siriknowledged`
- **PID:** 1324
- **Sandbox:** `com.apple.siriknowledged.sb`
- **MachServices:**
  - `com.apple.siriknowledged`
  - `com.apple.siriknowledged.vocabulary.admin`
  - `com.apple.siriknowledged.aps`
  - `com.apple.siriknowledged.koa.donate`
- **Key Entitlements:**
  - `com.apple.developer.icloud-container-identifiers` (com.apple.siri.knowledge)
  - `com.apple.developer.homekit`
  - `com.apple.findmy.*` (findmylocate friendship/location/settings, searchpartyd)
  - `com.apple.frontboard.launchapplications`
  - `com.apple.generativeexperiences.availabilityService`
  - `com.apple.private.accounts.allaccounts`
  - `com.apple.private.assets.bypass-asset-types-check`

### com.apple.knowledge-agent (CoreDuet Knowledge Store)
- **Binary:** `/usr/libexec/knowledge-agent`
- **PID:** 1381
- **Sandbox:** `com.apple.knowledge-agent.sb`
- **MachServices:**
  - `com.apple.coreduetd.knowledge.user`
  - `com.apple.coreduet.knowledge.sync.push`
- **Key Entitlements:**
  - `com.apple.coreduetd.allow/context/people`
  - `com.apple.Contacts.database-allow` (direct DB)
  - `com.apple.developer.icloud-container-identifiers` (knowledgestore2, knowledgestore4)
  - `com.apple.private.biome.pruner` (prunes 13 Biome streams)
  - `com.apple.private.biome.read-write` (App.RelevantShortcuts, App.InFocus, App.Intent)
  - `com.apple.private.imcore.spi.database-access` (Messages DB access)
  - `com.apple.private.intelligenceplatform.views.read-only`
- **Connection security:** Requires `com.apple.coreduetd.allow` entitlement, rejects connections without it.

### com.apple.intelligentroutingd
- **Binary:** `/usr/libexec/intelligentroutingd`
- **PID:** 1410
- **Sandbox:** `com.apple.intelligentroutingd.sb`
- **MachServices:**
  - `com.apple.intelligentroutingd.xpc.media`
- **Key Entitlements:**
  - `com.apple.bluetooth.system`
  - `com.apple.nearbyinteraction.*` (background, privileged, device-presence)
  - `com.apple.proximitycontrol` (including lockscreenControls)
  - `com.apple.microlocation.connection`
  - `com.apple.private.nearbyinteraction.device-presence`
  - `com.apple.private.assets.accessible-asset-types` (com.apple.MobileAsset.IntelligentRouting)
- **Notes:** Routes Intelligence requests between devices. Has deep access to Bluetooth, NearbyInteraction, and location services.

### com.apple.callintelligenced
- **Binary:** `/System/Library/PrivateFrameworks/CallIntelligence.framework/callintelligenced`
- **Sandbox:** `com.apple.callintelligenced.sb`
- **MachServices:**
  - `com.apple.callintelligenced.service`
- **Key Entitlements:**
  - `com.apple.coreaudio.CanTapTelephony` (telephony audio tap)
  - `com.apple.coreaudio.private.SystemWideTap` (system-wide audio)
  - `com.apple.private.audio.interprocess-tap` (cross-process audio)
  - `com.apple.intelligenceflow.orchestrator` + `.features` (executable-session, transcript-manipulation)
  - `com.apple.intelligenceflow.toolbox`
  - `com.apple.security.device.audio-input`
  - `com.apple.speech.localspeechrecognition`
  - `com.apple.telephonyutilities.callservicesd` (override-activity-verification, smart-holding, access-screen-calls)
  - `com.apple.private.sandbox.profile:embedded` = `temporary-sandbox`
- **CRITICAL SECURITY NOTE:** Has system-wide audio tap + telephony tap + interprocess audio tap. Can transcribe calls and manipulate transcripts. Uses temporary sandbox (weak). Has `override-activity-verification` for call services.

### com.apple.textunderstandingd
- **Binary:** `/usr/libexec/textunderstandingd`
- **Sandbox:** (embedded)
- **MachServices:**
  - `com.apple.TextUnderstanding.DocumentUnderstandingHarvesting`
  - `com.apple.TextUnderstanding.DocumentUpdateHandler`
  - `com.apple.TextUnderstanding.process`
  - `com.apple.TextUnderstanding.SmartReplies.Inference`
  - `com.apple.textunderstandingd`
  - `com.apple.corespotlight.receiver.textunderstandingd`
  - `com.apple.corespotlight.scheduled.receiver.textunderstandingd`
- **Key Entitlements:**
  - `com.apple.modelcatalog.full-access`
  - `com.apple.modelmanager.inference`
  - `com.apple.private.assetsd.xpcstore_restricted.access` (photos.person, photos.face)
  - `com.apple.private.calendar.allow-suggestions`
  - Writes 13 Biome data streams (DocumentUnderstanding, Output.Contact/Event/NamedEntity/Location/Topic/Link, WalletPaymentsCommerce)
  - `com.apple.finance.private` (financial data)
  - `com.apple.intelligenceplatform.EntityResolution/View`
  - `com.apple.mediaanalysisd.analysis/client`

### com.apple.textcomposerd (Writing Tools daemon)
- **Binary:** `/usr/libexec/textcomposerd`
- **Sandbox:** (embedded)
- **MachServices:**
  - `com.apple.generativeexperiences.externaltextcomposition` (feature-flagged)
  - `com.apple.generativeexperiences.textcomposition` (feature-flagged)
- **Key Entitlements:**
  - `com.apple.modelcatalog.full-access`
  - `com.apple.modelmanager.inference`
  - `com.apple.proactive.input.suggester`
  - `com.apple.security.network.client` + `com.apple.security.network.server` (network access)
  - `NSAppTransportSecurity.NSAllowsArbitraryLoads = true` (ALLOWS HTTP!)
- **NOTABLE:** Has NSAllowsArbitraryLoads=true, allowing non-HTTPS connections.

### com.apple.sirittsd
- **Binary:** `/System/Library/PrivateFrameworks/SiriTTSService.framework/sirittsd`
- **PID:** 1489
- **Sandbox:** `com.apple.sirittsd.sb`
- **MachServices:**
  - `com.apple.sirittsd`
- **Key Entitlements:**
  - `com.apple.modelmanager.inference`
  - `com.apple.generativeexperiences.availabilityService`
  - `com.apple.security.network.client`

### com.apple.siriactionsd
- **Binary:** `/System/Library/PrivateFrameworks/VoiceShortcuts.framework/Versions/A/Support/siriactionsd`
- **PID:** 1311
- **Sandbox:** `com.apple.siriactionsd.sb`
- **MachServices:**
  - `com.apple.aps.siriactionsd`
  - `com.apple.private.alloy.shortcuts-idswake`
  - `com.apple.siri.VoiceShortcuts.xpc`
  - `com.apple.siriactionsd.xpc`
  - `com.apple.usernotifications.delegate.com.apple.shortcuts`
- **Key Entitlements:**
  - `com.apple.coreduetd.allow/context`
  - `com.apple.developer.homekit`
  - `com.apple.frontboard.launchapplications`
  - `com.apple.intents.extension.discovery/uiextension.discovery`
  - `com.apple.linkd.registry/transcript.privileged`

### com.apple.ModelCatalogAgent
- **Binary:** `/System/Library/PrivateFrameworks/ModelCatalogRuntime.framework/Versions/A/ModelCatalogAgent`
- **PID:** 1469
- **MachServices:**
  - `com.apple.modelcatalog.subscriptions` (user-space)
- **Key Entitlements:**
  - `com.apple.private.security.storage.AppleIntelligencePlatform`
  - `com.apple.private.security.storage.MobileAssetGenerativeModels`
  - `com.apple.private.security.storage.os_eligibility.readonly`

### com.apple.knowledgeconstructiond
- **Binary:** `/System/Library/PrivateFrameworks/IntelligencePlatformCore.framework/Versions/A/knowledgeconstructiond`
- **Sandbox:** `com.apple.knowledgeconstructiond.sb`
- **MachServices:**
  - `com.apple.intelligenceplatform.KnowledgeConstruction`
- **Background tasks:** FullPipeline (daily), FastPass (post-photo-download), AutonamingMessagesPipeline (daily)
- **Notes:** Constructs the on-device knowledge graph. Resource-intensive, runs on external power.

### com.apple.intelligencetasksd
- **Binary:** `/System/Library/PrivateFrameworks/IntelligenceTasksEngine.framework/Support/intelligencetasksd`
- **Sandbox:** `com.apple.intelligencetasksd.sb`
- **No MachServices registered** (receives work via other mechanisms)
- **Key Entitlements:**
  - `com.apple.private.sandbox.profile:embedded` = `temporary-sandbox`
  - `platform-application`

### com.apple.assistant_cdmd (Continuous Dialog Manager)
- **Binary:** `/System/Library/PrivateFrameworks/ContinuousDialogManagerService.framework/assistant_cdmd`
- **MachServices:**
  - `com.apple.assistant.cdm`

### com.apple.corespeechd (Always-On Voice)
- **Binary:** `/System/Library/PrivateFrameworks/CoreSpeech.framework/corespeechd`
- **KeepAlive:** YES (always running)
- **RunAtLoad:** YES
- **MachServices:**
  - `com.apple.corespeech.audioinjection.xpc`
  - `com.apple.corespeech.corespeechd.activation.xpc`
  - `com.apple.corespeech.corespeechd.attending.service`
  - `com.apple.corespeech.corespeechd.endpointer.service`
  - `com.apple.corespeech.corespeechd.rchandling.service`
  - `com.apple.corespeech.corespeechd.speechprofileadmin.service`
  - `com.apple.corespeech.corespeechd.xpc`
  - `com.apple.corespeech.corespeechservices`
  - `com.apple.corespeech.voicetriggerservice`
  - `com.apple.private.ssr.voiceprofileservice`
  - `com.apple.siri.attendingstates.xpc`
  - `com.apple.siri.audiopowerupdate.xpc`
  - `com.apple.siri.localspeechrecognitionbridge.xpc`
  - `com.apple.siri.ssrvtuitrainingservice.xpc`
  - `com.apple.siri.voiceprofilemanager.xpc`
- **Notes:** Always-running speech service. `audioinjection.xpc` is interesting -- it allows injecting audio into the speech pipeline.

### com.apple.duetexpertd (Proactive Suggestions)
- **Binary:** `/usr/libexec/duetexpertd`
- **MachServices:** 18 services including:
  - `com.apple.proactive.ActionPrediction.predictions`
  - `com.apple.proactive.AppPrediction.predictions`
  - `com.apple.proactive.ContextualEngine.suggestions.xpc`
  - `com.apple.proactive.client.predictions`
  - `com.apple.proactive.timeIntelligence`
  - `com.apple.notifications.logging`
  - `com.apple.personalization.notificationCategorization`
  - `com.apple.usernotifications.delegate.com.apple.Siri.ActionPredictionNotifications`

---

## 3. XPC Services (In-Process, Framework-Hosted)

| XPC Service | Framework |
|---|---|
| IntelligencePlatformComputeService.xpc | IntelligencePlatformCompute.framework |
| SiriSuggestionsBookkeepingService.xpc | SiriSuggestionsSupport.framework |
| SiriUISetupXPC.xpc | SiriUI.framework |
| SAExtensionOrchestrator.xpc | SiriAnalytics.framework |
| RemoteGenerationViewService.xpc | CharacterPicker.framework |
| com.apple.SiriTTSService.TrialProxy.xpc | SiriTTSService.framework |
| CostModelSegmenter.xpc | CoreMLOdie.framework |
| HostInferenceProviderService.appex | ExtensionKit (runs as _modelmanagerd) |

---

## 4. Sandbox Profiles

All Intelligence services have dedicated sandbox profiles:
- `com.apple.intelligenceplatformd.sb`
- `com.apple.intelligenceplatform.IntelligencePlatformComputeService.sb`
- `com.apple.intelligenceflow.intelligencecontextd.sb`
- `com.apple.intelligenceflow.intelligenceflowd.sb`
- `com.apple.intelligencetasksd.sb`
- `com.apple.GenerativeFunctions.generativeexperiencesd.sb`
- `com.apple.intelligentroutingd.sb`
- `com.apple.siriinferenced.sb`
- `com.apple.siriknowledged.sb`
- `com.apple.siriactionsd.sb`
- `com.apple.sirittsd.sb`
- `com.apple.ModelCatalog.modelcatalogd.sb`
- `com.apple.knowledge-agent.sb`
- `com.apple.knowledgeconstructiond.sb`
- `com.apple.callintelligenced.sb`
- `com.apple.siri.SuggestionsBookkeepingService.sb`
- `modelmanagerd.sb`
- `safety-inference-extension-macos.sb` (safety guardrail inference sandbox)

**NOTABLE:** Three services use `temporary-sandbox` instead of a dedicated profile:
- modelmanagerd
- callintelligenced
- intelligencetasksd

---

## 5. Running Processes (at time of enumeration)

| PID | User | Process | Binary |
|---|---|---|---|
| 755 | root | modelcatalogd | ModelCatalogRuntime.framework |
| 1003 | _modelmanagerd | modelmanagerd | /usr/libexec/modelmanagerd |
| 1031 | _modelmanagerd | HostInferenceProviderService | ExtensionKit |
| 1311 | dmaynor | siriactionsd | VoiceShortcuts.framework |
| 1322 | dmaynor | siriinferenced | SiriInference.framework |
| 1324 | dmaynor | siriknowledged | /usr/libexec/siriknowledged |
| 1359 | dmaynor | generativeexperiencesd | GenerativeExperiencesRuntime.framework |
| 1381 | dmaynor | knowledge-agent | /usr/libexec/knowledge-agent |
| 1410 | dmaynor | intelligentroutingd | /usr/libexec/intelligentroutingd |
| 1467 | dmaynor | spotlightknowledged -u | CoreSpotlight.framework |
| 1469 | dmaynor | ModelCatalogAgent | ModelCatalogRuntime.framework |
| 1489 | dmaynor | sirittsd | SiriTTSService.framework |
| 1516 | dmaynor | spotlightknowledged | CoreSpotlight.framework |
| 1588 | dmaynor | intelligencecontextd | IntelligenceFlowContextRuntime.framework |
| 1617 | dmaynor | intelligenceplatformd | IntelligencePlatformCore.framework |
| 1620 | dmaynor | IntelligencePlatformComputeService | IntelligencePlatformCompute.framework |
| 1624 | dmaynor | SAExtensionOrchestrator | SiriAnalytics.framework |
| 1669 | dmaynor | SiriSuggestionsBookkeepingService | SiriSuggestionsSupport.framework |
| 1874 | dmaynor | Siri (agent) | Siri.app |
| 1906 | dmaynor | SiriNCService | Siri.app/XPCServices |
| 11075 | dmaynor | spotlightknowledged -x | CoreSpotlight.framework (importer) |

---

## 6. Private Frameworks Count

**230+ Intelligence-related private frameworks** identified, including major categories:
- IntelligencePlatform* (7 frameworks: Core, Compute, Library, Query, DataActions)
- IntelligenceFlow* (7 frameworks: Runtime, Context, ContextRuntime, Shared, Planner*, FeedbackDataCollector)
- IntelligenceEngine, IntelligenceSimulation, IntelligenceTasksEngine
- GenerativeExperiences*, GenerativeModels*, GenerativeFunctions*, GenerativeAssistant*, GenerativePartnerService*
- Siri* (50+ frameworks)
- Knowledge* (KnowledgeGraphKit, KnowledgeMonitor, SpotlightKnowledge*)
- ModelCatalog, ModelCatalogRuntime, ModelManagerServices, MLModelSpecification
- TokenGeneration, TokenGenerationCore, TokenGenerationInference
- TextGeneration, TextGenerationInference
- VisualGeneration
- LanguageModeling
- WritingTools, WritingToolsUI
- UIIntelligence* (UIIntelligenceSupport, UIIntelligenceInteraction, UIIntelligenceIntents)
- UIGrounding
- LighthouseCore* (ModelStore, ModelAnalysis, ModelMonitoring)
- PersonalIntelligenceCore
- PrivateMLClientInferenceProvider
- CallIntelligence
- PhotosIntelligence, PhotosIntelligenceCore, MomentsIntelligence, VideoIntelligence

---

## 7. Connection Security Assessment

### Services requiring entitlements for connection:
- `com.apple.coreduetd.knowledge.user` -- requires `com.apple.coreduetd.allow`
- `com.apple.modelmanager` -- has allowlist enforcement for process executable paths
- `com.apple.intelligenceplatform.*` -- requires `com.apple.intelligenceplatform.*` entitlements
- `com.apple.intelligenceflow.orchestrator` -- requires `com.apple.intelligenceflow.orchestrator`
- `com.apple.intelligenceflow.toolbox` -- requires `com.apple.intelligenceflow.toolbox`

### Services with WEAK or NO entitlement gating (potential targets):
- `com.apple.TextUnderstanding.SmartReplies.Inference` -- gated by entitlement of same name, but textcomposerd has it in its mach-lookup exceptions
- `com.apple.generativeexperiences.availabilityService` -- availability checking, many daemons have this entitlement
- `com.apple.modelcatalog.catalog` -- model catalog access, gated by `com.apple.modelcatalog.full-access` but widely granted
- `com.apple.spotlightknowledged` -- knowledge store access

### Key findings on access control:
1. **modelmanagerd** uses allowlist enforcement on connecting process paths and has sandbox exceptions
2. **siriknowledged** checks entitlements via `valueForEntitlement:` and sandbox initialization
3. **knowledge-agent** explicitly rejects PIDs lacking `com.apple.coreduetd.allow` entitlement
4. **intelligenceflowd** has the broadest entitlements of any daemon -- it can read ALL TCC permissions

---

## 8. High-Priority Attack Surface Notes

1. **intelligenceflowd** is the highest-value target: `tcc.manager.access.read` for `kTCCServiceAll`, clipboard access, camera, microphone, contacts, calendar, photos, email, HealthKit, HomeKit, shortcuts execution, and 37 Biome data streams. A vulnerability here grants near-complete device access.

2. **callintelligenced** can tap all system audio including telephony, has transcript manipulation capability, and uses `temporary-sandbox`.

3. **textcomposerd** has `NSAllowsArbitraryLoads=true` enabling non-HTTPS network connections.

4. **modelmanagerd** runs as dedicated `_modelmanagerd` user with ANE access and `temporary-sandbox`. It hosts inference provider extensions that could be attack vectors.

5. **generativeexperiencesd** stores external partner credentials (`ExternalPartnerCredentialStorage`) and can force model version switches (`forceAssetVersionSwitch`).

6. **corespeechd** is always-on (KeepAlive) with an `audioinjection.xpc` service that can inject audio into the speech pipeline.

7. Three daemons use `temporary-sandbox` (modelmanagerd, callintelligenced, intelligencetasksd) -- these have weaker isolation than peers with dedicated sandbox profiles.

8. **HostInferenceProviderService.appex** runs as `_modelmanagerd` and handles actual model inference -- it's an ExtensionKit extension, not sandboxed the same way as XPC services.
