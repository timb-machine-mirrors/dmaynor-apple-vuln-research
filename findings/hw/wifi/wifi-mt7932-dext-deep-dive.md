# WiFi DEXT Deep Dive — AppleSunriseWLAN Binary Analysis

**Date:** 2026-03-12
**Phase:** 5.1 MediaTek MT7932 WiFi/BT Deep Dive
**Target:** Mac17,5 (J700AP), Apple A18 Pro (t8140), macOS 26 Tahoe
**Binary:** `/System/Library/DriverExtensions/com.apple.AppleSunriseWLAN.dext/com.apple.AppleSunriseWLAN`

---

## Summary

The AppleSunriseWLAN DEXT is an 11.2 MB Universal Mach-O (x86_64 + arm64e) with **10,314 symbols** (8,031 text). It implements a full MediaTek MT7932 WiFi driver using the IO80211 DriverKit framework. The binary contains **486 Apple80211 IOCTL handlers** across 5 interface classes, a **debug command subsystem**, **monitor mode support**, extensive firmware loading infrastructure from MediaTek's codebase, and its own **MD5/SHA1 implementations**.

## Binary Statistics

| Metric | Value |
|--------|-------|
| Architecture | Universal (x86_64 + arm64e) |
| File size | 11,772,288 bytes (11.2 MB) |
| Total symbols | 10,314 |
| Text (code) symbols | 8,031 |
| Data symbols | ~2,283 |
| DriverKit classes | 22 (12 Apple classes + OSAction variants) |

## DriverKit Class Hierarchy

### 22 Exported Classes
| Class | Superclass | Role |
|-------|-----------|------|
| AppleSunriseWLAN | IO80211Controller | Main WiFi controller |
| AppleSunriseWLANInfraInterface | IO80211SkywalkInterface | Primary WiFi (en0) |
| AppleSunriseWLANAWDLInterface | IO80211SkywalkInterface | AWDL/AirDrop (awdl0) |
| AppleSunriseWLANNANInterface | IO80211NANProtocol | WiFi Aware discovery |
| AppleSunriseWLANNANDataInterface | IO80211NANDataProtocol | WiFi Aware data |
| AppleSunriseWLANSoftAP | IO80211VirtualInterface | Soft AP (ap1) |
| AppleSunriseWLANLowLatencyInterface | IO80211SkywalkInterface | Low-latency path (x2) |
| AppleSunriseWLANConfigManager | — | Configuration management |
| AppleSunriseWLANFirmwareLoader | — | Firmware loading |
| AppleSunriseWLANCoreDbg | IO80211CoreDbg | Debug command handler |
| AppleSunriseWLANStatistics | — | Statistics collection |
| AppleSunriseWLANStatisticsAdapter | — | Statistics adapter |
| AppleSunriseWLANSacAgent | — | SAC agent |
| AppleSunriseWLANLQMData | — | Link quality metrics |
| AppleSunriseWLANSkywalkPacket | — | Skywalk packet |
| AppleSunriseWLANSkywalkPacketPool | — | Skywalk packet pool |
| AppleSunriseWLANInterruptAction | — | Interrupt handler |
| AppleSunriseWLANTimerAction | — | Timer handler |
| AppleSunriseHALClient | — | Kernel HAL bridge |
| AppleSunriseIO80211IOMap | — | MMIO mapping |
| AppleSunriseIO80211IOMapper | — | MMIO mapper |
| + 6 OSAction variants | — | Async handlers |

## Apple80211 IOCTL Attack Surface

### 486 Total IOCTL Handlers Across 5 Interfaces

| Interface | get handlers | set handlers | Total | Notes |
|-----------|-------------|-------------|-------|-------|
| InfraInterface (en0) | ~120 | ~90 | **210** | Primary WiFi — largest surface |
| NAN (WiFi Aware) | ~55 | ~57 | **112** | New protocol — less audited |
| AWDL (AirDrop) | ~35 | ~37 | **72** | Over-the-air proximity |
| SoftAP (ap1) | ~22 | ~24 | **46** | Hotspot interface |
| Main Controller | ~25 | ~21 | **46** | Top-level control |

### Notable IOCTL Handlers (Security-Relevant)

**InfraInterface — 210 handlers:**
- `getWCL_LOW_LATENCY_INFO` / `setWCL_LOW_LATENCY_PARAMS` — Low-latency WiFi control
- `getSCAN_RESULT` / `setSCAN_REQUEST` — Scan trigger/results
- `getCIPHER_KEY` / `setCIPHER_KEY` — Encryption key access
- `getAUTH_TYPE` / `setAUTH_TYPE` — Authentication control
- `getASSOCIATE_RESULT` / `setASSOCIATE` — Association control
- `setRSN_IE` / `getRSN_IE` — RSN information element manipulation
- `setRANGING_*` (4 handlers) — WiFi ranging (new)
- `set/getNAN_ENABLE` / `setNAN_*` — NAN control from infra
- `setACTION_FRAME_PARAMS` / `setTX_ACTION_FRAME` — Raw action frame TX
- `setHOST_AP_MODE` — Start host AP mode
- `setMONITOR_MODE` — Enable monitor mode
- `setDEASSUME_IF` — Interface deassume

**NAN Interface — 112 handlers (P1 target):**
- `setNAN_PUBLISH` / `setNAN_SUBSCRIBE` — NAN service registration
- `setNAN_DATA_PATH_REQUEST` / `setNAN_DATA_PATH_RESPONSE` — NDP setup
- `setNAN_SECURITY_CONFIG` — NAN security
- `setNAN_RANGING_*` — NAN ranging
- `getNAN_PMK` — PMK access
- `setNAN_VENDOR_SPECIFIC_ATTR` — Vendor-specific attributes (CRITICAL — arbitrary data)
- `setNAN_MAC_RANDOM_INTERVAL` — MAC randomization control

**SoftAP — 46 handlers:**
- `softApStart(apple80211_network_data*)` — Direct AP start function exposed
- `setSoftAPWiFiNetworkIe` — Arbitrary IE injection
- `setCIPHER_KEY` / `setRSN_CONF` — AP crypto config
- `setSTA_DEAUTH` / `setSTA_DISASSOCIATE` — Station deauth control

## Debug Command Subsystem

### AppleSunriseWLANCoreDbg
A debug command handler with **apple80211 CLI interface**:

```
apple80211 enX -dbg='<command>'
```

**Known debug commands (from strings):**
- `SET_MONITOR <monitor_type> <monitor_subtype>` — Enable monitor mode with type
- `SET_INFRA_BAND <BAND>` — Force band selection
- `set_ampdu_rx <en>` / `set_ampdu_tx <en>` — AMPDU control
- `set_amsdu_rx <en>` / `set_amsdu_tx <en>` — AMSDU control
- `SET_REC_MODE <Value>` — Recording mode
- `set_ts_gpio=<numToggle>-<spacingNs>-<numIterations>-<periodUs>-<durationNs>-<pcieKeepL0>` — GPIO time sync
- `SET_TS_HOST=<tickCounter>-<timeNanosecond>-<m>-<b>` — Host time sync
- `set_ts_dbg -log=<logEnabled>` — Time sync debug logging
- `set_ts_dbg -test=<testFlag>` — Time sync test mode

**Debug command dispatch functions:**
- `AppleSunriseWLANCoreDbg::txPowerdBm` — TX power in dBm
- `AppleSunriseWLANCoreDbg::getDtimInfo` — DTIM information
- `AppleSunriseWLANCoreDbg::getTvpmInfo` — TVPM info
- `AppleSunriseWLANCoreDbg::txDutyCycle` — TX duty cycle
- `AppleSunriseWLANCoreDbg::getMinBTRSSI` — BT coex RSSI
- `AppleSunriseWLANCoreDbg::getWiFiBTCoexMode` — WiFi-BT coex mode

### UserSetProperties
`AppleSunriseWLAN::UserSetProperties_Impl(OSContainer*)` — allows setting driver properties from userspace. Combined with `allow-any-userclient-access`, any process can potentially set driver properties.

### setGET_DEBUG_INFO
`AppleSunriseWLAN::setGET_DEBUG_INFO(IO80211SkywalkInterface*, apple80211_debug_command*)` — the debug info command handler, accessible via Apple80211 IOCTLs.

## Monitor Mode

The driver has full monitor mode support:
- `AppleSunriseWLAN::getMonitorModeEnabled()` — query state
- `AppleSunriseWLAN::monitorModeSetEnabled(bool, unsigned int)` — enable/disable
- `SET_MONITOR` debug command with type/subtype selection
- This is **unusual for consumer WiFi** — monitor mode enables raw frame capture

## Firmware Infrastructure

### MediaTek Codebase
The DEXT contains extensive MediaTek driver code:
- **kalIoctl** — MediaTek's kernel abstraction layer IOCTL dispatcher
- **EXT_CMD_ID_EFUSE_BUFFER_MODE** — eFuse buffer mode commands
- **CUSTOM_IOCTL** — Private IOCTL passthrough
- **NanVendorIoctl** — NAN vendor-specific IOCTLs
- **priv_driver_dale80211_ioctl** — Private driver IOCTLs (dale80211 = Apple's name for the MTK integration)

### Crypto
The binary ships its own **MD5 and SHA1 implementations** (not using system frameworks):
- `_MD5Final`, `_MD5Transform`, `_MD5Update`
- `_SHA1Final`, `_SHA1Transform`, `_SHA1Update`

### ATEStart (Manufacturing Test)
`_MT_ATEStart` — Manufacturing ATE (Automatic Test Equipment) function present. Combined with MFG firmware shipping in the bundle, this suggests manufacturing test paths may be reachable.

### Boot Arguments
The binary calls `IOParseBootArgNumber` and `IOParseBootArgString` — it reads boot arguments for configuration. Relevant boot args could alter driver behavior.

## Dispatch Architecture

### IO80211 Controller IORPC Dispatch
```
AppleSunriseWLAN::Dispatch(IORPC)
  → IO80211Controller::_Dispatch() [framework]
  → AppleSunriseWLAN::UserSetProperties_Impl() [properties]

AppleSunriseWLANInfraInterface::Dispatch(IORPC)
  → IO80211InfraProtocol::_Dispatch() [framework]
  → 210 Apple80211 IOCTL handlers

AppleSunriseWLANNANInterface::Dispatch(IORPC)
  → IO80211NANProtocol::_Dispatch() [framework]
  → 112 NAN IOCTL handlers

AppleSunriseWLANAWDLInterface::Dispatch(IORPC)
  → IO80211AWDLProtocol::_Dispatch() [framework]
  → 72 AWDL IOCTL handlers
```

The Apple80211 IOCTLs are dispatched via `IO80211APIUserClient` → IO80211 framework → driver get/set methods. With `allow-any-userclient-access`, any process can open `IO80211APIUserClient` and dispatch IOCTLs.

## Security Assessment

### CRITICAL: 486 IOCTL Handlers With No Entitlement Gate
Combined with `allow-any-userclient-access = true`, any process on the system can potentially invoke any of the 486 IOCTL handlers. This is an enormous attack surface — each handler accepts an Apple80211 data structure as input.

### HIGH: NAN Vendor-Specific Attributes
`setNAN_VENDOR_SPECIFIC_ATTR` accepts arbitrary vendor attributes. NAN is a complex protocol with service discovery, security negotiation, and data path setup. The 112 NAN handlers are a high-priority fuzzing target.

### HIGH: Monitor Mode Available
`monitorModeSetEnabled` + debug `SET_MONITOR` command — if reachable from userspace, this enables raw frame capture which could leak other devices' traffic.

### HIGH: Action Frame TX
`setTX_ACTION_FRAME` and `setACTION_FRAME_PARAMS` — direct control over action frame transmission. Action frames are used for many management plane operations.

### MEDIUM-HIGH: Debug Command Interface
The `setGET_DEBUG_INFO` IOCTL dispatches to `AppleSunriseWLANCoreDbg::handleDebugCmd` which processes a variety of debug commands. GPIO control, time sync manipulation, and TX power modification are exposed.

### MEDIUM: Manufacturing Test Functions
`_MT_ATEStart` and MFG firmware in the bundle suggest ATE test paths. If activatable, these bypass normal driver validation.

### MEDIUM: Custom MD5/SHA1
Rolling own crypto instead of using system frameworks increases the chance of implementation bugs and prevents getting system-level crypto fixes.

## Priority Fuzzing Targets

| Priority | Target | Method Count | Input Structure |
|----------|--------|-------------|-----------------|
| **P0** | InfraInterface IOCTLs | 210 | apple80211_*_data structs |
| **P0** | NAN IOCTLs | 112 | apple80211_nan_* structs |
| **P1** | AWDL IOCTLs | 72 | apple80211_awdl_* structs |
| **P1** | Debug commands | ~12 | apple80211_debug_command |
| **P2** | SoftAP IOCTLs | 46 | apple80211_softap_* structs |
| **P2** | UserSetProperties | 1 | OSContainer |
| **P3** | Main Controller IOCTLs | 46 | mixed |

## SIP Blocks
None — all binary analysis performed from userspace.
