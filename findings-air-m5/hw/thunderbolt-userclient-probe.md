# IOThunderboltController Unprivileged UserClient Access

**Date:** 2026-03-12
**Device:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Severity:** MEDIUM — opens unprivileged, but functionally gated by device connection state
**Tool:** /tmp/tb_probe.c, /tmp/tb_deep_probe.c, /tmp/tb_fuzz_targeted.c

---

## Summary

IOThunderboltController opens unprivileged with **ALL 16 UserClient types** (0-15) without
any entitlement or sandbox check. This is the kernel-side Thunderbolt controller interface
backed by IOThunderboltFamily.kext (9.3.3).

This surface does NOT exist on the Neo (A18 Pro) because Neo has no Thunderbolt hardware.

## Key Findings

### 1. Open Without Entitlement

All 16 UserClient types open successfully from an unprivileged process:

| Type | Result |
|------|--------|
| 0-15 | ALL OPEN (0x0) |

No entitlement, no TCC, no sandbox check required.

### 2. Active Selectors (100/100 respond)

All 100 probed selectors (0-99) are active (not MIG_BAD_ID). Most return BadArg,
indicating they are real methods that expect specific arguments.

| Selector | Response | Analysis |
|----------|----------|----------|
| 0 | Offline (0xe00002e3) | Device query — returns Offline because no TB device connected |
| 1-3 | Unsupported | May require specific UC type or device state |
| 4 | BadArg (all variations) | Processes input but rejects — needs specific struct format |
| 5 | Offline (0xe00002e3) | Another device-dependent operation |
| 6-7 | Unsupported | |
| 8 | Exclusive (0xe00002c7) | Resource already claimed by another client |
| 9 | Unsupported | |
| 10-99 | BadArg | Massive method table — all accept calls but reject invalid args |

### 3. Device-Gated Functionality

Selectors 0 and 5 return `kIOReturnOffline` (0xe00002e3), indicating they check for connected
Thunderbolt devices before proceeding. **When a TB device IS connected, these selectors may
become live and process requests from unprivileged userspace.**

### 4. Selector 8: Exclusive Access

Returns `kIOReturnExclusiveAccess` (0xe00002c7) — the resource is already held by another client
(likely the system's Thunderbolt daemon). This confirms the method is real and processes requests
but is single-client locked.

### 5. Other Accessible TB Services

| Service | Status |
|---------|--------|
| IOThunderboltController | **OPEN (unprivileged)** |
| IOThunderboltLocalNode | BLOCKED (0xe00002c7) |
| IOThunderboltSwitch | BLOCKED (0xe00002c7) |
| AppleThunderboltNHI | BLOCKED (0xe00002c7) |
| AppleThunderboltPCIDownAdapter | BLOCKED (0xe00002c7) |
| AppleCentauriManager | BLOCKED (0xe00002c1) |

Only IOThunderboltController is open. NHI, LocalNode, and Switch are properly gated.

### 6. UserClient Type Behavior

All 16 types produce identical selector behavior — suggests the UC type is stored but
not used for dispatching. This might indicate:
- A single method table shared across all types
- Types may affect behavior only when a device is connected
- Or types are only meaningful for specific operations

## Security Implications

1. **Unprivileged access to TB controller**: Any process can open IOThunderboltController
   without entitlements. The 90 selectors accepting BadArg represent a large method surface
   that could potentially be exploited with correct argument formats.

2. **Device connection triggers live attack surface**: The Offline responses confirm that
   connecting a Thunderbolt device would unlock additional functionality from userspace.
   A malicious TB device + userspace component could work together.

3. **All 16 UC types accepted**: No client type validation at all — any type is accepted.

4. **Comparison with Neo**: Neo has NO Thunderbolt and therefore zero exposure to this
   attack surface. This is entirely M5-specific.

## DART Context (from thunderbolt-attack-surface.md)

The TB DARTs have:
- bypass SIDs (253, 255) with 4MB page granularity
- `relaxed-rw-protections` enabled
- 511GB virtual address space per controller

A combination of unprivileged UserClient access + connected TB device + DART bypass
could potentially enable DMA attacks from userspace.

## Recommendations for Further Research

1. Connect a Thunderbolt device and re-run the probe to see which selectors become live
2. Reverse IOThunderboltFamilyUserClient external method table to understand argument formats
3. Test if sel 4 (BadArg) can be satisfied with the correct struct layout
4. Test hot-plug race conditions with rapid connect/disconnect
5. Analyze IOThunderboltLib.plugin (CFPlugIn) for the expected API contract

## Comparison: M5 vs Neo

| Property | Neo (A18 Pro) | Air (M5) |
|----------|--------------|----------|
| Thunderbolt | **NONE** | TB4 / USB4 |
| IOThunderboltController UC | N/A | **OPEN (unprivileged, all 16 types)** |
| Active selectors | N/A | 100 (sel 0-99 all respond) |
| Device-gated | N/A | Yes (Offline when no device) |
| DART bypass SIDs | N/A | **bypass-253, bypass-255 on TB DARTs** |
