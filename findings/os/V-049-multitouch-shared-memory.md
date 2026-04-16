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
