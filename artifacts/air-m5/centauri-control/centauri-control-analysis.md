# AppleCentauriControl.dext — Comprehensive Reverse Engineering Analysis

**Target:** MacBook Air M5 (J813AP), Apple Centauri N1 WiFi/BT chip (t2026)
**Date:** 2026-03-12
**Binary:** `/System/Library/DriverExtensions/AppleCentauriControl.dext/AppleCentauriControl`

---

## 1. Binary Properties

| Property | Value |
|----------|-------|
| Size | 134,976 bytes (132 KB) |
| Architecture | Universal (x86_64 + arm64e) |
| Type | Mach-O executable (DriverKit DEXT) |
| Bundle ID | `com.apple.driver.AppleCentauriControl` |
| Project | AppleCentauriDexter_driverkit |
| Build Version | 2719 |
| Source Version | 25000000000000 |
| CDHash | `e39417f4dc9faae9555e03d5f273c7d25f2b3fcb` |
| Min DriverKit | 25.3 |
| Symbols in binary | 4 (stub binary — `_DummySymbol` + `__mh_execute_header` per arch) |
| Actual code | In DriverKit shared cache |

**Key:** The on-disk binary is a stub. All real code lives in the DriverKit dyld shared cache at:
`/System/Volumes/Preboot/Cryptexes/OS/System/DriverKit/System/Library/dyld/dyld_shared_cache_arm64e`

Framework split in shared cache:
- `CentauriControl.framework/CentauriControl` — main control logic
- `CentauriManager.framework/CentauriManager` — manager coordination
- `AirshipCentauriHelperServices.framework/AirshipCentauriHelperServices` — UserClient helpers
- `CentauriDebug.framework/CentauriDebug` — debug/logging subsystem
- `CoProcBinaryLogger.framework/CoProcBinaryLogger` — firmware binary log extraction

---

## 2. Entitlements

```
com.apple.developer.driverkit                      = true
com.apple.developer.driverkit.transport.pci        = true
com.apple.private.coprocessor-logging              = true
com.apple.private.corecaptureclient.driverkit      = true
com.apple.private.custom-coredump-location         = "AppleCentauriControl-dextcrash-%P.%T.core"
com.apple.private.driverkit.allows-publish         = true
com.apple.private.driverkit.driver-launch-configuration = true
com.apple.private.enable-coredump-on-panic         = "cent-ctrl"
com.apple.security.app-sandbox                     = true
```

**Security-relevant entitlements:**
- `driverkit.allows-publish` — Can publish IOService nubs for other drivers to match. This is how Control spawns nubs for Alpha/Beta/Manager.
- `driverkit.transport.pci` — Direct PCI device access (BAR mapping, MSI, config space).
- `coprocessor-logging` — Access to coprocessor log infrastructure.
- `enable-coredump-on-panic` — Enables full coredump collection when the chip panics.
- **NO** `com.apple.developer.driverkit.userclient-access` — UserClients are NOT gated by entitlement on the client side.

---

## 3. Class Hierarchy and Exported Symbols

### CentauriControl (main class)

Inheritance: `CentauriControl -> CentauriSubsystem -> IOService -> OSObject`

**Lifecycle:**
- `init()`, `free()`, `Start_Impl(IOService*)`, `Stop_Impl(IOService*)`
- `NewUserClient_Impl(uint, IOUserClient**)` — creates `CentauriControlUserClient`

**Memory Access Primitives (CRITICAL):**
- `WriteMem32(uint offset, uint value)` — Write 32-bit value to device memory
- `ReadMem32(uint offset, uint* value) const` — Read 32-bit value from device memory
- `MemoryReadBAR4(uint offset, uint size, void* buf) const` — Bulk read from BAR4

**Reset/Recovery:**
- `DoReset()`, `ResetDone()`, `PrepareForReset(bool)`, `ResetCompletion(block, int, bool)`
- `PrepareChipForReset(uint)`, `StartDextRecovery()`, `TriggerReenumeration()`
- `RegisterServiceOrStartDextRecovery()`
- `FunctionReset()` (inherited from CentauriSubsystem)

**Firmware Coordination:**
- `ExecStageChanged(uint)` — Firmware execution stage transitions
- `GetFirmwareState(uint64_t*) const`
- `IsValidBootStage(uint) const`
- `IsSartEnabled() const` — SART (System Address Region Table) for DMA protection
- `CreateChipObject()`
- `SetChipIdentifiersInRegistry()`

**Memory Swap (firmware memory management):**
- `FetchMemSwapInfo(CentauriRemoteSubsystemID)`
- `SetupMemSwapRegions(OSData*)`
- `AllocateSecondaryMemory(uint)`
- `GetSecondaryMemoryDescriptor() const`
- `ShouldDeferResetForMemswapReadiness() const`

**Diagnostics/Crashlog:**
- `CollectDiagnosticsForRemote(CentauriRemoteSubsystemID, void*, CentauriRemoteDiagnosticsType, OSDictionary*)`
- `CollectDiagnosticsForSubsystem(CentauriSubsystemID, CentauriDiagnosticsType, OSDictionary*, block)`
- `CoredumpCompletion(int, OSDictionary*, uint8_t, OSDictionary*)`
- `CrashlogCompletion(int, OSDictionary*, uint8_t, OSDictionary*)`
- `ClientCrashlogHandler(OSDictionary*)`
- `HandleChipCrashTimeout()`

**Power/PCI:**
- `DerivedSetPowerState(uint)`
- `SetASPMState(bool)` — Active State Power Management
- `EnablePTM()` — Precision Time Measurement

**Interrupt Handling:**
- `DerivedInterruptOccurred()` — Main interrupt handler
- `DiagnosticsInterruptOccurred_Impl(OSAction*, uint64_t, uint64_t)` — Diagnostics MSI
- `CentauriManagerErrorHandler_Impl(OSAction*, CentauriManagerErrorEventType, uint64_t)`
- `FiqCompletionEi` — FIQ completion (fast interrupt)
- `InitializeDiagnosticsMSI()`

**Remote Service:**
- `WaitForRemote()`, `ClientClose(const void*)`
- `ReportRemoteError(CentauriRemoteSubsystemID, uint)`
- `GetSharedEndpointInfo()`
- `TriggerClientLaunch()`

### CentauriSubsystem (base class — shared with Alpha/Beta)

Key inherited methods:
- `ClientOpen(const char*, const void*)` / `ClientClose(const void*)`
- `ReadMSIAddr(uint64_t*)` / `ReadMSIData(uint16_t*)` — MSI register access
- `PrepareDMACommand(IOBufferMemoryDescriptor*, IODMACommand**, IOAddressSegment*)`
- `TriggerPanic(OSString*)` — Can trigger chip panic
- `SendAnalytics(const char*, OSDictionary*)`
- `FunctionReset()` — PCI Function Level Reset
- `SaveDeviceState()` / `RestoreDeviceState()`
- `CollectLogs(...)` / `CollectLogsFatal(...)` / `CollectLogsAbort()`
- `GetCrashlogs(OSData**)`
- `DeferReset(block)` / `CancelDeferredWork()`
- `SetErrorHandler(block)` / `CancelErrorHandler()`
- `CacheErrors(uint, uint, void*)` / `ReportError(uint, uint, void*)`
- `AddSACFrequency(uint64_t, uint, uint)` / `RemoveSACFrequency(...)` — SAC = Subsystem Autonomous Clock?

---

## 4. IOKit Personalities and Matching

### Personality: CentauriControl (Primary)
- **IOPCIMatch:** `0x1901106b` or `0x1900106b`
- **IOProviderClass:** `IOPCIDevice`
- **IOUserClass:** `CentauriControl`
- **PCI class code:** `0xFF0000` (unclassified device)
- **DT compatible:** `"pci106b,1901"`, `"pciclass,ff0000"`, `"centauri-control"`
- **NumMSIs:** 3

### Personality: CentauriControlPCI
- **IONameMatch:** `CentauriControl`
- **IOUserClass:** `CentauriSubsystemPCI`
- Matches on the CentauriControl nub itself

### Personality: AirshipDriverControl
- **IONameMatch:** `CentauriControl`
- **AirshipDeviceClass:** `CentauriSubsystemPCI`
- **AirshipDriverName:** `AirshipDriverDKControl`
- **IOUserClass:** `AirshipDriverDK`
- **AirshipDeviceAttachTimeoutMS:** 4000
- Exposes 4 UserClient types (Boot, Interface, Memregion, Timesync)

### Personality: CentauriDebugControl
- **IONameMatch:** `AirshipDriverDKControl`
- **IOUserClass:** `CentauriDebug`
- Transport resource: `coexlogger` (coexistence logger — WiFi/BT arbitration)
- Debug ring: `coexlogger-rx` (4 TRs, 4096 byte buffer each)

### Personality: CentauriControlCCPlugin
- **IONameMatch:** `CCPluginNubControl`
- **IOUserClass:** `CentauriDebugPluginCC`
- CoreCapture plugin for coex firmware log capture (PCAP format)
- Pipe: `CoexFirmwareLogs` — 128KB pipe, 10MB files, 20 file rotation

### Personality: CoProcBinaryLoggerControl
- **IONameMatch:** `AirshipDriverDKControl`
- **IOUserClass:** `CoProcBinaryLogger`

### Personality: CentauriControlSystemEvents
- **IONameMatch:** `AirshipDriverDKControl`
- **IOUserClass:** `CentauriControlSystemEvents`

---

## 5. PCI Device Configuration

### Centauri N1 Chip — Three PCI Functions

| Function | Device ID | DT Name | Class Code | MSIs | Role |
|----------|-----------|---------|------------|------|------|
| 0 | 0x1901 | centauri-control | 0xFF0000 (unclassified) | 3+1 (diag) | Chip management, reset, coex |
| 1 | 0x1902 | centauri-alpha | 0x0D2000 (wireless) | 10+6 | WiFi |
| 2 | 0x1903 | centauri-beta | 0x0D1100 (wireless) | 2 | Bluetooth |

All three share:
- **Vendor ID:** 0x106B (Apple)
- **Subsystem vendor:** 0x106B
- **IOPCIDeviceMemoryMapBase:** 67110613
- **IOPCIDeviceMemoryMapSize:** 63723
- **IOPCIDeviceMapperPageSize:** 16384 (16KB)
- **IOPCITunnelCompatible:** Yes
- **Revision:** 1

### PCI Capability Offsets (Control function)
| Capability | Offset |
|-----------|--------|
| Power Management | 64 (0x40) |
| MSI | 80 (0x50) |
| PCI Express | 112 (0x70) |
| Error Reporting (AER) | 256 (0x100) |
| Virtual Channel | 328 (0x148) |
| SPCIe | 356 (0x164) |
| Latency Tolerance Reporting | 372 (0x174) |
| L1 PM Substates | 380 (0x17C) |
| PTM (Precision Time Measurement) | 652 (0x28C) |
| VSEC (Vendor-Specific) | 664 (0x298) |

### PCI BAR Layout (from `reg` property)
The Control function (0x1901) has 3 reg entries indicating:
- **BAR0:** Configuration space
- **BAR1:** 64-bit memory mapped (type 0x42 = prefetchable 64-bit)
- **BAR2:** 64-bit memory mapped

The `assigned-addresses` shows physical mapping at `0x18200000000` region.

---

## 6. UserClient Classes and Access Gating

### Direct UserClients (6 total)

| # | UserClient Class | Published By | Purpose | Entitlement Gate |
|---|-----------------|-------------|---------|-----------------|
| 1 | **CentauriControlUserClient** | CentauriControl | Primary control interface | **NONE** |
| 2 | **AirshipCentauriHelperBootUserClient** | AirshipDriverDKControl | Firmware boot, register R/W, image loading | **NONE** |
| 3 | **AirshipCentauriHelperInterfaceUserClient** | AirshipDriverDKControl | TX/RX data transfers | **NONE** |
| 4 | **AirshipCentauriHelperMemregionUserClient** | AirshipDriverDKControl | Shared memory region management | **NONE** |
| 5 | **AirshipCentauriHelperTimesyncUserClient** | AirshipDriverDKControl | Time synchronization | **NONE** |
| 6 | **CentauriControlRemoteInterface** | CentauriControl | Inter-driver communication | `com.apple.driver.centauri.publish` (publish-side only) |

### CoreCapture UserClients (diagnostic pipes)
| # | UserClient Class | Purpose |
|---|-----------------|---------|
| 7 | CCDataPipeUserClient | Binary data pipe access |
| 8 | CCLogPipeUserClient | Log pipe access |

**CRITICAL FINDING:** None of the 5 primary UserClients require client-side entitlements. The `IODriverKitPublishEntitlementsKey` on the RemoteInterface only gates which drivers can *publish* matching services, not which clients can *open* them.

### AirshipCentauriHelperBootUserClient — ExternalMethod Dispatch Table

| Selector | Method | Parameters |
|----------|--------|-----------|
| open | `dispatch_open` | OSAction, OSString (name) |
| close | `dispatch_close` | — |
| cancelOpen | `dispatch_cancelOpen` | — |
| sendImage | `dispatch_sendImage` | OSAction, IOMemoryDescriptor, uint, uint |
| cancelSendImage | `dispatch_cancelSendImage` | — |
| readRegister | `dispatch_readRegister` | OSString (name), uint (offset), uint (size), void* (out) |
| writeRegister | `dispatch_writeRegister` | OSString (name), uint (offset), uint (size), const void* (data) |
| setStopHandler | `dispatch_setStopHandler` | OSAction |

### AirshipCentauriHelperInterfaceUserClient — ExternalMethod Dispatch Table

| Selector | Method | Parameters |
|----------|--------|-----------|
| open | `dispatch_open` | OSAction, 6x OSString, bool, uint16_t, uint, uint16_t, uint |
| close | `dispatch_close` | — |
| cancelOpen | `dispatch_cancelOpen` | — |
| setBufferInfo | `dispatch_setBufferInfo` | 2x IOMemoryDescriptor |
| startRx | `dispatch_startRx` | OSAction |
| startTx | `dispatch_startTx` | OSAction |
| refillRx | `dispatch_refillRx` | — |
| flushTx | `dispatch_flushTx` | — |
| setStopHandler | `dispatch_setStopHandler` | OSAction |

### AirshipCentauriHelperMemregionUserClient — ExternalMethod Dispatch Table

| Selector | Method | Parameters |
|----------|--------|-----------|
| open | `dispatch_open` | OSAction, 2x OSString, IOMemoryDescriptor, uint, uint |
| close | `dispatch_close` | — |
| cancelOpen | `dispatch_cancelOpen` | — |
| setStopHandler | `dispatch_setStopHandler` | OSAction |

Low-level memregion functions (from framework):
- `airship_acipc_memregion_create` / `_destroy`
- `airship_acipc_memregion_map` / `_unmap`
- `airship_acipc_memregion_activate`
- `airship_acipc_memregion_set_backing_memory`
- `airship_acipc_memregion_get_state` / `_create_state_monitor`
- `airship_acipc_memregion_reset`

---

## 7. WriteMem32/ReadMem32 Access Path

### Direct Memory Access Chain

```
UserClient (from userspace)
  -> AirshipCentauriHelperBootUserClient::writeRegister(name, offset, size, data)
    -> CentauriControl::WriteMem32(offset, value)
      -> [PCI BAR MMIO write]

UserClient (from userspace)
  -> AirshipCentauriHelperBootUserClient::readRegister(name, offset, size, buf)
    -> CentauriControl::ReadMem32(offset, value_out)
      -> [PCI BAR MMIO read]
```

**Method signatures:**
```cpp
CentauriControl::WriteMem32(unsigned int offset, unsigned int value);
CentauriControl::ReadMem32(unsigned int offset, unsigned int* value) const;
CentauriControl::MemoryReadBAR4(unsigned int offset, unsigned int size, void* buf) const;
```

**The `getRegisterNameForSelector` method** on BootUserClient suggests register access is name-gated — the selector (uint64_t) maps to a register name string, which is then passed to readRegister/writeRegister. This provides a lookup-table style access control rather than allowing arbitrary offset access.

### Key Security Questions:
1. **Is offset validated against the register name's allowed range?** The name->offset mapping in `getRegisterNameForSelector` is the critical control point.
2. **Can the name parameter be spoofed?** If `dispatch_readRegister`/`dispatch_writeRegister` accept the name from the ExternalMethod arguments directly, a malicious client could potentially specify arbitrary register names.
3. **Is there bounds checking on the offset+size against the BAR size?** An out-of-bounds read/write would be catastrophic.

---

## 8. Firmware Coordination Between Alpha/Beta/Control

### Architecture

```
                    ┌─────────────────────────────┐
                    │   Centauri N1 Chip (t2026)   │
                    │                               │
                    │  ┌──────────┐  ┌──────────┐  │
                    │  │  WiFi FW │  │   BT FW  │  │
                    │  │  (Alpha) │  │  (Beta)  │  │
                    │  └────┬─────┘  └────┬─────┘  │
                    │       │             │         │
                    │  ┌────┴─────────────┴────┐   │
                    │  │    Coex Controller     │   │
                    │  │      (Control FW)      │   │
                    │  └────────────┬───────────┘   │
                    └───────────────┼───────────────┘
                                    │ PCI
                    ┌───────────────┼───────────────┐
                    │               │               │
              ┌─────┴────┐   ┌─────┴────┐   ┌──────┴─────┐
              │ CentauriA │   │ CentauriC │   │ CentauriBt │
              │  (0x1902)  │   │  (0x1901)  │   │  (0x1903)  │
              │   WiFi     │   │  Control   │   │    BT      │
              └─────┬─────┘   └─────┬─────┘   └──────┬─────┘
                    │               │                  │
                    │       ┌───────┴───────┐         │
                    │       │ AirshipDriverDK│         │
                    │       │   (Airship     │         │
                    │       │  IPC layer)    │         │
                    │       └───────┬───────┘         │
                    │               │                  │
              ┌─────┴───────────────┴──────────────────┴─────┐
              │            AppleCentauriManager               │
              │  (coordinates all three, firmware loading)    │
              └──────────────────────────────────────────────┘
```

### Boot Sequence
1. **PCI enumeration** discovers 3 functions (1901/1902/1903)
2. **CentauriControl** attaches to 0x1901 (unclassified function)
3. Control spawns **AirshipDriverDKControl** nub
4. **AirshipCentauriHelperBootUserClient** loads firmware via `sendImage(IOMemoryDescriptor, offset, size)`
5. Control monitors **ExecStageChanged(stage)** for firmware boot progress
6. Control validates **IsValidBootStage(stage)** and transitions
7. Once Control firmware is up, it publishes **CentauriControlRemoteInterface**
8. Alpha and Beta drivers connect to RemoteInterface for cross-subsystem coordination
9. **MemSwap** regions are configured for firmware memory management

### Coordination Mechanisms
- **CentauriControlRemoteInterface** — IORPC-based inter-driver communication
  - Gated by `com.apple.driver.centauri.publish` entitlement (publish side)
  - Used by Alpha/Beta to report errors, request resets, coordinate memswap
- **CentauriManagerErrorHandler** — Error event propagation from Manager
- **DiagnosticsInterruptOccurred** — Dedicated MSI for diagnostics collection
- **MemSwapCallback** — Firmware memory swap coordination across subsystems
- **Coex Logger** — WiFi/BT coexistence arbitration logging (PCAP format)

### Firmware State Tracking
- `GetFirmwareState(uint64_t*)` — Query current firmware execution state
- `IsValidBootStage(uint)` — Validate stage transitions
- `IsSartEnabled()` — Check if SART DMA protection is active
- `ExecStageChanged(uint)` — Called on each firmware stage transition

---

## 9. IORegistry Tree (Live)

```
IOPCIDevice (pci106b,1901)  -- PCI function 0, class FF0000
  └── CentauriControl  (IOUserService)
        ├── CCPipe "DriverLogs" (CCLogPipe, 256KB pipe)
        │     └── CCLogStream "loggerstream"
        ├── CCPipe "StateSnapshots" (CCDataPipe, 16KB pipe)
        │     └── CCDataStream "FaultReporter"
        ├── CCFaultReporter
        ├── CentauriControlRemoteInterface (IOUserService)
        │     [IODriverKitPublishEntitlementsKey = "com.apple.driver.centauri.publish"]
        └── AirshipDriverDKControl (IOUserService)
              ├── Chipset = "t2026"
              ├── Role = "CentauriControl"
              ├── Vendor = "Centauri"
              ├── CoProcBinaryLogger (IOUserService)
              ├── CentauriDebug (IOUserService)
              │     ├── CCPipe "DebugDriverLogs" (CCLogPipe, 128KB pipe)
              │     │     └── CCLogStream "loggerstream"
              │     └── CCPluginNubControl (IOUserService)
              │           └── CentauriDebugPluginCC
              │                 └── CCPipe "CoexFirmwareLogs" (128KB pipe, PCAP)
              └── CentauriControlSystemEvents (IOUserService)
```

**TargetName:** `J813AP` (MacBook Air M5 board identifier)
**AirshipDriverConfigName:** `t2026-CentauriControl`

---

## 10. Security Assessment

### HIGH RISK Findings

#### H1: Unentitled UserClient Access to Register R/W
**AirshipCentauriHelperBootUserClient** exposes `readRegister` and `writeRegister` ExternalMethods with **no entitlement gating**. These methods ultimately call `CentauriControl::ReadMem32`/`WriteMem32` which perform direct MMIO to the Centauri chip's PCI BAR.

**Impact:** Any process (or compromised app) that can open a connection to the BootUserClient can potentially read/write chip registers. The `getRegisterNameForSelector` method suggests there is a selector-to-name mapping that may limit which registers are accessible, but the exact validation needs binary-level analysis.

**Mitigation check needed:** Determine if IOServiceOpen requires any matching properties or process attributes.

#### H2: Firmware Image Loading Without Entitlement
`AirshipCentauriHelperBootUserClient::sendImage(OSAction, IOMemoryDescriptor, uint, uint)` allows loading firmware images to the chip. If this is reachable without entitlements, it could enable:
- Loading modified firmware
- Firmware downgrade attacks
- Arbitrary code execution on the Centauri coprocessor

#### H3: Memory Region Sharing
`AirshipCentauriHelperMemregionUserClient` provides shared memory region management with `airship_acipc_memregion_map/unmap/set_backing_memory`. This is a shared-memory IPC mechanism between host and firmware — corruption of these regions could compromise the chip or enable DMA attacks.

#### H4: No SART Validation Exposure
The `IsSartEnabled()` method suggests SART (DMA protection) might not always be active. If SART can be disabled or is not enabled during certain boot stages, the chip could perform arbitrary DMA to host memory.

### MEDIUM RISK Findings

#### M1: CoreCapture Log Pipes Expose Internal State
Multiple CCPipe instances (DriverLogs, DebugDriverLogs, CoexFirmwareLogs, StateSnapshots) with associated UserClients. These could leak:
- Internal driver state
- Firmware debug logs
- WiFi/BT coexistence arbitration decisions (PCAP format)

#### M2: FaultReporter and Crashlog Collection
`CoredumpCompletion`, `CrashlogCompletion`, `ClientCrashlogHandler` — crashlog data may contain sensitive firmware state, memory contents, or register dumps.

#### M3: Coex Logger PCAP Stream
The `CentauriControlCCPlugin` captures coexistence arbitration as PCAP data with 10MB files x 20 rotation = 200MB of WiFi/BT coex data accessible via `CCDataPipeUserClient`.

### LOW RISK Findings

#### L1: PTM (Precision Time Measurement) Enabled
`EnablePTM()` and `PTM = Yes` in IORegistry. PTM provides high-precision timestamping between host and device — generally benign but useful for timing attacks.

#### L2: ASPM State Control
`SetASPMState(bool)` — Active State Power Management control could be used for power analysis attacks.

### Attack Surface Summary

| Vector | Entry Point | Entitlement | Risk |
|--------|-------------|-------------|------|
| Register R/W | BootUserClient::readRegister/writeRegister | NONE | HIGH |
| Firmware load | BootUserClient::sendImage | NONE | HIGH |
| Shared memory | MemregionUserClient::open | NONE | HIGH |
| Data transfer | InterfaceUserClient::startRx/startTx | NONE | MEDIUM |
| Time sync | TimesyncUserClient::start | NONE | LOW |
| Control UC | CentauriControlUserClient (via NewUserClient) | NONE | MEDIUM |
| Log pipes | CCDataPipeUserClient / CCLogPipeUserClient | NONE | LOW |
| Remote iface | CentauriControlRemoteInterface | centauri.publish (publish only) | LOW |

### Recommended Next Steps

1. **Binary analysis** of `getRegisterNameForSelector` to enumerate the register whitelist
2. **Fuzz testing** of ExternalMethod dispatch tables on all 5 UserClients
3. **IOServiceOpen access check** — verify if macOS applies any implicit access controls (sandbox, TCC, etc.)
4. **SART state monitoring** — determine when SART is enabled/disabled during boot
5. **sendImage validation** — check if firmware images require signature verification
6. **MemSwap region analysis** — map the shared memory regions and their protections
7. **Coex PCAP analysis** — capture and analyze WiFi/BT arbitration data for information leakage
