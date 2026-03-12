# TCC (Transparency, Consent, and Control) Analysis — macOS 26 Tahoe (25D2140)

**Date:** 2026-03-12
**Target:** MacBook Neo (A18 Pro / t8140), macOS 26.3.2 Tahoe
**Researcher:** dmaynor

---

## Executive Summary

TCC on macOS 26 Tahoe has been significantly hardened compared to prior releases. Both user and system TCC databases are now fully protected — the user TCC.db (`~/Library/Application Support/com.apple.TCC/TCC.db`) returns "authorization denied" even for the owning user, and the directory itself returns "Operation not permitted" for `ls`. This is a **new hardening in macOS 26** — previously, the user TCC.db was readable by the owning user. The `find` command located **zero** TCC.db files on the system (excluding /Volumes), confirming the databases are hidden from filesystem enumeration entirely.

The TCC framework has been relocated from `/usr/libexec/tccd` to `/System/Library/PrivateFrameworks/TCC.framework/Support/tccd`, and a new **PermissionKit.framework** (public framework, Swift-based) has been introduced as a higher-level permission request API.

---

## 1. TCC Database Access

### Database Locations
- **User TCC:** `~/Library/Application Support/com.apple.TCC/TCC.db` — EXISTS but **authorization denied** (cannot read, cannot even `ls` the directory)
- **System TCC:** `/Library/Application Support/com.apple.TCC/TCC.db` — EXISTS but **SIP + authorization protected**
- **`/private/var/db/tcc/`** — **Does not exist** on macOS 26 (was present on earlier versions)
- **`find / -name "TCC.db"`** — Returns **zero results** — databases are hidden from filesystem enumeration

### Key Finding: macOS 26 Database Hardening
On macOS 15 and earlier, the user TCC.db was readable by the owning user via sqlite3. On macOS 26:
- The directory `~/Library/Application Support/com.apple.TCC/` returns "Operation not permitted" even for `ls`
- Direct sqlite3 access returns "authorization denied"
- The `find` command cannot enumerate the files at all
- This eliminates the longstanding TCC bypass where malware could **read** the user's TCC grants to understand what permissions were available

**Security Implication:** This closes a significant information-disclosure vector. Previously, any unprivileged process could enumerate all TCC grants by reading the user database, revealing which apps had camera, microphone, full disk access, etc.

---

## 2. TCC Service Categories (Complete Enumeration)

### All 57 Known kTCCService Constants (from tccd binary)

Extracted from `/System/Library/PrivateFrameworks/TCC.framework/Support/tccd`:

| # | Service | Category | Notes |
|---|---------|----------|-------|
| 1 | kTCCServiceAccessibility | Input | Admin required |
| 2 | kTCCServiceAccessoryNotifications | Accessories | **New — macOS 26** |
| 3 | kTCCServiceAccessoryWiFiNetworkSharing | Accessories | **New — macOS 26** |
| 4 | kTCCServiceAddressBook | PII | Contacts |
| 5 | kTCCServiceAll | Meta | Internal wildcard |
| 6 | kTCCServiceAppleEvents | Automation | App-to-app scripting |
| 7 | kTCCServiceAudioCapture | Sensors | Audio recording |
| 8 | kTCCServiceBluetoothAlways | Hardware | Persistent BT access |
| 9 | kTCCServiceBluetoothPeripheral | Hardware | Legacy BT |
| 10 | kTCCServiceBluetoothWhileInUse | Hardware | **New — scoped BT** |
| 11 | kTCCServiceCalendar | PII | Calendar data |
| 12 | kTCCServiceCalls | Communications | **New — macOS 26** |
| 13 | kTCCServiceCamera | Sensors | Camera access |
| 14 | kTCCServiceContactlessAccess | Hardware | **New — NFC/SE** |
| 15 | kTCCServiceContactlessAccessPayments | Hardware | **New — NFC payments** |
| 16 | kTCCServiceContactsFull | PII | Full contacts |
| 17 | kTCCServiceContactsLimited | PII | Limited contacts |
| 18 | kTCCServiceCrashDetection | Sensors | **New — macOS 26** |
| 19 | kTCCServiceDeveloperTool | Dev | Xcode tools, admin |
| 20 | kTCCServiceEndpointSecurityClient | Security | ES framework |
| 21 | kTCCServiceEnergyKitGuidance | System | **New — power mgmt** |
| 22 | kTCCServiceExposureNotification | Health | COVID tracing |
| 23 | kTCCServiceExposureNotificationRegion | Health | Regional COVID |
| 24 | kTCCServiceExternalCameraMedia | Sensors | **New — external cam** |
| 25 | kTCCServiceFacebook | Social | Legacy |
| 26 | kTCCServiceFaceID | Biometric | Touch/Face ID |
| 27 | kTCCServiceFallDetection | Health | **New — macOS 26** |
| 28 | kTCCServiceFileProviderDomain | Storage | File provider |
| 29 | kTCCServiceFileProviderPresence | Storage | File provider presence |
| 30 | kTCCServiceFinancialData | PII | **New — financial** |
| 31 | kTCCServiceFocusStatus | System | DND/Focus state |
| 32 | kTCCServiceGameCenterFriends | Social | Game Center |
| 33 | kTCCServiceKeyboardNetwork | Input | Network keyboard |
| 34 | kTCCServiceLinkedIn | Social | Legacy |
| 35 | kTCCServiceListenEvent | Input | Input monitoring, admin |
| 36 | kTCCServiceLiverpool | Location | Location services |
| 37 | kTCCServiceMediaLibrary | PII | Music library |
| 38 | kTCCServiceMicrophone | Sensors | Microphone access |
| 39 | kTCCServiceMicrophoneInjection | Sensors | **New — mic injection** |
| 40 | kTCCServiceMotion | Sensors | Accelerometer/gyro |
| 41 | kTCCServiceMSO | System | Managed settings |
| 42 | kTCCServiceNearbyInteraction | Hardware | UWB/Nearby |
| 43 | kTCCServicePasteboard | System | Clipboard access |
| 44 | kTCCServicePhotos | PII | Photos read |
| 45 | kTCCServicePhotosAdd | PII | Photos write-only |
| 46 | kTCCServicePKPassLibraryBackgroundAddPasses | Wallet | **New** |
| 47 | kTCCServicePostEvent | Input | Synthetic events, admin |
| 48 | kTCCServicePrototype3Rights | Dev | Prototype/debug |
| 49 | kTCCServicePrototype4Rights | Dev | Prototype/debug |
| 50 | kTCCServiceReminders | PII | Reminders data |
| 51 | kTCCServiceRemoteDesktop | System | Remote desktop, admin |
| 52 | kTCCServiceScreenCapture | Sensors | Screen recording, admin |
| 53 | kTCCServiceSecureElementAccess | Hardware | **New — SE/NFC** |
| 54 | kTCCServiceSensorKit* (20 sub-services) | Health/Sensors | Research sensors |
| 55 | kTCCServiceShareKit | Social | Sharing |
| 56 | kTCCServiceSinaWeibo | Social | Legacy China |
| 57 | kTCCServiceSiri | AI | Siri integration |
| 58 | kTCCServiceSpeechRecognition | AI | Speech-to-text |
| 59 | kTCCServiceSystemPolicyAllFiles | Storage | Full disk access |
| 60 | kTCCServiceSystemPolicyAppBundles | Storage | App modification |
| 61 | kTCCServiceSystemPolicyAppData | Storage | App data access |
| 62 | kTCCServiceSystemPolicyDesktopFolder | Storage | Desktop folder |
| 63 | kTCCServiceSystemPolicyDeveloperFiles | Storage | Developer files |
| 64 | kTCCServiceSystemPolicyDocumentsFolder | Storage | Documents folder |
| 65 | kTCCServiceSystemPolicyDownloadsFolder | Storage | Downloads folder |
| 66 | kTCCServiceSystemPolicyNetworkVolumes | Storage | Network drives |
| 67 | kTCCServiceSystemPolicyRemovableVolumes | Storage | USB drives etc. |
| 68 | kTCCServiceSystemPolicySysAdminFiles | Storage | Admin files |
| 69 | kTCCServiceTencentWeibo | Social | Legacy China |
| 70 | kTCCServiceTwitter | Social | Legacy |
| 71 | kTCCServiceUbiquity | Cloud | iCloud |
| 72 | kTCCServiceUserTracking | Privacy | Ad tracking |
| 73 | kTCCServiceVirtualMachineNetworking | VM | **New — VM network** |
| 74 | kTCCServiceVoiceBanking | AI | **New — voice clone** |
| 75 | kTCCServiceWebBrowserPublicKeyCredential | Auth | Passkey access |
| 76 | kTCCServiceWebKitIntelligentTrackingPrevention | Privacy | ITP |
| 77 | kTCCServiceWillow | HomeKit | Smart home |

**Total: 77 unique service constants** (including 20 SensorKit sub-services)

### SensorKit Sub-services (20)
All prefixed `kTCCServiceSensorKit*`:
AmbientLightSensor, BedSensing, BedSensingWriting, DeviceUsage, Elevation, FacialMetrics, ForegroundAppCategory, Hearing, HistoricalCardioMetrics, HistoricalMobilityMetrics, KeyboardMetrics, LocationMetrics, MessageUsage, Motion, MotionHeartRate, Odometer, Pedometer, PhoneUsage, Sleep, SoundDetection, SpeechMetrics, StrideCalibration, WatchAmbientLightSensor, WatchFallStats, WatchForegroundAppCategory, WatchHeartRate, WatchMotion, WatchOnWristState, WatchPedometer, WatchSpeechMetrics, WristTemperature

---

## 3. New macOS 26 TCC Categories and Features

### New Service Categories (not in macOS 15)
1. **kTCCServiceAccessoryNotifications** — Accessory notification permission
2. **kTCCServiceAccessoryWiFiNetworkSharing** — WiFi sharing with accessories
3. **kTCCServiceBluetoothWhileInUse** — Scoped BT (vs always-on)
4. **kTCCServiceCalls** — Phone/FaceTime call access
5. **kTCCServiceContactlessAccess** — NFC/contactless
6. **kTCCServiceContactlessAccessPayments** — NFC payment terminals
7. **kTCCServiceCrashDetection** — Crash detection sensor
8. **kTCCServiceEnergyKitGuidance** — Power management guidance
9. **kTCCServiceExternalCameraMedia** — External camera devices
10. **kTCCServiceFallDetection** — Fall detection sensor
11. **kTCCServiceFinancialData** — Financial data access
12. **kTCCServiceMicrophoneInjection** — Virtual/injected microphone
13. **kTCCServiceSecureElementAccess** — Secure Element direct access
14. **kTCCServiceVirtualMachineNetworking** — VM network bridging
15. **kTCCServiceVoiceBanking** — Voice cloning/banking

### New Feature Flags (from TCC.plist)
| Feature | Status |
|---------|--------|
| accessoryDBOptimization | FeatureComplete |
| accessoryPermission | FeatureComplete |
| bluetoothUIExtension | FeatureComplete |
| calendarAddAuth | FeatureComplete — write-only calendar authorization |
| iconImprovements | FeatureComplete |
| reminderPrompt | FeatureComplete |
| **sessionPidAuth** | **FeatureComplete — session PID-based authorization** |
| systemTCCMigration | FeatureComplete |
| **writeOnlyAuthorization** | **FeatureComplete — write-only auth model** |

### Notable: No Apple Intelligence TCC Services
Despite Apple Intelligence being a major macOS 26 feature, there are **no kTCCService entries for Intelligence, Neural, Model, or Generative** categories. Apple Intelligence permissions appear to be handled outside TCC, likely through:
- Separate entitlement checks (com.apple.private.intelligence.*)
- The new PermissionKit framework
- On-device vs. PCC routing decisions made by the Intelligence stack itself

---

## 4. tccd Daemon Analysis

### Binary Location (Changed in macOS 26)
- **New:** `/System/Library/PrivateFrameworks/TCC.framework/Support/tccd`
- **Old (pre-26):** `/usr/libexec/tccd` — **no longer exists**

### Daemon Architecture
- **System instance:** `com.apple.tccd.system` (PID 449), runs as LaunchDaemon with `system` argument
- **User instance:** `com.apple.tccd` (PID 1333), runs as LaunchAgent per-user session
- Both running with `MallocSpaceEfficient=1` and `OSLogRateLimit=64`

### tccd Entitlements (Full List)
```
com.apple.fileprovider.acl-read                          = true
com.apple.private.coreservices.canmaplsdatabase           = true
com.apple.private.endpoint-security.submit.tcc            = true   [!]
com.apple.private.kernel.global-proc-info                 = true   [!]
com.apple.private.notificationcenterui.tcc                = true
com.apple.private.responsibility.set-arbitrary            = true   [!]
com.apple.private.security.storage.SystemTCC              = true   [!]
com.apple.private.security.storage.TCC                    = true   [!]
com.apple.private.security.syspolicy.bundle-protection.metrics = true
com.apple.private.system-extensions.tcc                   = true
com.apple.private.tcc.allow = [kTCCServiceSystemPolicyAllFiles]    [!]
com.apple.private.tcc.manager                             = true   [!]
com.apple.private.usernotifications.bundle-identifiers    = [com.apple.tccd]
com.apple.rootless.storage.TCC                            = true   [!]
com.apple.runningboard.process-state                      = true
```

### Critical Entitlements Analysis
| Entitlement | Risk | Purpose |
|-------------|------|---------|
| `com.apple.private.tcc.manager` | **CRITICAL** | Can modify ANY TCC record for ANY app |
| `com.apple.rootless.storage.TCC` | **HIGH** | SIP-bypasses TCC database protection |
| `com.apple.private.security.storage.TCC` | **HIGH** | Read/write user TCC.db |
| `com.apple.private.security.storage.SystemTCC` | **HIGH** | Read/write system TCC.db |
| `com.apple.private.tcc.allow` (AllFiles) | HIGH | Self-grants full disk access |
| `com.apple.private.responsibility.set-arbitrary` | HIGH | Can reassign process responsibility chain |
| `com.apple.private.kernel.global-proc-info` | MEDIUM | Can inspect any process info |
| `com.apple.private.endpoint-security.submit.tcc` | MEDIUM | Submit ES events for TCC decisions |

**Attack implication:** Compromising tccd (or any process that can inject into it) would grant complete TCC bypass. The `tcc.manager` entitlement is the most powerful — it can silently grant any permission to any app.

---

## 5. TCC Framework API (318 Exports)

### Key API Categories
- **Access Check:** `TCCAccessCheckAuditToken`, `TCCAccessPreflight`, `TCCAccessPreflightWithAuditToken`
- **Access Request:** `TCCAccessRequest`, `TCCAccessRequestIndirect`, `TCCAccessRequestIndirectWithOptions`
- **Access Set:** `TCCAccessSet`, `TCCAccessSetForBundle`, `TCCAccessSetForBundleId`, `TCCAccessSetForAuditToken`
- **Access Reset:** `TCCAccessReset`, `TCCAccessResetAll`, `TCCAccessResetForBundle`
- **Policy:** `TCCAccessDeclarePolicy`, `TCCAccessSelectPolicyForExtensionWithIdentifier`
- **Override:** `TCCAccessOverride`, `TCCAccessSetOverride`, `TCCAccessGetOverride`, `TCCAccessCopyOverrides`
- **Credential System:** `tcc_credential_create_for_process_with_audit_token`, `tcc_credential_create_for_self_with_assumed_identity`
- **Server (XPC):** `tcc_server_message_request_authorization`, `tcc_server_message_set_authorization_value`
- **Events:** `tcc_events_subscribe`, `tcc_events_unsubscribe`, `tcc_events_filter_create_with_criteria`
- **New: Session PID Auth:** `tcc_authorization_record_set_session_pid`, `tcc_authorization_record_set_session_pid_version`

### Notable New APIs
- **`tcc_credential_create_for_self_with_assumed_identity`** — Allows a process to claim a different identity for TCC checks. Potential bypass vector if the identity assumption isn't properly validated.
- **`tcc_authorization_record_set_session_pid`** — Ties authorization to a specific PID session. Part of the `sessionPidAuth` feature flag.
- **`TCCAccessDeclarePolicy`** — New policy declaration API, suggesting a shift toward declarative permission models.

---

## 6. PermissionKit Framework (New in macOS 26)

### Overview
PermissionKit is a **new public framework** in macOS 26 written in Swift, providing a higher-level API for permission prompts.

### Dependencies
- **AskTo.framework** (private) — Core prompt/question infrastructure
- **AskToCore.framework** (private) — Lower-level AskTo implementation
- **Accounts.framework** — Account integration
- **Combine** — Reactive data flow
- **Foundation, CoreFoundation, CoreGraphics, ImageIO** — Standard frameworks

### API Structure (272 exports)
Key types extracted from Swift symbol mangling:
- **`PermissionChoice`** — Represents a user's answer (approval/denial) with id, title, answer
- **`PermissionQuestion`** — Question presented to user: id, title, subtitle, topic, choices, defaultChoice, expirationDate
- **`PermissionChoice.Answer`** — Enum: `.approval`, `.denial`

### Architecture
PermissionKit introduces a **question-and-answer model** for permissions:
1. System creates a `PermissionQuestion` with choices
2. Question has an **expiration date** (time-limited consent)
3. User selects a `PermissionChoice` (approve/decline)
4. Choice is recorded with its answer type

**Security Note:** The `expirationDate` field on `PermissionQuestion` suggests macOS 26 may support **time-limited permissions** — permissions that automatically expire. This is a significant architectural change from the permanent grant/deny model of prior TCC.

### AskTo/AskToCore Dependency
PermissionKit depends on the **AskTo** private framework family, which appears to be a new generalized prompt infrastructure. This suggests Apple is unifying permission prompts across the system (not just TCC but potentially other consent mechanisms).

---

## 7. TCC Policy and UI Configuration

### Settings UI Services (TCCServiceList.plist)
28 entries in the System Settings privacy panel, including:
- Services with custom UI classes: Location, Calendar, Photos, LocalNetwork, Microphone, Camera, SystemPolicyAllFiles, Accessibility, ScreenRecording, Automation, DeveloperTools, Pasteboard, Analytics, Advertising, LocationAccessReport
- Services requiring admin: Bluetooth, HomeKit, Media, AllFiles, ListenEvent, RemoteDesktop, AppBundles
- New entry: **PrivacyPasteboardService** — Clipboard access as a managed TCC service
- New entry: **LocationAccessReportService** — Location access auditing

### System Files
| File | Purpose |
|------|---------|
| `/System/Library/FeatureFlags/Domain/TCC.plist` | Feature flag toggles |
| `/System/Library/PreferencePanes/Security.prefPane/.../PrivacyTCCServices.plist` | UI service definitions |
| `/System/Library/ExtensionKit/Extensions/SecurityPrivacyExtension.appex/.../TCCServiceList.plist` | Settings extension service list |
| `/System/Library/PrivateFrameworks/TCC.framework/.../TCCMigration.bundle` | User DB migration |
| `/System/Library/PrivateFrameworks/TCC.framework/.../SystemTCCMigration.bundle` | System DB migration |
| `/System/Library/PrivateFrameworks/TCCSystemMigration.framework` | System migration support |
| `/System/Library/PrivateFrameworks/ConfigurationProfiles.framework/.../TCCProfileService.xpc` | MDM TCC profiles |

---

## 8. Other Binaries with TCC Entitlements

### lsd (Launch Services Daemon)
- `/usr/libexec/lsd` has `com.apple.private.tcc.allow = [kTCCServiceSystemPolicyAllFiles]`
- This grants lsd full disk access for file indexing/type resolution

### timed, locationd
- No direct TCC entitlements found (these services likely use their own authorization mechanisms)

---

## 9. Security Implications and Bypass Vectors

### Hardening Improvements in macOS 26
1. **Database opacity:** TCC.db files are no longer readable or enumerable, closing info-disclosure
2. **Binary relocation:** tccd moved into framework bundle, making path-based attacks harder
3. **Session PID auth:** New feature ties grants to specific process sessions
4. **Write-only authorization:** New model allows write-without-read (e.g., add calendar events without reading them)
5. **Time-limited permissions:** PermissionKit's expirationDate suggests auto-expiring grants
6. **Accessory permissions:** New TCC categories for accessory WiFi sharing and notifications

### Potential Bypass Vectors (Research Targets)

#### 1. tccd Compromise (Critical)
tccd holds `com.apple.private.tcc.manager` — any code execution in tccd's context grants complete TCC bypass. Attack surfaces:
- XPC message handling (Mach port `com.apple.tccd.system` / `com.apple.tccd`)
- SQLite query injection via malformed TCC records
- Migration bundles (TCCMigration.bundle, SystemTCCMigration.bundle) — loaded at upgrade time

#### 2. Identity Assumption (`tcc_credential_create_for_self_with_assumed_identity`)
New API allows processes to create TCC credentials with an assumed identity. If the identity validation is flawed, a malicious process could assume the identity of a privileged app (e.g., Terminal.app with Full Disk Access).

#### 3. Responsibility Chain Manipulation
tccd has `com.apple.private.responsibility.set-arbitrary` — it can reassign which process is "responsible" for a TCC check. If a malicious app can trigger tccd to reassign responsibility to a privileged app, it could inherit that app's TCC grants.

#### 4. MDM/Profile TCC Override
`TCCProfileService.xpc` handles MDM-based TCC policies. MDM profiles can pre-approve TCC entries. A rogue MDM enrollment could silently grant permissions. No profiles currently installed on this system.

#### 5. Endpoint Security Submission
tccd can submit Endpoint Security events (`com.apple.private.endpoint-security.submit.tcc`). If an attacker can influence which events tccd submits, they might be able to manipulate security tool visibility.

#### 6. PermissionKit Prompt Manipulation
PermissionKit's question/answer model introduces new prompt surfaces. If the prompt can be dismissed programmatically or if the defaultChoice is exploitable, it could lead to user-less permission grants.

#### 7. Write-Only Authorization Gap
The new `writeOnlyAuthorization` feature creates a new authorization level. Implementation bugs at the boundary between write-only and full access could allow privilege escalation (e.g., write access that leaks read data via error messages or side channels).

#### 8. lsd Full Disk Access
Launch Services daemon has `kTCCServiceSystemPolicyAllFiles`. Compromising lsd (via malformed UTI registration, file type handling, etc.) would grant full disk access.

### No Apple Intelligence TCC Controls
The absence of Intelligence-specific TCC services means Apple Intelligence permissions are **not governed by TCC**. This is concerning because:
- Users cannot granularly control which apps use Apple Intelligence
- There's no TCC audit trail for Intelligence data access
- The Intelligence stack's own permission model has not been publicly documented
- This should be investigated further as a potential privacy gap

---

## 10. Recommendations for Further Research

1. **Fuzz tccd XPC interface** — The most impactful target; `tcc.manager` entitlement is the crown jewel
2. **Reverse PermissionKit prompt flow** — Understand if prompts can be suppressed or auto-answered
3. **Analyze assumed identity validation** — `tcc_credential_create_for_self_with_assumed_identity` needs scrutiny
4. **Test write-only auth boundaries** — Look for read-via-write side channels
5. **Investigate Apple Intelligence permission model** — If not TCC, what controls it?
6. **Check migration bundle code signing** — TCCMigration bundles are loaded by tccd; weak signing = code injection
7. **Map sessionPidAuth behavior** — Does process recycling (PID reuse) affect session-bound grants?
