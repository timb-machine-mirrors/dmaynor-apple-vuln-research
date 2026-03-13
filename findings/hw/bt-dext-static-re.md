# Phase 8.3: BT DEXT Static Reverse Engineering — MacBook Neo (A18 Pro)

**Date:** 2026-03-13
**Target:** AppleSunriseBluetooth.arm64e (MediaTek MT7932 Bluetooth DriverKit extension)
**Binary:** `artifacts/bt-dext-re/AppleSunriseBluetooth.arm64e` (1067 functions)
**Method:** Static RE via Ghidra decompilation + otool disassembly (active probing BLOCKED due to kernel panic risk)

## Summary

Static analysis of the AppleSunriseBluetooth DEXT binary confirms two bugs found during active probing (Phase 6.1) and identifies their root causes:

1. **SendImage assertion crash**: structureInputSize=0xFFFFFFFF (no validation), firmware download path hits assertion on invalid state
2. **HCI IPC NULL deref**: `OSData::getLength()` called before null validation — classic use-before-check
3. **Full dispatch table mapped**: 10 selectors for BluetoothClient, 2 for IPCClient, all accessible unprivileged
4. **Firmware validation gap**: SendImage maps arbitrary user data as firmware image with no integrity checking

## Dispatch Tables

### AppleSunriseBluetoothClient — 10 Selectors (0-9)

sMethods at virtual address 0x100048648, each entry 32 bytes.

| Selector | Function | Address | structInputSize | Notes |
|----------|----------|---------|-----------------|-------|
| 0 | open | 0x100008ca0 | 0 | No input |
| 1 | close | 0x100008df8 | 0 | No input |
| 2 | powerCycle | 0x100008f50 | 0 | No input, **PCIe FLR** |
| 3 | coredumpModule | 0x1000091bc | 0 | No input, firmware coredump |
| 4 | functionReset | 0x100009318 | 0 | flags=0x4080 (differs from others) |
| 5 | (reserved) | - | - | Zero entry |
| 6 | SendImage | 0x100009774 | **0xFFFFFFFF** | Accepts ANY size structure |
| 7 | TimeSync | 0x100009bc0 | 0 | scalarInput=1 |
| 8 | (reserved) | - | - | Zero entry |
| 9 | (reserved) | - | - | Zero entry |

**Note:** Selector numbering from dispatch table differs from active probing indices due to the open/close being implicit selectors 0/1.

### AppleSunriseBluetoothIPCClient — 2 Selectors (0-1)

sMethods at 0x100048588.

| Selector | Function | Address | structInputSize | structOutputSize |
|----------|----------|---------|-----------------|-----------------|
| 0 | read | 0x100007160 | 0xFFFFFFFF | 0xFFFFFFFF |
| 1 | write | 0x100007900 | 0xFFFFFFFF | 0 |

Both IPC selectors accept arbitrary structure sizes — no validation at dispatch level.

## Bug 1: SendImage Assertion Crash (SIGABRT → DEXT Crash → Kernel Panic)

### Root Cause

`AppleSunriseBluetoothClient::SendImage` at 0x100009774:

1. Checks if `_gDriver` is NULL (line 1198)
2. If `_gDriver` exists but power state is off → returns 0xe00002e3 (kIOReturnNotReady)
3. If `_gDriver` exists but HAL is in SoC reset → returns 0xe00002e9 (kIOReturnTimeout)
4. Otherwise, maps the user's structure input via `IOMemoryDescriptor::CreateMapping`:
   ```c
   uVar8 = IOMemoryDescriptor::CreateMapping(
       *(param_3 + 0x30),  // structureInput descriptor
       0, 0, 0, 0,
       (IOMemoryMap **)0x0,
       &local_68);          // output mapping
   ```
5. Gets address and length from mapping
6. Stores in driver ivars: `*(*(param_1 + 0x40) + 8) = address`, `*(*(param_1 + 0x40) + 0x10) = length`
7. Calls `_fw_img_download()` with the mapped data
8. **If fw_img_download fails** → returns 0xe00002bc (kIOReturnError)
9. **If `_hci_ipc_wait_for_ready()` returns -0x3c** → returns 0xe00002e9

The crash occurs in the cold paths (0x10002f194, 0x10002f1e0, 0x10002f22c, 0x10002f290) which call `___assert_rtn` with strings like:
```
"static IOReturn AppleSunriseBluetoothClient::SendImage(AppleSunriseBluetoothClient *, void *, IOUserClientMethodArguments *)"
```

### Security Analysis

- **No firmware image validation**: The mapped data is passed directly to `_fw_img_download()` without signature checking, format validation, or size limits
- **structureInputSize=0xFFFFFFFF**: The dispatch table accepts any size, so the user controls both the firmware content and size
- **Assertion failure = abort() = DEXT crash**: After 3-5 DEXT crashes, IOUserServer threshold triggers kernel panic
- **No rate limiting**: Repeated SendImage calls can rapidly crash the DEXT

### Attack Scenario

1. Open AppleSunriseBluetoothClient (no entitlement needed)
2. Call SendImage (selector 6/7) with crafted structure input
3. _fw_img_download hits invalid firmware format → assertion failure → abort()
4. DEXT crashes and restarts
5. Repeat 3-5 times → kernel panic (IOUserServer.cpp:4295)

## Bug 2: HCI IPC NULL Dereference (SIGSEGV → DEXT Crash)

### Root Cause

`_hci_ipc_send_frame` at 0x10001f3c0:

```c
ulong _hci_ipc_send_frame(undefined8 param_1, int param_2) {
    lVar8 = g_hci_dev;
    uVar4 = OSData::getLength();        // ← CALLED FIRST, before any null check
    ...
    if ((lVar8 == 0 || uVar4 < 2) || ...) {
        return 0xffffffff;              // ← NULL check happens AFTER getLength()
    }
}
```

**The `OSData::getLength()` call at the top of the function dereferences the data parameter BEFORE checking if `g_hci_dev` is valid or if the data is valid.** If the write call provides empty data (or the data is internally NULL), `getLength()` attempts to read from a NULL or invalid object → SIGSEGV.

This is a classic **use-before-check** bug pattern. The fix would be to check `g_hci_dev != NULL` and validate the data parameter BEFORE calling `getLength()`.

### HCI Packet Type Validation

After getLength(), the function validates HCI packet types:
```c
bVar1 = *pbVar5;        // First byte = HCI packet type
if (bVar1 < 3) {
    if (bVar1 == 1) goto OK;           // HCI Command (type 1, param_2 must be 0)
    if (bVar1 != 2 || param_2 != 1)    // ACL Data (type 2, param_2 must be 1)
        goto COLD_3;                     // → assertion failure
} else if (bVar1 == 3) {
    if (param_2 != 2) goto COLD_3;      // SCO Data (type 3, param_2 must be 2)
} else if (bVar1 != 5 || param_2 != 3) {// ISO Data (type 5, param_2 must be 3)
    goto COLD_3;                         // → assertion failure via cold_3
}
```

Type/param_2 mismatches hit cold_3 (assertion). Valid combinations:
- Type 1 (HCI Command) + param_2=0
- Type 2 (ACL Data) + param_2=1
- Type 3 (SCO Data) + param_2=2
- Type 5 (ISO Data) + param_2=3
- Type 4 is MISSING (HCI Event — events are device→host only, not sent)

## Additional Static Findings

### Firmware Loading Path

`_fw_img_download()` calls `_btmtk_load_rom_patch_common` at 0x10000ab64, which is a large function (~1.5KB) implementing the MediaTek connac3 firmware loading protocol. This involves:
- DMA command preparation via `IODMACommand::PrepareForDMA` / `IODMACommand::CompleteDMA`
- PCIe configuration reads/writes via `IOPCIDevice::ConfigurationRead32/Write32`
- Custom memory allocator via `___kalMemAlloc` / `_kalMemFreeHW` (the TLSF allocator noted in Phase 5.1)

### Debug Infrastructure

- `PE_i_can_has_debugger` is called (imported)
- `CCLogStream` debug logging throughout
- `_kdebug_trace` instrumentation in hot paths (HCI send/receive)
- `_btmtk_send_assert_cmd` / `_fd5b_assert_cmd` / `_wmt_assert_cmd` — multiple firmware assert/diagnostic command paths

### Memory Management Concerns

- `___kalMemAlloc` at 0x100005b20: custom kernel allocator wrapper (TLSF-style)
- `_kalMemFreeHW` at 0x100005c5c: hardware memory free with 4 cold paths (4 assertion sites!)
- `_dev_alloc_skb`: Socket buffer allocation (Linux-style, adapted)
- `_kfree_skb`: Socket buffer free
- Multiple NULL-after-use patterns in cold paths

### String Constants (Security-Relevant)

```
"%s@%d:ivars is NULL"
"%s: bdev == NULL"
"%s: skb == NULL"
"%s@%d:NULL pipe"
"%s: Searchcontent is NULL"
"%s: search_result is NULL"
"%s: Search_end is NULL"
```

These format strings in cold paths confirm widespread NULL-check failures that trigger assertion aborts.

## Security Implications

### CRITICAL: Unprivileged Kernel Panic via BT DEXT
Both bugs (SendImage assertion, HCI IPC NULL deref) crash the DEXT process. 3-5 DEXT crashes trigger IOUserServer's crash threshold → **kernel panic**. Any unprivileged app can trigger this.

### HIGH: Arbitrary Firmware Upload
SendImage accepts any-size arbitrary data and passes it to `_fw_img_download()` without integrity checking. This could potentially:
- Upload modified firmware to the MT7932 BT controller
- Corrupt the BT firmware state
- Trigger hardware-level bugs in the firmware parser

### MEDIUM: Raw HCI Channel Access
The IPC client's read/write selectors accept 0xFFFFFFFF size inputs on HCI, ACL, SCO, and ISO channels. These provide raw protocol-level access to the BT controller.

## SIP Impact
- Binary analysis done entirely without SIP disable
- DEXT binary is in the shared cache, extracted via `dyld_shared_cache_util`
- No SIP blocks for static analysis

## Tools Used
- Ghidra: Full decompilation of 1067 functions
- otool: ExternalMethod disassembly, dispatch table extraction
- nm: Symbol enumeration
- xxd: Raw data segment dump
