# Live Runtime State Comparison: Neo (A18 Pro) vs Air (M5)

**Date**: 2026-04-22
**Source**: `sudo lsof` captures taken same day
**Neo**: 13,440 lines, ~452 processes
**Air**: 11,910 lines, ~418 processes

---

## 1. Processes Unique to Each Machine

### Neo (A18 Pro) Only -- 42 unique process names

| Process | What It's Doing |
|---------|----------------|
| **ANEStorageMaintainer** | Apple Neural Engine storage maintenance XPC service -- manages on-device ML model cache |
| **ciphermld** | Cipher ML daemon -- has writable sqlite cache in sandboxed container, network policy active |
| **corecaptured** | 17 open writable file handles logging WiFi/BT firmware: pcapng captures, driver logs, firmware logs, roam logs, ICS logs, debug UART. All under `/private/var/log/CoreCapture/` for **KalWLAN** (Sunrise) and **KalBluetooth** (SunriseBT) drivers |
| **ecosystemd** | Reading Trial/Treatment config (`PICKLED_RIND_BEACON`), Ecosystem.framework -- device ecosystem coordination |
| **feedbackd** | Reading 4 Biome streams: `Feedback.EvaluationResponse`, `Feedback.TextToTextEvaluationData`, `Feedback.TextToImageEvaluationData`, `Feedback.TextImageToImageEvaluationData` -- AI feedback collection |
| **GamePolicyDaemon** | Game policy enforcement, loaded appearance bundles |
| **griddatad** | Grid data daemon, minimal footprint |
| **mlruntimed** | ML runtime daemon -- orchestrates on-device model execution |
| **privatecloudcomputed** | **Critical**: Writing `attestationstore_v2.sqlite` in sandboxed container under `PrivateCloudCompute/Stores_production/` -- Private Cloud Compute attestation |
| **RemoteManagementAgent** | Writing `RemoteManagement.sqlite` -- MDM/remote management state |
| **wifivelocityd** | Root daemon with UDP socket (`*:*`), WiFi performance measurement using MCXToolsInterface |
| **writeconfig** | SystemAdministration.framework XPC service for writing system configuration |
| **XProtect + XprotectService** | XProtect actively loaded with `libXProtectPayloads.dylib`, csparser, BridgeService |
| **userfsd** | UserFS filesystem daemon, CWD in UserFS.framework/PlugIns |
| **avatarsd** | Writing `avatars.db` (Animoji/Memoji CoreData backend) with 9+ open FDs |
| **ssh-agent** | Running on Neo, not Air (Air has `sshd-session` instead -- active inbound SSH) |
| **tipsd** | Tips daemon writing Cache.db and httpstorages |
| **spindump_agent** | Performance sampling agent |
| **usbnotifier** | USB device notification daemon |
| **IMAutomaticHistoryDeletion** | iMessage automatic history cleanup |
| **MessagesBlastDoor** | Messages sandboxed parser (not HubbleBlastDoor) |
| **SafariContentBlocker** | Safari content blocking engine |
| **SpeechSynthesisServer** | TTS synthesis server |

### Air (M5) Only -- 10 unique process names

| Process | What It's Doing |
|---------|----------------|
| **centaurid** | Centauri daemon -- coordinates with AppleCentauri driver extensions (Alpha, Beta, Control .dext). **This is Thunderbolt/USB4 controller firmware management unique to M-series** |
| **AppleCentauri (3 dexts)** | `AppleCentauriAlpha.dext`, `AppleCentauriBeta.dext`, `AppleCentauriControl.dext` -- Thunderbolt controller driver extensions |
| **ChatGPT + ChatGPTHelper** | Third-party app with Metal shader caches, WebRTC (LiveKitWebRTC), Sparkle updater, writing httpstorages.sqlite |
| **HubbleBlastDoorService** | Messages BlastDoor variant (Hubble = different sandbox profile than Neo's MessagesBlastDoor) |
| **ThunderboltAccessoryUpdaterService** | Thunderbolt accessory firmware update XPC service |
| **VTDecoderXPCService** | Video decoder using **AGXMetalG17G** (M5 GPU), Metal shader caches active |
| **CallHistoryPluginHelper** | Call history database with `CallHistory.storedata` open for write |
| **GeneralSettingsExtension** | System Preferences extension with icon service store active |
| **sshd-session** | Active inbound SSH session (ESTABLISHED connections), audit trail active |
| **syslogd** | Listening on UDP:52469 (not present as listener on Neo) |

---

## 2. Network Listeners Unique to Each Machine

### Shared listeners (both machines)
- `launchd` root: TCP *:22 (SSH), UDP *:137, *:138 (NetBIOS)
- `ControlCenter`: TCP *:5000, *:7000 (AirPlay)
- `mDNSResponder`: UDP *:5353
- `rapportd`: UDP *:3722
- Various UDP sockets for `airportd`, `sharingd`, `wifip2pd`, `homed`, `identityservicesd`

### Neo-only listeners
| Listener | Port | Note |
|----------|------|------|
| `rapportd` | TCP *:49496 (IPv4+IPv6) | Single rapportd listener |
| `symptomsd` | TCP *:52606 | Network diagnostics |
| `wifivelocityd` | UDP *:* | WiFi performance measurement (root) |

### Air-only listeners
| Listener | Port | Note |
|----------|------|------|
| `rapportd` | TCP *:49152, *:57325, *:57326 | **3 listeners** vs Neo's 1 -- more active device pairing |
| `symptomsd` | TCP *:57320 | Same service, different port |
| `syslogd` | UDP *:52469 | Remote syslog receiver (not on Neo) |

**Key difference**: Air has 3x the rapportd TCP listeners, suggesting more active Continuity/Handoff/AirDrop pairing sessions.

---

## 3. Databases Actively Being Written

### Neo-only writable databases (security-relevant)

| Database | Process | Significance |
|----------|---------|-------------|
| `attestationstore_v2.sqlite` | privatecloudcomputed | **PCC attestation store** -- validates cloud compute nodes |
| `cache.sqlite` (ciphermld container) | ciphermld | Cipher ML model cache |
| `RemoteManagement.sqlite` | RemoteManagementAgent | MDM state database |
| `avatars.db` | avatarsd | Animoji/Memoji data (9+ FDs, heavily written) |
| `DifferentialPrivacyClassC.db` | dprivacyd | Differential privacy data collection |
| `intelligentRouting.sqlite` | intelligentroutingd | AI request routing decisions |
| `IntelligencePlatform/*` (12+ DBs) | knowledgeconstructiond | **Massive**: graph.db, ontology.db, keyvalue.db, state.db, views.db, eventLog.db, feedbackLog.db, globalKnowledge.db, features.db, inferred_triples.db, entityRelevanceInferences.db, scoredTopics*.db |
| `ids-firewall-identityservicesd.db` | identityservicesd | Identity services firewall state |
| `milo.db` | milod | ML inference/learning orchestration |
| `ContentBlockerStatistics.db` | Safari | Content blocker stats |
| `com.apple.amsondevicestoraged` | amsondevicestoraged | Device storage management |
| `com.apple.ctcategories.service` (root) | Categories | Content categorization running as **root** |

### Air-only writable databases

| Database | Process | Significance |
|----------|---------|-------------|
| `CallHistory.storedata` | CallHistoryPluginHelper | Call history (not on Neo) |
| `com.openai.chat/httpstorages.sqlite` | ChatGPT | Third-party app database |
| `VUIndex.sqlite` (2 instances) | mediaanalysisd | Visual Understanding index for both main and Syndication photo libraries |
| `com.apple.akd/httpstorages.sqlite` | akd | Auth kit daemon HTTP storage |

### Both machines writing (shared)
- Keychain databases, ScreenTime stores, routined caches, Spotlight stores, syncdefaultsd KVS, CloudPhoto databases, reminder stores, trust/transparency analytics

---

## 4. Biome Streams Comparison

### Neo-only biome streams (user Library)
- `Feedback.EvaluationResponse` -- AI output quality feedback
- `Feedback.TextToTextEvaluationData` -- Text generation evaluation
- `Feedback.TextToImageEvaluationData` -- Image generation evaluation  
- `Feedback.TextImageToImageEvaluationData` -- Image editing evaluation
- `ProactiveHarvesting.Mail` -- Mail content harvesting for AI
- `ProactiveHarvesting.News.Article` -- News content harvesting
- `ProactiveHarvesting.Notes` -- Notes content harvesting
- `ProactiveHarvesting.Notifications` -- Notification harvesting
- `ProactiveHarvesting.NotificationStacks` -- Notification stack harvesting
- `ProactiveHarvesting.ParsecSearch` -- Search query harvesting
- `ProactiveHarvesting.Photos.KnowledgeGraphEnrichment` -- Photo knowledge graph
- `ProactiveHarvesting.Photos.View` -- Photo viewing behavior
- `ProactiveHarvesting.Siri.Query` -- Siri query harvesting
- `Safari.AutoPlay` -- Safari autoplay state
- `Safari.WebPagePerformance` -- Web performance telemetry
- `Safari.WindowProxy` -- Safari window proxy state
- `_DKEvent.Wifi.Connection` -- WiFi connection events

### Air-only biome streams
- `App.WebUsage` -- Web usage tracking (not on Neo)
- `Device.Wireless.BluetoothNearbyDevice` -- BT device proximity
- `MobileAsset.LifeCycle.InstrumentationEvent` -- Asset lifecycle events (system-level)

### Neo-only system biome streams (via assistantd)
- `AppleIntelligence.Reporting.AssetDeliveryLog.Availability` -- AI asset delivery tracking
- `Siri.SELFProcessedEvent` -- Siri SELF (on-device) processing events
- `Siri.SELFProcessedRemote` -- Siri SELF remote processing events

### Neo-only BiomeAgent activity
- Writing to `IntelligencePlatform.Views.Updated` stream
- Connected to `IntelligencePlatform/views.db` (with WAL)

**Assessment**: Neo is running the full Apple Intelligence data collection pipeline. The `ProactiveHarvesting.*` streams show it is actively scanning Mail, Notes, News, Photos, Notifications, and Siri queries to feed the on-device knowledge graph. Air appears to have Apple Intelligence infrastructure but the harvesting streams are NOT open at capture time.

---

## 5. Private Frameworks Loaded Uniquely

### Neo-only frameworks (21)
| Framework | Attack Surface Implication |
|-----------|---------------------------|
| **AppleIntelligenceReportingProcessing** | AI telemetry processing |
| **PrivateCloudCompute** | PCC client-side attestation and routing |
| **IntelligenceTasksEngine** | AI task scheduling and execution |
| **OnDeviceStorage** | On-device ML model storage |
| **Ecosystem** | Cross-device ecosystem coordination |
| **DeviceCheckInternal** | Device attestation internals |
| **EFILogin** | EFI/firmware login support |
| **SystemAdministration** | System config write capability |
| **UserFS / UVFSXPCService** | User filesystem support (external drives) |
| **Install** | Software installation framework |
| **BusinessChatService** | Business messaging |
| **AvatarPersistence** | Memoji/Avatar storage |
| **AVFCore** | Audio/Video foundation core |
| **Calculate** | Calculator framework |
| **ContactsDonation** | Contact data sharing |
| **CoreNameParser** | Name parsing |
| **SafariFoundation** | Safari internals |
| **SILManagerAssets** | SIL (?) asset management |
| **TextToSpeech** | TTS engine |

### Air-only frameworks (10)
| Framework | Attack Surface Implication |
|-----------|---------------------------|
| **VisualUnderstanding** | Visual AI/scene understanding |
| **VisualLookUp** | Visual search/identification |
| **TextUnderstanding** | Text comprehension/NLP |
| **MediaAnalysisAccess** | Media analysis APIs |
| **MediaConversionService** | Media format conversion |
| **PhotosFormats** | Photo format handling |
| **CallHistory** | Call history access |
| **ToneLibrary** | Ringtone/alert management |
| **UniversalAccess** | Accessibility framework |
| **IconServices** | Icon rendering |

**Key insight**: Neo loads **PrivateCloudCompute**, **IntelligenceTasksEngine**, and **AppleIntelligenceReportingProcessing** -- the full PCC client stack. Air loads **VisualUnderstanding** and **TextUnderstanding** instead, suggesting different AI inference paths. Air may be doing more local visual/text inference while Neo offloads to PCC.

---

## 6. Root Daemons with Writable File Handles

### Neo-only root-writable activity
| Daemon | Writable Target | Risk |
|--------|----------------|------|
| **corecaptured** (root) | 17 writable handles to CoreCapture logs: pcapng, firmware logs, driver logs, roam logs, UART debug | WiFi/BT firmware state fully logged. Firmware log file is on rotation #064 (high churn) |
| **ANEStorageMaintainer** (root) | Neural Engine storage | ANE model cache management |
| **dprivacyd** (root) | DifferentialPrivacyClassC.db | Privacy budget tracking |
| **Categories** (root) | ctcategories.service Cache.db + httpstorages | Content categorization as root |
| **wifivelocityd** (root) | UDP *:* socket | WiFi measurement with raw socket |
| **contextstore** (root) | 7 biome streams writable | Device state tracking |

### Air-only root-writable activity  
| Daemon | Writable Target | Risk |
|--------|----------------|------|
| **centaurid** (root) | Minimal FDs | Thunderbolt controller coordination |
| **eligibilityd** (root) | `datastore.data-wal` | Feature eligibility (writable WAL on Air, not seen on Neo) |
| **configd** (root) | `en2`, `en3` network interfaces | More network interfaces bound (Thunderbolt networking) |

---

## 7. IOKit Connections

### Neo-only IOKit
| Process | IOKit Resource |
|---------|---------------|
| **airportd** | IOUSBHostFamily (USB WiFi, not on Air's airportd) |
| **configd** | IOUSBHostFamily |
| **corecaptured** | IO80211Family -- 7 different interface captures (ControlPath, Infrastructure, LowLatency, SoftAP, AirLink, P2P, LQM) |
| **systemstatus** | IOUSBHostFamily |

### Air-only IOKit  
| Process | IOKit Resource |
|---------|---------------|
| **audioanalysisd** | IOHIDLib (audio device HID access) |
| **corebrightnessd** | IOHIDLib (brightness sensor HID) |
| **corerepaired** | IOHIDLib (repair diagnostics) |
| **mobilerepaired** | IOHIDLib (mobile repair diagnostics) |

**Key difference**: Neo's WiFi stack has IOKit USB host connections (Sunrise/Kal WiFi is USB-attached internally on A18 Pro, confirmed by IOUSBHostFamily loading). Air's WiFi appears PCIe-attached (no USB host references). Neo has corecaptured providing deep WiFi firmware observability not present on Air.

---

## 8. XPC Socket Connections

Minimal difference in XPC unix socket namespace -- both use standard launchd listener paths. The only meaningful difference is Neo running `ssh-agent` with launchd listener binding, while Air has the listener path at a different random suffix.

---

## 9. GPU/Metal Differences

- **Neo**: `AGXMetalG17P` -- the "P" variant (A18 Pro GPU)
- **Air**: `AGXMetalG17G` -- the "G" variant (M5 GPU)

Same GPU generation (G17), different configurations. Both have Metal shader cache infrastructure active.

---

## 10. WiFi/Bluetooth Firmware Stack

### Neo (A18 Pro)
- **KalWLAN driver** (com.apple.KalWLAN_driver) -- MediaTek-derived "Kal" WiFi
- **AppleSunriseWLAN** -- Apple's Sunrise WiFi silicon
- **KalBluetooth driver** (com.apple.KalBluetooth_driver) -- "SunriseBT"
- **corecaptured** actively logging: firmware logs, driver logs, ICS logs, datapath pcapng, roam logs, UART debug logs, timesync logs
- Firmware log rotation at #064 suggests high firmware activity/restarts

### Air (M5)
- **No KalWLAN/SunriseWLAN/KalBluetooth references at all**
- No corecaptured process
- WiFi managed through standard airportd without USB host layer

---

## Summary: Attack Surface Differential

### What A18 Pro (Neo) Is Doing That M5 (Air) Is NOT

1. **Full Apple Intelligence harvesting pipeline active**: 13 ProactiveHarvesting biome streams collecting from Mail, Notes, News, Photos, Notifications, Siri, and Search -- feeding the IntelligencePlatform knowledge graph (12+ writable databases)

2. **Private Cloud Compute client running**: `privatecloudcomputed` with attestation store, `PrivateCloudCompute.framework` loaded, `IntelligenceTasksEngine` scheduling inference tasks -- active PCC offloading

3. **Deep WiFi/BT firmware observability**: `corecaptured` with 17 writable handles logging Sunrise/Kal WiFi firmware in real-time including pcapng captures, firmware logs, and UART debug output. USB-attached WiFi (IOUSBHostFamily) creates different attack surface than PCIe

4. **ML runtime infrastructure**: `mlruntimed`, `ciphermld`, `ANEStorageMaintainer` -- active Neural Engine model management not running on Air

5. **AI feedback collection**: `feedbackd` reading 4 Feedback.* biome streams for text-to-text, text-to-image, and image-to-image evaluation

6. **Differential privacy active**: `dprivacyd` writing as root to DifferentialPrivacyClassC.db

7. **Content categorization as root**: Categories daemon with writable Cache.db under root

### What M5 (Air) Is Doing That A18 Pro (Neo) Is NOT

1. **Thunderbolt controller firmware stack**: `centaurid` + 3 AppleCentauri driver extensions (Alpha, Beta, Control) + `ThunderboltAccessoryUpdaterService` -- entire Thunderbolt/USB4 controller subsystem not present on Neo

2. **Visual/Text Understanding frameworks**: `VisualUnderstanding`, `VisualLookUp`, `TextUnderstanding` loaded -- suggests different on-device inference approach

3. **Media analysis with VUIndex**: `mediaanalysisd` actively writing Visual Understanding index databases for both main and Syndication photo libraries

4. **More active device pairing**: 3 rapportd TCP listeners vs Neo's 1

5. **Active inbound SSH session**: sshd-session with ESTABLISHED connections

6. **Bluetooth proximity tracking**: `Device.Wireless.BluetoothNearbyDevice` biome stream

### Critical Research Implications

- **The IntelligencePlatform knowledge graph on Neo is a massive data store** with writable access to graph.db, ontology.db, inferred_triples.db, and multiple feature/topic/relevance databases. Compromising `knowledgeconstructiond` gives access to a structured representation of all user activity.

- **Neo's WiFi firmware is USB-attached and heavily logged**, creating a fundamentally different attack path than Air's PCIe WiFi. The corecaptured logs (including firmware and UART debug) could leak firmware state to local attackers.

- **Air's Thunderbolt stack (Centauri) is a DMA-capable attack surface** not present on Neo. Three separate driver extensions running as root managing the Thunderbolt controller.

- **PCC attestation on Neo but not actively visible on Air** suggests either (a) Air's PCC stack wasn't active at capture time or (b) A18 Pro has different PCC routing behavior, possibly more aggressive offloading.
