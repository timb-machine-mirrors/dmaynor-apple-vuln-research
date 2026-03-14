# Sandbox Profile Gap Analysis — macOS 26 Tahoe (A18 Pro)
## Date: 2026-03-14

## Executive Summary

Analysis of sandbox profiles for 13+ security-critical daemons on macOS 26 reveals systemic sandbox gaps. **9 of 13 target daemons run completely unsandboxed** (7 as root). Among sandboxed daemons, critical overpermissions include report-only enforcement (23 profiles), unrestricted file access (2 daemons), and a debug artifact symlink race.

## Critical Findings

### C1: mediaremoted — Root Daemon with Report-Only Sandbox
- **Binary:** `/System/Library/PrivateFrameworks/MediaRemote.framework/Support/mediaremoted`
- **Profile:** `com.apple.mediaremoted.sb`
- **User:** root (PID 324)
- **Sandbox rule:** `(allow (with report) default)` — sandbox violations are LOGGED, not BLOCKED
- **Only deny:** `mach-priv-host-port`
- **IOKit:** Bluetooth (HCI, L2CAP, device), HID, RootDomain, AppleKeyStore
- **XPC services:** `com.apple.mediaremoted.xpc`, `com.apple.mediacontrol.xpc` — accessible from unprivileged
- **Impact:** Root process with effectively no sandbox. Bluetooth/AirPlay-facing with complex protocol parsing. Any bug in XPC message handling runs as root without containment.

### C2: secinitd — Full Filesystem Access
- **Profile rule:** `(allow file*)` — ALL filesystem operations (read/write/delete) on ALL paths
- **User:** root
- **JetsamPriority:** 40 (killed under memory pressure, confirmed in Phase 7.4)
- **Role:** Initializes sandbox containers for new apps
- **Impact:** If secinitd can be influenced during app install/migration, arbitrary file write. Combined with jetsam vulnerability (Phase 7.4), restart state may be influenceable.

### C3: registerassistantservice — Unrestricted File Read
- **Profile rule:** `(allow file-read*)` + `(allow process-info*)` — can read ANY file, inspect ANY process
- **User:** root (PID 390)
- **XPC services:** 6 MachServices including continuity capture helpers
- **Preference injection:** Reads `kCFPreferencesAnyApplication` (writable by any process)
- **Impact:** Root daemon that can read any file on disk. If XPC messages can specify file paths, arbitrary file disclosure primitive.

### C4: remotemanagementd — Debug Symlink Race
- **Profile rule:** `(allow file-read* file-write* (subpath "/private/tmp/rmd_test"))`
- **Comment in profile:** "for making use of the file conduit"
- **User:** `_rmd` with network + keychain access
- **Path status:** Does NOT exist by default. Unprivileged can create as symlink.
- **Tested:** `mkdir -p /private/tmp/rmd_test` SUCCESS, `ln -s /target /private/tmp/rmd_test` SUCCESS
- **Impact:** If remotemanagementd reads/writes this path, symlink redirects operations to attacker-chosen location with `_rmd` privileges and sandbox bypass.

## High Findings

### H1: 23 Report-Only Sandbox Profiles
Daemons with `(allow (with report) default)` — sandbox violations logged but NOT blocked:
- **mediaremoted** (root, Bluetooth/AirPlay)
- **accessoryupdaterd** (accessory firmware updates)
- **10 UARP services** (firmware update cluster — universal accessory update protocol)
- **icdd** (Image Capture, runs as user)
- **networkqualityd** / **networkqualityrelay** (network testing)
- **sensornetd** (sensor network)
- Others: auearlyboot, FeatureAccessAgent, Magnifier, email AccountsUI

### H2: 4 Allow-Default Profiles
- **writeconfig** — System Preferences helper, `(allow default)`
- **CryptegraftService** — Cryptex service, full access
- **cryptex-session-default** — Cryptex session, full access
- **darwin-container-default** — Darwin container, full access

### H3: 9 Unsandboxed Root/Service Daemons
| Daemon | User | Risk |
|--------|------|------|
| alwaysonexclavesd | root | Exclave lifecycle, unsandboxed |
| configd | root | Network config, reachable by all |
| coreauthd | root | Touch ID/password auth |
| storagekitd | root | Storage/disk management |
| cryptexd | root | Cryptex mounting, killed by jetsam |
| sandboxd | root | Sandbox enforcement itself |
| remoted | root | Device management/pairing |
| aonsensed | _aonsensed | Always-on sensors |
| cameracaptured | _cmiodalassistants | ISP conclave host |

### H4: intelligenceplatformd — Acknowledged Overpermission
- **Network:** `(remote ip)` — ALL IP protocols outbound (not just TCP)
- **Data access:** Contacts, location, photos, Biome behavioral data, CoreDuet interaction
- **Apple radar:** rdar://149009042 filed, comment says "Clean this up after Sports Action is moved to its own appExtension"
- **Impact:** If compromised, can exfiltrate contacts/location/photos over any IP protocol

## Medium Findings

### M1: Preference Injection Chain
- **50+ daemons** read `kCFPreferencesAnyApplication` (the global preference domain)
- **11 daemons** can WRITE to `kCFPreferencesAnyApplication`
- Any unprivileged process can write to this domain via `defaults write`
- High-value readers include: intelligenceplatformd, securityd, locationd, kernelmanagerd, siriinferenced
- **Impact:** Cross-daemon influence chain. Attacker writes pref → daemon A reads → behavior change

### M2: Apple Intelligence Daemon IOKit Surface
| Daemon | IOKit Classes | Notable |
|--------|--------------|---------|
| intelligencecontextd | 19 | GPU + ANE + AVE2 + JPEG hardware |
| intelligenceflowd | 15 | GPU + ANE + network |
| intelligenceplatformd | 15 | GPU + ANE + network (all IP) |
| appleh16camerad | 10+ | ISP + ANE + AVE2 + JPEG |

### M3: UARP Firmware Update Cluster
10 UARP services with report-only sandboxes handle firmware updates for:
- Thunderbolt accessories
- USB-C accessories
- HID devices
- Audio accessories
- Generic kexts
- USB-PD controllers

All effectively unsandboxed. Firmware update services parsing untrusted data (from accessories) without sandbox enforcement.

## Methodology

1. Enumerated all profiles in `/System/Library/Sandbox/Profiles/` (501 total)
2. Analyzed 13 pre-identified high-value daemons from prior research phases
3. Searched all profiles for `(allow (with report) default)`, `(allow default)`, `(allow file-read*)`, `(allow file*)`, `user-preference-read`, `kCFPreferencesAnyApplication`
4. Cross-referenced with running processes, launchd plists, and entitlements
5. Verified remotemanagementd symlink race condition manually

## Security Implications

1. **mediaremoted** is the highest-priority target: root, no real sandbox, Bluetooth-facing, XPC accessible from unprivileged
2. **registerassistantservice** arbitrary file read via XPC is worth investigating
3. **secinitd + jetsam** combination from Phase 7.4 is more dangerous with `(allow file*)` — restart under memory pressure could process attacker-controlled paths
4. **UARP firmware update cluster** is under-hardened — 10 services parsing untrusted accessory data without enforcement
5. **Preference injection chain** affects 50+ daemons including security-critical ones

## Artifacts
- `artifacts/sandbox-analysis/sandbox-profile-analysis.md` — Initial analysis
- `artifacts/sandbox-analysis/sandbox-followup-analysis.md` — Follow-up analysis
- `artifacts/sandbox-analysis/sandbox-rules-extract.json` — Machine-readable rules
