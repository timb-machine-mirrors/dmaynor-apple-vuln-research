# CRITICAL CORRECTION: M5 Air Bluetooth Architecture

**Date:** 2026-03-12
**Severity:** CRITICAL finding correction
**Target:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)

---

## Summary

**The M5 Air does NOT use AppleSunriseBluetooth for its active BT stack.** Despite the DEXT
binary being present on disk, the M5's Bluetooth is handled by **AppleCentauriBeta** — Apple's
in-house N1 wireless silicon driver.

This means the 3 BT bugs found on the Neo (NULL deref, SendImage assert, unprivileged control)
**may NOT be directly reproducible on the M5** because:

1. `AppleSunriseBluetooth` is NOT in the IORegistry (not loaded, not matched)
2. `AppleBluetoothModule` is NOT matchable via IOServiceMatching
3. The active BT driver is `AppleCentauriBeta.dext` (Apple Centauri N1)

## Evidence

### IOServiceMatching results
| Service Name | Status |
|-------------|--------|
| AppleSunriseBluetooth | **NOT FOUND** |
| AppleBluetoothModule | **NOT FOUND** |
| AppleCentauriBeta (via IOUserService) | Active, loaded |

### Active DEXT servers (IORegistry)
- `com.apple.driver.AppleCentauriAlpha` — WiFi
- `com.apple.driver.AppleCentauriBeta` — **BT (active)**
- `com.apple.driver.AppleCentauriControl` — Wireless control
- `com.apple.IOUserBluetoothSerialDriver` — BT serial
- No `AppleSunrise*` entries in IORegistry

### CentauriBeta entitlements (the active BT driver)
```
com.apple.developer.driverkit = true
com.apple.developer.driverkit.transport.pci = true
com.apple.driver.centauri.publish = true
com.apple.private.corecaptureclient.driverkit = true
com.apple.private.custom-coredump-location = AppleCentauriBeta-dextcrash-%P.%T.core
com.apple.private.driverkit.driver-launch-configuration = true
com.apple.private.enable-coredump-on-panic = cent-beta
com.apple.security.app-sandbox = true
```

**Key differences from AppleSunriseBluetooth:**
- **NO `allow-any-userclient-access`** — CentauriBeta does NOT have this entitlement
- **NO `test-driver`** — No test-driver entitlement in production
- **HAS `app-sandbox`** — CentauriBeta is sandboxed (Sunrise was NOT)
- Uses `IOUserService` but without allow-any-userclient-access, client access should be gated

## Why AppleSunriseBluetooth.dext is on disk but not loaded

The M5 Air (T8142) has Apple N1 BT silicon, not MediaTek MT7932. The Sunrise DEXT is
on disk as part of the universal macOS install (it matches MT7932 PCIe device IDs like
`0x7902/0x7922`). Since the M5 has a different BT PCIe device (`0x1903106b` — Apple N1),
the IOKit matching system loads CentauriBeta instead.

## Impact on BT Bug Reproduction (Phase 7.1/8.1)

The 3 Neo BT bugs are in AppleSunriseBluetooth specifically:
- Bug 1 (NULL deref): in `hci_ipc_send_frame` — Sunrise-specific code path
- Bug 2 (SendImage assert): in `SendImage` handler — Sunrise-specific selector
- Bug 3 (unprivileged control): via Sunrise's IOUserService with allow-any-userclient-access

**CentauriBeta is a completely different driver** with different:
- Entitlements (no allow-any-userclient-access, has app-sandbox)
- UserClient classes (CentauriBetaUserClient, not AppleSunriseBluetoothClient)
- Code paths (Apple-written, not MediaTek-ported Linux btmtk code)

**Assessment:** The Neo BT bugs are **MediaTek Sunrise-specific**, not generic Apple BT bugs.
They affect devices with MT7932 hardware (MacBook Neo with A18 Pro). The M5 Air is NOT
vulnerable to these specific bugs because it uses different BT silicon and driver.

However: CentauriBeta is Apple's FIRST in-house BT driver — it's new, untested silicon
with zero prior security research. It deserves its own deep dive.

## Devices likely affected by Neo BT bugs

Only devices with MediaTek MT7932 (Sunrise) BT:
- MacBook Neo (A18 Pro / T8140) — **CONFIRMED**
- Possibly other A18-based Macs if any ship with MT7932
- NOT the M5 Air (uses Apple N1 / Centauri)
- NOT iPhones (use Broadcom)
