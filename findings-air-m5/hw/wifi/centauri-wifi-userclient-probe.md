# Air M5: CentauriAlpha WiFi UserClient IOServiceOpen Probe

**Date:** 2026-03-12
**Target:** MacBook Air M5 (M5 chip, macOS 26 Tahoe)
**Probe tool:** `tools/custom/air-m5-centauri-wifi-probe/centauri_wifi_probe.c`
**Raw output:** `artifacts/air-m5-centauri-wifi-probe-output.txt`

## Summary

Tested IOServiceOpen access to all CentauriAlpha/Beta WiFi-related IOKit services from unprivileged userspace (UID 501). **All services denied access** -- no UserClient connections were possible without entitlements.

## Key Results

### Error Code Reference (corrected)
| Hex Code     | IOKit Name                | Meaning |
|-------------|--------------------------|---------|
| 0xe00002bc  | kIOReturnError           | General error (service doesn't support opening) |
| 0xe00002c1  | kIOReturnNotPrivileged   | Entitlement/privilege check failed |
| 0xe00002c5  | kIOReturnExclusiveAccess | Already opened exclusively |
| 0xe00002e2  | kIOReturnNotPermitted    | Operation not permitted |

### Per-Service Results

| Service | Error | Interpretation |
|---------|-------|----------------|
| **CentauriAlpha** (main WiFi radio) | 0xe00002e2 (NotPermitted) | Provider service, no UserClient defined for unprivileged |
| **CentauriBeta** (secondary radio) | 0xe00002e2 (NotPermitted) | Same as Alpha |
| **CentauriControl** (ctrl plane) | 0xe00002e2 (NotPermitted) | Same |
| CentauriControlRemoteInterface | 0xe00002bc (Error) | No UserClient factory |
| CentauriSubsystemPCI (x3) | 0xe00002bc (Error) | No UserClient factory |
| CentauriDebug (x3) | 0xe00002bc (Error) | No UserClient factory |
| CentauriDebugPluginCC (x3) | 0xe00002bc (Error) | No UserClient factory |
| **AirshipDriverDKAlpha** | type=0: 0xe00002bc, types 1-3: 0xe00002e2 | Interesting: different errors by type |
| AirshipDriverDKControl | 0xe00002e2 (NotPermitted) | No access |
| **AppleWLANDriver** | types 0,1,3: 0xe00002bc; **type=2: 0xe00002c5 (ExclusiveAccess)** | Type 2 is gated by exclusive lock |
| IO80211ReporterProxy | 0xe00002bc (Error) | No UserClient factory |
| **IOUserNetworkWLAN** (x4 instances) | 0xe00002bc (Error) | STA, Hotspot, AWDL, LowLatency all denied |
| CCIOService (many instances) | Mix of 0xe00002bc and 0xe00002e2 | CoreCapture services, all denied |

### Phase 3 (Existing IOUserUserClient instances)
No CentauriAlpha/Beta/Control UserClient instances found in the registry. This means no other process currently holds an open UserClient to these services, OR they are instantiated on-demand and destroyed on close.

The only existing IOUserUserClient instance found was `AirshipCentauriHelperInterfaceUserClient` (from ioreg tree), but it was not matchable via IOServiceGetMatchingServices (likely because it's !registered).

### Phase 5 (Broad sweep)
Zero WiFi-related IOUserUserClient instances were matchable.

## Entitlement Analysis

### CentauriAlpha.dext Entitlements
- `com.apple.developer.driverkit` = true
- `com.apple.developer.driverkit.transport.pci` = true
- `com.apple.driver.centauri.publish` = true
- `com.apple.private.wifi.driverkit` = true
- **NO `allow-any-userclient-access`**

### CentauriBeta.dext Entitlements
- Same as Alpha, **NO `allow-any-userclient-access`**

### CentauriControl.dext Entitlements
- `com.apple.private.driverkit.allows-publish` = true
- **NO `allow-any-userclient-access`**

### AppleSunriseWLAN.dext (NOT loaded on M5, it's for Broadcom)
- **HAS `allow-any-userclient-access` = true**
- Has `com.apple.developer.driverkit.family.networking` = true
- Has `/cores/` write access
- This dext is for BCM WiFi Macs, not MediaTek/Centauri

## Comparison with Neo (A18 Pro)

| Aspect | Neo (A18 Pro) | Air M5 |
|--------|---------------|--------|
| WiFi chip | MediaTek MT7932 | MediaTek (Centauri, likely MT7925/MT7927) |
| Driver stack | CentauriAlpha/Beta/Control | CentauriAlpha/Beta/Control (same) |
| IOUserNetworkWLAN gate | Returns kIOReturnError | Returns kIOReturnError (same) |
| allow-any-userclient-access | Not on Centauri dexts | Not on Centauri dexts (same) |
| WLAN driver (SunriseWLAN) | Has allow-any-userclient | Present but NOT loaded |

## Notable Findings

1. **AppleWLANDriver type=2 returns kIOReturnExclusiveAccess (0xe00002c5)** -- This is distinct from the other errors. It means the service recognizes type=2 as a valid UserClient type but it's already held by another client (likely the system WiFi daemon). This suggests the driver does have a UserClient factory for type 2, but it's exclusive. Worth investigating what entitlement is needed for types 0, 1, 3.

2. **AirshipDriverDKAlpha returns different errors per type** -- type=0 gets kIOReturnError (no factory?), types 1-3 get kIOReturnNotPermitted (factory exists but permission denied). This suggests Airship helper UserClients may be reachable with proper entitlements.

3. **The CentauriAlpha/Beta/Control main providers return kIOReturnNotPermitted** -- not kIOReturnError. This means they have UserClient factories defined but the permission check fails. The `CentauriUserClientProperties` in the IOKit personality defines `CentauriAlphaUserClient` as the UserClient class, confirming this.

4. **Unlike Bluetooth (which has allow-any-userclient-access on its dext), WiFi properly restricts UserClient access.** The BT finding (from bluetooth-attack-surface.md) showed that any process can open BT UserClients. WiFi does not have this weakness.

## Attack Surface Assessment

- **Direct UserClient access: BLOCKED** -- All 10+ WiFi-related services deny unprivileged IOServiceOpen
- **Entitlement required:** `com.apple.private.wifi.driverkit` or similar private entitlement likely needed
- **ExclusiveAccess on AppleWLANDriver type=2:** Interesting but requires entitlement first
- **Contrast with BT:** WiFi is significantly more hardened than Bluetooth on the same machine
- **Next steps:** Check if any system daemon holds entitlements that could be leveraged (confused deputy), or if SIP-off would change behavior
