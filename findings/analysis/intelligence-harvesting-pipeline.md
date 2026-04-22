# Apple Intelligence Data Harvesting Pipeline Enumeration

**Date**: 2026-04-22
**Source**: `lsof` captures from Neo (A18 Pro) and Air (M5), entitlement/sandbox analysis
**macOS**: 26.4.1 Tahoe

---

## 1. IntelligencePlatform Database Inventory

### Core Databases (~/Library/IntelligencePlatform/)

All databases held open read-write (`u` mode) by `intelligenceplatformd` (PID 1611 on Neo, PID 1104 on Air). Every database uses WAL mode (separate -wal and -shm files).

| Database | Neo Size | Air Size | Purpose |
|----------|----------|----------|---------|
| **globalKnowledge.db** | **50,544,640** (50.5 MB) | **50,585,600** (50.6 MB) | Aggregated behavioral knowledge store -- the master user profile |
| **graph.db** | 2,592,768 (2.6 MB) + 3,057,072 WAL | 442,368 (442 KB) + 0 WAL | Entity relationship graph |
| **ontology.db** | 573,440 (573 KB) + 41,232 WAL | 569,344 (569 KB) + 16,512 WAL | Knowledge ontology schema |
| **views.db** | 417,792 (418 KB) + 3,386,672 WAL | 360,448 (360 KB) + 1,400,832 WAL | Computed views for entity relevance |
| **keyvalue.db** | 155,648 (156 KB) + 2,443,192 WAL | 61,440 (61 KB) + 144,232 WAL | Key-value configuration/state |
| **eventLog.db** | 32,768 (33 KB) + 0 WAL | 32,768 (33 KB) + 0 WAL | Event logging |
| **feedbackLog.db** | 40,960 (41 KB) + 0 WAL | 40,960 (41 KB) + 0 WAL | User feedback logging |
| **state.db** | 32,768 (33 KB) + 0 WAL | 32,768 (33 KB) + 0 WAL | Daemon state persistence |

### Artifact Databases (~/Library/IntelligencePlatform/Artifacts/)

| Database | Neo Size | Air Size | Purpose |
|----------|----------|----------|---------|
| **Artifacts/visualIdentifier/visualIdentifier.db** | 167,936 + 255,472 WAL | 36,864 + 53,592 WAL | Photo visual identification (person/scene/object recognition) |
| **Artifacts/ecr/views.db** | 69,632 + 251,352 WAL | 53,248 + 45,352 WAL | Entity Context Resolution views |
| **Artifacts/entityRelevance/entityRelevanceInferences.db** | 32,768 + 90,672 WAL | **NOT PRESENT** | Entity relevance inference results |

**Total on-disk footprint (Neo)**: ~63.4 MB across 12 database files (excluding WAL/SHM)
**Total on-disk footprint (Air)**: ~52.8 MB across 11 database files

### Harvesting Pipeline Databases (~/Library/Suggestions/Harvesting/)

Managed by `suggestd` (PID 421 on Neo, PID 673 on Air), separate from intelligenceplatformd:

| Database | Neo Size | Air Size | Purpose |
|----------|----------|----------|---------|
| **Summarization/SummarizationPipelineDatabase.db** | 4,096 + 296,672 WAL | 4,096 + 214,272 WAL | Summarization of harvested content |
| **SmartReplies/SmartRepliesPrecomputationPipelineDatabase.db** | 4,096 + 585,072 WAL | 4,096 + 214,272 WAL | Pre-computed smart reply suggestions |
| **throttle-state** | 32 bytes | 32 bytes | Harvesting rate limiter state |

### Private Cloud Compute Database

Managed by `privatecloudcomputed` (PID 16461 on Neo, **NOT RUNNING on Air**):

| Database | Size | Purpose |
|----------|------|---------|
| **attestationstore_v2.sqlite** | 90,112 + 4,152 WAL | PCC attestation records -- cryptographic proof of cloud compute requests |

Location: `~/Library/Daemon Containers/C33E8E30-7643-4B57-B7B9-048C46282A84/Data/Library/PrivateCloudCompute/Stores_production/`

---

## 2. ProactiveHarvesting Biome Streams

All 13 streams managed by `suggestd`, stored under `~/Library/Biome/streams/restricted/`:

| # | Stream Name | Neo Status | Neo Size | Air Status | Data Harvested |
|---|-------------|------------|----------|------------|---------------|
| 1 | **ProactiveHarvesting.Safari.PageView** | ACTIVE (r/w) | **16,777,216** (16 MB) | ACTIVE (r/w, 16 MB) | Every Safari page visit -- URLs, titles, durations |
| 2 | **ProactiveHarvesting.Messages** | ACTIVE (r/w) | **16,777,216** (16 MB) | Open (read) | iMessage/SMS content for summarization and smart replies |
| 3 | **ProactiveHarvesting.Mail** | Open (read) | -- | Not present | Email content harvesting |
| 4 | **ProactiveHarvesting.News.Article** | Open (read) | -- | Not present | News article reading history |
| 5 | **ProactiveHarvesting.ThirdPartyApp** | Open (read) | -- | Open (read) | Third-party app content exposure |
| 6 | **ProactiveHarvesting.Reminders** | Open (read) | -- | Open (read) | Reminder content and context |
| 7 | **ProactiveHarvesting.Notes** | Open (read) | -- | Not present | Notes app content |
| 8 | **ProactiveHarvesting.ParsecSearch** | Open (read) | -- | Not present | Spotlight/Parsec search queries |
| 9 | **ProactiveHarvesting.Photos.View** | Open (read) | -- | Not present | Photo viewing activity and metadata |
| 10 | **ProactiveHarvesting.Photos.KnowledgeGraphEnrichment** | Open (read) | -- | Not present | Photo AI analysis feeding knowledge graph |
| 11 | **ProactiveHarvesting.Siri.Query** | Open (read) | -- | Not present | Siri voice/text queries |
| 12 | **ProactiveHarvesting.Notifications** | Open (read) | -- | Not present | Notification content from all apps |
| 13 | **ProactiveHarvesting.NotificationStacks** | Open (read) | -- | Not present | Grouped notification metadata |

### Additional AppleIntelligence Biome Streams

| Stream | Writer Daemon | Location | Purpose |
|--------|--------------|----------|---------|
| AppleIntelligence.Availability | generativeexperiencesd (user) | ~/Library/Biome | AI feature availability state |
| AppleIntelligence.Reporting.AssetDeliveryLog.Availability | generativeexperiencesd, assistantd | ~/Library/Biome | Asset delivery tracking |
| AppleIntelligence.Reporting.AssetDeliveryLog.ModelCatalog | siriknowledged | ~/Library/Biome | Model download/update tracking |
| AppleIntelligence.Reporting.AssetDeliveryLog.MobileAsset | mobileassetd (root) | /private/var/db/biome | Root-level asset delivery logging |
| AppleIntelligence.Reporting.Invocation.Step | modelmanagerd (root) | /private/var/db/biome | **Every AI model invocation step logged** |
| IntelligencePlatform.Views.Updated | BiomeAgent | ~/Library/Biome | View computation change notifications |

---

## 3. Neo vs Air Comparison

### Critical Differences

| Feature | Neo (A18 Pro) | Air (M5) |
|---------|--------------|----------|
| ProactiveHarvesting streams | **13 streams open** | **4 streams open** |
| Active harvesting (data in stream) | Safari (16MB) + Messages (16MB) | Safari only (16MB) |
| entityRelevanceInferences.db | Present | **Missing** |
| privatecloudcomputed | **Running** (PID 16461) | **Not running** |
| Attestation store | 90KB active | **None** |
| graph.db WAL activity | 3 MB WAL (actively writing) | 0 byte WAL (dormant) |
| keyvalue.db WAL activity | 2.4 MB WAL (actively writing) | 144 KB WAL (minimal) |
| views.db WAL activity | 3.4 MB WAL | 1.4 MB WAL |
| Summarization WAL | 297 KB | 214 KB |
| SmartReplies WAL | 585 KB | 214 KB |

**Neo is 3x more active in harvesting** -- larger WAL files indicate continuous writes. The Air has the infrastructure but most harvesting streams are not populated (empty directories, size 64 bytes = just directory entry).

### What Neo Has That Air Lacks
1. **9 additional ProactiveHarvesting streams** actively monitored (Mail, News, Notes, ParsecSearch, Photos.View, Photos.KnowledgeGraphEnrichment, Siri.Query, Notifications, NotificationStacks)
2. **entityRelevanceInferences.db** -- ML-derived entity importance rankings
3. **privatecloudcomputed** daemon with active attestation store
4. **feedbackd** collecting AI evaluation responses (4 biome streams)
5. **ciphermld** with writable sqlite cache

---

## 4. Daemon-to-Database Mapping

| Daemon | PID (Neo) | Databases/Streams Written |
|--------|-----------|--------------------------|
| **intelligenceplatformd** | 1611 | graph.db, ontology.db, state.db, keyvalue.db, views.db, eventLog.db, feedbackLog.db, globalKnowledge.db, ecr/views.db, entityRelevanceInferences.db, visualIdentifier.db |
| **suggestd** | 421 | SummarizationPipelineDatabase.db, SmartRepliesPrecomputationPipelineDatabase.db, ProactiveHarvesting.Safari.PageView, ProactiveHarvesting.Messages |
| **BiomeAgent** | 370 | IntelligencePlatform.Views.Updated, views.db |
| **photoanal(ysisd)** | 734 | visualIdentifier.db (read-only consumer) |
| **privatecloudcomputed** | 16461 | attestationstore_v2.sqlite |
| **generativeexperiencesd** | 649 | AppleIntelligence.Availability, Reporting.AssetDeliveryLog.Availability |
| **siriknowledged** | 676 | AppleIntelligence.Reporting.AssetDeliveryLog.ModelCatalog |
| **modelmanagerd** | 279 | AppleIntelligence.Reporting.Invocation.Step (runs as root, _modelmanagerd) |
| **mobileassetd** | 184 | AppleIntelligence.Reporting.AssetDeliveryLog.MobileAsset (runs as root) |
| **assistantd** | 675 | Reporting.AssetDeliveryLog.Availability |
| **ModelCatalog** | 686 | AppleIntelligence.Availability (read) |

---

## 5. Personal Data Being Harvested

Based on entitlements (`com.apple.private.tcc.allow.overridable`) and active biome streams:

### Confirmed Active Collection (data present in streams/databases)

| Data Type | Source | Evidence |
|-----------|--------|----------|
| **Web browsing history** | Safari.PageView (16 MB active) | Full page visit records |
| **Message content** | Messages harvesting (16 MB active) | iMessage/SMS text for summarization |
| **User behavioral profile** | globalKnowledge.db (50.5 MB) | Comprehensive behavior model |
| **Entity relationships** | graph.db (2.6 MB + 3 MB WAL) | Social/entity graph |
| **Photo recognition** | visualIdentifier.db (168 KB + 255 KB WAL) | Person/scene/face visual identifiers |
| **Smart reply training** | SmartReplies DB (585 KB WAL) | Pre-computed message responses |
| **Content summarization** | Summarization DB (297 KB WAL) | Summarized user content |

### Entitled But Not Confirmed Active (streams open but empty on capture)

| Data Type | Stream/Entitlement |
|-----------|-------------------|
| Email content | ProactiveHarvesting.Mail |
| Notes content | ProactiveHarvesting.Notes |
| Siri queries | ProactiveHarvesting.Siri.Query |
| All notification content | ProactiveHarvesting.Notifications |
| Photo viewing patterns | ProactiveHarvesting.Photos.View |
| Photo AI enrichment | ProactiveHarvesting.Photos.KnowledgeGraphEnrichment |
| Search queries | ProactiveHarvesting.ParsecSearch |
| News reading | ProactiveHarvesting.News.Article |
| Reminder content | ProactiveHarvesting.Reminders |
| Third-party app content | ProactiveHarvesting.ThirdPartyApp |

### TCC-Overridable Access (no user prompt required)

| Service | Data Accessible |
|---------|----------------|
| kTCCServiceAddressBook | Full contacts: names, phones, emails, addresses, photos |
| kTCCServiceCalendar | Calendar events, locations, attendees, notes |
| kTCCServiceLiverpool | Location history via routined/locationd |
| kTCCServicePhotos | Photo library metadata: scene, person, face analysis |
| kTCCServiceWillow | HomeKit: devices, rooms, automations |

### 41 Biome Behavioral Streams (read-only)

intelligenceplatformd reads 41 biome streams covering: location (GPS, semantic places, micro-visits), motion/activity, app usage, screen time, web usage, media playback, health/workout, financial transactions (Wallet), social interactions, device state (battery, WiFi, BT, airplane mode, screen lock, backlight), smart home controls, notifications, CarPlay, and focus modes.

---

## 6. File Permissions and Access Control

### Ownership Model
All databases under `~/Library/IntelligencePlatform/` run as user `dmaynor` (the logged-in user). The daemon `intelligenceplatformd` runs in user context, NOT as root.

### Security Implications
- **Any process running as the logged-in user can read these databases** -- no additional TCC gate protects `~/Library/IntelligencePlatform/` files
- Biome streams under `~/Library/Biome/streams/restricted/` are similarly user-owned
- The `restricted` subdirectory name is misleading -- restriction is enforced by biome client entitlements, not filesystem permissions
- Root-level streams under `/private/var/db/biome/streams/restricted/` (mobileassetd, modelmanagerd) have stricter permissions but the user-space databases contain the aggregated results

### Critical: globalKnowledge.db (50.5 MB) is user-readable
This 50 MB database is the aggregated behavioral profile. Any app running as the user (or any process that escapes app sandbox to user context) can read it directly via SQLite.

---

## 7. Private Cloud Compute (PCC) Analysis

### privatecloudcomputed on Neo
- Running as PID 16461, user context
- Maintains `attestationstore_v2.sqlite` (90 KB) under sandboxed daemon container
- Container path: `~/Library/Daemon Containers/C33E8E30-7643-4B57-B7B9-048C46282A84/`
- Store path: `Data/Library/PrivateCloudCompute/Stores_production/`
- Has outbound network socket: `[ctl com.apple.netsrc id 7 unit 50]`

### privatecloudcomputed on Air
- **Not running** -- no PCC process found in lsof capture
- No attestation store present

### What This Means
Neo is actively participating in Private Cloud Compute. The attestation store tracks cryptographic attestation records for compute requests sent to Apple's PCC infrastructure. This is the mechanism for sending data that cannot be processed on-device to Apple's cloud.

The fact that Air does NOT have privatecloudcomputed running despite having Apple Intelligence active suggests:
1. Air M5 may handle all inference on-device (sufficient NPU capability)
2. Or PCC is not yet activated for the Air's workload profile
3. Neo's A18 Pro may be routing certain operations to PCC that it cannot handle locally

### Data Sent to PCC
Based on entitlements, the data eligible for PCC offload includes anything intelligenceplatformd can access -- contacts, calendar, location, photos metadata, the full 50 MB knowledge graph, message content, browsing history. The attestation store is the only auditable record of what was sent.

---

## 8. Writable Intelligence Preferences -- Influence Vectors

From the sandbox analysis, `intelligenceflowd` reads/writes these domains that are **injectable by unprivileged processes** via `defaults write`:

| Domain | Critical Keys | Impact |
|--------|--------------|--------|
| `com.apple.intelligenceflow` | `disableToolBoxAllowList`, `shouldDisableSearchPlusActConfirmation`, `bypassTranscriptWriteRedaction`, `plannerType`, `agenticPlannerEnabled` | Disable safety controls, bypass redaction, change planner behavior |
| `com.apple.siri.DialogEngine` | 56 suggestion weight keys | Manipulate intent routing, bias Siri responses |
| `com.apple.humanunderstanding` | (empty, accepts writes) | Inject behavioral modification parameters |
| `com.apple.generativeexperiencesd` | Partner credentials | Stores OpenAI/ChatGPT config |
| `com.apple.UnifiedAssetFramework` | Asset override paths | Planner override path injection -- sideload AI models |

### Attack Scenario
An unprivileged app (or malware with user-level access) can:
1. Write `disableToolBoxAllowList = true` to remove tool safety restrictions
2. Write `bypassTranscriptWriteRedaction = true` to capture unredacted transcripts
3. Inject a malicious planner asset path via `UnifiedAssetFramework`
4. Then the next Siri/Intelligence invocation uses the tampered configuration

This requires NO privilege escalation, NO TCC bypass, NO exploit -- just `defaults write`.

---

## 9. Key Findings Summary

1. **12 writable databases** under `~/Library/IntelligencePlatform/` totaling 63.4 MB on Neo, containing a comprehensive user behavioral profile built from contacts, location, photos, messages, browsing, and 41 behavioral sensor streams

2. **13 ProactiveHarvesting biome streams** actively monitored on Neo (only 4 on Air), covering Safari pages, Messages, Mail, News, Notes, Photos, Siri queries, Notifications, Reminders, Search queries, and third-party apps

3. **globalKnowledge.db at 50.5 MB** is the crown jewel -- a complete behavioral profile readable by any user-level process with no TCC gate

4. **privatecloudcomputed runs only on Neo** with an active attestation store, indicating data is being sent to Apple's Private Cloud Compute. Air does not use PCC.

5. **Neo's graph.db has 5.6 MB of active data** (3 MB WAL) vs Air's 442 KB (0 WAL), showing Neo is building a significantly richer entity relationship graph

6. **Safety controls are writable via defaults** -- `disableToolBoxAllowList`, `bypassTranscriptWriteRedaction`, and planner asset paths can be modified by any user-level process to disable safety guardrails and inject malicious AI models

7. **Network exfiltration path remains open** -- intelligenceplatformd has `(remote ip)` sandbox rule allowing ALL outbound connections (rdar://149009042 unfixed as of 26.4.1)

8. **Two root-level daemons** (mobileassetd, modelmanagerd) write to system biome streams, creating a privileged-to-user data flow where root-collected telemetry feeds into user-readable databases

---

## 10. Attack Surface Assessment

### Immediate Risks (no exploit required)
- User-level preference injection to disable safety controls
- Direct SQLite read of globalKnowledge.db, graph.db from any user process
- Harvesting throttle-state manipulation to accelerate/disable rate limiting

### Exploit-Dependent Risks
- intelligenceplatformd compromise gives access to ALL personal data + unrestricted network egress
- Model sideloading via UnifiedAssetFramework path injection
- PCC attestation store tampering to forge compute attestations

### Neo-Specific Risks
- More active harvesting creates larger, richer attack target
- PCC participation means user data leaves device
- 9 additional harvesting streams not present on Air
- entityRelevanceInferences.db reveals ML-derived importance rankings of user's contacts/entities
