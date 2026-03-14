# MT7932 WiFi Advanced Feature Probe — macOS 26 Tahoe

## Phase 22.3 — Monitor Mode, NAN/WiFi Aware, Packet Injection
**Date:** 2026-03-14
**Target:** MacBook Neo (A18 Pro), macOS 26 Tahoe (25D2140)
**Chipset:** MediaTek MT7932 "Sunrise/IZUBA" (DriverKit userspace driver)

## Summary

Probed MT7932 WiFi advanced features including monitor mode, WiFi Aware (NAN),
and packet injection from unprivileged. The MT7932's DriverKit architecture
fundamentally changes the WiFi attack surface — legacy Apple80211 IOCTLs are
non-functional, but WiFi Aware classes instantiate freely.

## Key Findings

### 1. Monitor Mode — NOT Accessible
- `CWInterface.monitorMode` property exists (returns BOOL) but value is `NO`
- No `setMonitorMode:` setter method on CWInterface
- Apple80211.framework has NO `SetMonitorMode`, `StartMonitorMode`, `SendRawFrame`, or `InjectPacket` symbols
- Apple80211 C API (`Apple80211Open/Get/Set`) crashes (SIGSEGV) because MT7932 uses DriverKit/Skywalk, not kernel IOCTLs
- SIOCGA80211/SIOCSA80211 socket IOCTLs all return "Device not configured" (ENXIO)
- IOSkywalkInterface: all 4 connection types return NotPrivileged

### 2. WiFi Aware (NAN) — Classes Instantiate from Unprivileged
**CRITICAL FINDING:** WiFi Aware publish/subscribe framework classes are fully instantiable:

- `WiFiAwarePublisher`: **instantiates from unprivileged** — `<WiFiAwarePublisher: PublishID=unset, Service=(null), MaximumNANDataPathSupported=unset>`
- `WiFiAwareSubscriber`: **instantiates from unprivileged** — `<WiFiAwareSubscriber: SubscribeID=unset, Service=(null)>`
- Full publish/subscribe/datapath/pairing/multicast API surface:
  - `WiFiAwarePublishConfiguration` — service name, SSI, datapath config, auth type, channel info
  - `WiFiAwareSubscribeConfiguration` — service name, match filter, active/passive
  - `WiFiAwareDataSession` — data paths with PSK/PMK/passphrase security
  - `WiFiAwarePairingConfiguration` — pair setup methods, caching, PIN
  - `WiFiAwareMulticastConfiguration` — multicast address, dynamic link rate
  - `WiFiAwareDataSessionStatisticsReport` — 30+ telemetry counters (tx/rx errors, RSSI histograms, CCA, firmware errors)
  - `WiFiAwareInternetSharingConfiguration` — internet sharing via NAN

**WiFi Aware API Surface:**
- 20+ classes with 200+ methods total
- Full service discovery, data path establishment, and pairing
- Complete telemetry/diagnostics (packet counts, error histograms, RSSI, channel info)
- Internet sharing configuration capability

**BUT:** WiFiAwarePublisher `start` requires XPC connection to `wifid`/`sharingd` daemon. Instantiation is free; operational use likely gated by daemon authorization.

### 3. Packet Injection — NOT Available
- No `Apple80211SendRawFrame` or `Apple80211InjectPacket` symbols
- No packet injection IOCTLs found in 0-550 range
- MT7932 DriverKit architecture prevents direct frame injection
- Raw socket access (BPF/PACKET) not tested (likely requires root)

### 4. Apple80211 IOCTL Results
| IOCTL Range | Result |
|-------------|--------|
| 0-550 (GET) | ALL "Device not configured" |
| 339-345 (SET monitor) | ALL "Device not configured" |

The MT7932 uses IOUserNetworkWLAN (DriverKit/Skywalk) which completely bypasses the legacy Apple80211 IOCTL path. This means:
- All documented Apple80211 IOCTLs are non-functional
- The 486 IOCTLs found in binary RE (Phase 5.1) exist in the DEXT but are not reachable via socket IOCTLs
- Control path is entirely through IO80211APIUserClient (which is IOUserUserClient — not directly accessible)

### 5. WiFi Interface Architecture (MT7932)
```
IOKit Services:
  AppleSunriseWLAN (IOUserService) — main DEXT
  AppleSunriseWLANInfraInterface (IOUserNetworkWLAN) — infrastructure
  AppleSunriseWLANSoftAP (IOUserNetworkWLAN) — SoftAP/hotspot
  AppleSunriseWLANAWDLInterface (IOUserNetworkWLAN) — AWDL/AirDrop
  AppleSunriseWLANLowLatencyInterface (IOUserNetworkWLAN) — low latency
  IO80211APIUserClient × 24 instances — per-interface/per-client
  IO80211ReporterProxy (IOUserService) — telemetry
  AppleSunriseHALClient × 2 — HAL interface
  wlan-debug (AppleSimpleUARTSync) — debug UART
```

### 6. WiFi Capabilities
- **331 channels**: 13 (2.4GHz) + 89 (5GHz) + 229 (6GHz WiFi 6E)
- PHY Mode: 6 (WiFi 6/6E)
- Security: 4 (WPA2/3)
- TX Rate: 1201.0 Mbps
- RSSI: -28 dBm
- MAC: 10:a1:da:29:ca:f0
- Interface: en0

## Security Assessment

### WiFi Aware (NAN) Attack Surface — MEDIUM
- Classes instantiate freely without entitlements
- Full API surface for service discovery, data paths, pairing, multicast
- `wifid`/`sharingd` daemon authorization likely required for actual NAN operations
- If daemon accepts unauthenticated publish/subscribe: enables NAN service discovery spoofing, data path interception, and device tracking
- WiFiAwareStatisticsReport provides 30+ detailed telemetry counters

### Monitor Mode / Packet Injection — LOW
- Completely blocked by DriverKit architecture
- No legacy IOCTL path available
- Apple80211 framework C API non-functional on MT7932
- IOSkywalkInterface not accessible from unprivileged

### Residual
- `wlan-debug` UART interface present in IORegistry (debug UART for firmware)
- DEV+MFG firmware shipped (from Phase 5.1) but not reachable via IOCTLs
- 24 IO80211APIUserClient instances exist but are IOUserUserClient (not directly callable)

## Tools Built
- `wifi_advanced_probe.m` — IOKit, CoreWLAN, Apple80211 IOCTL, NAN framework, debug symbol analysis
- `wifi_aware_probe.m` — WiFi Aware class enumeration, instantiation, and method catalog
