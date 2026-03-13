# AppleCentauriBeta (Bluetooth) Deep Reverse-Engineering

## Binary Overview

| Property | Value |
|----------|-------|
| Path | `/System/Library/DriverExtensions/AppleCentauriBeta.dext/AppleCentauriBeta` |
| Size | 134,848 bytes (~132 KB) |
| Architecture | Universal: x86_64 + arm64e |
| Type | Mach-O DEXT (stub binary) |
| Bundle ID | `com.apple.driver.AppleCentauriBeta` |
| Platform | DriverKit 25.3 |
| Signing | Software Signing -> Apple Code Signing CA -> Apple Root CA |
| Signed | Jan 16, 2026 |
| EnableCoreDumps | true |
| PCI Match | `0x1903106b 0x1181106b` (Apple N1 silicon, Vendor 106b) |
| MSI Count | 2 |

## Architecture: Stub Binary + Shared Cache

**Critical finding**: The DEXT binary is a minimal stub (~132KB) containing only `_DummySymbol` and `__mh_execute_header`. All actual driver code lives in private frameworks loaded from the DriverKit shared cache:

```
/System/Volumes/Preboot/Cryptexes/OS/System/DriverKit/System/Library/dyld/dyld_shared_cache_arm64e
```

### Linked Frameworks

1. **CentauriBeta.framework** - Bluetooth subsystem implementation
2. **AirshipCentauriHelperServices.framework** - UserClient implementations, IPC helpers
3. **CentauriDebug.framework** - Debug ring buffer, firmware log capture
4. **DriverKit.framework** - Base DriverKit runtime

### Source Code Layout (from build paths)
```
AppleCentauri_driverkit/CentauriSubsystem/CentauriSubsystem.cpp
AppleCentauri_driverkit/CentauriSubsystem/CentauriSubsystemUserClient.cpp
```

Project name: `AppleCentauri-1` (version 1 -- first generation)

## Class Hierarchy

From symbol analysis of the DriverKit shared cache:

```
IOService
  -> CentauriSubsystem (base class for Alpha/Beta/Control)
       -> CentauriBeta (Bluetooth-specific subclass)
       -> CentauriAlpha (WiFi-specific subclass)
       -> CentauriControl (Multi-function manager)
  -> CentauriSubsystemPCI (PCIe BAR management)
  -> CentauriDebug (firmware debug log handler)
  -> CentauriDebugNub (debug ring nub)
  -> AirshipDriverDK (transport layer)

IOUserClient
  -> CentauriBetaUserClient (BT-specific, entitlement-gated)
  -> AirshipCentauriHelperInterfaceUserClient (data transfer)
  -> AirshipCentauriHelperMemregionUserClient (memory regions)
  -> AirshipCentauriHelperTimesyncUserClient (time synchronization)
```

## Entitlements

```
com.apple.developer.driverkit                          = true
com.apple.developer.driverkit.transport.pci            = true
com.apple.driver.centauri.publish                      = true
com.apple.private.corecaptureclient.driverkit          = true
com.apple.private.custom-coredump-location             = "AppleCentauriBeta-dextcrash-%P.%T.core"
com.apple.private.driverkit.driver-launch-configuration = true
com.apple.private.enable-coredump-on-panic             = "cent-beta"
com.apple.security.app-sandbox                         = true
```

### Security Comparison vs Sunrise

| Entitlement | Sunrise | CentauriBeta |
|-------------|---------|-------------|
| `allow-any-userclient-access` | YES (dangerous) | NO (absent) |
| `test-driver` | YES (dangerous) | NO (absent) |
| `app-sandbox` | NO | YES |
| `files.absolute-path.read-write /cores/` | YES | NO |

**Verdict**: CentauriBeta removes both of Sunrise's most dangerous entitlements. The `allow-any-userclient-access` removal means UserClient access now requires a proper entitlement check. The `test-driver` entitlement removal means no test/debug bypass in production. App-sandbox is now enforced.

## IOKit Personalities / UserClient Interfaces

CentauriBeta exposes 6 UserClient classes:

1. **CentauriBetaUserClient** - Main BT control interface (IOUserClass in CentauriUserClientProperties)
2. **AirshipCentauriHelperInterfaceUserClient** - Data transfer (Tx/Rx ring management)
3. **AirshipCentauriHelperMemregionUserClient** - Memory region sharing
4. **AirshipCentauriHelperTimesyncUserClient** - Time synchronization
5. **CCDataPipeUserClient** - CoreCapture data pipe
6. **CCLogPipeUserClient** - CoreCapture log pipe

### UserClient ExternalMethod Dispatch

From symbol analysis, the **AirshipCentauriHelperInterfaceUserClient** exposes 10 dispatch methods:
- `dispatch_open`
- `dispatch_close`
- `dispatch_cancelOpen`
- `dispatch_setStopHandler`
- `dispatch_setBufferInfo`
- `dispatch_startRx`
- `dispatch_startTx`
- `dispatch_flushTx`
- `dispatch_refillRx`
(All follow DriverKit `IOUserClientMethodDispatch` pattern)

The **CentauriBetaUserClient** itself does NOT export its own ExternalMethod -- it inherits from `CentauriSubsystemUserClient` which implements `NewUserClient_Impl`. The previous probe returned `kIOReturnNoResources`, confirming entitlement gating is active.

## Firmware / IPC Interface (ACIPC Protocol)

The firmware interface uses Apple's **ACIPC** (Apple Coprocessor IPC) protocol, NOT the MediaTek btmtk protocol used by Sunrise.

### Transport Configuration (from t2026-CentauriBeta.plist)

| Property | Value |
|----------|-------|
| Protocol | `acipc` |
| Chipset | `t2026` |
| Vendor | `Centauri` |
| Role | `CentauriBeta` |
| IPC Version | 768 (0x300) |
| Doorbell Count | 16 (index mode) |
| Doorbell Register | Bank 0, Offset 0x1000 |

### Transfer Rings (16 total)

| Ring | ID | Direction | Size | Footer | Resource |
|------|----|-----------|------|--------|----------|
| hci-tx | 1 | TX | 5 | 260 | hci |
| hci-rx | 7 | RX | 17 | 260 | hci |
| acl-tx | 2 | TX | 9 | 2592 | acl |
| acl-rx | 8 | RX | 9 | 2592 | acl |
| sco-tx | 3 | TX | 9 | 724 | sco |
| sco-rx | 9 | RX | 9 | 724 | sco |
| le-tx | 4 | TX | 17 | 256 | le |
| le-rx | 10 | RX | 17 | 256 | le |
| lea-tx | 5 | TX | 9 | 260 | lea |
| lea-rx | 11 | RX | 9 | 268 | lea |
| lla-tx | 6 | TX | 5 | 1024 | lla |
| lmp-rx | 13 | RX | 17 | 260 | lmp |
| debug-rx | 12 | RX | 128 | 1024 | debug |
| tsi-tx | 14 | TX | 9 | 1304 | tsi |
| tsi-rx | 15 | RX | 9 | 1304 | tsi |

### HCI Interface

Unlike Sunrise which used MediaTek's btmtk HCI layer, CentauriBeta uses native ACIPC-based HCI:
- Dedicated `hci-tx` (ID 1) and `hci-rx` (ID 7) transfer rings
- In-place transfers (DMA buffers managed by firmware)
- Doorbell moderation: 1000us interval, 50us leeway

### BAR / Register Map

| Register | Offset | Purpose |
|----------|--------|---------|
| ipc_status | 0x000 | IPC status readback |
| context_info_address_lo | 0x004 | Context info DMA addr (low) |
| context_info_address_hi | 0x008 | Context info DMA addr (high) |
| window_base_lo | 0x00C | DMA window base (low) |
| window_base_hi | 0x010 | DMA window base (high) |
| window_size | 0x014 | DMA window size |
| exec_stage | 0x018 | Execution stage readback |
| doorbell base | 0x1000 | Doorbell registers (16 entries) |
| sleep_control | 0x1078 | Sleep control |
| ipc_control | 0x107C | IPC control |

### Errata

- `ring_header_footer_scaling`: true (workaround for hardware bug)
- `window_base_mask`: 0xFFFFFFFFFF (40-bit address mask)

## Security Analysis

### Positive Findings (vs Sunrise)

1. **No `allow-any-userclient-access`**: UserClient access is properly entitlement-gated
2. **No `test-driver` entitlement**: No debug bypass in production
3. **App-sandbox enforced**: DEXT runs sandboxed
4. **No TLSF allocator**: Uses DriverKit's standard xzone malloc (libmalloc_driverkit)
5. **No JTAG references**: No `jtag_detect_enable` or similar exports
6. **No MediaTek code**: Entirely Apple-native code, no third-party firmware handling bugs
7. **Proper IPC protocol**: ACIPC with structured ring buffers, not ad-hoc HCI frame parsing
8. **CentauriBeta is minimal**: Only 6 symbols exported -- init, free, Start_Impl, Dispatch, _Dispatch, SetResetHint

### Concerns / Attack Surface

1. **CentauriDebugTransportTest in production**: The string `CentauriDebugTransportTest` and `OSAction_CentauriDebugTransportTest_NotifyTimeout` are present in the shared cache. This is test transport code shipped in production -- potential debug surface.

2. **sendImage interface**: `AirshipCentauriHelperBootUserClient::sendImage` and `cancelSendImage` -- firmware image loading through UserClient. The `dispatch_sendImage` is in the ExternalMethod table. If the image validation is weak, this is a firmware injection vector. The boot user client also exposes:
   - `dispatch_readRegister` -- direct register reads
   - `dispatch_writeRegister` -- direct register writes
   These are extremely powerful primitives if accessible.

3. **WriteMem32 / ReadMem32**: `CentauriControl::WriteMem32(uint, uint)` and `CentauriControl::ReadMem32(uint, uint*)` -- direct 32-bit memory read/write to the coprocessor. Used by the control subsystem.

4. **TriggerPanic exported**: `CentauriSubsystem::TriggerPanic(OSString*)` -- can trigger kernel panic with a string argument. Must verify access control.

5. **CentauriSubsystem::test(uint)**: A `test` method is exported. Purpose unclear but present in production.

6. **Debug Ring Configuration**: Debug ring 0 with 128 entries, 1024-byte footer, captures firmware logs. CoreCapture pipes configured with `LogPolicyCapture: false` but `isEnabled: true`.

7. **Assertion patterns**: Multiple assertion failure strings present in shared cache, indicating runtime checks exist. However, assertion crashes in DriverKit DEXTs cause the DEXT to restart, not kernel panic (improvement over kext model).

8. **FPGA configurations ship in production**: `t2026-CentauriBeta_BetaPrimeFPGA.plist` with different register offsets (e.g., doorbell at offset 0x0E000000 vs 0x1000). These FPGA configs suggest pre-silicon hardware support code is still present.

### Comparison Summary: CentauriBeta vs Sunrise

| Category | Sunrise (Neo) | CentauriBeta (M5) |
|----------|--------------|-------------------|
| Binary Size | ~200KB + MediaTek | ~132KB stub + shared cache frameworks |
| Architecture | Monolithic DEXT | Modular (Subsystem + Airship + Debug) |
| Firmware Code | MediaTek btmtk (3rd party) | Apple ACIPC (1st party) |
| Allocator | TLSF embedded | xzone malloc (standard) |
| JTAG refs | jtag_detect_enable | None |
| UserClient gate | allow-any (NO check) | Entitlement required |
| Test entitlement | YES | NO |
| Sandbox | NO | YES |
| NULL deref risk | hci_ipc_send_frame | Unknown (code in shared cache) |
| SendImage validation | Assertion crash | sendImage via BootUserClient (needs analysis) |
| IPC Protocol | Ad-hoc HCI framing | Structured ACIPC rings |
| PCI Device IDs | MediaTek MT7922/7923 | Apple 0x1903106b / 0x1181106b |

### Recommended Next Steps

1. **Extract CentauriBeta.framework from shared cache** using `dyld_shared_cache_util -extract` or ipsw tool for full disassembly
2. **Analyze sendImage code path** in AirshipCentauriHelperBootUserClient for validation gaps
3. **Map readRegister/writeRegister** access control -- are these restricted to specific BAR regions?
4. **Fuzz ACIPC ring buffers** -- craft malformed transfer ring entries via the hci-tx ring
5. **Analyze CentauriSubsystemUserClient.cpp** implementation for ExternalMethod dispatch table size and validation
6. **Check if CentauriDebugTransportTest** paths are reachable in production
7. **Verify TriggerPanic** is not reachable from unprivileged context
