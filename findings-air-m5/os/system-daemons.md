# System Daemons Inventory -- MacBook Air M5 (T8142)

**Date:** 2026-03-12
**Target:** MacBook Air M5 (T8142), macOS Tahoe
**Baseline comparison:** MacBook Neo (A18 Pro / T8140), macOS 26 Tahoe (25D2140)

## Summary

| Metric | Air M5 (T8142) | Neo (A18 Pro) | Delta |
|---|---|---|---|
| Total daemons | 425 | 422 | +3 |
| Root daemons | 349 (82.1%) | 350 (83%) | -1 |
| Service account daemons | 69 | 49 | +20 |
| Unique service accounts | 48 | -- | -- |
| `nobody` daemons | 3 | -- | -- |
| Daemons exposing Mach services | 315 | 315 | 0 |
| Total Mach service endpoints | 754 | 661 | +93 |
| Network listeners (at time of scan) | 6 | 27 | -21 |
| Conclave-tagged daemons | 10 | -- | -- |

## Key Observations

### 1. Daemon Count Nearly Identical (425 vs 422)

The Air M5 has 3 more daemons than Neo. Both run the same macOS Tahoe base. The slight increase likely reflects M5-specific drivers or updated system services. The daemon composition is functionally equivalent.

### 2. Privilege Distribution: 82% Root

349 of 425 daemons (82.1%) run as root. This is consistent with Neo (83%). The overwhelming majority of system daemons run with maximum privilege -- a persistent macOS architectural pattern that means any daemon compromise yields root.

69 daemons run under 48 distinct service accounts (`_locationd`, `_mdnsresponder`, `_coreaudiod`, etc.). 3 run as `nobody`. Service accounts provide privilege separation but many still have broad capabilities.

### 3. Mach Services: 315 Daemons Expose 754 Endpoints

The same 315 daemons expose Mach services on both platforms, but the Air M5 exposes 754 total endpoints vs 661 on Neo (+93 endpoints, +14%). This suggests newer or updated daemons register additional Mach service names.

**Top root daemons by Mach service count (high-value targets):**

| Mach Services | Daemon |
|---|---|
| 22 | com.apple.AirPlayXPCHelper |
| 20 | com.apple.WindowServer |
| 15 | com.apple.bluetoothd |
| 14 | com.apple.backupd |
| 13 | com.apple.lsd |
| 12 | com.apple.icloud.searchpartyd |
| 11 | com.apple.configd |
| 10 | com.apple.airportd |
| 9 | com.apple.CoreAuthentication.daemon |
| 8 | com.apple.opendirectoryd |
| 8 | com.apple.coreduetd |

Each Mach service is a potential IPC attack surface reachable from unprivileged processes.

### 4. Network Listeners: 6 Active (Low Due to Clean State)

Only 6 network listeners detected at scan time, significantly fewer than Neo's 27. This is expected -- the Air M5 is described as "clean, unopened," meaning fewer services have been activated. Active listeners:

- **rapportd** (port 49153, IPv4+IPv6) -- Continuity/Handoff relay
- **ControlCenter** (ports 7000, 5000, IPv4+IPv6) -- AirPlay receiver

These are user-session processes, not system daemons. As the machine is configured and more services start, the listener count will grow.

### 5. Conclave-Tagged Daemons: 10 Identified

Conclave tags indicate exclave/secure enclave interaction. 10 daemons reference Conclave:

| Privilege | Daemon | Conclave ID |
|---|---|---|
| **root** | com.apple.alwaysonexclavesd | com.apple.conclave.AlwaysOnExclaves |
| **root** | com.apple.mobileassetd | (conclave reference) |
| **root** | com.apple.audio.micactivityd | (conclave reference) |
| **root** | com.apple.historicalaudiod | (conclave reference) |
| **root** | com.apple.WindowServer | (conclave reference) |
| **root** | com.apple.jetsamproperties.Mac | (conclave reference) |
| _audiomxd | com.apple.audiomxd | (conclave reference) |
| _cmiodalassistants | com.apple.cameracaptured | (conclave reference) |
| _corespeechd | com.apple.corespeechd.system | (conclave reference) |
| _aonsensed | com.apple.aonsensed | (conclave reference) |

**alwaysonexclavesd** remains the most interesting: it runs as root, has no sandbox profile referenced in its plist, maintains a Mach service (`com.apple.alwaysonexclaves`), and is configured to restart on crash (`KeepAlive.Crashed = 1`). This matches the Neo finding.

### 6. Intelligence/AI-Adjacent Daemons

Daemons with intelligence, biometric, or proactive data roles found in LaunchDaemons:

- `com.apple.biomed.plist` -- Biome data store (runs as `_biome`)
- `com.apple.biometrickitd.plist` -- Biometric framework
- `com.apple.icloud.searchpartyd.plist` -- Find My / search (root, 12 Mach services)
- `com.apple.triald.system.plist` -- A/B testing and feature trials (root, 6 Mach services)
- `com.apple.corespeechd.system.plist` -- Speech/Siri processing (runs as `_corespeechd`)

Most Apple Intelligence daemons likely run as LaunchAgents (user session) rather than LaunchDaemons (system). The system-level daemons here provide data feeds to the intelligence stack.

### 7. High-Value Targets for Further Research

Root daemons combining network exposure, large Mach service surfaces, or exclave interaction:

| Daemon | Why |
|---|---|
| **alwaysonexclavesd** | Root, unsandboxed, exclave bridge, persists across crashes |
| **AirPlayXPCHelper** | Root, 22 Mach services, network-adjacent (AirPlay) |
| **WindowServer** | Root, 20 Mach services, conclave-tagged, enormous attack surface |
| **bluetoothd** | Root, 15 Mach services, wireless stack (MediaTek on Neo, likely Broadcom on Air) |
| **configd** | Root, 11 Mach services, network configuration |
| **airportd** | Root, 10 Mach services, WiFi stack |
| **mobileassetd** | Root, conclave-tagged, asset downloads (remote content) |
| **searchpartyd** | Root, 12 Mach services, network-connected (Find My) |

## Comparison with Neo (A18 Pro)

The Air M5 and Neo daemon landscapes are nearly identical in structure:

- **Same daemon count range** (425 vs 422) -- macOS Tahoe base is consistent
- **Same root privilege ratio** (~82-83%) -- no improvement in privilege separation
- **Same Mach service daemon count** (315) -- identical service architecture
- **More Mach endpoints on M5** (754 vs 661) -- possibly newer OS build or M5-specific services
- **alwaysonexclavesd** present and identically configured on both -- confirmed cross-platform target
- **Fewer active listeners on M5** -- artifact of clean/unused state, not architectural

The attack surface is structurally equivalent. Research findings on either platform should transfer directly.

## Artifacts

- `artifacts/air-m5/system-daemons/daemon-users.txt` -- Full daemon inventory with privilege levels
- `artifacts/air-m5/system-daemons/mach-services-daemons.txt` -- Daemons exposing Mach services (file paths)
- `artifacts/air-m5/system-daemons/mach-service-counts.txt` -- Per-daemon Mach service endpoint counts
- `artifacts/air-m5/system-daemons/network-listeners.txt` -- Active network listeners at scan time
- `artifacts/air-m5/system-daemons/conclave-daemons.txt` -- Conclave-tagged daemon plists
- `artifacts/air-m5/system-daemons/intelligence-daemons.txt` -- Intelligence/AI-related daemons
