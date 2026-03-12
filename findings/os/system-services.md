# Phase 2.3: System Services — Mach Services, XPC, and launchd Analysis

**Date:** 2026-03-12
**Target:** MacBook Neo (A18 Pro / t8140), macOS 26 Tahoe (25D2140)
**Kernel:** xnu-12377.91.3 RELEASE_ARM64_T8140

---

## Summary

Full enumeration of system and user domain services. **2,007 total Mach services** across both domains. Major finding: **Apple Intelligence platform exposes 29+ Mach services and 12+ daemons** — the largest new service surface in macOS Tahoe. The system runs 422 LaunchDaemons and 460 LaunchAgents (882 total launch plists).

---

## Service Inventory Overview

| Domain | Total Services | Active | On-Demand |
|--------|---------------|--------|-----------|
| System | 664 | 407 | 257 |
| User (uid 501) | 1,343 | 885 | 458 |
| **Total** | **2,007** | **1,292** | **715** |

### Launch Plists

| Location | Count | Privilege |
|----------|-------|-----------|
| /System/Library/LaunchDaemons | 422 | root |
| /System/Library/LaunchAgents | 460 | user |
| /Library/LaunchDaemons | 0 | root (third-party) |
| /Library/LaunchAgents | 0 | user (third-party) |
| ~/Library/LaunchAgents | 0 | user (per-user) |

87 daemons run with `KeepAlive` (always running), 325 are on-demand.

### Top Service Namespaces

**System Domain:**
| Namespace | Count | Notes |
|-----------|-------|-------|
| com.apple.coremedia | 14 | Media framework |
| com.apple.icloud | 13 | iCloud services |
| com.apple.system | 12 | Core system |
| com.apple.lsd | 12 | Launch Services |
| com.apple.audio | 12 | Audio stack |
| com.apple.security | 10 | Security services |
| com.apple.SystemConfiguration | 9 | Network config |
| com.apple.mobile | 9 | iOS-heritage mobile services |
| com.apple.aps | 9 | Push notification |

**User Domain:**
| Namespace | Count | Notes |
|-----------|-------|-------|
| com.apple.aps | 73 | Push notifications (largest!) |
| com.apple.private | 54 | Private APIs |
| com.apple.proactive | 38 | Proactive suggestions |
| com.apple.siri | 29 | Siri/voice assistant |
| com.apple.ScreenTimeAgent | 16 | Screen Time |
| com.apple.suggestd | 14 | Suggestions daemon |
| **com.apple.intelligenceplatform** | **14** | **Apple Intelligence (NEW)** |
| com.apple.telephonyutilities | 13 | Phone/FaceTime |
| com.apple.passd | 13 | Apple Pay |
| com.apple.coreservices | 13 | Core Services |
| com.apple.assistant | 13 | Siri assistant |
| **com.apple.generativeexperiences** | **12** | **Generative AI (NEW)** |
| com.apple.dt | 12 | Developer tools |
| com.apple.corespotlight | 12 | Spotlight |

---

## Apple Intelligence Services (NEW — Major Finding)

### 29 Mach Services

macOS Tahoe introduces a substantial Apple Intelligence service layer:

**Intelligence Platform (14 services):**
- `com.apple.intelligenceplatform.AssetRegistry` — model asset management
- `com.apple.intelligenceplatform.EntityResolution` — entity recognition
- `com.apple.intelligenceplatform.EventLog` — event logging
- `com.apple.intelligenceplatform.Feedback` — user feedback
- `com.apple.intelligenceplatform.InferenceSupport` — model inference
- `com.apple.intelligenceplatform.Internal` — internal API
- `com.apple.intelligenceplatform.InternalBiome` — biome data
- `com.apple.intelligenceplatform.KGSimulation` — knowledge graph simulation
- `com.apple.intelligenceplatform.Knosis` — knowledge service
- `com.apple.intelligenceplatform.KnowledgeConstruction` — knowledge building
- `com.apple.intelligenceplatform.Lighthouse` — attention/relevance
- `com.apple.intelligenceplatform.Sysdiagnose` — diagnostics
- `com.apple.intelligenceplatform.View` — data views
- `com.apple.intelligenceplatform.Coordination` — orchestration

**Intelligence Flow (8 services):**
- `com.apple.intelligenceflow.orchestrator` — main orchestration
- `com.apple.intelligenceflow.internal` — internal API
- `com.apple.intelligenceflow.context` — context collection
- `com.apple.intelligenceflow.contextIntelligence` — contextual AI
- `com.apple.intelligenceflow.querydecoration` — query enhancement
- `com.apple.intelligenceflow.snippet-streaming` — streaming output
- `com.apple.intelligenceflow.toolbox` — tool calling
- `com.apple.intelligenceflow.transcript-entity-querying` — transcript analysis
- `com.apple.intelligenceflow.uiContext` — UI context

**Generative Experiences (12 services):**
- `com.apple.generativeexperiences.availabilityService` — feature gating
- `com.apple.generativeexperiences.classification` — content classification
- `com.apple.generativeexperiences.externaltextcomposition` — external text gen
- `com.apple.generativeexperiences.generativeexperiencessession` — session management
- `com.apple.generativeexperiences.retriever` — RAG/retrieval
- `com.apple.generativeexperiences.summarization` — text summarization
- `com.apple.generativeexperiences.textcomposition` — text generation
- `com.apple.generativeexperiences.ExternalPartnerCredentialStorage` — partner credentials
- `com.apple.generativeexperiences.corefollowup` — follow-up actions
- `com.apple.generativeexperiences.FailureTracking` — failure telemetry
- `com.apple.generativeexperiences.availability.internal` — internal feature flags
- `com.apple.generativeexperiences.sysdiagnose` — diagnostics

**Related AI/ML Services:**
- `com.apple.ciphermld` — CipherML (on-device inference framework)
- `com.apple.callintelligenced.service` — call transcription intelligence
- `com.apple.uiintelligencesupport.agent` — UI intelligence
- `com.apple.siri.intelligence-tool-helper-service` — Siri AI tools
- `com.apple.siri.orchestration.intelligencesession` — Siri+AI integration
- `com.apple.suggestd.mail-intelligence` — mail summarization

### Intelligence Platform Daemons

| Daemon | Type | Notes |
|--------|------|-------|
| intelligenceplatformd | LaunchAgent | Biome data processing, AppIntents, entity tagging |
| intelligenceflowd | LaunchAgent | Feature-flagged (IntelligenceFlow), device upgrade migration |
| generativeexperiencesd | LaunchAgent | Periodic tasks, availability updates, out-of-space handling |
| intelligencecontextd | LaunchAgent | Context collection |
| intelligencetasksd | LaunchAgent | Background intelligence tasks |
| knowledgeconstructiond | LaunchAgent | Knowledge graph construction |
| ciphermld | LaunchDaemon | CipherML model cache cleaning (daily), rotation (12hr) |
| siriinferenced | LaunchAgent | On-device Siri inference |
| textcomposerd | LaunchAgent | Text generation/composition |
| aned | LaunchDaemon | ANE daemon, IOKit user access entitlement |
| aneuserd | LaunchDaemon | ANE user-facing daemon |

### Security Implications

1. **ExternalPartnerCredentialStorage**: Stores third-party AI provider credentials — credential theft target
2. **intelligenceflow.toolbox**: Tool-calling framework — potential for injection/confused deputy
3. **generativeexperiences.retriever**: RAG retrieval — data exfiltration vector
4. **intelligenceflow.querydecoration**: Modifies queries — manipulation target
5. **ciphermld model rotation**: Periodic model updates — supply chain target
6. **Feature flags control availability**: `IntelligenceFlow/IntelligenceFlow` flag gates entire subsystem

---

## Exclave Services

**alwaysonexclavesd** — Always-on Exclave daemon:
- Runs in `com.apple.conclave.AlwaysOnExclaves` conclave
- `KeepAlive` with crash recovery (Crashed=true, SuccessfulExit=false)
- Provides `com.apple.alwaysonexclaves` Mach service
- This is the userspace coordinator for the Exclave coprocessor framework

---

## Security Services

### Active Security Services in System Domain

| Service | State | Notes |
|---------|-------|-------|
| com.apple.tccd.system | Active | TCC (Transparency, Consent, Control) |
| com.apple.security.syspolicy.exec | Active | Executable policy (Gatekeeper) |
| com.apple.security.syspolicy.kext | Active | Kext policy |
| com.apple.security.syspolicy | Active | General system policy |
| com.apple.authd | Active | Authorization framework |
| com.apple.trustd | Active | Certificate trust evaluation |
| com.apple.trustdFileHelper | Active | Trustd file helper |
| com.apple.sandboxd | Active | Sandbox enforcement |
| com.apple.amfi.nsxpc | Active | AMFI (Apple Mobile File Integrity) XPC |
| com.apple.endpointsecurity.* | Active | Endpoint Security framework |
| com.apple.applekeystored | Active | Key storage daemon |
| com.apple.biometrickitd | Active | Touch ID/biometric |
| com.apple.security.cryptexd | Active | Cryptex management |

### On-Demand Security Services

| Service | Notes |
|---------|-------|
| com.apple.amfi.xpc | AMFI on-demand XPC |
| com.apple.amfi.lockdown | AMFI lockdown mode |
| com.apple.security.agent.login | SecurityAgent (auth UI) |
| com.apple.security.authhost | Authorization host |
| com.apple.security.authtrampoline | Auth privilege escalation |

### Key Security Daemon Configurations

- **securityd**: Runs as root, `MinimalBootProfile` (early boot), provides `com.apple.SecurityServer`
- **securityd.system**: Recovery-only variant, provides `com.apple.securityd.systemkeychain`, has DEBUGSCOPE env
- **trustd**: Runs as root, `Adaptive` priority, has DEBUGSCOPE and WAIT4DEBUGGER env vars
- **xprotectd**: `KeepAlive` always-on, no pressured exit (critical service)
- **cryptexd**: Conditional load (`rem` boot mode), path-state keep-alive

**Note:** `securityd.system` and `trustd` both have debug environment variables set (DEBUGSCOPE, WAIT4DEBUGGER). While WAIT4DEBUGGER=NO, the presence of these suggests debug infrastructure is compiled in.

---

## Siri Services (29 services)

The Siri stack has expanded significantly for Apple Intelligence integration:

- **Orchestration**: sirix, capabilities, intelligencesession
- **Voice**: ssrvtuitrainingservice, voiceprofilemanager, localspeechrecognitionbridge
- **Context**: contextcollector, context.service, attendingstates
- **Execution**: execution_service, flowtools, shared_flow_plugin_service
- **AI Integration**: intelligence-tool-helper-service, inference.EntityMatcher
- **External**: external_request, tether, invoke

---

## XPC Services

- **96 XPC services** embedded in public frameworks (/System/Library/Frameworks)
- **284 XPC services** in private frameworks (/System/Library/PrivateFrameworks)
- **380 total embedded XPC services**
- No top-level XPC services in /System/Library/XPCServices (all embedded in frameworks)

---

## ANE (Neural Engine) Services

Two daemons manage the Neural Engine:
- **aned**: System daemon with `com.apple.ane.iokit-user-access` entitlement, IOKit matching
- **aneuserd**: User-facing ANE daemon

The ANE daemon launches on IOKit device matching and LaunchServices application events — activates when any app registers/changes state.

---

## Security Implications Summary

### High Priority

1. **Apple Intelligence: 29+ services, 12+ daemons** — largest new attack surface. Includes external partner credential storage, tool-calling, retrieval, and text generation. Most run in user domain without KeepAlive (crash = restart on demand).

2. **2,007 Mach services total** — massive IPC surface. Each service potentially accessible to any process in the same domain unless sandbox-restricted.

3. **Push notifications (73 APS services)** — the largest single namespace in user domain. APS is historically targeted for notification spoofing.

4. **Debug env vars in security daemons** — trustd and securityd.system have DEBUGSCOPE enabled, suggesting debug code paths are present in production.

5. **alwaysonexclavesd** — always-on Exclave coordinator with crash recovery. Compromise = persistent Exclave access.

### Medium Priority

6. **generativeexperiences.ExternalPartnerCredentialStorage** — stores third-party AI credentials.
7. **Feature flag gating** — Intelligence subsystem gated by feature flags; flag manipulation could enable/disable AI features.
8. **ciphermld model rotation** — 12-hour rotation cycle for ML models; supply chain vector.
9. **87 KeepAlive daemons** — always-running, higher-value persistent targets.
10. **SecurityAgent runs as _securityagent user** — separate privilege domain for auth UI.

### Low Priority

11. **No third-party LaunchDaemons/Agents** — clean system, no third-party attack surface.
12. **IOFireWire/IOAudio planes empty** — no legacy attack surface.

---

## Artifacts

- `artifacts/system-services/launchctl-system-domain.txt` — Full system domain dump (1,559 lines)
- `artifacts/system-services/launchctl-user-domain.txt` — Full user domain dump (1,460 lines)
- `artifacts/system-services/launchctl-list.txt` — Running job list (498 jobs)
- `artifacts/system-services/mach-services-system.txt` — System Mach services (664)
- `artifacts/system-services/mach-services-user.txt` — User Mach services (1,343)
- `artifacts/system-services/launch-daemons.txt` — System daemon names (422)
- `artifacts/system-services/launch-agents.txt` — System agent names (460)
