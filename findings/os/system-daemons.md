# Phase 2.7: System Daemons — Inventory with Privilege Levels

**Date:** 2026-03-12
**Target:** MacBook Neo (A18 Pro, t8140), macOS 26 Tahoe (25D2140)
**Status:** Complete

## Summary

422 system daemons registered in `/System/Library/LaunchDaemons/`, with 460 system launch agents. At snapshot time, ~186 root processes and ~107 non-root service account processes were running under launchd (PID 1).

## Daemon Counts

| Metric | Count |
|--------|-------|
| Total daemon plists | 422 |
| Running as root | 350 (83%) |
| Running as non-root service accounts | 72 (17%) |
| KeepAlive (always) | 30 |
| KeepAlive (conditional) | 56 |
| Network socket listeners | 27 |
| Daemons with Mach services | 315 |
| Total registered Mach services | 661 |
| Interactive ProcessType | 55 |
| EnablePressuredExit | 220 |
| Unique service accounts | 49 |

## Privilege Level Breakdown

### Root Daemons (350 / 83%)
The vast majority run as root. These include all core system services: `logd`, `configd`, `bluetoothd`, `airportd`, `amfid`, `securityd`, `runningboardd`, `tccd`, `syspolicyd`, `kernelmanagerd`, `sandboxd`, `endpointsecurityd`, and more.

**Security note:** 83% root is high. Each root daemon with Mach services represents a potential privilege escalation path if its IPC can be reached from a sandboxed or unprivileged context.

### Non-Root Service Accounts (72 / 17%, 49 unique accounts)

Active non-root service accounts (running at snapshot time):

| Account | Running Processes | Notable Daemons |
|---------|-------------------|-----------------|
| `_rmd` | 12 | remotemanagementd |
| `_accessoryupdater` | 11 | accessoryupdaterd, uarpd, uarphidd |
| `_cmiodalassistants` | 9 | appleh13camerad, appleh16camerad, cameracaptured |
| `_locationd` | 6 | locationd |
| `_coreaudiod` | 6 | coreaudiod, usbaudiod |
| `_driverkit` | 5 | DriverKit dexts |
| `_nsurlsessiond` | 4 | nsurlsessiond |
| `_applepay` | 4 | nfcd, seld |
| `_modelmanagerd` | 3 | modelmanagerd (Apple Intelligence) |
| `_corespeechd` | 3 | corespeechd |
| `_fpsd` | 3 | fairplayd, adid, lskdd |
| `_gamecontrollerd` | 3 | gamecontrollerd |
| `_softwareupdate` | 3 | softwareupdated |
| `_neuralengine` | 1 | aneuserd (ANE) |

### Service Account Categories

**Hardware/Sensor:** `_coreaudiod`, `_audiomxd`, `_cmiodalassistants`, `_hidd`, `_locationd`, `_neuralengine`, `_aonsensed`

**Security/Payments:** `_applepay`, `_fpsd`, `_trustd`, `_trustevaluationagent`, `_ctkd`, `_securityagent`

**Networking:** `_mdnsresponder`, `_networkd`, `_netbios`, `_captiveagent`, `_nsurlsessiond`

**AI/Intelligence:** `_modelmanagerd`, `_neuralengine`, `_corespeechd`

**System Services:** `_installcoordinationd`, `_appinstalld`, `_softwareupdate`, `_distnote`, `_biome`, `_analyticsd`, `_rmd`

## High-Value Attack Targets (Score >= 8)

Scored by: root (+3), Interactive (+2), KeepAlive (+2/+1), MachService count, network sockets (+3), non-pressured-exit (+1).

| Score | Daemon | User | Mach Svcs | Network | Type |
|-------|--------|------|-----------|---------|------|
| 20 | `bluetoothd` | root | 15 | no | - |
| 20 | `AirPlayXPCHelper` | root | 14 | no | - |
| 17 | `configd` | root | 11 | no | - |
| 17 | `lsd` | root | 13 | no | - |
| 15 | `airportd` | root | 10 | no | - |
| 15 | `audiomxd` | _audiomxd | 12 | no | Interactive |
| 15 | `searchpartyd` | root | 12 | no | - |
| 15 | `logd` | root | 6 | yes | - |
| 14 | `WindowServer` | root | 10 | no | - |
| 14 | `remoted` | root | 6 | no | Interactive |
| 13 | `opendirectoryd` | root | 7 | no | - |
| 12 | `CoreAuthentication.daemon` | root | 9 | no | - |
| 12 | `metadata.mds` | root | 4 | no | Interactive |
| 11 | `avbdeviced` | root | 5 | no | Interactive |
| 11 | `coreduetd` | root | 8 | no | Adaptive |
| 10 | `racoon` | root | 1 | yes | Interactive |
| 10 | `screensharing` | root | 1 | yes | Interactive |
| 10 | `cupsd` | root | 0 | yes | Interactive |

**55 total daemons scored >= 8** (see `artifacts/system-daemons/high_value_daemons.json`)

## Network-Exposed Daemons (27 with Sockets)

These daemons bind to network sockets, making them reachable without local access:

- **Active by default:** `mDNSResponder`, `logd`, `syslogd`, `diagnosticd`
- **On-demand:** `ssh`, `screensharing`, `cupsd`, `racoon` (IPsec), `smbd`
- **Legacy/inetd:** `bootps`, `ftp-proxy`, `kdumpd`, `tftp`, `ntalk`, `cups-lpd`, `uucp`
- **RPC/SMB:** `rpcbind`, `netbiosd`, 6 `msrpc.*` services (echosvc, lsarpc, mdssvc, netlogon, srvsvc, wkssvc)
- **Directory:** `odproxyd`, `xscertd`, `eppc`

**Security note:** The 6 MSRPC daemons are legacy Windows interop. `racoon` is the IPsec daemon. Most of these are disabled by default but available for activation.

## KeepAlive Daemons (86 total — highest availability targets)

30 always-alive + 56 conditionally-alive. Key always-alive root daemons:
`configd`, `diskarbitrationd`, `fseventsd`, `logd`, `logind`, `metadata.mds`, `opendirectoryd`, `PerfPowerServices`, `powerd`, `remoted`, `revisiond`, `syslogd`, `timed`, `UserEventAgent-System`, `xprotectd`, `corebrightnessd`, `dasd`

## AI/Intelligence Daemons

| Daemon | User | Notes |
|--------|------|-------|
| `centaurid` | root | Centauri framework coordinator, KeepAlive conditional, Interactive |
| `alwaysonexclavesd` | root | Exclave manager, KeepAlive conditional |
| `modelcatalogd` | root | Model catalog management |
| `modelmanagerd` | _modelmanagerd | Model download/management, 5 Mach services |
| `aneuserd` | _neuralengine | ANE userspace driver |
| `aned` | root | ANE kernel-side daemon |
| `corespeechd.system` | _corespeechd | Speech recognition, KeepAlive always |

**Security note:** `centaurid` and `alwaysonexclavesd` run as root. `modelmanagerd` has 5 Mach services accessible for model operations. `alwaysonexclavesd` was previously noted as unsandboxed (Phase 2.6).

## ProcessType Distribution

| Type | Count | Notes |
|------|-------|-------|
| Interactive | 55 | Highest scheduling priority |
| Adaptive | 105 | Adjusts to system load |
| Background | 19 | Lowest priority |
| Standard | 5 | Default QoS |
| App | 3 | App-like daemons |
| (none) | 235 | No ProcessType specified |

## inetd-Compatible Daemons (Legacy)

9 daemons use `inetdCompatibility`, the oldest daemon activation pattern:
`bootps`, `eppc`, `ftp-proxy`, `kdumpd`, `uucp`, `ntalk`, `cups-lpd`, `ssh`, `tftp`

These are activated on-demand by incoming connections. Most are disabled but the plists are present.

## Security Observations

1. **83% root is the dominant finding.** Unlike iOS where more daemons are de-privileged, macOS still runs the vast majority as root. This means Mach service exploitation often yields root directly.

2. **315 daemons expose 661 Mach services.** Each Mach service is a potential IPC attack vector. Combined with the Phase 2.2 finding of 240 unprotected UserClients, the IPC surface is massive.

3. **`bluetoothd` (score 20)** — Root, 15 Mach services, KeepAlive conditional, controls the MediaTek MT7932 stack. Top attack target.

4. **`AirPlayXPCHelper` (score 20)** — Root, 14 Mach services, KeepAlive always. Historically targeted for remote exploitation.

5. **`centaurid` + `alwaysonexclavesd`** — New AI/Exclave root daemons. `alwaysonexclavesd` is unsandboxed (Phase 2.6 finding).

6. **`racoon` as network+root+Interactive** — IPsec daemon, historically a high-value target for remote attacks. Score 10.

7. **220 daemons have EnablePressuredExit** — Memory pressure can kill them, but 202 don't, meaning they persist even under resource exhaustion.

8. **`_rmd` has 12 running processes** — Remote Management daemon has a large footprint for a service account.

## Artifacts

- `artifacts/system-daemons/daemon_inventory.json` — Full 422-daemon inventory with all plist fields
- `artifacts/system-daemons/high_value_daemons.json` — 55 daemons with attack score >= 8

## Commands Used

```bash
find /System/Library/LaunchDaemons -name '*.plist' | wc -l
launchctl print system/
ps -eo uid,user,pid,ppid,comm | awk '$4 == 1'
/usr/libexec/PlistBuddy -c "Print :UserName" <plist>
python3 plistlib for structured extraction
```
