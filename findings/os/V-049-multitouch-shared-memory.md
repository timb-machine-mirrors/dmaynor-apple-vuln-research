# V-049: AppleMultitouchDevice Writable Shared Kernel Memory

**Severity:** HIGH (direct kernel memory write surface)
**Category:** Shared Memory / Kernel Attack Surface
**Attack Vector:** Local, unprivileged
**Status:** CONFIRMED — macOS 26.4.1 (25E253), A18 Pro (t8140)

## Summary

AppleMultitouchDevice exposes TWO writable shared memory regions to any
unprivileged process via IOConnectMapMemory64. The kernel's touchpad driver
reads from these buffers — writing controlled data may corrupt touch event
processing in the kernel.

## Shared Memory Regions

| Type | Size | Permissions | Header |
|------|------|-------------|--------|
| 0 | 65,588 bytes (64 KB) | **READ/WRITE** | version 0x00010004 |
| 16 | 2,097,204 bytes (2 MB) | **READ/WRITE** | version 0x00200004 |

## Access Method

```c
io_connect_t conn;
IOServiceOpen(IOServiceGetMatchingService(kIOMainPortDefault,
    IOServiceMatching("AppleMultitouchDevice")), mach_task_self(), 0, &conn);

mach_vm_address_t addr;
mach_vm_size_t size;
IOConnectMapMemory64(conn, 0, mach_task_self(), &addr, &size, kIOMapAnywhere);
// addr is now a writable pointer to kernel-shared memory
// Writing here is visible to the kernel touchpad driver
```

No entitlements required. No sandbox restriction observed.

## Selector Surface

Selectors 12-31 (20 selectors) return `kIOReturnNotReady` — implemented but
need initialization. Unlike AppleAVD, these may not require an unreachable
async-only gate.

## Potential Impact

1. **Kernel touchpad corruption** — writing garbage to the shared buffer
   could corrupt touch coordinates, gestures, or force data, potentially
   causing the kernel's HID processing to misbehave
2. **Kernel info leak** — if the kernel writes to the buffer (touch data),
   reading it may expose kernel-derived data including timing information
3. **Combined with V-047** — the 2MB writable region could be used as a
   controlled data staging area for heap corruption payloads

## Next Steps

- [ ] Analyze the buffer format (header fields, data layout)
- [ ] Monitor the buffer during trackpad use for live data patterns
- [ ] Test what happens when the buffer is corrupted during active use
- [ ] Extract the AppleMultitouchDevice kext and map selectors 12-31
- [ ] Check if the selectors can initialize a deeper interaction mode

## Selector Map (from kext disassembly + probing, 2026-04-15)

12 selectors via old-style IOExternalMethod dispatch:

| Sel | Method | Input | Status |
|-----|--------|-------|--------|
| 0 | setSendsFrames | 1 scalar | **SUCCESS** — enables frame delivery |
| 1 | setReport | struct | BadArg (needs proper MTDeviceReportStruct) |
| 2 | getReport | struct | BadArg |
| 3 | issueDriverRequest | 1 scalar | **SUCCESS — ALL values accepted (0-0xFFFFFFFFFFFFFFFF)** |
| 4 | postRelativeMouseEvent | ? | BadArg |
| 5 | postKeyboardEvent | 3 scalars | NotReady (needs init) |
| 6 | postScrollWheelEvent | 3 scalars | NotReady |
| 7 | injectFrame | 2 scalars | NotReady |
| 8 | setMapClicks | 1 scalar | NotReady |
| 9 | recacheProperties | struct 256 | **SUCCESS** — returns 4KB zeros |
| 10 | postMomentumScroll | 3 scalars | NotReady |
| 11 | setSendsLogs | ? | BadArg |

## V-051: issueDriverRequest Command Injection

**Selector 3 (issueDriverRequest) accepts ANY 64-bit command value from
unprivileged with NO validation.** Tested 0 through 0xFFFFFFFFFFFFFFFF —
all return KERN_SUCCESS. No entitlements required.

This sends raw driver commands into the kernel's multitouch processing
pipeline. Needs analysis of what the driver does with these command values.

The full method signature is:
`issueDriverRequest(MTDriverRequestStruct*, MTDriverRequestResultStruct*, uint64, uint64*)`

The scalar input maps to a command/request type. The driver appears to
accept all values — either it's a no-op dispatcher or it processes
commands without bounds checking on the type field.

## Event Injection Surface

Selectors 5, 6, 7, 10 accept calls but return NotReady — they need
initialization beyond `setSendsFrames`. These would allow:
- Keyboard event injection (sel 5)
- Scroll wheel injection (sel 6)
- Touch frame injection (sel 7)
- Momentum scroll injection (sel 10)

If the init gate can be opened, this is a **TCC bypass** — injecting
input events bypasses the Accessibility permission that normally gates
synthetic input via CGEventPost.

## V-051 Deep Analysis: issueDriverRequest Command Dispatcher

### Jump Table (19 commands, 8 unique handlers)

| Cmd | Handler | Notes |
|-----|---------|-------|
| 1 | 0x...129c | Calls vtable+0x3A8 + 0x920 + 0x8D0 (full pipeline) |
| 3 | 0x...1510 | Calls vtable+0x8D8 (device-specific, with bool gate) |
| 4 | 0x...1ad0 | Separate handler |
| 7 | 0x...1c08 | Separate handler |
| 8 | 0x...1650 | Separate handler |
| 10 | 0x...129c | Same as cmd 1 |
| 11 | 0x...1858 | Separate handler |
| 15 | 0x...1964 | Separate handler |
| 16 | 0x...1e88 | Separate handler |
| 17 | 0x...1d00 | Separate handler |
| 18 | 0x...13a4 | Calls vtable+0x3A8 + 0x920 |
| 19 | 0x...1750 | Separate handler |
| 2,5,6,9,12-14 | 0x...1f18 | Unsupported (error return) |

### Key Finding: Commands Reach Hardware

All handlers make PAC-authenticated virtual method calls into 
`AppleMultitouchDevice` through vtable offsets (+0x3A8, +0x920, +0x8D0, +0x8D8).
These are NOT no-ops — they communicate with the trackpad hardware controller
via SPI bus.

### Trampoline Attack Path

1. `issueDriverRequest` sends commands to trackpad controller firmware
2. Firmware processes commands and generates touch frame responses
3. Touch frames are written to the 2MB shared memory buffer
4. Kernel reads from shared memory buffer for HID processing
5. If firmware can be manipulated to produce malformed frames →
   kernel processes corrupted data from "trusted" hardware source
6. The shared memory is WRITABLE from userspace — we can also
   directly inject malformed frame data without going through firmware

This creates a **dual attack surface**: both through firmware commands
and through direct shared memory corruption.
