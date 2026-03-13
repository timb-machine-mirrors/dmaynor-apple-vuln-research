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

### Recommended Fuzzing Targets

1. **IO80211APIUserClient ExternalMethod dispatch** - Largest external API surface
2. **EAPOL ring** - Pre-authentication attack vector
3. **Monitor ring** - Raw frame processing
4. **cmd-request ring** - Command injection into firmware
5. **data-tx ring with multi-count 166** - Ring selection/routing logic
6. **AppleWLANCLIUserClient** - CLI command parsing
