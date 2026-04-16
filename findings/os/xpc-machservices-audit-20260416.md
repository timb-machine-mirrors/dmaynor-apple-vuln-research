# XPC MachServices Audit — MacBook Neo (macOS 26.4.1)

**Date:** 2026-04-16
**Scope:** `:MachServices` keys from `/System/Library/LaunchDaemons/*.plist`
**Method:** PlistBuddy read of each plist; count and enumerate registered services
**Platform:** MacBook Neo (A18 Pro / t8140), macOS 26.4.1

## Summary

- **316 daemons** expose at least one XPC Mach service
- **666 total services** registered across all LaunchDaemons
- Distribution: 192 daemons have only 1 service; 18 daemons expose **≥5 services** (fat attack surface)

## Distribution

| # services | # daemons |
|------------|-----------|
| 1  | 192 |
| 2  | 57  |
| 3  | 23  |
| 4  | 12  |
| 5  | 8   |
| 6  | 9   |
| 7  | 4   |
| 8  | 3   |
| 10 | 2   |
| 11 | 1   |
| 12 | 2   |
| 13 | 1   |
| 14 | 1   |
| 15 | 1   |

## Top 20 Fattest Daemons

| Rank | Services | Daemon |
|------|----------|--------|
| 1  | 15 | com.apple.bluetoothd |
| 2  | 14 | com.apple.AirPlayXPCHelper |
| 3  | 13 | com.apple.lsd |
| 4  | 12 | com.apple.icloud.searchpartyd |
| 5  | 12 | com.apple.audiomxd |
| 6  | 11 | com.apple.configd |
| 7  | 10 | com.apple.WindowServer |
| 8  | 10 | com.apple.airportd |
| 9  | 8  | com.apple.installandsetup.systemmigrationd |
| 10 | 8  | com.apple.coreduetd |
| 11 | 8  | com.apple.CoreAuthentication.daemon |
| 12 | 7  | com.apple.opendirectoryd |
| 13 | 7  | com.apple.GameController.gamecontrollerd |
| 14 | 7  | com.apple.ecosystemd |
| 15 | 7  | com.apple.accessoryupdaterd |
| 16 | 6  | com.apple.triald.system |
| 17 | 6  | com.apple.remoted |
| 18 | 6  | com.apple.powerexperienced |
| 19 | 6  | com.apple.mobileassetd |
| 20 | 6  | com.apple.logd |

## Notable Surfaces

### 1. `com.apple.bluetoothd` — 15 services (largest surface)

```
com.apple.server.bluetooth.le.att.xpc
com.apple.server.bluetooth
com.apple.server.bluetooth.le.pipe.xpc
com.apple.bluetooth.BTPacketLogger.ios
com.apple.server.bluetooth.bbprovider.xpc
com.apple.usernotifications.delegate.com.apple.ExposureNotification.UserNotification
com.apple.server.bluetooth.classic.xpc
com.apple.bluetooth.BTPacketLogger
com.apple.ExposureNotification
com.apple.wirelessproxd
com.apple.BTAudioHALPlugin.xpc
com.apple.ULLAConcierge.xpc.diagnostics
com.apple.server.bluetooth.general.xpc
com.apple.bluetooth.cloudkit.xpc
com.apple.bluetooth.xpc
```

Notable: `ExposureNotification` (contact tracing, still shipping post-pandemic),
`ULLAConcierge.xpc.diagnostics` (Ultra-Low-Latency Audio, AirPods Pro path),
`wirelessproxd` (wireless proximity / Handoff), `bluetooth.cloudkit.xpc`
(device pairing cloud sync). LE ATT and LE Pipe servers are separate from
classic — both are direct protocol parsers.

### 2. `com.apple.AirPlayXPCHelper` — 14 services

```
com.apple.coremedia.routediscoverer.xpc
com.apple.AirPlayXPCHelper
com.apple.coremedia.endpointmanager.xpc
com.apple.coremedia.endpointpicker.xpc
com.apple.coremedia.samplebufferconsumer.xpc
com.apple.coremedia.endpointstreamaudioengine.xpc
com.apple.coremedia.bufferedairplayglobalroutingregistry.xpc
com.apple.coremedia.endpoint.xpc
com.apple.coremedia.endpointremotecontrolsession.xpc
com.apple.coremedia.endpointstream.xpc
com.apple.coremedia.endpointplaybacksession.xpc
com.apple.coremedia.routingcontext.xpc
com.apple.coremedia.endpointuiagent.xpc
com.apple.coremedia.volumecontroller.xpc
```

The `coremedia.endpointstream.xpc` and
`coremedia.endpointstreamaudioengine.xpc` services are likely the parsing
path for AirPlay audio/video streams — classic attack-surface patterns
(audio codec handling, remote control session negotiation). AirPlay is a
well-studied area but each new macOS rev can expose new endpoints.

### 3. Non-Apple namespace services (stand out)

Three services from Heimdal Kerberos (H5L):

```
org.h5l.kcm
org.h5l.kdc
org.h5l.ntlm-service
```

These are part of the shipped Kerberos stack. Worth noting as non-Apple
namespace; third-party-provenance attack surface that stays subject to
Heimdal upstream patching cadence.

## Methodology Notes

- Read-only plist parsing via `PlistBuddy`. No process execution, no
  `xpc_connect`, no sudo.
- Only `/System/Library/LaunchDaemons` was surveyed; `LaunchAgents`
  (user-context), `/Library/LaunchDaemons` (third-party), and
  `XPCServices` bundles are separate audits, deferred.
- Some launchd plists embed MachServices under alternate keys
  (`UserLaunchServices`, etc.) — not covered here.

## Priority Follow-Ups

1. **`bluetoothd.xpc` sub-services** — probe the LE ATT/Pipe and
   classic parsers. Classic BT is on the kill-capture blocklist during
   overnight monitoring, but static analysis of the bluetoothd binary
   (dispatch tables) is safe.
2. **`AirPlayXPCHelper` stream endpoints** — `endpointstream.xpc` looks
   like a codec-parser front-end. Good static-RE target.
3. **`ecosystemd`** (7 services) — new ecosystem/continuity daemon,
   unaudited in this project. Cross-reference Rapport (VS66.10).
4. **`accessoryupdaterd`** (7 services) — likely handles UARP firmware
   updates for accessories. Intersects with MT7932 `SendImage` research
   (Report #2 / MediaTek disclosure). Should examine how DEXT firmware
   updates reach from this daemon to the chip.
5. **`org.h5l.*`** — confirm Heimdal version shipping; check
   `cross-reference` with known Kerberos CVEs.

## Provenance

- Overnight autonomous research loop, iter 4
- Pure file-read operations (`PlistBuddy`, no IOKit, no XPC, no sudo)
- Related: `findings/os/dext-entitlement-audit-20260416.md` (iter 1)
