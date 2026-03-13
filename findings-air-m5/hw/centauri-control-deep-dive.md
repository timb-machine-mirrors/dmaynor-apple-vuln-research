# AppleCentauriControl Deep Reverse-Engineering

## Binary Overview

| Property | Value |
|----------|-------|
| Path | `/System/Library/DriverExtensions/AppleCentauriControl.dext/AppleCentauriControl` |
| Size | 134,976 bytes (~132 KB) |
| Architecture | Universal: x86_64 + arm64e |
| Type | Mach-O DEXT (stub binary) |
| Bundle ID | `com.apple.driver.AppleCentauriControl` |
| Platform | DriverKit 25.3 |
| Build Version | 2719 |
| PCI Match | `0x1901106b` or `0x1900106b` (Apple Centauri Control) |
| MSI Count | 3 + 1 diagnostics |
| Target | J813AP (MacBook Air M5) |

## Architecture

CentauriControl is the **coordinator** for the Centauri N1 tri-function chip. It manages chip lifecycle, firmware loading, WiFi/BT coexistence, and inter-subsystem communication.

### Centauri N1 — Three PCI Functions

| Function | Device ID | Role | MSIs | Driver |
|----------|-----------|------|------|--------|
| 0 | 0x1901 | Control/Coex/Boot | 3+1 | AppleCentauriControl |
| 1 | 0x1902 | WiFi (802.11be) | 10+6 | AppleCentauriAlpha |
| 2 | 0x1903 | Bluetooth (N1) | 2 | AppleCentauriBeta |

### Shared Cache Frameworks

1. **CentauriControl.framework** — main control logic
2. **CentauriManager.framework** — orchestrator coordination
3. **AirshipCentauriHelperServices.framework** — UserClient helpers
4. **CentauriDebug.framework** — debug/logging subsystem
5. **CoProcBinaryLogger.framework** — firmware binary log extraction

## Entitlements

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

Notable:
- `driverkit.allows-publish` — publishes nubs for Alpha/Beta/Manager to match
- `coprocessor-logging` — coprocessor log infrastructure access
- **NO** `allow-any-userclient-access` — requires proper client gating
- **NO** `test-driver` — no debug bypass
- App sandbox enforced

## Class Hierarchy

```
CentauriControl -> CentauriSubsystem -> IOService -> OSObject
  Critical Methods:
    - WriteMem32(uint offset, uint value)          ← raw MMIO write
    - ReadMem32(uint offset, uint* value)           ← raw MMIO read
    - MemoryReadBAR4(uint offset, uint size, buf)   ← Bulk read from BAR4
    - ExecStageChanged(uint)                        ← Firmware stage transitions
    - GetFirmwareState(uint64_t*)
    - IsSartEnabled()                               ← DMA protection check
    - DoReset() / PrepareChipForReset(uint)
    - TriggerReenumeration()
    - FetchMemSwapInfo(CentauriRemoteSubsystemID)
    - CollectDiagnosticsForRemote(...)
    - TriggerPanic(OSString*)                       ← Can trigger chip panic
```

## IOKit Service Tree (Live)

```
IOPCIDevice (pci106b,1901, class FF0000)
  └── CentauriControl (IOUserService)
        ├── CCPipe "DriverLogs" (256KB, CCLogPipe)
        │     └── CCLogStream "loggerstream"
        ├── CCPipe "StateSnapshots" (16KB, CCDataPipe)
        │     └── CCDataStream "FaultReporter"
        ├── CCFaultReporter
        ├── CentauriControlRemoteInterface (IOUserService)
        │     [publish entitlement: com.apple.driver.centauri.publish]
        └── AirshipDriverDKControl (IOUserService)
              ├── Chipset: t2026, Vendor: Centauri, Role: CentauriControl
              ├── CoProcBinaryLogger
              ├── CentauriDebug
              │     ├── CCPipe "DebugDriverLogs" (128KB)
              │     └── CCPluginNubControl → CentauriDebugPluginCC
              │           └── CCPipe "CoexFirmwareLogs" (128KB, PCAP, 10MB×20 rotation)
              └── CentauriControlSystemEvents
```

## UserClient Attack Surface

### 6 Primary UserClients

| # | UserClient | Exposed Methods | Access Gate |
|---|-----------|-----------------|-------------|
| 1 | **CentauriControlUserClient** | NewUserClient dispatch | IOUserService (DriverKit gating) |
| 2 | **AirshipCentauriHelperBootUserClient** | open, close, sendImage, readRegister, writeRegister | IOUserService (DriverKit gating) |
| 3 | **AirshipCentauriHelperInterfaceUserClient** | open, close, setBufferInfo, startRx, startTx, flushTx, refillRx | IOUserService (DriverKit gating) |
| 4 | **AirshipCentauriHelperMemregionUserClient** | open, close, memregion_map/unmap/activate | IOUserService (DriverKit gating) |
| 5 | **AirshipCentauriHelperTimesyncUserClient** | open, close | IOUserService (DriverKit gating) |
| 6 | **CentauriControlRemoteInterface** | Inter-driver comms | `com.apple.driver.centauri.publish` |

### BootUserClient Dispatch Table (8 methods)

| Selector | Method | Parameters | Security Impact |
|----------|--------|-----------|-----------------|
| 0 | dispatch_open | OSAction, OSString | Session setup |
| 1 | dispatch_close | — | Cleanup |
| 2 | dispatch_cancelOpen | — | Cancel |
| 3 | **dispatch_sendImage** | OSAction, IOMemoryDescriptor, uint, uint | Firmware injection vector |
| 4 | dispatch_cancelSendImage | — | Cancel send |
| 5 | **dispatch_readRegister** | OSString name, uint offset, uint size, void* | PCI BAR register read |
| 6 | **dispatch_writeRegister** | OSString name, uint offset, uint size, void* | PCI BAR register write |
| 7 | dispatch_setStopHandler | OSAction | Stop callback |

### MemregionUserClient — Memory Mapping Functions

Low-level shared memory operations:
- `airship_acipc_memregion_create` / `_destroy`
- `airship_acipc_memregion_map` / `_unmap`
- `airship_acipc_memregion_activate`
- `airship_acipc_memregion_set_backing_memory`
- `airship_acipc_memregion_get_state` / `_create_state_monitor`

## WriteMem32/ReadMem32 Access Path

### Direct Memory Access Chain

```
UserClient (ExternalMethod)
  → BootUserClient::dispatch_readRegister(name, offset, size, buf)
    → readRegister(OSString* name, uint, uint, void*)
      → CentauriControl::ReadMem32(offset, value_out)
        → [PCI BAR MMIO read]

UserClient (ExternalMethod)
  → BootUserClient::dispatch_writeRegister(name, offset, size, data)
    → writeRegister(OSString* name, uint, uint, void*)
      → CentauriControl::WriteMem32(offset, value)
        → [PCI BAR MMIO write]
```

### Register Name Gating

`getRegisterNameForSelector(uint64_t)` maps selectors to register names. This provides a whitelist-style access control — the selector maps to a pre-defined register name, which is then used for the read/write. Direct arbitrary offset access may not be possible without a valid selector mapping.

**Critical questions**:
1. Is offset validated against the register name's allowed range?
2. How many register names are in the whitelist?
3. Can arbitrary data be written, or is the value also constrained?

## PCI BAR Layout

CentauriControl (0x1901) BAR configuration:
- **BAR0**: Configuration/control registers
- **BAR1**: 64-bit prefetchable memory mapped at `0x18200000000` region

### PCI Capabilities

| Capability | Offset | Notes |
|-----------|--------|-------|
| Power Management | 0x40 | |
| MSI | 0x50 | 3+1 vectors |
| PCI Express | 0x70 | |
| AER (Error Reporting) | 0x100 | |
| Virtual Channel | 0x148 | |
| L1 PM Substates | 0x17C | |
| PTM | 0x28C | Precision Time Measurement |
| VSEC (Vendor-Specific) | 0x298 | Apple-proprietary |

## Firmware Architecture

### ftab.bin: 34.4 MB Monolithic Firmware (47 sections)

Stored on Preboot volume in Apple `rkos` container format. Key sections:

| Tag | Size | Description |
|-----|------|-------------|
| rkos | 856 KB | RTKit OS (primary) |
| rkol | 799 KB | RTKit OS (low-power) |
| aciw | 2.4 MB | WiFi firmware |
| acib | 1.8 MB | BT firmware |
| phyb | 271 KB | PHY firmware |
| crta | 27 KB | Certificate/crypto data |
| _wfa/_wma | 3 MB each | WiFi calibration |
| bver | 66 B | Build version |
| wfrd | 37 KB | Regulatory data |
| P002-P019 | 283-401 KB | Platform calibration (6 entries) |
| + 30 more | Various | Per-band LP/PP/monitor/test variants |

### Three-Layer Firmware Validation

1. **IMG4 manifests** — per-device (`centauri.j813ap.im4m`), same trust as iBoot
   - `insecure.im4m` variant exists (security-relevant for research)
2. **IOFileValidation** — SHA-based content verification
   - Debug bypass: `iofilevalidation.debug.csr-access` (SIP disabled)
   - Skip option: `iofilevalidation.skip-key-sha`
3. **Chip-side** — image response codes from chip bootloader

### Boot Sequence

1. CentauriControl::Start_Impl() → CreateChipObject() → TriggerClientLaunch()
2. BootUserClient::open() → establishes ACIPC boot channel
3. Firmware loading loop: sendImage() → chip ACK → ExecStageChanged() → next section
4. Post-boot: Alpha (WiFi) and Beta (BT) attach to published services

### Firmware Coordination

```
                    ┌─────────────────────────────┐
                    │   Centauri N1 Chip (t2026)   │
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
              ┌─────────────────────┼───────────────────┐
              │                     │                     │
        CentauriAlpha         CentauriControl        CentauriBeta
         (0x1902)              (0x1901)               (0x1903)
                                    │
                         AppleCentauriManager
                      (top-level orchestrator)
```

## Coexistence Logging

CentauriControl hosts the WiFi/BT coexistence logger:
- `CoexFirmwareLogs` pipe: **PCAP format**, 128KB pipe, 10MB files × 20 rotation = 200MB
- Transport: `coexlogger-rx` (4 transfer rings, 4096B each)
- Accessible via `CCDataPipeUserClient`

This data reveals WiFi/BT arbitration decisions — useful for understanding timing and channel allocation behavior.

## Security Assessment

### HIGH RISK

**H1: BootUserClient readRegister/writeRegister**
Direct PCI BAR MMIO read/write via ExternalMethod. Even with register name gating (`getRegisterNameForSelector`), this provides chip register access. The exact access control depends on:
- Whether IOServiceOpen to the BootUserClient is blocked for unprivileged
- How many register names are whitelisted
- Whether offset/size are validated within each register's range

**H2: sendImage firmware loading**
Firmware delivery to chip via ExternalMethod. Production firmware requires IMG4 signature, but:
- `insecure.im4m` manifests exist for this device
- `iofilevalidation.debug.csr-access` bypass available with SIP disabled
- Chip bootloader's ftab.bin parser is a fuzzing target

**H3: MemregionUserClient shared memory**
Shared memory regions between host and firmware. Corruption enables DMA attacks, firmware state manipulation, or host memory disclosure.

### MEDIUM RISK

**M1: IsSartEnabled() — DMA protection may not always be active**
SART protects against arbitrary DMA. If inactive during boot stages, unrestricted DMA is possible.

**M2: Coex PCAP logs expose internal state**
200MB of WiFi/BT arbitration data in PCAP format accessible via CoreCapture.

**M3: TriggerPanic(OSString*)**
Exported method to trigger chip panic. Access control needs verification.

### Comparison vs Neo

| Aspect | Neo (A18 Pro) | Air M5 (CentauriControl) |
|--------|--------------|-------------------------|
| WiFi/BT coordination | MediaTek proprietary | Apple ACIPC + RemoteInterface |
| Firmware signing | Not observed (MT7932) | IMG4 + IOFileValidation + chip-side |
| Register R/W | Not exposed | BootUserClient dispatch |
| Memory sharing | TLSF allocator in DEXT | ACIPC memregion (structured) |
| Coex logging | Not present | PCAP stream via CoreCapture |
| Error handling | DEXT crash → kernel panic | Graceful recovery + reenumeration |
| Debug code | JTAG, ATE, MFG in production | CentauriDebugTransportTest |

### CRITICAL GAP: IOServiceOpen Not Yet Tested

The WiFi probe confirmed all CentauriAlpha services are blocked from unprivileged. **CentauriControl's UserClients have NOT been tested.** The BootUserClient, MemregionUserClient, InterfaceUserClient, and TimesyncUserClient on the Control function need explicit IOServiceOpen testing.

## Recommended Next Steps

1. **IOServiceOpen probe for Control UserClients** — determine if readRegister/writeRegister/sendImage are reachable
2. **Binary analysis of getRegisterNameForSelector** — enumerate register whitelist
3. **SART state monitoring** — when is DMA protection active/inactive?
4. **insecure.im4m analysis** — what does this manifest allow?
5. **ftab.bin parser fuzzing** — target chip bootloader
6. **Coex PCAP capture** — analyze arbitration data for info leakage
