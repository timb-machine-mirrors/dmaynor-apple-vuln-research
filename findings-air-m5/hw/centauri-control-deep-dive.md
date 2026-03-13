# AppleCentauriControl (Multi-Function Manager) Deep Reverse-Engineering

## Binary Overview

| Property | Value |
|----------|-------|
| Path | `/System/Library/DriverExtensions/AppleCentauriControl.dext/AppleCentauriControl` |
| Size | 134,976 bytes (~132 KB) |
| Architecture | Universal: x86_64 + arm64e |
| Type | Mach-O DEXT (stub binary) |
| Bundle ID | `com.apple.driver.AppleCentauriControl` |
| Platform | DriverKit 25.3 |
| Signing | Software Signing -> Apple Code Signing CA -> Apple Root CA |
| PCI Match | `0x1901106b 0x1900106b` (Apple N1 silicon) |
| MSI Count | 3 |

## Architecture

CentauriControl is the **master controller** for the entire Centauri chip. It manages:
- Secure boot (ROM -> boot -> OS execution stages)
- Firmware image loading
- Chip reset coordination across subsystems
- Power management
- Coexistence logging (WiFi/BT coex)
- System events
- Binary logging (CoProcBinaryLogger)

### Linked Frameworks

1. **CentauriControl.framework** - Control subsystem
2. **AirshipCentauriHelperServices.framework** - Shared helpers
3. **CentauriDebug.framework** - Debug/logging
4. **CoProcBinaryLogger.framework** (weak link) - Coprocessor binary logging
5. **DriverKit.framework** - Base runtime

## Entitlements

```
com.apple.developer.driverkit                          = true
com.apple.developer.driverkit.transport.pci            = true
com.apple.private.coprocessor-logging                  = true
com.apple.private.corecaptureclient.driverkit          = true
com.apple.private.custom-coredump-location             = "AppleCentauriControl-dextcrash-%P.%T.core"
com.apple.private.driverkit.allows-publish             = true
com.apple.private.driverkit.driver-launch-configuration = true
com.apple.private.enable-coredump-on-panic             = "cent-ctrl"
com.apple.security.app-sandbox                         = true
```

Notable: Has `com.apple.private.coprocessor-logging` and `com.apple.private.driverkit.allows-publish` (can publish services for other DEXTs). No `allow-any-userclient-access` or `test-driver`.

## IOKit Personalities

### Major Personalities

1. **CentauriControl** - Primary PCI driver (IOPCIDevice, matches 0x1901106b/0x1900106b)
2. **AirshipDriverControl** - Airship transport with 4 UserClient types including **BootUserClient**
3. **CentauriControlPCI** - PCI subsystem
4. **CentauriDebugControl** - Debug subsystem (coexlogger)
5. **CentauriControlCCPlugin** - CoreCapture for coex logs
6. **CentauriControlSystemEvents** - System event handling
7. **CoProcBinaryLoggerControl** - Binary logger

### Unique to CentauriControl: BootUserClient

Only CentauriControl has the `AirshipCentauriHelperBootUserClient` in its personality. This UserClient handles firmware image loading and has the most powerful methods:

```
dispatch_open
dispatch_close
dispatch_cancelOpen
dispatch_setStopHandler
dispatch_sendImage        <-- Firmware image upload
dispatch_cancelSendImage  <-- Cancel firmware upload
dispatch_readRegister     <-- Direct register read
dispatch_writeRegister    <-- Direct register write
```

### RemoteService

CentauriControl publishes a `CentauriControlRemoteInterface` service that other DEXTs (Alpha/Beta) connect to:

```
IODriverKitPublishEntitlementsKey: com.apple.driver.centauri.publish
IOUserClass: CentauriControlRemoteInterface
```

This is the inter-DEXT communication channel. The `com.apple.driver.centauri.publish` entitlement gates who can connect.

## Firmware Boot Process

### Execution Stages

The Centauri chip has a multi-stage boot process:

| Stage | Value | IPC Stage | Purpose |
|-------|-------|-----------|---------|
| rom | 0 | rom | ROM bootloader |
| boot | 1 | boot | First-stage bootloader |
| os | 2 | os | Main OS firmware |
| abort | 3 | -- | Error/abort state |
| preboot | 4 | -- | Pre-boot initialization |
| lpm-boot | 6 | lpm-boot | Low-power mode boot |
| lpm-os | 7 | lpm-os | Low-power mode OS |

### ROM Stage (Secure Boot)

The ROM stage exposes client registers for secure boot:

| Register | Offset | Length | Purpose |
|----------|--------|--------|---------|
| domain_mode | 0x8004 | 4 | Security domain mode |
| chip_info | 0x8008 | 4 | Chip identification |
| ecid | 0x800C | 8 | Unique chip ID (ECID) |
| boot_nonce_hash | 0x8014 | 32 | Boot nonce hash (SHA-256) |
| boot_nonce | 0x8034 | 8 | Boot nonce value |
| boot_mode | 0x803C | 4 | Boot mode selection |
| host_platform_id | 0x804C | 4 | Host platform identifier |

#### Image Loading Registers

| Register | Offset | Purpose |
|----------|--------|---------|
| image_response | 0x8040 | Firmware response code |
| image_address_lo | 0x8044 | DMA address for FW image (low) |
| image_address_hi | 0x8048 | DMA address for FW image (high) |
| image_size | 0x804C | Size of firmware image |
| image_doorbell (rom) | 0x9000 | ROM stage doorbell |
| image_doorbell (boot) | 0x9070 | Boot stage doorbell |

Success code: 1, Failure codes: [2, 3, 4, 5, 6, 7]

`image_table: true` -- indicates images are loaded via an image table structure, not raw binary.

### BAR / Register Map

| Register | Offset | Purpose |
|----------|--------|---------|
| exec_stage | 0x8000 | Execution stage |
| ipc_status | 0x8010 | OS IPC status |
| context_info_lo | 0x8014 | Context info DMA (low) |
| context_info_hi | 0x8018 | Context info DMA (high) |
| window_base_lo (os) | 0x4014 | DMA window base (low) |
| window_base_hi (os) | 0x4018 | DMA window base (high) |
| window_size (os) | 0x401C | DMA window size |
| sleep_control | 0x9078 | Sleep control |
| ipc_control | 0x907C | IPC control |
| ringdb base | 0x9000 | Doorbell registers (13 entries) |
| SystemEvents db | 0x909C | System events doorbell |

### Transfer Rings (13 rings)

| Ring | ID | Direction | Size | Resource |
|------|----|-----------|------|----------|
| binlogger-tx | 1 | TX | 16 | binlogger |
| binlogger-rx | 2 | RX | 16 | binlogger |
| cchi-tx | 3 | TX | 16 | cchi |
| cchi-rx | 4 | RX | 16 | cchi |
| dbg-rx | 5 | RX | 16 | dbg |
| coexlogger-rx | 8 | RX | 4 | coexlogger |
| loopback-tx | 9 | TX | 2 | loopback |
| loopback-rx | 10 | RX | 2 | loopback |
| aonsensed-tx | 11 | TX | 4 | aonsensed |
| aonsensed-rx | 12 | RX | 4 | aonsensed |

### Resources

| Resource | Purpose |
|----------|---------|
| boot | Firmware image loading |
| binlogger | Binary logging |
| cchi | Centauri Chip Host Interface |
| dbg | Debug |
| coexlogger | WiFi/BT coexistence logging |
| loopback | Loopback testing |
| aonsensed | Always-On Sense daemon |
| SystemEvents | System event notifications |

## CentauriControl-Specific Symbols

```cpp
// Core lifecycle
CentauriControl::Start_Impl(IOService*)
CentauriControl::Stop_Impl(IOService*)
CentauriControl::init()
CentauriControl::free()
CentauriControl::NewUserClient_Impl(uint, IOUserClient**)

// Chip management
CentauriControl::CreateChipObject()
CentauriControl::SetChipIdentifiersInRegistry()
CentauriControl::EnablePTM()
CentauriControl::SetASPMState(bool)

// Memory access (CRITICAL SECURITY)
CentauriControl::WriteMem32(uint, uint)
CentauriControl::ReadMem32(uint, uint*) const

// Reset management
CentauriControl::DoReset()
CentauriControl::ResetDone()
CentauriControl::PrepareForReset(bool)
CentauriControl::PrepareChipForReset(uint)
CentauriControl::ResetCompletion(block_pointer, int, bool)
CentauriControl::HandleChipCrashTimeout()

// Firmware & diagnostics
CentauriControl::ExecStageChanged(uint)
CentauriControl::FiqCompletion(int)
CentauriControl::CoredumpCompletion(int, OSDictionary*, uint8, OSDictionary*)
CentauriControl::CrashlogCompletion(int, OSDictionary*, uint8, OSDictionary*)
CentauriControl::CollectDiagnosticsForRemote(CentauriRemoteSubsystemID, void*, CentauriRemoteDiagnosticsType, OSDictionary*)
CentauriControl::CollectDiagnosticsForSubsystem(CentauriSubsystemID, CentauriDiagnosticsType, OSDictionary*, block_pointer)
CentauriControl::CollectLogsFatal(OSDictionary**, OSDictionary*, OSString**)
CentauriControl::CollectLogsFatalOnDefaultQueue(OSDictionary**, OSDictionary*)
CentauriControl::DerivedCollectLogs(uint, const char*)
CentauriControl::DerivedCollectManagerLogs(OSDictionary*)

// Remote subsystem management
CentauriControl::WaitForRemote()
CentauriControl::FetchMemSwapInfo(CentauriRemoteSubsystemID)
CentauriControl::ReportRemoteError(CentauriRemoteSubsystemID, uint)
CentauriControl::SetupMemSwapRegions(OSData*)
CentauriControl::AllocateSecondaryMemory(uint)

// Recovery
CentauriControl::StartDextRecovery()
CentauriControl::TriggerClientLaunch()
CentauriControl::TriggerReenumeration()
CentauriControl::RegisterServiceOrStartDextRecovery()
CentauriControl::UserClientTerminated()

// Diagnostics MSI
CentauriControl::InitializeDiagnosticsMSI()
CentauriControl::DiagnosticsInterruptOccurred_Impl(OSAction*, uint64, uint64)
CentauriControl::DerivedInterruptOccurred()

// Power
CentauriControl::DerivedSetPowerState(uint)

// Error handling
CentauriControl::CentauriManagerErrorHandler_Impl(OSAction*, CentauriManagerErrorEventType, uint64)
CentauriControl::SetCrashlogHandler(block_pointer)
CentauriControl::CancelCrashlogHandler()
CentauriControl::ClientCrashlogHandler(OSDictionary*)

// Analytics
CentauriControl::SendTimeSinceLastFLRAnalyticsv()
CentauriControl::WakeupLoggerQueue()
CentauriControl::GetSharedEndpointInfo()
CentauriControl::ClientClose(const void*)
```

## CentauriRemoteInterface (Inter-DEXT IPC)

The `CentauriRemoteInterface` class mediates between CentauriControl and the Alpha/Beta subsystems:

```cpp
CentauriRemoteInterface::Open(CentauriRemoteSubsystemID, uint64, OSAction*, ...)
CentauriRemoteInterface::Close(CentauriRemoteSubsystemID, uint64, ...)
CentauriRemoteInterface::ReportError(CentauriRemoteSubsystemID, uint64, uint, ...)
CentauriRemoteInterface::CollectDiagnostics(...)
CentauriRemoteInterface::CollectLogsCompletion(...)
CentauriRemoteInterface::CollectLogsCallback(...)
CentauriRemoteInterface::CompletionCallback(...)
CentauriRemoteInterface::ChipResetCallback(...)
CentauriRemoteInterface::WatchdogCallback(...)
CentauriRemoteInterface::MemSwapCallback(...)
CentauriRemoteInterface::FetchMemSwapInfo(...)
```

## Security Analysis

### Critical: Firmware Loading Path

CentauriControl is the **only** subsystem that handles firmware loading. The boot sequence is:

1. ROM stage reads `ecid`, `chip_info`, `boot_nonce_hash`, `domain_mode`
2. Host uploads firmware image via `sendImage` (through BootUserClient)
3. ROM validates image (image_response: success=1, failures=2-7)
4. Boot stage runs, loads main firmware
5. OS stage activates IPC rings

The `AirshipCentauriHelperBootUserClient` methods are the most security-sensitive:

- **sendImage**: Uploads firmware to coprocessor via DMA. Parameters: `(OSAction*, IOMemoryDescriptor, uint, uint)`. The IOMemoryDescriptor contains the firmware image. If size validation is weak, buffer overflow in DMA.
- **readRegister/writeRegister**: Take an `OSString` selector + offset + size. The `getRegisterNameForSelector` method maps selectors to register names. Arbitrary register read/write if selector validation fails.
- **cancelSendImage**: Race condition potential with sendImage.

### Critical: WriteMem32 / ReadMem32

`CentauriControl::WriteMem32(uint offset, uint value)` and `ReadMem32(uint offset, uint* value)` provide direct 32-bit MMIO access to the Centauri chip. These are called from the control subsystem's own code, not directly from UserClient, but any logic bug leading to controlled offset/value would give arbitrary chip memory write.

### Loopback Ring

The `loopback-tx` and `loopback-rx` rings (2 entries each, 4096B transfers) are explicitly for **testing**. These are present in production firmware and could provide a testing/debug interface if reachable.

### Always-On Sense (aonsensed)

The `aonsensed-tx` and `aonsensed-rx` rings handle always-on sensor data. This runs even in low power mode and processes sensor data that could be from external (potentially hostile) RF sources.

### CCHI (Centauri Chip Host Interface)

The `cchi-tx/rx` rings with 1024-byte footers are the primary command interface to the chip. They operate in both `os` and `lpm-os` exec stages, meaning they're active even in low-power mode.

### LPM (Low Power Mode) Attack Surface

CentauriControl uniquely supports `lpm-boot` and `lpm-os` stages, meaning the chip maintains IPC connectivity even in system sleep. The LPM window has its own register set:

```
lpm window_base_lo: 0x4014
lpm window_base_hi: 0x4018
lpm window_size: 0x401C
lpm ipc_control: 0x907C
```

This creates an **always-on attack surface** -- the chip can receive and process commands even when the system appears to be sleeping.

### SystemEvents Doorbell

The `SystemEvents` doorbell (offset 0x909C, vector 1) provides a separate notification channel for system-level events. This is distinct from the regular ring doorbell and could potentially be triggered by crafted firmware behavior.

### FIQ Completion

`CentauriControl::FiqCompletion(int)` -- FIQ (Fast Interrupt Request) handling. FIQs are the highest priority ARM interrupt. A controlled FIQ could disrupt normal interrupt processing.

### Inter-DEXT Trust

CentauriControl trusts Alpha and Beta through the `CentauriRemoteInterface`. The entitlement gate is `com.apple.driver.centauri.publish`. If a compromised Alpha/Beta DEXT can call into Control, it could:
- Trigger chip resets
- Collect crashlogs/coredumps
- Access memory swap regions
- Report errors causing diagnostic collection

### Positive Security Properties

1. Multi-stage secure boot (ROM -> boot -> OS with image validation)
2. App-sandbox enforced
3. No `allow-any-userclient-access`
4. No `test-driver` entitlement
5. Entitlement-gated inter-DEXT communication
6. Structured IPC with explicit ring configurations
7. ECID + boot nonce + nonce hash -- AP-level secure boot validation
8. Image table format (not raw binary loading)
9. Standard xzone allocator (not embedded TLSF)

### make_installer.sh Finding

The `CentauriManager.framework` ships a `make_installer.sh` build script in production. This script references internal build paths and project structure:
- Projects: Airship, Airship_driverkit, AppleCentauri, AppleCentauri_driverkit, AppleCentauriDexter_driverkit, AppleConvergedFirmwareUpdater, CentauriUpdater, CoreCapture, BluetoothControllerAccess, ACIWiFiDeviceUtils
- Also references `AppleCentauriManager.kext` (kernel extension, possibly legacy)
- Internal radar: `rdar://119681165`

This is an information leak -- internal build infrastructure details shipped in production.

## Comparison: CentauriControl vs Sunrise

| Aspect | Sunrise | CentauriControl |
|--------|---------|-----------------|
| Boot Model | Single-stage FW load | Multi-stage secure boot (ROM/boot/OS/LPM) |
| FW Validation | Minimal (assertion crash) | Image table + response codes (6 failure types) |
| Chip Access | btmtk USB/PCIe commands | Structured ACIPC + WriteMem32/ReadMem32 |
| Subsystem Model | Monolithic | Tri-DEXT (Control/Alpha/Beta) with RemoteInterface |
| LPM Support | None | Full LPM boot + LPM OS stages |
| Coprocessor Logging | None | CoProcBinaryLogger framework |
| Reset Recovery | Manual | Automatic DEXT recovery + re-enumeration |
| Secure Boot | NO | YES (ECID, nonce hash, domain mode) |

## Recommended Next Steps

1. **Extract AirshipCentauriHelperBootUserClient from shared cache** for full sendImage disassembly
2. **Analyze readRegister/writeRegister selector mapping** -- which registers are exposed?
3. **Test loopback ring accessibility** -- is it reachable from any UserClient?
4. **Analyze ROM stage failure codes (2-7)** -- do they reveal useful error information?
5. **Test LPM attack surface** -- can IPC rings be accessed during system sleep?
6. **Investigate CentauriSubsystem::test(uint)** method -- what does it do?
7. **Map memory swap regions** -- what memory is shared between host and chip?
8. **Fuzz CCHI ring** commands -- this is the primary command interface
