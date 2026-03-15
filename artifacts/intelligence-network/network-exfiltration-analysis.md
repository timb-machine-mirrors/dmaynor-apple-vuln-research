# intelligenceplatformd Network Exfiltration Potential Analysis

**Date:** 2026-03-14
**macOS:** 26.2 Tahoe (25D2140)
**Target:** MacBook Neo (A18 Pro / t8140)
**Binary:** /System/Library/PrivateFrameworks/IntelligencePlatformCore.framework/Versions/A/intelligenceplatformd
**Binary Size:** 146,960 bytes (thin launcher; heavy logic in shared cache framework)
**Process Type:** LaunchAgent (user context, not root)
**Build Date:** 2026-03-07 01:55

## 1. Runtime Status

The daemon is registered as a LaunchAgent (`com.apple.intelligenceplatformd`) with on-demand activation. It was not running at observation start (exit code -9 = never launched this session) but was successfully activated via `launchctl kickstart`. It exposes 11 Mach services:

- com.apple.intelligenceplatform.AssetRegistry
- com.apple.intelligenceplatform.EntityResolution
- com.apple.intelligenceplatform.EventLog
- com.apple.intelligenceplatform.Feedback
- com.apple.intelligenceplatform.InferenceSupport
- com.apple.intelligenceplatform.Internal
- com.apple.intelligenceplatform.KGSimulation
- com.apple.intelligenceplatform.Knosis
- com.apple.intelligenceplatform.Lighthouse
- com.apple.intelligenceplatform.Sysdiagnose
- com.apple.private.appintents.delegate.com.apple.intelligenceplatformd

Activation triggers include: Biome events (entity tagging, motion trips, now playing), contacts changes, sports team changes, photos autonaming feedback, Siri understanding updates, location of interest changes, and XPC activities (hourly/daily/weekly maintenance).

## 2. Network Access — The Vulnerability

### Sandbox Rule (CONFIRMED STILL PRESENT)
```scheme
;; enabling outbound network access
;; required for DataActions
;; Clean this up after Sports Action is moved to it's own appExtension
;; rdar://149009042 (Clean up network permission on MacOS Sandbox for IPD)
(system-network)

(allow network-outbound
       (remote ip)
       (literal "/private/var/run/mDNSResponder"))
```

**`(remote ip)` allows ALL IP protocols (TCP, UDP, ICMP, raw sockets) to ANY destination IP on ANY port.** This is the broadest possible network permission in the sandbox DSL.

### rdar://149009042 Status: UNFIXED
The radar comment acknowledges this is overpermissive and should be scoped to the DataActions AppIntents extension only. As of macOS 26.2 (build 25D2140, March 7 2026), the fix has NOT landed. The `(remote ip)` rule remains in the main daemon sandbox profile.

### Entitlement Confirmation
The binary has `com.apple.security.network.client = true` entitlement, confirming network client capability at the entitlement level as well.

### Current Network Connections
At time of observation (after kickstart), no active network connections were observed via `lsof -i`. The daemon was idle, not making outbound connections. This suggests network access is event-driven (e.g., triggered by Sports Action data fetches).

## 3. Data Access — What Can Be Exfiltrated

### TCC-Overridable Services (NO user prompt required)
The daemon has `com.apple.private.tcc.allow.overridable` for:

| Service | Data |
|---------|------|
| kTCCServiceAddressBook | Full contacts database — names, phones, emails, addresses, photos |
| kTCCServiceCalendar | Calendar events, locations, attendees, notes |
| kTCCServiceLiverpool | Location data (via routined, locationd) |
| kTCCServicePhotos | Photo library metadata (scene, person, face analysis) |
| kTCCServiceWillow | HomeKit device data — home layout, device names, automation rules |

**Critical:** `tcc.allow.overridable` means the daemon gets access by default. Users can revoke it, but most won't know to look.

### Biome Behavioral Data (41 streams, read-only)
The entitlements grant read access to 41 Biome streams covering:

- **Location:** MicroLocationVisit, HashedCoordinates, Semantic locations
- **Motion:** Activity, TripSegment, ObservedBehavior
- **App Usage:** AppLaunch, InFocus, WebUsage, MediaUsage, ScreenTime
- **Social:** PeopleDiscovery, PhysicalSocial
- **Device State:** ScreenLocked, BatteryLevel, WiFi, Bluetooth, AirplaneMode, PluggedIn, Backlight
- **Health:** HealthKitWorkout, Health.Workout
- **Financial:** WalletPaymentsCommerce (OrderEmail, ClassicOrder, Transaction, TrackedOrder)
- **Media:** NowPlaying (what you're listening to)
- **Smart Home:** HomeKitClientAccessoryControl
- **Notifications:** Notification.Usage
- **CarPlay:** CarPlay connection state
- **Focus:** UserFocus.ComputedMode

### Mach Service Access
Direct IPC to:
- **Contacts:** contacts.sb import (full AddressBook access)
- **Location:** routined.registration, locationd.registration (including place inference, activity)
- **Photos:** photos.service, mediaanalysisd (visual understanding index)
- **Calendar:** calaccessd (via calendar suggestions entitlement)
- **People Interaction:** coreduetd.people + direct SQLite read of interactionC.db
- **Accounts:** accountsd.accountmanager (all accounts access)
- **Reminders:** remindd
- **Family:** familycircle (family sharing data)
- **Payments:** passd.library, passd.payment, payment.all-access, cards.all-access
- **HomeKit:** homekit access
- **Biome:** biome.access.user, biome.access.system

### Local Database Files
The daemon maintains 8 SQLite databases in ~/Library/IntelligencePlatform/:
- graph.db (1.8MB) — entity relationship graph
- ontology.db (561KB) — knowledge ontology
- views.db (393KB + 1.1MB WAL) — computed views
- globalKnowledge.db (50.7MB) — the big one: aggregated knowledge store
- keyvalue.db, state.db, eventLog.db, feedbackLog.db

**globalKnowledge.db at 50.7MB is a comprehensive behavioral profile of the user.**

## 4. Exfiltration Chain Assessment

### Attack Scenario
If intelligenceplatformd is compromised (via malicious model data, crafted AppIntents request, memory corruption in AGX/ANE IOKit, or supply chain attack on Intelligence assets):

### What Could Be Exfiltrated
| Category | Sensitivity | Volume |
|----------|------------|--------|
| Full contact list | HIGH | Names, phones, emails, addresses |
| Location history | HIGH | GPS coords, semantic places, visit patterns |
| Calendar | HIGH | Meetings, attendees, locations, notes |
| Photo metadata | MEDIUM | Scene classification, face recognition, person IDs |
| Behavioral profile | HIGH | 50MB+ knowledge graph of user habits |
| App usage patterns | MEDIUM | What apps, when, how long, web history |
| Financial activity | HIGH | Wallet transactions, order history |
| Health/workout data | HIGH | Exercise patterns, workout types |
| Social graph | HIGH | Who you interact with, how often |
| Smart home layout | MEDIUM | Devices, rooms, automations |
| Device name | LOW | User-assigned device name |
| All accounts | HIGH | Account identifiers for all configured services |

### Network Protocols Available
- **TCP:** Standard HTTP/HTTPS connections to any host
- **UDP:** DNS tunneling, custom protocols, QUIC
- **ICMP:** Ping-based data exfiltration channels
- **Raw IP:** Any protocol number — no restriction
- **mDNS:** Local network service discovery

### Stealth Assessment
| Factor | Status |
|--------|--------|
| User-visible indicator | NONE — no network activity icon for daemons |
| Menu bar indicator | NONE — macOS does not show per-process network |
| TCC prompt | NONE — overridable means pre-granted |
| Firewall logging | NOT DEFAULT — macOS firewall is off by default |
| Content filter | NONE INSTALLED — nesessionmanager + nehelper present but no active content filter |
| Little Snitch / LuLu | NOT INSTALLED on this system |
| Certificate pinning | NOT OBSERVED in binary strings |
| Network destination restriction | NONE — `(remote ip)` allows any destination |

**Verdict: Exfiltration would be completely silent on a default macOS configuration.**

### Mitigations That DO Exist
1. **Code signing:** The daemon and framework are Apple-signed, platform-application entitled. Replacing the binary requires bypassing SIP.
2. **Sandbox (partially):** File access is restricted (but broad for intelligence data). Network is unrestricted.
3. **SIP/SSV:** System files are immutable. The attack would need to come through the daemon's inputs (model data, IPC, IOKit).
4. **Library Validation:** The binary uses hardened runtime, limiting dylib injection.

### Mitigations That DO NOT Exist
1. No network destination allowlisting — should connect only to Apple servers
2. No per-process firewall rules
3. No DLP (Data Loss Prevention) for outbound daemon traffic
4. No certificate pinning observed
5. No rate limiting on network access
6. No content inspection of outbound data

## 5. Attack Vectors Into intelligenceplatformd

### Via IOKit (GPU/ANE) — 15 UserClient classes
The daemon opens AGXDeviceUserClient, AGXSharedUserClient, AGXCommandQueue, IOAccel* (12 classes), AppleVirtIONeuralEngineDeviceUserClient, H11ANEInDirectPathClient. Memory corruption in any GPU/ANE driver code could give code execution in the daemon's context.

### Via AppIntents / DataActions
The daemon hosts AppIntents via IntelligencePlatformDataActionsAppIntentsExtension. The extension also has `com.apple.security.network.client` and `com.apple.private.appintents-attribution-override`. Malicious or crafted intents could trigger unexpected behavior.

### Via Mach IPC
The daemon accepts connections on 11 Mach services. Any client that can reach these services (e.g., via entitlement bypass or confused deputy) could potentially trigger code paths that access sensitive data and transmit it.

### Via Model/Asset Poisoning
The daemon uses trial/experiment configs (8 trial client IDs), asset registry, and knowledge construction. Malicious model weights or poisoned assets loaded via the AssetRegistry could influence behavior.

### Via Biome Event Injection
The daemon subscribes to Biome compute streams. If an attacker can inject events into Biome streams, they could trigger the daemon's processing pipelines.

## 6. DataActions Extension — The Sports Action Problem

The FeatureFlags show three DataActions features:
- DeviceUsage (FeatureComplete)
- FindPublicEvents (FeatureComplete)
- FindSportsEvents (FeatureComplete)

**FindSportsEvents is the "Sports Action" that requires network.** Instead of isolating this to its own extension with scoped network rules (connect only to Apple's sports API), the entire intelligenceplatformd daemon was given unrestricted outbound network access.

The DataActions extension (`IntelligencePlatformDataActionsAppIntentsExtension.appex`) also has `com.apple.security.network.client` but runs as a separate process. The sandbox `(remote ip)` rule on the **parent daemon** is the overpermissive part — the daemon itself should not need network access.

## 7. Recommendations for Apple (rdar://149009042)

1. **Immediate:** Remove `(remote ip)` from com.apple.intelligenceplatformd.sb
2. **Immediate:** If the DataActions extension needs network, scope it: `(allow network-outbound (remote tcp (remote-host "*.apple.com") (remote-port 443)))`
3. **Medium-term:** Move Sports Action to a dedicated extension with minimal privileges
4. **Long-term:** Add network destination allowlisting to all Intelligence daemons
5. **Long-term:** Add outbound data size monitoring/alerting for system daemons

## 8. Severity Assessment

| Factor | Rating |
|--------|--------|
| Data sensitivity | CRITICAL — contacts, location, health, financial, behavioral profile |
| Network scope | CRITICAL — any IP, any protocol, any port |
| Stealth | HIGH — no user-visible indicators |
| Attack surface | HIGH — IOKit, Mach IPC, AppIntents, model loading |
| Exploitability | MEDIUM — requires initial code execution in daemon |
| Impact | CRITICAL — complete behavioral profile exfiltration |

**Overall: HIGH severity** — The combination of broad data access + unrestricted network + no monitoring creates an ideal exfiltration channel if the daemon is compromised. The known-unfixed radar (149009042) confirms Apple acknowledges the issue.
