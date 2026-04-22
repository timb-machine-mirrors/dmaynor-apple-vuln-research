# contextstored Attack Surface Enumeration

**Date:** 2026-04-22
**Target:** contextstored (root daemon) + ContextStoreAgent (per-user agent)
**Platform:** Neo2 (M4 Pro, macOS 26.4.1) and Air (M5, macOS 26.5 beta)

---

## 1. Binary Locations

| Component | Path | Runs As |
|-----------|------|---------|
| contextstored (daemon) | `/System/Library/PrivateFrameworks/CoreDuetContext.framework/Versions/A/Resources/contextstored` | root (PID 133 on Neo, 362 on Air) |
| ContextStoreAgent (agent) | `/System/Library/PrivateFrameworks/CoreDuetContext.framework/Versions/A/Resources/ContextStoreAgent` | user (PID 586 on Neo, 612 on Air) |

Both live in CoreDuetContext.framework. The daemon is system-wide; the agent is per-user session.

## 2. LaunchDaemon Configuration

**Plist:** `/System/Library/LaunchDaemons/com.apple.contextstored.plist`

### Mach Service Exposed
- `com.apple.coreduetd.context` (single service)

### Published Event Streams (XPC)
- `com.apple.coreduetcontext.client_event_stream` (RequireTrusted: true)
- `com.apple.coreduetcontext.mdcs_events` (RequireTrusted: true)

### Notification Triggers (19 total)
The daemon wakes on every significant device state change:
- **Lock/Unlock:** `com.apple.sessionagent.screenIsLocked`, `screenIsUnlocked`, `com.apple.mobile.keybagd.lock_status`
- **Power:** `poweradapter`, `useractivity2`, `uservisiblepowerevent`, `powersources.percent`, `thermalpressurelevel`
- **Sleep preventers:** `idlesleeppreventers`, `restartpreventers`, `systemsleeppreventers`
- **Network:** `config.network_change`, `symptoms.materialLinkQualityChange`
- **Bluetooth:** `bluetooth.connection`, `bluetooth.pairing`
- **Media:** `MediaRemote.nowPlayingApplicationIsPlayingDidChange`, `nowPlayingInfoDidChange`
- **Time:** `SignificantTimeChangeNotification`, `timezone.prefschanged`

**Key observation:** This daemon has complete real-time awareness of device behavioral state.

## 3. POSIX Shared Memory

### Sandbox-Allowed SHM Names (Predictable)
From `com.apple.contextstored.sb`:
```
(allow ipc-posix-shm*
    (ipc-posix-name "contextstored")
    (ipc-posix-name "/CDCSS")
    (ipc-posix-name "com.apple.contextstored"))
```

Three predictable shared memory segment names with **full read-write** (`ipc-posix-shm*` = all operations).

The entitlement `com.apple.private.contextstored.read_write_shm` gates access. However:
- SHM names are static/predictable
- `ipcs` shows no SysV shared memory -- these are POSIX shm segments (via `shm_open()`)
- POSIX shm permissions depend on the mode bits set at creation time
- If created with permissive mode (e.g., 0666), any process could read/write

**Attack vector:** If the shm segment is created before contextstored starts (race condition), an attacker could create it first with controlled content. The daemon would then map attacker-controlled memory.

## 4. Entitlements (contextstored daemon -- root)

### High-Value Entitlements
| Entitlement | Impact |
|-------------|--------|
| `com.apple.private.tcc.allow` | Bypasses TCC for: **Calendar**, **Contacts**, **Location** (kTCCServiceLiverpool) |
| `com.apple.rootless.storage.coreduet_knowledge_store` | Write to SIP-protected knowledgeC.db |
| `com.apple.private.kernel.system-override` | Override kernel-level system restrictions |
| `com.apple.private.kernel.override-cpumon` | Bypass CPU monitoring limits |
| `com.apple.notify.root_access` | Root-level notification access |
| `com.apple.private.contextstored.read_write_shm` | Custom SHM entitlement |
| `com.apple.CallHistory.sync.allow` | Read call history |
| `com.apple.Contacts.database-allow` | Direct contacts DB access |

### Biome Write Access (daemon)
Read-write to 7 behavioral streams:
1. `Activity.Level`
2. `Device.Display.Backlight`
3. `Device.Power.BatteryLevel`
4. `Device.Power.PluggedIn`
5. `Device.ScreenLocked`
6. `Device.TimeZone`
7. `Media.NowPlaying`

### Biome Write Access (ContextStoreAgent -- user)
Read-write to 11 streams (superset includes user-facing ones):
- `App.InFocus`, `Device.Display.Backlight`, `Device.Power.BatteryLevel`
- `Device.Power.LowPowerMode`, `Device.Power.PluggedIn`, `Device.Wireless.Bluetooth`
- `Device.Wireless.WiFi`, `GameController.Connected`, `Media.NowPlaying`
- `Screen.Sharing`, `ScreenTime.AppUsage`

Additionally the agent has `com.apple.private.biome.writer` for:
- `App.Activity`, `App.LocationActivity`

And `com.apple.private.biome.pruner` for 8 streams including:
- `Siri.Remembers.*` (CallHistory, AudioHistory, InteractionHistory, MessageHistory)
- `IntelligenceEngine.Interaction.Donation`

## 5. Sandbox Profile Analysis

**Profile:** `/System/Library/Sandbox/Profiles/com.apple.contextstored.sb`

### File Write Access
```
(allow file-read* file-write*
    (subpath (param "DARWIN_TEMP_DIR"))
    (subpath (param "DARWIN_CACHE_DIR"))
    (subpath "/private/var/db/CoreDuet"))
```
**Full read-write to entire `/private/var/db/CoreDuet`** -- this includes knowledgeC.db and all CoreDuet data.

### Mach Services It Can Reach (27 services)
Critical ones:
- `com.apple.coreduetd.knowledge` -- knowledge store
- `com.apple.coreduetd.people` -- people graph
- `com.apple.biome.access.system` -- system-level Biome access
- `com.apple.biome.compute.source` -- Biome compute pipeline
- `com.apple.biome.compute.publisher.service` -- Biome publish
- `com.apple.CoreLocation.agent` + `locationd.desktop.*` -- location
- `com.apple.windowserver` / `windowserver.active` -- window state
- `com.apple.apsd` -- push notifications
- `com.apple.cookied` -- cookie access
- `com.apple.symptom_analytics` -- network diagnostics

### Network Access
```
(allow network-outbound (remote ip))
```
**Unrestricted outbound network.** A root daemon with behavioral telemetry data and unrestricted network is a prime exfiltration target.

## 6. Open File Descriptors (from lsof)

### Neo2 (contextstored as root, PID 133)
**knowledgeC.db:** FDs 3 (rw), 4 (wal, rw), 5 (shm, rw), 15 (read), 16 (rw), 18 (wal, rw) -- 6 open handles

**Biome streams (system-level, /private/var/db/biome/streams/restricted/):**
| Stream | Access |
|--------|--------|
| Activity.Level | read + write |
| Device.Display.Backlight | read + write |
| Device.ScreenLocked | read + write |
| Device.Power.BatteryLevel | read dir + write |
| Device.Power.PluggedIn | read dir + write |
| _DKEvent.Activity.Level | read dir + write |

### Neo2 (ContextStoreAgent as dmaynor, PID 586)
**User knowledgeC.db:** `~/Library/Application Support/Knowledge/knowledgeC.db` -- FDs 13 (rw), 14 (wal), 15 (shm)

**User Biome streams (~/Library/Biome/streams/restricted/):**
- App.InFocus (rw)
- ScreenTime.AppUsage (rw)
- Device.Power.LowPowerMode (rw)
- Device.Wireless.WiFi (rw)

**System Biome streams also accessed by agent:**
- Device.Display.Backlight (rw)
- _DKEvent.App.InFocus (rw)

### Air (M5) Comparison
Same architecture confirmed. contextstored runs as root (PID 362), ContextStoreAgent as user (PID 612). Same Biome streams, same knowledgeC.db layout. No architectural difference between M4 Pro and M5 Air.

## 7. knowledgeC.db Access

- **System copy:** `/private/var/db/CoreDuet/Knowledge/knowledgeC.db` -- owned by root, protected by SIP via `com.apple.rootless.storage.coreduet_knowledge_store`
- **User copy:** `~/Library/Application Support/Knowledge/knowledgeC.db` -- owned by user (dmaynor), mode 0644
- **User copy size:** 8.7 MB on Neo, 2.9 MB on Air
- **TCC-protected:** Even though the user copy has readable permissions (0644), `file` command returns "Operation not permitted" -- TCC enforcement blocks direct read without entitlement

## 8. intelligencecontextd (Apple Intelligence Bridge)

**Plist:** `/System/Library/LaunchAgents/com.apple.intelligencecontextd.plist`
**Binary:** `/System/Library/PrivateFrameworks/IntelligenceFlowContextRuntime.framework/Versions/A/intelligencecontextd`

This is the Apple Intelligence layer that consumes context from contextstored. It exposes:
- `com.apple.intelligenceflow.context`
- `com.apple.intelligenceflow.contextIntelligence`
- `com.apple.intelligenceflow.contextTool`
- `com.apple.intelligenceflow.uiContext`
- `com.apple.uiintelligencesupport.agent`

Its sandbox grants **GPU/ANE access** (AGX, H11ANE) for on-device ML inference and can reach:
- `com.apple.biome.access.user` -- user Biome access
- `com.apple.intelligenceplatform.View` / `Knosis` -- intelligence platform
- `com.apple.siriinferenced` -- Siri inference
- `com.apple.naturallanguaged` -- NLP
- Contacts, Calendar, Media analysis, Shortcuts

**Attack chain implication:** contextstored behavioral data flows into intelligencecontextd, which feeds Apple Intelligence. Corrupting Biome streams or shm could influence AI model decisions.

## 9. Attack Surface Summary

### Primary Attack Vectors

1. **POSIX SHM Race Condition (HIGH)**
   - Three predictable names: `contextstored`, `/CDCSS`, `com.apple.contextstored`
   - If an attacker can create these segments before the daemon, they control the mapped memory
   - Daemon runs as root -- corrupted shm could lead to privilege escalation
   - Requires testing: what mode bits does contextstored set on `shm_open()`?

2. **Biome Stream Injection (MEDIUM-HIGH)**
   - The agent (user-level) writes to system-level Biome streams (`/private/var/db/biome/streams/restricted/`)
   - If a user-level process can impersonate or replace the ContextStoreAgent, it can inject false behavioral data
   - False behavioral data propagates to: knowledgeC.db, intelligencecontextd, Apple Intelligence models

3. **knowledgeC.db as Behavioral Oracle (MEDIUM)**
   - Contains complete device usage history (apps, screen time, activity levels, media)
   - User copy is TCC-protected but mode 0644 -- the TCC check is the only barrier
   - A TCC bypass grants full behavioral surveillance capability

4. **Mach Service Attack Surface (MEDIUM)**
   - `com.apple.coreduetd.context` is the single exposed Mach service
   - Published event streams require trusted clients but worth fuzzing
   - 27 outbound Mach connections create a large confused-deputy surface

5. **Unrestricted Network + Behavioral Data (HIGH for exfil)**
   - Root daemon with `(allow network-outbound (remote ip))` and access to:
     - Call history, contacts, location, screen lock state, app usage, media playback
   - Compromising this daemon = silent behavioral exfiltration

6. **Cross-Component Trust Chain**
   ```
   contextstored (root) --> Biome streams --> intelligencecontextd (user)
                        --> knowledgeC.db --> Apple Intelligence
                        --> POSIX SHM --> ContextStoreAgent (user)
   ```
   The daemon is the single point of trust for all behavioral context. No integrity verification on Biome stream writes was observed.

### Neo vs Air Comparison
No difference in architecture, entitlements, or file layout between M4 Pro (Neo) and M5 (Air). The attack surface is identical across both platforms.

### Recommended Next Steps
1. Test POSIX shm creation race: can an unprivileged process `shm_open("contextstored", O_CREAT|O_RDWR, 0666)` before the daemon?
2. Check Biome stream file permissions at `/private/var/db/biome/streams/restricted/` -- can user write?
3. Fuzz the `com.apple.coreduetd.context` Mach service for input validation bugs
4. Check if `com.apple.private.contextstored.read_write_shm` entitlement is actually enforced at kernel level or just by sandbox
5. Enumerate the XPC message format for `com.apple.coreduetcontext.client_event_stream`
