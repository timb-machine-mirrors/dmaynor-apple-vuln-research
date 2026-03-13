# AppleCentauriAlpha (WiFi) Deep Reverse-Engineering

## Binary Overview

| Property | Value |
|----------|-------|
| Path | `/System/Library/DriverExtensions/AppleCentauriAlpha.dext/AppleCentauriAlpha` |
| Size | 134,944 bytes (~132 KB) |
| Architecture | Universal: x86_64 + arm64e |
| Type | Mach-O DEXT (stub binary) |
| Bundle ID | `com.apple.driver.AppleCentauriAlpha` |
| Platform | DriverKit 25.3 |
| Signing | Software Signing -> Apple Code Signing CA -> Apple Root CA |
| PCI Match | `0x1902106b` (Apple N1 silicon) |
| MSI Count | 10 |

## Architecture

Same stub pattern as CentauriBeta. All code in DriverKit shared cache.

### Linked Frameworks

1. **CentauriAlpha.framework** - WiFi subsystem implementation
2. **AirshipCentauriHelperServices.framework** - Shared UserClient helpers
3. **CentauriDebug.framework** - Debug/logging
4. **AppleWLANPrime.framework** (weak link) - WiFi driver framework
5. **DriverKit.framework** - Base runtime

## Entitlements

```
com.apple.developer.driverkit                          = true
com.apple.developer.driverkit.transport.pci            = true
com.apple.driver.centauri.publish                      = true
com.apple.private.corecaptureclient.driverkit          = true
com.apple.private.custom-coredump-location             = "AppleCentauriAlpha-dextcrash-%P.%T.core"
com.apple.private.driverkit.driver-launch-configuration = true
com.apple.private.enable-coredump-on-panic             = "cent-alpha"
com.apple.private.wifi.driverkit                       = true
com.apple.security.app-sandbox                         = true
```

Note: Has `com.apple.private.wifi.driverkit` (WiFi-specific). Same security posture as Beta: no `allow-any-userclient-access`, no `test-driver`, sandbox enforced.

## Class Hierarchy

```
CentauriSubsystem
  -> CentauriAlpha
       -> CentauriAlphaController (WiFi controller logic)

IOUserClient
  -> CentauriAlphaUserClient (WiFi control)
  -> AppleWLANDriver (main WiFi driver)
  -> AppleWLANCLIUserClient (CLI interface)
  -> AppleWLANVendorUserClient (vendor-specific)
  -> AppleWLANWDUserClient (WiFi Diagnostics)
  -> IO80211APIUserClient (80211 API)
  -> AirshipCentauriHelperInterfaceUserClient
  -> AirshipCentauriHelperMemregionUserClient
  -> AirshipCentauriHelperTimesyncUserClient
  -> CCDataPipeUserClient
  -> CCLogPipeUserClient
```

## IOKit Personalities

### Major Personalities

1. **CentauriAlpha** - Primary PCI driver personality (IOPCIDevice provider, IOPCIMatch 0x1902106b)
2. **AppleWLANDriver** - WiFi stack integration (matches AirshipDriverDKAlpha)
3. **AirshipDriverAlpha** - Airship transport layer
4. **CentauriAlphaPCI** - PCI subsystem management
5. **CentauriDebugAlpha** - Debug log subsystem
6. **CentauriAlphaCCPlugin** - CoreCapture plugin

### WiFi Interface Stack

CentauriAlpha creates a rich set of WiFi interfaces:

| Interface | IOUserClass | Role |
|-----------|-------------|------|
| InfraInterface | AppleWLANInterfaceSTA | Infrastructure (main WiFi) |
| AwdlInterface | AppleWLANInterfaceAWDL | AirDrop/AirLink |
| HotspotInterface | AppleWLANInterfaceHotspot | Personal Hotspot/SoftAP |
| NANInterface | AppleWLANInterfaceNAN | WiFi-Aware Discovery |
| NANDataInterface | AppleWLANInterfaceNANData | WiFi-Aware Data |
| AWDLLLWInterface | AppleWLANLowLatencyInterface | AWDL Low Latency |
| NANLLWInterface | AppleWLANLowLatencyInterface | NAN Low Latency |

Chipset criteria: `Vendor: Centauri, Chipset: proxima, Category: CentauriAlpha`

### Skywalk Configuration

```
packetBufferSize: 4096
PacketsPerBuffer: 1
PoolSize: 4096
RxCompletionQueueSize: 1024
RxSubmissionQueueSize: 1024
TxCompletionQueueSize: 4096
TxSubmissionQueueSize: 1536
```

## Firmware / IPC Interface (ACIPC Protocol)

### Transport Configuration (from t2026-CentauriAlpha.plist)

| Property | Value |
|----------|-------|
| Protocol | `acipc` |
| Chipset | `t2026` |
| Vendor | `Centauri` |
| Role | `CentauriAlpha` |
| IPC Version | 768 (0x300) |
| Transfer Ring Index Count | 192 |
| Completion Ring Index Count | 234 |
| Scratch Size | 5,242,880 (5 MB) |

### Ring Architecture (Much More Complex than Beta)

Alpha uses a **split ring architecture** with separate Transfer Rings and Completion Rings, plus Completion Groups.

#### Doorbells (3 independent doorbell registers)

| Doorbell | Mode | Offset | Purpose |
|----------|------|--------|---------|
| ringdb-control | shared_constant | 0x1004 | Control plane |
| ringdb-data-tx | shared_constant | 0x1030 | TX data plane |
| ringdb-data-rx | shared_constant | 0x1050 | RX data plane |

#### Interrupts (Multiple MSI vectors)

| Interrupt | Vector | Purpose |
|-----------|--------|---------|
| main | 0 | Primary interrupt |
| control | 2 | Control plane |
| data-tx | 3 (multi: 5) | TX completion (5 vectors) |
| data-rx | 8 | RX data |
| data-rx-llw | 9 | RX low latency |

#### Transfer Rings

| Ring | ID | Multi-Count | Size | Resource |
|------|----|----|------|----------|
| cmd-request | 1 | 1 | 64 | command |
| cmd-response | 2 | 1 | 192 | command |
| events | 3 | 1 | 96 | events |
| management | 4 | 1 | 192 | management |
| hw_debug | 5 | 1 | 16 | debug |
| fw_debug | 6 | 1 | 128 | debug |
| data-rx | 12 | 1 | 2048 | data-rx |
| data-rx-llw | 13 | 1 | 2048 | data-rx-llw |
| data-tx | 25 | **166** | 2048 | data-tx |
| eapol | 24 | 1 | 2048 | eapol |
| monitor | 14 | 1 | 256 | monitor |

**Key finding**: 166 TX data rings allow parallel data transmission across multiple channels/queues. This is a significant complexity increase over Beta's simple HCI ring model.

#### Completion Rings

| Ring | ID | Multi-Count | Size | Resource |
|------|----|----|------|----------|
| cmd-request | 1 | 1 | 1024 | command |
| cmd-response | 2 | 1 | 1024 | command |
| events | 3 | 1 | 1024 | events |
| management | 4 | 1 | 1024 | management |
| hw_debug | 5 | 1 | 16 | debug |
| fw_debug | 6 | 1 | 1024 | debug |
| data-tx | 76 | **12** | 2048 | data-tx |
| data-rx | 15 | **27** | 2048 | data-rx |
| data-rx-llw | 12 | 2 | 2048 | data-rx-llw |
| monitor | 14 | 1 | 256 | monitor |

#### Memory Regions

| Region | ID | Resource |
|--------|-----|----------|
| debug | 1 | region-debug |

### BAR / Register Map

| Register | Offset | Purpose |
|----------|--------|---------|
| ipc_status | 0x00C | IPC status |
| context_info_address_lo | 0x010 | Context addr low |
| context_info_address_hi | 0x014 | Context addr high |
| window_base_lo | 0x018 | DMA window base low |
| window_base_hi | 0x01C | DMA window base high |
| window_size | 0x020 | DMA window size |
| exec_stage | 0x008 | Execution stage |
| sleep_control | 0x1024 | Sleep control |
| ipc_control | 0x1028 | IPC control |
| ringdb-control | 0x1004 | Control doorbell |
| ringdb-data-tx | 0x1030 | TX data doorbell |
| ringdb-data-rx | 0x1050 | RX data doorbell |

### Errata

- `ignore_zeroed_cd`: true (ignore zeroed completion descriptors)
- `window_base_mask`: 0xFFFFFFFFFF (40-bit)

## CentauriAlpha-Specific Symbols

```cpp
CentauriAlpha::Start_Impl(IOService*)
CentauriAlpha::Stop_Impl(IOService*)
CentauriAlpha::ClientOpen(const char*, const void*)
CentauriAlpha::ClientClose(const void*)
CentauriAlpha::ClientPrepareForReset(bool)
CentauriAlpha::Reset(block_pointer)
CentauriAlpha::TriggerPanic(OSString*)
CentauriAlpha::CollectLogs(uint, const char*, const char*, int, const char*, uint, block_pointer)
CentauriAlpha::SetErrorHandler(block_pointer)
CentauriAlpha::CancelErrorHandler(block_pointer)
CentauriAlpha::SetCrashlogHandler(block_pointer)
CentauriAlpha::CancelCrashlogHandler(block_pointer)
CentauriAlpha::ClientCrashlogHandler(OSDictionary*)
CentauriAlpha::SetPrepareForResetHandler(block_pointer)
CentauriAlpha::CancelPrepareForResetHandler(block_pointer)
CentauriAlpha::AddSACFrequency(uint64, uint, uint)
CentauriAlpha::RemoveSACFrequency(uint64, uint, uint)
CentauriAlpha::ClearSACFrequency()
CentauriAlpha::SetPropertyUpdateNotificationHandler(block_pointer)
CentauriAlpha::CancelPropertyUpdateNotificationHandler(block_pointer)

CentauriAlphaController::initWithOptions(CentauriAlphaControllerOptions*)
CentauriAlphaController::allocWithOptions(CentauriAlphaControllerOptions*)
CentauriAlphaController::registerCallbackHandlers()
CentauriAlphaController::resetChip()
CentauriAlphaController::collectLogs(int, uint, const char*, const char*, uint, const char*, void*)
CentauriAlphaController::getProperty(const char*)
CentauriAlphaController::getHardwareID()
CentauriAlphaController::getFaultReporter()
CentauriAlphaController::ReportFault(int, const char*)
CentauriAlphaController::TriggerPanic(const char*)
CentauriAlphaController::triggerPanic(const char*)
CentauriAlphaController::addSacFreq(uint64, uint, uint)
CentauriAlphaController::removeSacFreq(uint64, uint, uint)
```

## WiFi 7 (802.11be) Implementation

### Confirmed WiFi 7 Support

System profiler confirms: `Supported PHY Modes: 802.11 a/b/g/n/ac/ax/be`
- Full 6GHz band support: 97 channels (1-233 in 6GHz)
- Currently connected via 802.11ax (WiFi 7 available but AP-dependent)
- Target board: J813AP (MacBook Air M5)

### MLO (Multi-Link Operation) Implementation

MLO is Apple's first multi-link WiFi implementation. Key symbols found:

```cpp
// MLO Core Functions
IO80211BSSBeacon::parseMloIe(IEEEExtensionIEHeader*)     // Parse MLO IE from beacons
IO80211BssManager::setMloContext(apple_mlo_context&)      // Set MLO connection context
IO80211BssManager::isMloConnection()                       // Check if current connection is MLO
ACIConnectionAdapter::getMloInfo(IO80211BufferCursor&, apple_mlo_context*) // Get MLO info from firmware
ACIConnectionAdapter::initMldGlobalConfiguration()         // Initialize MLD (Multi-Link Device) config
ACIStationAdapter::startInterface(mloAddrArray&)           // Start interface with MLO addresses
ACIStationAdapter::reconfigureInterface(mloAddrArray&)     // Reconfigure for MLO changes

// MLD (Multi-Link Device) Support
IO80211BSSBeacon::isMld()                                  // Is this an MLD beacon?
IO80211BSSBeacon::getMldAddress()                          // Get MLD MAC address
IO80211BSSBeacon::mldAddressMatches(ether_addr)            // Match MLD addresses
WCLDeviceConfiguration::isMldEnabled()                     // Is MLD enabled in config?
WCLDeviceConfiguration::setMldAllow(bool)                  // Enable/disable MLD
WCLDeviceConfiguration::isAvoid2gMldLink()                 // Avoid 2.4GHz for MLO links
WCLJoinRequest::setMldEnabled(bool)                        // Enable MLD for join

// MLO Statistics
IO80211LQMData::setMLOTrafficSwitchState(uint)            // Track MLO traffic switches
ACIStatisticsAdapter::printMloInfoStats(...)               // Print MLO statistics
ACIStatisticsAdapter::convertMloInfoReport(...)            // Convert MLO stats from firmware
// Debug strings show: mloLinkAddCnt, mloLinkDeleteCnt, mloPrefBandChangeCnt, numOfMloLinks

// MLO Debug
ACIDebugAdapter::dumpMloStatus(char*, uint, uint)          // Dump MLO status
WCLCoreDbg::cmdWCLSetMloEnabled(apple80211_debug_command*, WCLController*) // Debug: toggle MLO
```

**Security note**: `cmdWCLSetMloEnabled` is a debug command that can toggle MLO. If the debug interface is reachable, this could force link reconfiguration. The `mlo-enable` string suggests this is also a configurable property.

### EHT (Extremely High Throughput) Support

```cpp
IO80211BSSBeacon::parseEhtOp(io80211EhtOperationIe*, overrideChannelContext&)  // Parse EHT Operation IE
IO80211BSSBeacon::isEhtEnabled()                           // Check EHT capability
IO80211BSSBeacon::overrideChannel(io80211EhtOperationIe*, io80211HeOperationIe*,
    io80211VhtOperationIe*, io80211HtInfo*, io80211DsParams*)  // Channel override chain (EHT→HE→VHT→HT)
WCLDeviceConfiguration::isEhtSupported()                   // Is EHT supported?
```

The `overrideChannel` function is the **channel negotiation chain** — it processes EHT, HE, VHT, and HT operations in priority order. This is complex parsing of untrusted beacon data.

**Security note**: The `txRatePreambleEnable=eht` debug string confirms EHT preamble support. The EHT Operation IE parsing handles bandwidth negotiation, which is a classic attack surface in WiFi drivers. Additional EHT strings: `"failed to patch B0 EHT header with error code 0x%x"` (firmware interaction), `"Scan Phy Mode 11BE"`, `_wnm_11be_1stream`/`_wnm_11be_2stream` (WNM power-save for 11be).

### WCLBeaconDuplicator — ML Beacon Reconstruction (CRITICAL PARSER)

A complete 802.11be-specific subsystem for reconstructing per-link beacons from Multi-Link beacons. This is a **high-value fuzzing target** — it parses complex, nested, untrusted OTA data:

```cpp
// ML Beacon Duplication (reconstructs per-link beacons from ML beacons)
WCLBeaconDuplicator::duplicateBeacons(callback, BeaconMetaData&, unsigned char*, unsigned int)
WCLBeaconDuplicator::initContext(BeaconMetaData&, beaconDuplicatorContext&)
WCLBeaconDuplicator::completeBeacon(BeaconMetaData&, unsigned char*, beaconDuplicatorContext&, callback)
WCLBeaconDuplicator::createNonInheritanceContext(IEEEExtensionIEHeader*, nonInheritanceContext&)
WCLBeaconDuplicator::isNonInheritance(IEEEStandardIE*, nonInheritanceContext&)
WCLBeaconDuplicator::isNeedToAddIe(IEEEStandardIE*, unsigned char*, unsigned long)
WCLBeaconDuplicator::calculateNewBssid(ether_addr&, ether_addr&, unsigned char, unsigned char)
WCLBeaconDuplicator::updateIEs(ether_addr&, IEEEStandardIE*, unsigned char, beaconDuplicatorContext&)
```

**Security concerns**:
1. `calculateNewBssid` derives BSSID from MLD address + link ID — missing link ID validation → OOB
2. `createNonInheritanceContext` parses Extension IE 56 (Non-Inheritance) — complex nested IE parsing
3. `updateIEs` modifies IEs for per-link beacons — buffer management during IE manipulation
4. Up to 3 simultaneous MLO links (per log format: `"setting MLO links =<MAC1>,<MAC2>,<MAC3>"`) — array bounds in link management
5. All this runs on **untrusted OTA beacon data** received before authentication

### WiFi 7 Coexistence IOCTLs (MWS)

WiFi 7 specific IOCTLs for cellular coexistence:
- `APPLE80211_IOC_MWS_WIFI_TYPE_7_BITMAP_WIFI_ENH` — WiFi 7 channel bitmap
- `ACIStationAdapter::setWiFiType7BitmapsWiFiEnh(apple80211_mws_wifi_channel_bitmap*)` — pushes to firmware
- `apple80211_mws_wifi_channel_bitmap` includes UNII-5/6/7/8 sub-band fields (6GHz)
- Association protection and RFEM config bitmaps for WiFi ENH bands

### ACI Adapter Architecture (29 Hardware Abstraction Classes)

The Apple Centauri Interface (ACI) layer provides 29 adapter classes (960 total symbols):

| Adapter | Function | Security Relevance |
|---------|----------|-------------------|
| ACIStationAdapter | STA management, MLO | MLO address arrays, join logic |
| ACIConnectionAdapter | Connection lifecycle, MLO | MLD config, association |
| ACIAxAdapter | 802.11ax/be features | MIMO config, UL-OFDMA, channel width |
| ACIScanAdapter | Scanning | Untrusted beacon parsing |
| ACIRoamAdapter | Roaming | Roam triggers, candidate evaluation |
| ACIAwdlAdapter | AWDL/AirDrop | Peer management, LLW sessions |
| ACINanAdapter | NAN (WiFi-Aware) | Discovery, publish/subscribe |
| ACINanDataAdapter | NAN data path | NDP, data transfer |
| ACIIPCAdapter | Firmware IPC | Ring management, packet allocation |
| ACICommanderAdapter | Command queue | Sync/async commands to firmware |
| ACIDebugAdapter | Debug | MLO status dump, debug commands |
| ACIGASAdapter | GAS (ANQP) | Hotspot 2.0 queries |
| ACIHotspotAdapter | SoftAP | Hotspot configuration |
| ACIRegulatoryAdapter | Regulatory/DFS | Country codes, channel restrictions |
| ACIEventAdapter (4 variants) | Events | STA, AWDL, Hotspot, NAN event handlers |
| ACIRXPktFilterAdapter | RX filtering | Packet filter rules |
| ACIStatisticsAdapter | Stats/counters | MLO info reports |
| ACIBGScanAdapter | Background scan | Scan scheduling |
| ACIChanSpecAdapter | Channel spec | Channel management |
| ACILoggerAdapter | Logging | Debug logging |
| ACIMgmtAdapter | Management | Management frame handling |
| ACINetAdapter | Network | Network interface |
| ACISystemAdapter | System | Power, lifecycle |
| ACIWnmAdapter | WNM | 802.11v WNM operations |
| ACICrashLog | Crash handling | Firmware crash log parsing |

## IOCTL Handler Enumeration

### APPLE80211_IOC_ Count: 578

578 unique APPLE80211_IOC_ IOCTL identifiers found in the DriverKit shared cache. For comparison, Neo's MediaTek MT7932 Sunrise driver had 486 WiFi IOCTLs — CentauriAlpha has **19% more** (92 additional).

### IOCTL Breakdown by Category

| Category | Count | Notes |
|----------|-------|-------|
| NAN (WiFi-Aware) | 89 | Largest category |
| AWDL (AirDrop) | 82 | Substantial |
| STATS | 57 | Telemetry/monitoring |
| **WCL (new)** | **41** | WiFi Controller Layer — new to Centauri |
| SCAN | 28 | Scan control |
| P2P | 13 | Peer-to-peer |
| ROAM | 13 | Roaming |
| Other | 255 | Core WiFi, PHY, security, etc. |

### WCL IOCTLs (New to Centauri — 41 commands)

The WCL (WiFi Controller Layer) is Apple's new WiFi management layer, unique to CentauriAlpha. These 41 IOCTLs control join/leave, scanning, roaming, QoS, and link management:

Key WCL IOCTLs of security interest:
- `WCL_ASSOCIATE` / `WCL_REASSOC` — connection management
- `WCL_ACTION_FRAME` — arbitrary action frame transmission
- `WCL_BSS_INFO` / `WCL_EXTENDED_BSS_INFO` — BSS information (parsing untrusted data)
- `WCL_LINK_STATE_UPDATE` / `WCL_LINK_UP_DONE` — link state machine
- `WCL_ULOFDMA_STATE` — UL-OFDMA (WiFi 6/7 feature)
- `WCL_TX_RX_LATENCY` — latency measurement
- `WCL_SET_ROAM_LOCK` — roam locking (ties into MLO)
- `WCL_WNM_OFFLOAD` / `WCL_WNM_OPS` — WNM operations

### IOCTL vs IOUC Transition

CentauriAlpha supports both legacy IOCTL and the new IOUC (IO UserClient) path:
- `wlan.disableIOCTL` boot-arg disables legacy path
- `wlan.useIOUCWhenPossible` boot-arg prefers IOUC path
- `shouldPanicOnIOCTL` — debug: panic on IOCTL (testing IOUC migration)
- The IOUC path uses `IO80211APIUserClient::ExternalMethod` dispatch with methods:
  - `extRunDriverCommand` — run arbitrary driver command
  - `extRunLargeBufferCommand` — large buffer variant
  - `extMapUserBuffer` — map user buffer into driver
  - `extSubscribeEvent` — subscribe to WiFi events
  - `extEventMonitorInit/Exit` — event monitoring
  - `extQueryIsDKSupported` — check DriverKit support
  - `extQueryUseIOUCEventPipe` — query IOUC event pipe usage
  - `extQueryUseIOUCWhenPossible` — query IOUC preference

### IO80211APIUserClient ExternalMethod Table

8 external methods in IO80211APIUserClient — this is the primary API surface:

| # | Method | Purpose | Security Note |
|---|--------|---------|---------------|
| 0 | extRunDriverCommand | Execute any driver command | Main dispatch — routes to all IOCTLs |
| 1 | extRunLargeBufferCommand | Large buffer command | Potential for large allocation abuse |
| 2 | extMapUserBuffer | Map user buffer | Memory mapping into driver space |
| 3 | extSubscribeEvent | Subscribe to events | Event notification |
| 4 | extEventMonitorInit | Initialize event monitor | Event pipe setup |
| 5 | extEventMonitorExit | Cleanup event monitor | Cleanup path |
| 6 | extQueryIsDKSupported | Query DriverKit support | Info leak |
| 7 | extQueryUseIOUCWhenPossible | Query IOUC preference | Info leak |

### WCL Debug Commands (20 commands, potentially reachable)

```
cmdWCLStart / cmdWCLStop / cmdWCLTerminate    — WiFi controller lifecycle
cmdWCLSetMloEnabled                            — Toggle MLO (WiFi 7)
cmdWCLGetOmiStatus                             — OMI (Operating Mode Indication)
cmdWCLDebbounceTest                            — Debounce testing
cmdWCRoamProfileTest                           — Roam profile testing
cmdWCPnoTest / cmdWCForcePnoTest               — PNO (Preferred Network Offload) test
cmdScanCache / cmdScanDwellTime                — Scan parameters
cmdSoiConfig                                    — SOI configuration
cmdSISOMode                                     — SISO (Single-Input Single-Output) mode
cmdForceTdRec                                   — Force TD recommendation
cmdAllowPscScan                                 — Allow PSC (Preferred Scanning Channel) scan
cmdWD                                           — WiFi diagnostics
cmdLastRomStatus                                — Last ROM status
```

## Unprivileged IOServiceOpen Probe Results

### All WiFi UserClients BLOCKED

Probe tested all CentauriAlpha-related IOKit services with IOServiceOpen types 0-3 from unprivileged (UID 501):

| Service Class | IOUserClass | Result |
|---------------|-------------|--------|
| IOUserNetworkWLAN | AppleWLANInterfaceSTA | **kIOReturnNotPrivileged** |
| IOUserNetworkWLAN | AppleWLANInterfaceHotspot | **kIOReturnNotPrivileged** |
| IOUserNetworkWLAN | AppleWLANInterfaceAWDL | **kIOReturnNotPrivileged** |
| IOUserNetworkWLAN | AppleWLANLowLatencyInterface | **kIOReturnNotPrivileged** |
| CCIOService (all instances) | Various | **kIOReturnNotPrivileged** or 0xe00002e2 |
| IOUserService (all instances) | Various | **kIOReturnNotPrivileged** or kIOReturnExclusiveAccess |

**Zero services accessible from unprivileged.** `IOUserNetworkWLAN` class provides kernel-level gating identical to Neo's WiFi behavior.

The `AppleWLANCLIUserClient` has explicit entitlement checks: "failed in entitlement check" error string confirms runtime entitlement validation beyond IOKit class gating.

### Comparison vs Neo (MT7932 Sunrise)

| Aspect | Neo (MT7932 Sunrise) | Air (Centauri Alpha) |
|--------|---------------------|---------------------|
| WiFi UserClient access | kIOReturnNotPrivileged | kIOReturnNotPrivileged |
| Gating mechanism | IOUserNetworkWLAN class | IOUserNetworkWLAN class |
| allow-any-userclient | YES (but irrelevant for WiFi) | NO |
| Additional entitlement checks | No | Yes (AppleWLANCLIUserClient) |
| BT UserClient access | OPEN (allow-any) | BLOCKED (no allow-any) |

WiFi security is identical on both platforms. The critical difference remains BT — Neo's Sunrise BT has `allow-any-userclient-access` while CentauriBeta does not.

## Security Analysis

### UserClient Attack Surface (Largest of the Three)

CentauriAlpha has the most UserClient classes:
- **CentauriAlphaUserClient** - Subsystem control
- **AppleWLANCLIUserClient** - CLI commands (similar to airport tool interface)
- **AppleWLANVendorUserClient** - Vendor-specific ops
- **AppleWLANWDUserClient** - WiFi diagnostics
- **IO80211APIUserClient** - 802.11 API (used by CoreWLAN/airport)
- Plus the shared Airship helpers (Interface, Memregion, Timesync)

### Complexity Concerns

1. **166 TX data transfer rings**: Each ring is a potential source of ring buffer corruption or race conditions. The `out_of_order` flag on data-rx rings means completion can arrive out of order, adding complexity.

2. **5 MSI TX interrupt vectors**: Multi-interrupt handling adds concurrency complexity.

3. **EAPOL ring**: Dedicated ring for 802.1X authentication frames. If EAPOL processing has validation bugs, this could be exploitable before authentication completes.

4. **Monitor ring**: Dedicated monitor mode ring (256 entries). Monitor mode access from userland could leak raw 802.11 frames.

5. **Low Latency Wireless (LLW)**: Separate data-rx-llw rings with dedicated interrupt vector. These bypass normal queue processing for latency-sensitive traffic.

6. **Constraint system**: Ring sizes have min/max constraints, interrupt selectors have ranges. Off-by-one errors in constraint validation could allow oversized allocations.

### SAC Frequency (Spectrum Access Control)

The `AddSACFrequency/RemoveSACFrequency/ClearSACFrequency` methods handle RF spectrum management. These take `(uint64, uint, uint)` parameters -- likely (frequency, bandwidth, flags). Improper validation could allow unauthorized spectrum access.

### Debug Infrastructure in Production

- Two debug rings: `fw_debug` (128 entries, 2048B transfers) and `hw_debug` (16 entries, 2048B)
- Alpha debug pipes configured with **1MB pipe size** (vs 128KB for Beta)
- 90 log files for AlphaFwLogs, 10 for high-priority logs
- `CentauriDebugTransportTest` class present in shared cache

### FPGA Config Ships in Production

`t2026-CentauriAlpha_AlphaPrimeFPGA.plist` is present with an alternate register map, suggesting pre-silicon hardware paths exist in the driver.

### Positive Security Properties

1. Sandbox enforced
2. No `allow-any-userclient-access`
3. No `test-driver` entitlement
4. Standard xzone malloc allocator
5. No JTAG references
6. Pure Apple code (no third-party WiFi firmware handler like bcmwl/iwl)
7. Structured ACIPC protocol with ring constraints

### Over-the-Air Attack Surface (No IOServiceOpen needed)

The most promising attack vector is **over-the-air** — crafted WiFi frames processed by the firmware and driver without any IOKit access:

1. **EHT Operation IE parsing** (`parseEhtOp`) — processes untrusted beacon data with complex bandwidth negotiation
2. **MLO IE parsing** (`parseMloIe`) — processes Multi-Link element from beacons, new and complex
3. **MLD address matching** — `mldAddressMatches` compares addresses from untrusted beacons
4. **Channel override chain** — `overrideChannel` processes EHT→HE→VHT→HT in priority order from untrusted data
5. **EAPOL ring** — pre-authentication frames processed before any auth completes
6. **WNM operations** — 802.11v management frames (BSS transition, sleep mode, etc.)
7. **NAN discovery** — WiFi-Aware frames processed during peer discovery (89 NAN IOCTLs)
8. **AWDL peer management** — AirDrop frames (82 AWDL IOCTLs)
9. **GAS/ANQP** — Hotspot 2.0 query frames

### Recommended Fuzzing Targets (Prioritized)

1. **OTA beacon parsing** (EHT/MLO IEs) — Zero-click, untrusted input, new protocol
2. **IO80211APIUserClient ExternalMethod dispatch** — 8 methods routing to 578 IOCTLs
3. **EAPOL ring** — Pre-authentication attack vector
4. **WCL IOCTLs** (41 new commands) — New, untested code paths
5. **Monitor ring** — Raw frame processing
6. **cmd-request ring** — Command injection into firmware
7. **data-tx ring with multi-count 166** — Ring selection/routing logic
8. **AppleWLANCLIUserClient** — CLI command parsing (entitlement-gated but rich surface)
9. **MLO link reconfiguration** — `reconfigureInterface(mloAddrArray&)` — dynamic link changes
