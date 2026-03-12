# Bluetooth DEXT Deep Dive — AppleSunriseBluetooth Binary Analysis

**Date:** 2026-03-12
**Phase:** 5.1 MediaTek MT7932 WiFi/BT Deep Dive
**Target:** Mac17,5 (J700AP), Apple A18 Pro (t8140), macOS 26 Tahoe
**Binary:** `/System/Library/DriverExtensions/com.apple.AppleSunriseBluetooth.dext/com.apple.AppleSunriseBluetooth`

---

## Summary

The AppleSunriseBluetooth DEXT is a 1.16 MB Universal Mach-O with **1,357 symbols** (931 text). It implements a MediaTek connac3 Bluetooth driver with **two UserClient classes exposing 11 ExternalMethod selectors** (9 on main client, 2 on IPC client). Critical findings: **JTAG detection is exported**, **PE_i_can_has_debugger is called** (debug hardware check), and the firmware loading stack includes **WMT command injection** and **DMA-based firmware patch loading** — all in a binary with `test-driver` and `allow-any-userclient-access` entitlements.

## Binary Statistics

| Metric | Value |
|--------|-------|
| Architecture | Universal (x86_64 + arm64e) |
| File size | 1,162,304 bytes (1.16 MB) |
| Total symbols | 1,357 |
| Text (code) symbols | 931 |
| Data symbols | ~426 |
| DriverKit classes | 8 (+ 4 OSAction variants) |
| Source path | `AppleSunriseBluetooth_driverkit/Sunrise/dale/gl_device.cpp` |

## DriverKit Class Hierarchy

### 8 Exported Classes
| Class | Role |
|-------|------|
| **AppleSunriseBluetooth** | Main BT controller |
| **AppleSunriseBluetoothClient** | UserClient (main) — **9 ExternalMethod selectors** |
| **AppleSunriseBluetoothIPC** | IPC protocol provider (HCI/ACL/SCO/ISO) |
| **AppleSunriseBluetoothIPCClient** | UserClient (IPC) — **2 ExternalMethod selectors** |
| **AppleSunriseFirmwareLoader** | Firmware loading (LoadFirmware/ReleaseFirmware) |
| **AppleSunriseHALClient** | Kernel HAL bridge |
| **AppleSunriseInterruptAction** | Interrupt handler |
| **AppleSunriseTimerAction** | Timer handler |

## CRITICAL: ExternalMethod Dispatch Tables

### AppleSunriseBluetoothClient — 9 Selectors

Static dispatch table at `sMethods` (0x100048648):

| Selector | Method | Input Checks | Notes |
|----------|--------|-------------|-------|
| **0** | `powerModule` | No scalar, no struct | Power module on/off |
| **1** | `open` | No scalar, no struct | Open client connection |
| **2** | `close` | No scalar, no struct | Close client connection |
| **3** | `powerCycle` | No scalar, no struct | Full power cycle of BT module |
| **4** | `coredumpModule` | No scalar, no struct | **Trigger firmware coredump** |
| **5** | `functionReset` | No scalar, no struct, different PAC flag | **PCIe Function Level Reset** |
| **6** | (empty) | — | Unused selector |
| **7** | `SendImage` | structureInputSize=0xFFFFFFFF | **Send firmware image — accepts arbitrary data** |
| **8** | `TimeSync` | scalarInputCount=1 | Time synchronization |

**CRITICAL FINDINGS:**
- **Selector 4 (coredumpModule)**: Any process can trigger a full firmware coredump to `/cores/`. The coredump includes MCU state, PC logs, and memory contents — potential information disclosure.
- **Selector 5 (functionReset)**: Any process can trigger a PCIe Function Level Reset of the BT controller. This is a denial-of-service primitive and could be used to force firmware reload.
- **Selector 7 (SendImage)**: Accepts arbitrary-length structured input (`structureInputSize=0xFFFFFFFF`). This sends a firmware image to the controller. If not properly validated, this could allow **firmware replacement**.
- **All selectors have no input validation checks** (scalar and struct counts are 0 except SendImage and TimeSync).

### AppleSunriseBluetoothIPCClient — 2 Selectors

Static dispatch table at `sMethods` (0x100048588):

| Selector | Method | Input Checks | Notes |
|----------|--------|-------------|-------|
| **0** | `read` | scalarInput=1, structInput=0xFFFFFFFF, structOutput=0xFFFFFFFF | Read from HCI/ACL/SCO/ISO channel |
| **1** | `write` | structInput=0xFFFFFFFF | Write to HCI/ACL/SCO/ISO channel |

**CRITICAL**: The IPC client provides direct **read/write access to BT protocol channels**. Each of the 4 protocol types (HCI, ACL, SCO, ISO) has its own IPC client instance. With `allow-any-userclient-access`, any process can potentially:
- **Read HCI events** (selector 0) — observe all BT traffic
- **Write HCI commands** (selector 1) — inject arbitrary HCI commands
- **Read/write ACL data** — access BT data channels
- **Read/write SCO audio** — tap or inject audio
- **Read/write ISO data** — manipulate LE Audio streams

## JTAG and Debug Hardware Detection

### JTAGDetectEnable (EXPORTED)
```
0000000100073060 S _JTAGDetectEnable
```
A **global exported symbol** for JTAG detection. This suggests the driver has JTAG-related functionality — potentially for manufacturing test or debug. The `S` (BSS/data segment) means it's a global variable that controls JTAG detection behavior.

### PE_i_can_has_debugger
The binary imports `_PE_i_can_has_debugger` — this is Apple's function to check if the system is in development/debug mode. Code paths gated on this function may behave differently on internal builds.

### isLoggingEnabled Debug Check
```
AppleSunriseBluetooth::isLoggingEnabled()::debuggable  (BSS static)
```
A static variable in `isLoggingEnabled()` called `debuggable` — likely caches the result of `PE_i_can_has_debugger`. Debug logging paths may expose additional information.

## Firmware Loading Stack

### connac3 Protocol (MediaTek)
The driver uses MediaTek's **connac3 firmware loading protocol**:

```
btmtk_load_rom_patch_connac3
  ├── btmtk_load_fw_patch_using_dma     (PCIe DMA transfer)
  ├── btmtk_load_fw_patch_using_wmt_cmd  (WMT command protocol)
  ├── btmtk_load_code_from_bin           (binary image loading)
  ├── btmtk_load_code_from_bin_check     (image verification)
  └── btmtk_load_fw_cfg_setting          (config loading)
```

### Firmware Loading Functions (20+)
| Function | Purpose |
|----------|---------|
| `btmtk_load_rom_patch_connac3` | Main connac3 firmware load |
| `btmtk_dynamic_load_rom_patch` | Dynamic ROM patch loading |
| `btmtk_load_fw_patch_using_dma` | DMA-based firmware transfer |
| `btmtk_load_fw_patch_using_wmt_cmd` | WMT command-based loading |
| `btmtk_load_code_from_bin` | Load from binary image |
| `btmtk_load_code_from_bin_check` | Verify loaded binary |
| `btmtk_load_fw_by_bin_info` | Load by binary info |
| `btmtk_load_fw_cfg_setting` | Load configuration settings |
| `btmtk_load_code_from_setting_files` | Load from setting files |
| `btmtk_pcie_load_code_from_bin` | PCIe-specific binary load |
| `btmtk_pcie_load_fw_patch_using_dma` | PCIe DMA firmware patch |
| `AppleSunriseFirmwareLoader::LoadFirmware` | DEXT-level firmware load |
| `AppleSunriseFirmwareLoader::ReleaseFirmware` | DEXT-level firmware release |

### WMT Command Interface
The WMT (Wireless Management Task) protocol is MediaTek's management interface:
- `btmtk_main_send_cmd` — Send arbitrary commands to the BT controller
- `btmtk_pcie_send_cmd` — PCIe-level command send
- Multiple command types: `TCI CMD`, `WMT CMD`, `APCF_DELETE_CMD`, `APCF_FILTER_CMD`, `AUDIO_ENABLE_CMD`, `AUDIO_SLAVE_CMD`
- **HCI command passthrough**: `"got command: 0x03 0C 00 (HCI_RESET)"` — the driver processes raw HCI commands

### Firmware Image Transfer (SendImage)
The `AppleSunriseBluetoothClient::SendImage` ExternalMethod (selector 7) accepts arbitrary data and passes it to the firmware loading stack. The getter/setter pair:
- `setFWImgInfo(void const*, unsigned long)` — set firmware image buffer
- `getFWImgInfo(void const**, unsigned long*)` — get firmware image buffer

## Coredump Infrastructure

### Comprehensive Dump Capability
The driver has **11+ coredump-related functions**:
- `btmtk_coredump_do_coredump` — Main coredump handler
- `btmtk_pcie_coredump_trigger` — Trigger via PCIe
- `btmtk_pcie_host_coredump_trigger` — Host-initiated trigger
- `btmtk_pcie_mmio_coredump` — MMIO fallback dump
- `btmtk_pcie_driver_recv_coredump` — Receive coredump data
- `btmtk_pcie_dump_coredump_debug_cr` — Debug register dump
- `btmtk_pcie_dump_debug_register` — PCIe debug register dump
- `btmtk_pcie_dump_debug_sop` — SOP (Statement Of Purpose) debug dump

### Coredump Output
- File: `SunriseBTFWCoredump.bin`
- Location: `/cores/bt-sunrise-dextcrash-*.core`
- Includes: MCU PC log, memory dump, debug registers, fabric status
- Checksum verification on coredump data
- Timer-based with timeout handling
- **MMIO fallback**: If DMA coredump fails, falls back to MMIO register reads

### Coredump Triggers
- `BT_Device_CoreDump` — Device-initiated
- `BT_Host_CoreDump` — Host-initiated (via driver)
- `BT_Manual_Host_CoreDump` — Manual trigger
- `setCoreDumpReason(char const*)` — Set dump reason string
- Checksum mismatch: `"checksum_cr != checksum, trigger host coredump and debug sop"`
- Fabric error: `"check fabric 1.1, 1.2 and trigger coredump"`

## Debug SOP (Standard Operating Procedure)

The driver has a built-in **debug SOP system**:
- `btmtk_get_debug_SOP_data` — Get debug SOP data
- `btmtk_pcie_dump_debug_sop` — Execute debug SOP
- `btmtk_clean_debug_reg_file` — Clean debug register dump
- `btmtk_initialize_debug_reg_items` — Initialize debug register items
- `btmtk_free_debug_reg_struct` — Free debug register data
- `bt.debug.enable` — Debug enable flag (string reference)
- `bt-debugstream-sunrise` — Debug log stream name
- `BT-DumpDebugSOP` — Debug SOP dump identifier

The debug SOP reads from a structured format and dumps register values. The string `"use pre-define debug sop"` suggests a built-in default debug procedure.

## PCIe Packet Handling

### Exported Packet Handlers
```
PCIe_HOST_Packet_RX_Handler  (T symbol — exported)
PCIe_HOST_Packet_TX_Handler  (T symbol — exported)
```

These are the core PCIe packet receive and transmit handlers. They process raw PCIe packets containing HCI/ACL/SCO/ISO data.

### PCIe Reset
- `pci_core_reset_function` — PCIe FLR (Function Level Reset)
- `pci_adaptive_poll_ms` — Adaptive PCIe polling

## Memory Allocator

The driver includes its own **TLSF (Two-Level Segregated Fit) memory allocator**:
- `block_split`, `block_absorb`, `block_insert`, `block_remove`
- `block_merge_next`, `block_locate_free`, `block_prepare_used`
- `integrity_walker`, `default_walker`
- `adjust_request_size`
- `control_t` structure with first-level and second-level bitmaps

A custom memory allocator in a DriverKit extension is unusual and introduces potential memory safety issues (UAF, double-free, heap overflow) that wouldn't exist with the system allocator.

## HCI Snoop Logging

```
btmtk_hci_snoop_save
```

The driver has **HCI snoop logging** — captures raw HCI traffic. Combined with the coredump mechanism, this means a triggered coredump could contain HCI command/event history including pairing data.

## Security Assessment

### CRITICAL: SendImage ExternalMethod (Selector 7)
`AppleSunriseBluetoothClient::SendImage` accepts **arbitrary-length data** (`structureInputSize = 0xFFFFFFFF`) and feeds it into the firmware loading pipeline. With `allow-any-userclient-access`, any process can call this. If the firmware validation is insufficient, this is a **firmware replacement primitive**.

### CRITICAL: IPC Read/Write (HCI/ACL/SCO/ISO)
The `AppleSunriseBluetoothIPCClient` provides raw read/write access to all 4 BT protocol channels. Combined with `allow-any-userclient-access`, any process could:
- Inject arbitrary HCI commands (including pairing, key extraction)
- Read/write ACL data (sniff BT data connections)
- Manipulate ISO streams (LE Audio injection)

### CRITICAL: Coredump Trigger From Unprivileged Process
Selector 4 (`coredumpModule`) triggers a firmware coredump to `/cores/`. The dump contains MCU state, memory contents, HCI snoop data, and debug registers. If `/cores/` is readable, this is an **information disclosure** primitive.

### HIGH: PCIe Function Level Reset (DoS)
Selector 5 (`functionReset`) triggers a PCIe FLR. Any process can crash BT connectivity. Repeated resets could also be used to race firmware loading.

### HIGH: JTAG Detection in Production
`JTAGDetectEnable` is exported and the driver checks `PE_i_can_has_debugger`. On a development device (or with boot-arg manipulation), JTAG-related code paths may enable hardware debug interfaces to the MT7932.

### HIGH: Custom TLSF Memory Allocator
The TLSF allocator is a complex C implementation with manual block management. Memory corruption bugs (overflow, UAF, double-free) in this allocator affect the DEXT process which has PCIe DMA access.

### HIGH: WMT Command Injection
The WMT protocol provides firmware management commands. If reachable via the IPC write path, arbitrary WMT commands could be sent to the controller firmware.

### MEDIUM: HCI Snoop Save
`btmtk_hci_snoop_save` logs HCI traffic. Coredumps may contain captured pairing exchanges, link keys, or other sensitive BT protocol data.

## Comparison with WiFi DEXT

| Aspect | WiFi DEXT | BT DEXT |
|--------|-----------|---------|
| Binary size | 11.2 MB | 1.16 MB |
| Symbols | 10,314 | 1,357 |
| ExternalMethod selectors | Via IO80211 framework (486 IOCTLs) | Direct dispatch (9+2 selectors) |
| Debug entitlement | None extra | **test-driver = true** |
| Firmware loading | Via WiFi HAL | connac3 + WMT + DMA |
| Custom allocator | No | **Yes (TLSF)** |
| JTAG support | No | **Yes (JTAGDetectEnable)** |
| PE_i_can_has_debugger | No | **Yes** |
| Coredump | CoreCapture only | Full MCU dump + HCI snoop |
| IPC channels | IO80211 framework | **4 raw protocol channels** |

## Priority Attack Vectors

| Priority | Vector | Approach |
|----------|--------|----------|
| **P0** | SendImage firmware injection | Build PoC to call selector 7, fuzz firmware validation |
| **P0** | IPC write HCI commands | Open IPCClient, write crafted HCI commands |
| **P0** | Coredump info disclosure | Call selector 4, check `/cores/` for dump, examine contents |
| **P1** | FLR race firmware load | Trigger FLR, race SendImage during firmware reload |
| **P1** | TLSF heap corruption | Fuzz paths that allocate/free via TLSF, look for UAF/overflow |
| **P2** | WMT command injection | Via IPC write, send WMT management commands |
| **P2** | JTAG activation | Check JTAGDetectEnable behavior on debug builds |
| **P3** | HCI snoop data extraction | Trigger coredump after pairing, examine snoop log |

## SIP Blocks
None — all binary analysis performed from userspace with standard tools.
