# MTP Shared Memory Activation Analysis

## Phase 22.2 — MTP Shared Memory Activation & Live Touch Data Extraction
**Date:** 2026-03-14
**Target:** MacBook Neo (A18 Pro), macOS 26 Tahoe (25D2140)

## Summary

Attempted to activate the 65,588-byte AppleMultitouchDevice shared memory region to extract live trackpad touch data from unprivileged. All approaches failed — touch input is properly gated on macOS 26.

## Approaches Tested

### 1. Direct IOKit Selector Activation
- Sel 0-11 probed with various scalar and struct arguments
- Sel 0/3: all return `kIOReturnError` (0xe00002c2) — require specific calling convention not discoverable
- Sel 9: returns SUCCESS but zeroed struct output (status query only)
- Notification port: type 0 registration succeeds, types 1-3 fail — no notifications received during monitoring
- **Result:** Shared memory remained completely static (0 changes in 15 seconds of trackpad use)

### 2. MultitouchSupport Private Framework
- Framework loads successfully via dlopen
- 13 API symbols resolved (MTDeviceCreateList, MTDeviceStart, MTRegisterContactFrameCallback, etc.)
- **MTDeviceCreateList → SIGBUS** (crash in internal initialization)
- **MTDeviceCreateFromService → SIGBUS** (crash in MTDeviceGetFamilyID after creation)
- Root cause: KERN_PROTECTION_FAILURE at __TEXT segment — framework returns corrupted device object
- Framework requires daemon-side initialization (likely via `hidd` or `coreduetd`) that doesn't exist in our process context

### 3. IOHIDManager Public API
- `IOHIDManagerOpen(kIOHIDOptionsTypeNone)` → `kIOReturnNotPermitted` (0xe00002e2) — **TCC blocks**
- `IOHIDManagerOpen(kIOHIDOptionsTypeSeizeDevice)` → SUCCESS (bypass)
- 2 devices matched: "Apple Internal Keyboard / Trackpad" (VID=0, PID=0, max report 1752 bytes)
- Despite seize-mode open, **0 events received** during 15 seconds of active trackpad use
- TCC "Input Monitoring" permission required for data flow, seize bypasses open check but not data delivery

### 4. HID Transport Alternative
- AppleHIDTransportDeviceFIFO: opens successfully but provides no additional activation path
- Same service, different UserClient class, same gating

## Shared Memory Analysis

| Property | Value |
|----------|-------|
| Size | 65,588 bytes |
| Memory type | 0 (only type that maps successfully) |
| Header | `04 00 01 00` (magic/version 0x00010004) |
| Non-zero bytes | 2 / 65,588 (0.003%) |
| Changes during 15s monitoring | 0 |
| Notification port events | 0 |

The shared memory region is a kernel-allocated buffer that AppleMultitouchDevice kext populates when a properly authenticated client completes the registration handshake. Without proper registration (which requires the full initialization sequence from `hidd` daemon), the kernel doesn't write touch data to the buffer.

## Security Assessment

**Touch input is properly gated on macOS 26:**

1. **IOKit shared memory**: maps from unprivileged but contains no data without initialization
2. **MultitouchSupport.framework**: requires daemon-side context; crashes without it
3. **IOHIDManager**: TCC "Input Monitoring" blocks both open and data delivery
4. **No TCC-free path to touch data** found

**Residual notes:**
- `IOHIDManagerOpen(kIOHIDOptionsTypeSeizeDevice)` bypasses the open permission check but not data delivery
- The shared memory allocation itself is permissive — any process can map 65KB at memory type 0
- 28 trackpad preference keys readable from IORegistry (non-sensitive configuration)

## Tools Built
- `mtp_activate.m` — IOKit selector activation with notification port and shared memory monitoring
- `mtp_hid_monitor.m` — IOHIDManager digitizer monitoring with shared memory correlation
- `mtp_fw_safe.m` — MultitouchSupport.framework with crash handling
- `mtp_from_service.m` — MTDeviceCreateFromService with signal handler

## Verdict

**NOT EXPLOITABLE.** Touch input monitoring requires TCC "Input Monitoring" permission on macOS 26. The IOKit shared memory region is accessible but dormant without proper initialization that only privileged daemons can perform. MultitouchSupport framework is not usable from arbitrary processes.
