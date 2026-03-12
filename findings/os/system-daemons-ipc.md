# Phase 2.7: System Daemons — IPC Surface Mapping

**Date:** 2026-03-12
**Target:** MacBook Neo (A18 Pro, t8140), macOS 26 Tahoe (25D2140)
**Status:** Complete

## Summary

312 of 422 daemons expose IPC surfaces via Mach services, network sockets, or both. Total of 650 named Mach services registered across daemon plists, plus 27 network socket listeners. 119 daemons use LaunchEvents for event-driven activation.

## IPC Mechanism Distribution

| Mechanism | Daemons | Notes |
|-----------|---------|-------|
| Mach services only | 308 | Primary IPC — XPC over Mach |
| Network sockets only | 20 | Legacy/network services |
| Both Mach + sockets | 7 | Highest exposure |
| XPC Activity events | 41 | Periodic task triggers |
| No IPC registered | 87 | Helper/one-shot daemons |

## Dual-Exposure Daemons (Mach + Network Sockets)

These 7 daemons are reachable both locally (Mach) and remotely (network) — highest risk:

| Daemon | Mach Services | Socket Purpose |
|--------|---------------|----------------|
| `diagnosticd` | diagnostics IPC | diagnostic data collection |
| `logd` | 6 services | remote log ingestion |
| `mDNSResponder` | DNS resolution | mDNS/Bonjour |
| `racoon` | 1 service | IPsec IKE (UDP 500/4500) |
| `screensharing` | 1 service | VNC/ARD |
| `smbd` | 1 service | SMB/CIFS |
| `AEServer` (eppc) | Apple Events | Remote Apple Events |

## Top Mach Service Exposures

| Count | Daemon | Key Services |
|-------|--------|-------------|
| 15 | `bluetoothd` | bluetooth LE, GATT, pipe, bbprovider, general |
| 13 | `lsd` | open, dissemination, extensions, plugin, diagnostics |
| 12 | `audiomxd` | endpoint UI, route discovery, volume, system controller |
| 12 | `searchpartyd` | beacon scanning, pairing, observation store |
| 11 | `configd` | DNS, IP monitor, PPP, network category, preferences |
| 10 | `AirPlayXPCHelper` | endpoint manager/stream, audio engine, pickable |
| 10 | `WindowServer` | iohideventsystem, watchdog, SpatialConnect |
| 10 | `airportd` | wifi sharekit, useragent, corewifi |
| 9 | `CoreAuthentication.daemon` | LocalAuth, TouchID, endpoint provider |
| 8 | `coreduetd` | knowledge, suggestions, Spotlight receiver |

## LaunchEvent Activation Triggers (119 daemons)

| Trigger Type | Count | Description |
|-------------|-------|-------------|
| `com.apple.xpc.activity` | 43 | Periodic XPC activities |
| `com.apple.notifyd.matching` | 39 | Darwin notification triggers |
| `com.apple.iokit.matching` | 39 | IOKit device appearance |
| `com.apple.bg.system.task` | 11 | Background task scheduler |
| `com.apple.distnoted.matching` | 10 | Distributed notification |
| `com.apple.fsevents.matching` | 4 | File system events |
| `com.apple.OpenDirectory.ODTrigger` | 4 | Directory service events |
| `com.apple.cmio.*.matching` | 4 | Camera/media device events |
| `com.apple.remoteservicediscovery` | 3 | Remote device discovery |
| Others | 13 | Various (reachability, VFS, UARP, etc.) |

**Security note:** 39 daemons activate on IOKit device matching — plugging in a USB device can trigger daemon activation, potentially before the user has interacted with the device.

## Network Socket Listeners (27 daemons)

### Active by Default
- `mDNSResponder` — Bonjour/mDNS (UDP 5353)
- `logd` — Remote log collection
- `syslogd` — Legacy syslog (UDP 514)
- `diagnosticd` — Diagnostic data

### On-Demand Activation
- `ssh` — OpenSSH (TCP 22)
- `screensharing` — VNC/ARD (TCP 5900)
- `cupsd` — CUPS printing (TCP 631)
- `racoon` — IPsec (UDP 500/4500)
- `smbd` — SMB file sharing (TCP 445)

### Legacy/inetd (9 daemons)
`bootps`, `eppc`, `ftp-proxy`, `kdumpd`, `uucp`, `ntalk`, `cups-lpd`, `ssh`, `tftp`

### RPC/Directory
- `rpcbind` — Sun RPC port mapper
- `netbiosd` — NetBIOS name service
- 6x `msrpc.*` — Windows RPC services (echosvc, lsarpc, mdssvc, netlogon, srvsvc, wkssvc)
- `odproxyd` — OpenDirectory proxy
- `xscertd` — XS certificate

## IPC Surface Categories

### Authentication/Security (high value)
- `CoreAuthentication.daemon` — 9 services: LocalAuth, TouchID, biometric
- `securityd` — Code signing, keychain (system domain)
- `securityd_system` — System-level security
- `trustd` — Certificate trust evaluation
- `authd` — Authorization services (XPC service in Security.framework)
- `amfid` — Code signing verification

### Hardware/Sensor Access
- `bluetoothd` — 15 services, MediaTek MT7932 control
- `airportd` — 10 services, WiFi/MediaTek control
- `locationd` — 6 services, location data
- `audiomxd` — 12 services, audio routing/endpoint
- `coreaudiod` — 7 services, low-level audio
- `WindowServer` — 10 services, display/input
- `gamecontrollerd` — 7 services, HID/haptics

### AI/Intelligence
- `modelmanagerd` — 5 services (model download/management)
- `centaurid` — 1 service (AI coordination)
- `ospredictiond` — 5 services (on-device predictions)
- `corespeechd.system` — 1 service (speech recognition)

### System Management
- `configd` — 11 services, network configuration
- `lsd` — 13 services, launch services database
- `powerd` — 3 services, power management
- `dasd` — 1 service, Duet Activity Scheduler
- `runningboardd` — 1 service, process lifecycle
- `storagekitd` — 1 service, disk management

## Security Observations

1. **650 named Mach services** from 312 daemons — massive IPC surface. Each service endpoint is a potential vulnerability entry point.

2. **7 dual-exposure daemons** are reachable both locally and remotely. `racoon` (IPsec), `screensharing` (VNC), and `smbd` (SMB) are classic remote targets.

3. **39 daemons activate on IOKit device matching** — USB device insertion triggers daemon code paths before any user interaction. This is a hardware-triggered IPC activation surface.

4. **`bluetoothd` (15 services)** — Largest Mach service exposure. Controls the new MediaTek MT7932 stack. Every Bluetooth service is a potential entry for wireless attacks.

5. **87 daemons with no registered IPC** are helpers/one-shot jobs, but they may still be reachable via their parent daemon's IPC.

6. **`audiomxd` runs as `_audiomxd` but has 12 Mach services** — Non-root but high surface area. Compromise gives audio endpoint/routing control.

## Artifacts

- `artifacts/system-daemons/mach_service_map.json` — Full 650-service mapping to daemon owners
- `artifacts/system-daemons/daemon_inventory.json` — Full plist-extracted inventory (from task 1)

## Commands Used

```bash
python3 plistlib — Parsed all 422 daemon plists for MachServices, Sockets, LaunchEvents
launchctl print system/ — Active service enumeration
find /System/Library/{PrivateFrameworks,CoreServices,Frameworks} -name '*.xpc'
```
