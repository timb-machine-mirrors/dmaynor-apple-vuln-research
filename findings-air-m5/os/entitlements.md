# Entitlement Extraction and Analysis - MacBook Air M5

**Date:** 2026-03-12
**Device:** MacBook Air M5
**Methodology:** codesign entitlement extraction from /usr/bin, /usr/sbin, /usr/libexec

---

## Summary Statistics

| Metric | Air M5 | Neo (reference) |
|---|---|---|
| Total executable binaries scanned | 1,691 | — |
| Binaries with entitlements | 483 | 813 |
| Unique entitlement keys | 2,009 | 2,377 |
| Private entitlement keys (com.apple.private.*) | 997 | 1,223 |
| Exclave entitlement keys | 5 | 6 |
| Intelligence/Generative entitlement keys | 21 | 15+ |
| Binaries with Intelligence entitlements | 21 | — |
| Binaries with TCC entitlements | 65 | — |
| Unique TCC services referenced | 36 | — |
| Platform identifier | 26 | — |

**Key observation:** The Air M5 shows fewer entitled binaries (483 vs 813) than Neo, which is consistent with the Air being a consumer device with a smaller system binary footprint. However, the intelligence/generative entitlement surface has grown (21 unique keys vs 15+), indicating continued expansion of Apple Intelligence infrastructure.

---

## Platform Binary Identification

```
Platform identifier=26
```

All system binaries in /usr/bin, /usr/sbin, /usr/libexec are platform binaries signed by Apple with platform identifier 26. This grants them implicit trust in AMFI and exempts them from certain code signing restrictions that apply to third-party software.

---

## Exclave Entitlements (5 unique keys)

Exclaves are hardware-isolated execution environments on Apple Silicon. The following entitlement keys govern access:

| Entitlement Key | Binaries |
|---|---|
| `com.apple.private.exclaves.boot` | init_exclavekit |
| `com.apple.private.exclaves.conclave-host` | aonsensed, alwaysonexclavesd, cameracaptured, historicalaudiod |
| `com.apple.private.exclaves.conclave-spawn` | xpcproxy |
| `com.apple.private.exclaves.kernel-domain` | logd |
| `com.apple.private.vfs.exclave-fs-register` | MSUEarlyBootTask |

**Analysis:** The conclave-host entitlement on cameracaptured and historicalaudiod confirms that camera and microphone data flows through exclave-isolated processing paths. This is Apple's hardware-enforced privacy architecture — even a kernel compromise cannot intercept these sensor streams without exclave cooperation. The aonsensed and alwaysonexclavesd daemons indicate always-on sensor processing also runs in exclave isolation.

**Compared to Neo:** Neo had 6 exclave keys; Air M5 has 5. The missing key may be device-specific (e.g., a sensor not present on the Air).

---

## Intelligence/Generative Entitlements (21 unique keys, 21 binaries)

Apple Intelligence entitlements have expanded significantly. The 21 unique entitlement keys are:

### Intelligence Platform Core
- `com.apple.private.intelligenceplatform.client-identifier` — identifies clients to the intelligence platform
- `com.apple.private.intelligenceplatform.use-cases` — declares permitted AI use cases per binary
- `com.apple.private.intelligenceplatform.views.read-only` — read-only access to intelligence data views
- `com.apple.intelligenceplatform.Coordination` — cross-component intelligence coordination
- `com.apple.intelligenceplatform.EntityResolution` — entity resolution services
- `com.apple.intelligenceplatform.View` — intelligence platform view access
- `com.apple.intelligenceplatform.Sysdiagnose` — diagnostics for intelligence platform

### Intelligence Flow (NEW category)
- `com.apple.intelligenceflow.context` — contextual data flow for AI
- `com.apple.intelligenceflow.internal` — internal intelligence data flow
- `com.apple.intelligenceflow.toolbox` — AI toolbox access
- `com.apple.intelligenceflow.uiContext` — UI context for AI features

### Generative Experiences
- `com.apple.generativeexperiences.availabilityService` — generative AI availability checks
- `com.apple.generativeexperiences.availabilityService.secureWriteCloudSubscriptionFeaturesAvailability` — cloud AI subscription management
- `com.apple.generativeexperiences.availabilityService.waitlistStatus` — waitlist status for generative features
- `com.apple.generativeexperiences.sysdiagnose` — generative experiences diagnostics
- `com.apple.generativeexperiences.textcomposition` — text generation/composition

### OS Intelligence & Supporting
- `com.apple.osintelligence.battery` — battery prediction intelligence
- `com.apple.osintelligence.charging` — charging optimization intelligence
- `com.apple.batteryintelligenced.batteryanalysis-read` — battery analysis data access
- `com.apple.private.diagnostic-intelligence` — diagnostic intelligence
- `com.apple.private.security.storage.MobileAssetGenerativeModels` — access to on-device generative model assets

### Notable binaries with intelligence entitlements
- **modelmanagerd** — manages on-device AI models, accesses GenerativeModels assets, reports AI invocation steps
- **textunderstandingd** — text understanding with entity resolution and generative model access
- **textcomposerd** — text composition with generative model access
- **naturallanguaged** — NLP with generative experience entitlements
- **dprivacyd** — differential privacy daemon with Apple Intelligence reporting (FedStatsTransparencyLog)
- **spindump** — system diagnostics tool now reads generative model instrumentation biome data

**Security-relevant finding:** The `intelligenceflow.*` entitlements appear to be a new category not previously documented, suggesting a new inter-process communication framework for AI data flow. The `secureWriteCloudSubscriptionFeaturesAvailability` entitlement indicates cloud-based AI subscription gating at the entitlement level.

---

## TCC Entitlements (65 binaries, 36 unique services, 13 TCC key patterns)

### TCC Entitlement Key Patterns

| Key Pattern | Purpose |
|---|---|
| `com.apple.private.tcc.allow` | Unconditional access to TCC-protected resources |
| `com.apple.private.tcc.allow-prompting` | Access with user prompt |
| `com.apple.private.tcc.allow.overridable` | Access that can be revoked by user |
| `com.apple.private.tcc.check-allow-on-responsible-process` | Check TCC on responsible (parent) process |
| `com.apple.private.tcc.external.report` | External TCC reporting |
| `com.apple.private.tcc.manager.access.delete` | Delete TCC authorization records |
| `com.apple.private.tcc.manager.access.modify` | Modify TCC authorization records |
| `com.apple.private.tcc.manager.access.read` | Read TCC authorization records |
| `com.apple.private.tcc.manager.check-by-audit-token` | Check TCC by audit token |
| `com.apple.private.tcc.manager.compute-designated-requirement` | Compute designated requirements |
| `com.apple.private.tcc.manager.compute-indirect-object-identity` | Compute indirect object identity |
| `com.apple.private.tcc.manager.get-identity-for-credential` | Get identity for credential |
| `com.apple.private.tcc.override-prompt-policy` | Override TCC prompt policy |

### High-Value TCC Targets (Full Disk Access — kTCCServiceSystemPolicyAllFiles)

9 binaries hold unconditional full disk access:

1. `/usr/libexec/amfid` — Apple Mobile File Integrity daemon
2. `/usr/libexec/xprotectd` — XProtect malware detection
3. `/usr/libexec/diskimagesiod` — Disk image I/O
4. `/usr/libexec/taskgated` — Task gating for code signing
5. `/usr/libexec/taskgated-helper` — Task gating helper
6. `/usr/libexec/syspolicyd` — System policy daemon
7. `/usr/libexec/lsd` — Launch Services daemon
8. `/usr/libexec/sandboxd` — Sandbox daemon
9. `/usr/libexec/AppleQEMUGuestAgent` — QEMU guest agent (VM support)

**Attack surface note:** Any of these 9 binaries, if compromised, grants full filesystem access bypassing TCC. The AppleQEMUGuestAgent is notable — it has full disk access and is present even on physical hardware, potentially as a Virtualization.framework component.

### TCC Manager Binaries (can modify TCC database)

These binaries can read, modify, or delete TCC authorization records:

- **sandboxd** — can check TCC for all services, compute designated requirements, override prompt policy
- **syspolicyd** — can modify DeveloperTool TCC, read all TCC records
- **testmanagerd** — can delete TCC records for 19+ service types (broadest delete access)
- **videosubscriptionsd** — can read all TCC records
- **seserviced** — can read all TCC records, check by audit token for all services
- **pkd** — can read all TCC records
- **replayd** — can modify and read ScreenCapture TCC, check multiple services
- **gamed** — can delete GameCenterFriends TCC records

**Security-relevant finding:** testmanagerd has the broadest TCC deletion capability (19+ service types). If exploitable, an attacker could silently remove TCC protections for address book, calendar, photos, camera, microphone, and full disk access. The ptpcamerad daemon can override TCC prompt policy for camera access.

### Unique TCC Services (36 total)

kTCCServiceAccessibility, kTCCServiceAddressBook, kTCCServiceAll, kTCCServiceAppleEvents, kTCCServiceBluetoothPeripheral, kTCCServiceCalendar, kTCCServiceCamera, kTCCServiceContactsFull, kTCCServiceContactsLimited, kTCCServiceDeveloperTool, kTCCServiceEndpointSecurityClient, kTCCServiceExposureNotification, kTCCServiceFocusStatus, kTCCServiceGameCenterFriends, kTCCServiceListenEvent, kTCCServiceLiverpool, kTCCServiceMediaLibrary, kTCCServiceMicrophone, kTCCServiceMotion, kTCCServiceMSO, kTCCServicePhotos, kTCCServicePhotosAdd, kTCCServicePostEvent, kTCCServiceReminders, kTCCServiceRemoteDesktop, kTCCServiceScreenCapture, kTCCServiceSystemPolicyAllFiles, kTCCServiceSystemPolicyDesktopFolder, kTCCServiceSystemPolicyDocumentsFolder, kTCCServiceSystemPolicyDownloadsFolder, kTCCServiceSystemPolicyNetworkVolumes, kTCCServiceSystemPolicyRemovableVolumes, kTCCServiceSystemPolicySysAdminFiles, kTCCServiceUbiquity, kTCCServiceUserTracking, kTCCServiceWillow

**Note:** kTCCServiceLiverpool (location services) and kTCCServiceWillow (health data) are internal codenames.

---

## Top 20 Most Common Entitlements

| Count | Entitlement |
|---|---|
| 121 | com.apple.private.tcc.allow |
| 111 | com.apple.security.exception.mach-lookup.global-name |
| 93 | com.apple.security.iokit-user-client-class |
| 83 | application-identifier |
| 75 | com.apple.application-identifier |
| 68 | com.apple.security.network.client |
| 56 | keychain-access-groups |
| 53 | platform-application |
| 44 | com.apple.security.exception.files.absolute-path.read-only |
| 43 | com.apple.security.exception.shared-preference.read-only |
| 42 | com.apple.security.application-groups |
| 42 | com.apple.private.accounts.allaccounts |
| 41 | com.apple.bluetooth.system |
| 40 | seatbelt-profiles |
| 39 | com.apple.private.security.restricted-application-groups |
| 39 | com.apple.developer.icloud-services |
| 39 | com.apple.developer.hardened-process |
| 38 | com.apple.duet.activityscheduler.allow |
| 37 | com.apple.private.usernotifications.bundle-identifiers |
| 36 | com.apple.private.assets.accessible-asset-types |

**Analysis:** 121 of 483 entitled binaries (25%) have TCC access. 111 binaries have Mach port lookup exceptions, which defines the IPC attack surface. 93 binaries have IOKit user client exceptions, directly relevant to kernel attack surface.

---

## Key Binary Entitlement Profiles

### amfid (Apple Mobile File Integrity Daemon)
- Full disk access (kTCCServiceSystemPolicyAllFiles)
- Developer mode control
- NVRAM read/write access
- IOKit: AppleMobileFileIntegrityUserClient
- Hardened process

**Attack relevance:** amfid is the gatekeeper for code signing enforcement. NVRAM write access means a compromised amfid could potentially persist boot arguments.

### airportd (WiFi Daemon)
- Keychain access including FDR and SIK keys
- Network settings modification (networkd.modify_settings)
- Location access
- Country code access
- CoreWiFi internal access
- BSSID access

**Attack relevance:** Holds cryptographic key material access and can modify network configuration. WiFi stack vulnerabilities could pivot to keychain access.

### spindump (System Diagnostics)
- Reads GenerativeModels biome data
- Intelligence platform use cases
- Kernel extension info access
- Stack shot capability
- System task port reading
- Logging diagnostic access

**Attack relevance:** Now integrated with intelligence platform, meaning diagnostic data collection includes AI model instrumentation telemetry.

---

## Security Research Observations

1. **Intelligence surface expansion:** 21 unique intelligence/generative entitlement keys with a new `intelligenceflow.*` category suggests a maturing AI data pipeline. The breadth of binaries with these entitlements (from diagnostics to NLP to text composition) indicates deep OS integration.

2. **Exclave isolation is narrow:** Only 5 entitlement keys and ~8 binaries interact with exclaves, confirming a tight security boundary. Camera and microphone are the primary beneficiaries.

3. **TCC attack surface:** 65 binaries with TCC entitlements, 9 with full disk access, and several with TCC manager capabilities (ability to modify the TCC database itself). testmanagerd's broad delete capability is a notable target.

4. **Private entitlement density:** 997 of 2,009 unique keys (49.6%) are private (com.apple.private.*), indicating roughly half the entitlement surface is undocumented Apple-internal functionality.

5. **Missing securityd:** The traditional securityd binary is absent from /usr/libexec, suggesting its functionality has been absorbed into secd or other components.

6. **AppleQEMUGuestAgent anomaly:** A VM guest agent with full disk access present on physical hardware warrants investigation — it may be exploitable in Virtualization.framework contexts.

---

## Artifacts

- Raw key binary entitlements: `artifacts/air-m5/entitlements/key-binaries.txt`
- All binaries with entitlements: `artifacts/air-m5/entitlements/all-binaries-with-entitlements.txt`
- All unique entitlement keys (2,009): `artifacts/air-m5/entitlements/all-unique-keys.txt`
- Exclave entitlements: `artifacts/air-m5/entitlements/exclave-entitlements.txt`
- Intelligence entitlements: `artifacts/air-m5/entitlements/intelligence-entitlements.txt`
- TCC entitlements: `artifacts/air-m5/entitlements/tcc-entitlements.txt`
- Unique TCC services: `artifacts/air-m5/entitlements/unique-tcc-services.txt`
- Top entitlements by frequency: `artifacts/air-m5/entitlements/top-entitlements.txt`
- /usr/libexec unique keys sample: `artifacts/air-m5/entitlements/libexec-unique-keys-sample.txt`
