# Finding: MT7932 WiFi IOCTL Active Probing Results

**Date:** 2026-03-12
**Severity:** LOW (direct IOKit access blocked) / HIGH (architectural comparison with BT)
**Target:** MacBook Neo (A18 Pro / t8140), macOS 26 Tahoe (25D2140)
**Component:** com.apple.AppleSunriseWLAN DriverKit extension (MediaTek MT7932)

---

## Summary

Despite `allow-any-userclient-access=true` in the WiFi DEXT entitlements, the 486 WiFi IOCTL
handlers are **NOT accessible** from unprivileged processes. The kernel-side `IOUserNetworkWLAN`
class (from IOSkywalkFamily) enforces client entitlement checks that `IOUserService` (used by BT)
does not.

This creates a stark security contrast between WiFi and Bluetooth on the same chip:

| Property | WiFi (WLAN) | Bluetooth |
|----------|-------------|-----------|
| DEXT entitlement | `allow-any-userclient-access` | `allow-any-userclient-access` |
| Kernel class | `IOUserNetworkWLAN` | `IOUserService` |
| Client entitlement required | YES (`IO80211APIUserClient` + DriverKit access) | **NO** |
| IOServiceOpen from any process | **BLOCKED** (kIOReturnError) | **ALLOWED** |
| Total IOCTL/method surface | 486 IOCTLs | 11 selectors + 2 IPC |
| Unprivileged reach | 0 IOCTLs | ALL selectors |

---

## WiFi Access Control Architecture

### What blocks unprivileged WiFi access

```
Unprivileged Process → IOServiceOpen(IOUserNetworkWLAN)
                       ↓
  Kernel: IOUserNetworkWLAN::newUserClient()
  Checks: com.apple.security.iokit-user-client-class == "IO80211APIUserClient"
  AND:    com.apple.private.driverkit.driver-access includes WiFi
                       ↓ (FAIL for unprivileged process)
  Returns kIOReturnError (0xe00002bc)
```

### What allows privileged WiFi access

```
airportd (root) → IOServiceOpen(IOUserNetworkWLAN)
                  ↓
  Kernel checks entitlements:
    ✓ com.apple.security.iokit-user-client-class: IO80211APIUserClient
    ✓ com.apple.private.driverkit.driver-access: com.apple.private.wifi.driverkit
                  ↓ (PASS)
  Returns kIOReturnSuccess → IO80211APIUserClient created
```

### Why BT is different

```
Any Process → IOServiceOpen(IOUserService [BT])
              ↓
  Kernel: IOUserService::newUserClient()
  Checks: DEXT has allow-any-userclient-access → PASS
  (NO client-side entitlement check)
              ↓ (PASS for ANY process)
  Returns kIOReturnSuccess → AppleSunriseBluetoothClient created
```

---

## Probing Results

### Direct IOKit (IOServiceOpen)
| Interface | Class | IOServiceOpen | Result |
|-----------|-------|---------------|--------|
| AppleSunriseWLANInfraInterface | IOUserNetworkWLAN | BLOCKED | kIOReturnError |
| AppleSunriseWLANAWDLInterface | IOUserNetworkWLAN | BLOCKED | kIOReturnError |
| AppleSunriseWLANSoftAP | IOUserNetworkWLAN | BLOCKED | kIOReturnError |
| AppleSunriseWLANLowLatencyInterface | IOUserNetworkWLAN | BLOCKED | kIOReturnError |
| AppleSunriseWLAN (parent) | IOUserService | BLOCKED | kIOReturnError |
| CCPipe (CoreCapture) | CCIOService | BLOCKED | kIOReturnExclusiveAccess |
| CCCapture | CCIOService | BLOCKED | kIOReturnUnsupported |
| AppleSunriseBluetooth | IOUserService | **OPEN** | kIOReturnSuccess |
| AppleSunriseBluetoothIPC (×4) | IOUserService | **OPEN** | kIOReturnSuccess |

### Apple80211 Private Framework
- `Apple80211Open()`: SUCCESS (returns handle)
- `Apple80211GetIfListCopy()`: SUCCESS (returns ["en0"])
- `Apple80211BindToInterface("en0")`: **FAILS** (err=-1) — UserClient open blocked internally
- `Apple80211BindToInterfaceWithService(svc)`: **FAILS** (err=-1) — same reason
- GET/SET IOCTLs: Cannot reach (bind fails)

### CoreWLAN Framework (public)
- Interface enumeration: YES (en0 visible)
- SSID/BSSID: **REDACTED** (privacy feature in macOS 26, returns null)
- WiFi scan: YES (24 networks found, SSIDs/BSSIDs hidden)
- Channel info: YES (ch 149, 80MHz, WiFi 6E)
- Signal: YES (RSSI -27 dBm, noise -94 dBm, 1201 Mbps)
- Supported channels: 331 total (13 2.4GHz, 89 5GHz, 229 6GHz — WiFi 6E)
- Monitor mode set: NOT AVAILABLE through CoreWLAN
- WiFiAware (NAN) runtime: NOT AVAILABLE at app level

---

## Entitlement Analysis

### WiFi DEXT (com.apple.AppleSunriseWLAN)
```
com.apple.developer.driverkit = true
com.apple.developer.driverkit.allow-any-userclient-access = true
com.apple.developer.driverkit.family.networking = true
com.apple.developer.driverkit.transport.pci = true
com.apple.developer.driverkit.transport.pci.bridge = true
com.apple.private.wifi.driverkit = true  ← WiFi-specific
```

### BT DEXT (com.apple.AppleSunriseBluetooth)
```
com.apple.developer.driverkit = true
com.apple.developer.driverkit.allow-any-userclient-access = true
com.apple.developer.driverkit.family.networking = true
com.apple.developer.driverkit.transport.pci = true
com.apple.developer.driverkit.transport.pci.bridge = true
com.apple.private.bluetooth.driverkit = true  ← BT-specific
com.apple.private.driverkit.test-driver = true  ← TEST DRIVER (BT only!)
```

### airportd (WiFi daemon, CLIENT)
```
com.apple.security.iokit-user-client-class: IO80211APIUserClient
com.apple.private.driverkit.driver-access: com.apple.private.wifi.driverkit
com.apple.security.temporary-exception.iokit-user-client-class: IO80211APIUserClient
```

**Key difference:** airportd has `iokit-user-client-class: IO80211APIUserClient`, which the kernel
checks. No equivalent entitlement is required for BT UserClients because `IOUserService` doesn't
enforce client-side entitlement checks.

---

## Security Implications

### Positive Findings (WiFi is properly gated)
1. Despite `allow-any-userclient-access`, WiFi IOCTLs are kernel-gated
2. The IOUserNetworkWLAN class adds defense-in-depth beyond DriverKit entitlements
3. CoreWLAN redacts SSID/BSSID from non-privileged processes (privacy improvement)
4. WiFiAware (NAN) is not available at app level
5. Monitor mode not settable through public APIs

### Negative Finding (BT should have same gating)
1. **The BT DEXT registers as plain IOUserService instead of IOUserNetworkBluetooth** (or equivalent)
2. This bypasses the kernel-side entitlement check that protects WiFi
3. Same DEXT team (MediaTek Sunrise), same `allow-any-userclient-access`, different security posture
4. **Recommendation:** BT should use a kernel class that enforces client entitlements, matching WiFi's model

### Attack Surface Comparison
- **WiFi attack surface from unprivileged:** CoreWLAN scan results only (no IOCTLs)
- **BT attack surface from unprivileged:** ALL 11 main selectors + 4 IPC channels + raw HCI

---

## Artifacts

- `tools/custom/wifi-probe/wifi_probe.c` — IOKit-based WiFi probe (demonstrates blocking)
- `tools/custom/wifi-probe/wifi_apple80211_probe.c` — Apple80211 framework probe
- CoreWLAN test data: 331 channels, WiFi 6E (2.4/5/6 GHz), 24 networks

## Next Steps

1. The WiFi attack surface is effectively gated — focus should remain on BT
2. airportd as a privileged target: compromise airportd → full WiFi IOCTL access
3. Check if any other daemon with WiFi entitlements is less hardened
4. CoreCapture CCPipe returns ExclusiveAccess — suggests it IS openable but airportd holds it
