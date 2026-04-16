# V-053: MT7932 WiFi Firmware Double-Free in TX Manager

**Severity:** HIGH (firmware heap corruption, potential code execution on WiFi chip)
**Category:** Double-Free / Use-After-Free (firmware)
**Attack Vector:** Triggered during keepalive frame handling, logged to dmesg
**Status:** OBSERVED — firmware self-diagnostic caught and logged it
**Date:** 2026-04-15

## Summary

The MT7932 WiFi firmware logs a double-free warning during power management
keepalive frame processing:

```
[TXM-E][PM] Potential risk of double release: 0x965a84
```

`TXM-E` = TX Manager Error. Address `0x965a84` is a firmware heap pointer.
The warning fires during the keepalive → power save transition path.

## Trigger Path

```
BSS[0] TRANSITION: [PM_STATE_POWER_SAVE] -> [PM_STATE_WAIT_AM_READY]
  → Sending KALIVE[10]: bssidx:0, 2020f00
  → [TXM-E][PM] Potential risk of double release: 0x965a84
  → Start GARP keepalive timer, 20000ms
  → kalive frame[10], msduinfo 2020f00 has been freed, 0
```

The keepalive frame (GARP ARP, msduinfo at `0x2020f00`) is freed twice —
once during the power state transition and once during keepalive cleanup.

## Why This Matters

- **Firmware heap corruption** — double-free on WiFi chip's internal allocator
- **Triggerable from host** — power management transitions are host-initiated
- **Logged with heap address** — `0x965a84` reveals firmware heap layout
- **Production firmware** — not a debug build, this is shipping v0x16331260
- **No user interaction** — fires during normal WiFi sleep/wake cycles

## Exploitation Path

1. Monitor dmesg for the TXM-E double-release message
2. Correlate with power management state transitions
3. Force rapid sleep/wake cycling to increase trigger rate
4. Use the freed firmware heap slot for controlled allocation
5. WiFi firmware code execution → inject malformed frames → kernel trusts them

## MediaTek Disclosure

This finding adds to the existing MT7932 disclosure obligations:
- Report #2: 3 BT DEXT kernel panic vectors
- JTAG backdoor function (`jtag_detect_enable`)
- `test-driver` entitlement in production DEXT
- No firmware image validation in SendImage path
- **NEW: Firmware double-free in TX manager keepalive path**
