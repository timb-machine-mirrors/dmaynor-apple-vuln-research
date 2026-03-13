# IOThunderboltFamilyUserClient API Reverse Engineering

**Date:** 2026-03-12
**Device:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Kext:** IOThunderboltFamily.kext (no binary — codeless kext, logic in kernel cache)
**Plugin:** IOThunderboltLib.plugin (user-space CFPlugIn in kext PlugIns directory)
**Tool:** tools/custom/air-m5-fuzzing/tb_struct_probe.c

---

## Summary

Complete reverse engineering of the IOThunderboltFamilyUserClient external method table
by disassembling the user-space plugin `IOThunderboltLib.plugin`. The plugin is a CFPlugIn
that wraps `IOConnectCallScalarMethod` calls. All 13 selectors (0-12) use **scalar methods
only** — no struct-based external methods exist in the official API.

Key discovery: **Selectors 10-11 (getTraceCount/getTraceInfo) return live data** even
without a Thunderbolt device connected. Three kernel trace buffers (54KB total) are
accessible from unprivileged userspace.

## IOServiceOpen Type

The official plugin opens with `IOServiceOpen(service, task, 42, &conn)` — type **42 (0x2a)**.
However, all types 0-15 also open successfully. The type parameter appears to be unchecked
by the kernel UserClient.

## Complete Selector Map

Reversed from `IOThunderboltLib.plugin` arm64e disassembly. All calls use `IOConnectCallScalarMethod`.

| Sel | Function | Scalar In | Scalar Out | Status (no device) |
|-----|----------|-----------|------------|-------------------|
| 0 | configRead | 6: route(u64), space(u32), port(u32), offset(u32), length(u32), adaptor(u64) | 1 | Offline |
| 1 | configWrite | 6: route(u64), space(u32), port(u32), offset(u32), length(u32), adaptor(u64) | 0 | Unsupported |
| 2 | i2cCommand / i2cCommandWithFlags | 7: route(u64), read(u8), offset(u32), data(u64), length(u32), adaptor(u64), flags(u32) | 0 | Unsupported |
| 3 | setI2CClockRate | 2: route(u64), rate(u32) | 0 | Unsupported |
| 4 | iecsCommand / iecsCommandWithReadLength | 8: route(u64), cap(u32), subcmd(u32), read(u8), offset(u32), data(u64), write(u8), length(u32) | 0-2 | BadArg |
| 5 | findCapability | 5: route(u64), space(u32), vsec_id(u32), cap_id(u32), port(u32) | 1 | Offline |
| 6 | configReadJTAG | 4: device(u8), offset(u32), mask(u32), length(u32) | 1 | Unsupported |
| 7 | configWriteJTAG | 5: device(u8), offset(u32), mask(u32), length(u32), data(u32) | 0 | Unsupported |
| 8 | hostDeviceConnect | 1: flag(i32) | 0 | Exclusive |
| 9 | routerOperation | 5: route(u64), op(u16), in_data(u32), flags(i32), length(u32) | variable | Unsupported |
| 10 | **getTraceCount** | **0** | **1** | **SUCCESS (count=3)** |
| 11 | **getTraceInfo** | **1: index(u32)** | **2** | **SUCCESS (requires exactly outcnt=2)** |
| 12 | readTraceData | 3: index(u32), offset(u64), length(u64) | 0 | NotAttached (0xe00002e8) |

## Live Data: Trace Buffers

Selectors 10 and 11 succeed without any device connected:

```
Trace count: 3

Trace[0]: type=0x0  size=0x5dc0 (24000 bytes)
Trace[1]: type=0x1  size=0x5dc0 (24000 bytes)
Trace[2]: type=0x2  size=0x1770 (6000 bytes)
```

Total: 54,000 bytes of kernel trace buffer metadata accessible from unprivileged userspace.
The `readTraceData` (sel 12) returns `kIOReturnNotAttached` (0xe00002e8), suggesting the
actual data readout requires a memory mapping or shared buffer setup that isn't available
without a connected device or additional initialization.

**Note:** `getTraceInfo` is picky about output count — it requires **exactly 2** output
scalars. Requesting 1 or 3+ returns BadArg. This is a strict validation pattern.

## Controller Type Comparison

| Class | Type 0 | Type 42 | Notes |
|-------|--------|---------|-------|
| IOThunderboltController | SUCCESS | SUCCESS | Primary target |
| IOThunderboltControllerType7 | SUCCESS | SUCCESS | Same as base controller |
| IOThunderboltLocalNode | Exclusive | Exclusive | Already claimed by system |
| IOThunderboltPort | Exclusive | Exclusive | Already claimed |
| IOThunderboltSwitch | Exclusive | Exclusive | Already claimed |
| IOThunderboltNHI | Exclusive | Exclusive | Already claimed |

`IOThunderboltControllerType7` exists in the registry and opens identically to
`IOThunderboltController`. Both are present simultaneously — likely the Type7 is a
subclass representing the USB4/TB4 generation controller in the T8142.

## Notification Paths

| Method | Result |
|--------|--------|
| IOConnectSetNotificationPort (types 0-4) | Exclusive (0xe00002c7) |
| IOConnectCallAsyncScalarMethod (sel 0) | Offline |
| IOConnectCallAsyncScalarMethod (sel 1) | Unsupported |

The plugin's `startStatic()` calls `IOCreateReceivePort(0x39, &port)` after opening the
service. Port type 0x39 = 57 is an IOKit-specific notification port type. The Exclusive
return on `IOConnectSetNotificationPort` suggests the kernel-side notification mechanism
is single-client and already claimed by the system TB daemon.

## Struct Method Exploration

All struct-based method calls return the same codes as their scalar equivalents. The kext
does not appear to have separate struct-input external methods — it only uses scalar dispatch.

## Extended Selectors (13-99)

All selectors 13-99 return BadArg with every tested input count (0-8 scalars). This
contradicts the earlier finding that "all 100 selectors are active." Clarification:

- Selectors 13-99 are **not MIG_BAD_ID** (they are dispatched, not rejected at the MIG level)
- They all return **BadArg**, meaning the external method dispatch table handles them but
  the input validation fails for any input count
- This likely means the kernel dispatch table has 100 entries but only selectors 0-12 have
  real implementations; 13-99 may be reserved/padding that falls through to a default BadArg path

## IOThunderboltLib Plugin Architecture

Path: `/System/Library/Extensions/IOThunderboltFamily.kext/Contents/PlugIns/IOThunderboltLib.plugin/Contents/MacOS/IOThunderboltLib`

- Universal binary (x86_64 + arm64e)
- CFPlugIn UUID: `3A0F596B-5D02-41D3-99D4-E27D4F218A54`
- Implements `IOThunderboltLibPriv` class with vtable dispatch
- Only imports: `IOConnectCallScalarMethod`, `IOServiceOpen`, `IOServiceClose`,
  `IOCreateReceivePort`, `IOObjectConformsTo` — no struct/method calls
- Uses `vm_allocate`/`vm_deallocate` for buffer management (trace data)
- User Client Version property: 6

## Attack Surface Assessment

### Accessible without device:
1. **getTraceCount (sel 10)** — Returns live kernel data (count=3)
2. **getTraceInfo (sel 11)** — Returns trace buffer sizes from kernel
3. **hostDeviceConnect (sel 8)** — Returns Exclusive, but processes the call

### Accessible with device connected:
4. **configRead (sel 0)** — Direct TB config space read (currently Offline)
5. **findCapability (sel 5)** — TB capability enumeration (currently Offline)
6. **configWrite (sel 1)** — Config space write (currently Unsupported)
7. **i2cCommand (sel 2)** — Direct I2C bus access (currently Unsupported)
8. **routerOperation (sel 9)** — Router-level operations (currently Unsupported)

### Risk when device connected:
**If a Thunderbolt device is connected, selectors 0 and 5 (which currently return Offline)
may become fully functional, allowing unprivileged config space reads from userspace.**
Selectors 1-3 (config write, I2C) returning "Unsupported" may be gated differently —
they could require a specific UC type or be disabled at the controller level.

### Trace buffer info leak:
The ability to query kernel trace buffer metadata (count, type, size) from unprivileged
userspace is a low-severity information leak. The actual trace data is not readable
(NotAttached), but the metadata reveals kernel memory allocation patterns.

## Next Steps

1. **Connect a TB device** — Re-run probe to see which selectors transition from Offline
   to functional
2. **Trace buffer memory mapping** — Investigate if `readTraceData` needs an
   `IOConnectMapMemory` call first (the plugin uses `vm_allocate`)
3. **iecsCommand (sel 4)** — Still returns BadArg even with correct arg count; may need
   specific capability/subcmd values from a real device
4. **hostDeviceConnect race** — The Exclusive return suggests single-client locking;
   investigate if timing attacks can steal the lock from the system daemon
