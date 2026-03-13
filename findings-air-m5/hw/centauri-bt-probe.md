# AppleCentauriBeta Bluetooth DEXT IOKit Probe Results

**Date:** 2026-03-12
**Target:** MacBook Air M5 (T8142 / N1 Proxima Silicon) — J813AP
**Driver:** AppleCentauriBeta — Apple's first in-house Bluetooth driver
**PCI Match:** `0x1903106b 0x1181106b` (Intel Vendor 0x106b = Apple custom, Device 0x1903/0x1181)
**Mode:** Observational only, no crash-inducing inputs

---

## Executive Summary

All CentauriBeta IOKit services are **properly gated**. No unprivileged userspace process can open any Centauri-related service without the `com.apple.developer.driverkit.userclient-access` entitlement specifically listing `com.apple.driver.AppleCentauriBeta`. The DEXT entitlement model is functioning correctly for this driver stack.

However, notable findings:
1. **No `allow-any-userclient-access`** is set on any Centauri DEXT — access is entitlement-restricted
2. Two distinct error codes reveal the internal gating architecture
3. `bluetoothd` holds the required entitlement and is the sole intended client
4. The Airship helper UserClients (Memregion, Timesync, Interface) are internal DEXT-to-DEXT only
5. There are **7 distinct UserClient types** defined across the Centauri stack, none reachable from unprivileged userspace

---

## 1. Service Inventory

### 1.1 IOUserService Instances (DEXT services)

Total IOUserService instances found: **24** (system-wide)
Centauri-related: **22** across 3 DEXTs

| # | Service Name | IOUserClass | DEXT Server | Open(type=0) | Open(type=1) |
|---|-------------|-------------|-------------|--------------|--------------|
| 1 | CentauriBeta | CentauriBeta | com.apple.driver.AppleCentauriBeta | 0xe00002e2 | 0xe00002e2 |
| 2 | CentauriAlpha | CentauriAlpha | com.apple.driver.AppleCentauriAlpha | 0xe00002e2 | 0xe00002e2 |
| 3 | CentauriControl | CentauriControl | com.apple.driver.AppleCentauriControl | 0xe00002e2 | 0xe00002e2 |
| 4 | AirshipDriverDKBeta | AirshipDriverDK | com.apple.driver.AppleCentauriBeta | 0xe00002bc | 0xe00002e2 |
| 5 | AirshipDriverDKAlpha | AirshipDriverDK | com.apple.driver.AppleCentauriAlpha | 0xe00002bc | 0xe00002e2 |
| 6 | AirshipDriverDKControl | AirshipDriverDK | com.apple.driver.AppleCentauriControl | 0xe00002e2 | 0xe00002e2 |
| 7 | CentauriControlRemoteInterface | CentauriControlRemoteInterface | com.apple.driver.AppleCentauriControl | 0xe00002bc | 0xe00002bc |
| 8 | CentauriSubsystemPCI (Alpha) | CentauriSubsystemPCI | com.apple.driver.AppleCentauriAlpha | 0xe00002bc | 0xe00002bc |
| 9 | CentauriSubsystemPCI (Control) | CentauriSubsystemPCI | com.apple.driver.AppleCentauriControl | 0xe00002bc | 0xe00002bc |
| 10 | CentauriSubsystemPCI (Beta) | CentauriSubsystemPCI | com.apple.driver.AppleCentauriBeta | 0xe00002bc | 0xe00002bc |
| 11 | CentauriDebug (Alpha) | CentauriDebug | com.apple.driver.AppleCentauriAlpha | 0xe00002bc | 0xe00002bc |
| 12 | CentauriDebug (Control) | CentauriDebug | com.apple.driver.AppleCentauriControl | 0xe00002bc | 0xe00002bc |
| 13 | CentauriDebug (Beta) | CentauriDebug | com.apple.driver.AppleCentauriBeta | 0xe00002bc | 0xe00002bc |
| 14 | CCPluginNubAlpha | CentauriDebugNub | com.apple.driver.AppleCentauriAlpha | 0xe00002bc | 0xe00002bc |
| 15 | CCPluginNubControl | CentauriDebugNub | com.apple.driver.AppleCentauriControl | 0xe00002bc | 0xe00002bc |
| 16 | CCPluginNubBeta | CentauriDebugNub | com.apple.driver.AppleCentauriBeta | 0xe00002bc | 0xe00002bc |
| 17 | CentauriDebugPluginCC (Control) | CentauriDebugPluginCC | com.apple.driver.AppleCentauriControl | 0xe00002bc | 0xe00002bc |
| 18 | CentauriDebugPluginCC (Beta) | CentauriDebugPluginCC | com.apple.driver.AppleCentauriBeta | 0xe00002bc | 0xe00002bc |
| 19 | CentauriDebugPluginCC (Alpha) | CentauriDebugPluginCC | com.apple.driver.AppleCentauriAlpha | 0xe00002bc | 0xe00002bc |
| 20 | CoProcBinaryLogger | CoProcBinaryLogger | com.apple.driver.AppleCentauriControl | 0xe00002bc | 0xe00002bc |
| 21 | IO80211ReporterProxy | IO80211ReporterProxy | com.apple.driver.AppleCentauriAlpha | 0xe00002bc | 0xe00002bc |
| 22 | AppleWLANDriver | AppleWLANDriver | com.apple.driver.AppleCentauriAlpha | 0xe00002bc | 0xe00002bc |

### 1.2 IOUserUserClient Instances (pre-opened by DEXT framework)

These are instantiated by the DEXT runtime for inter-DEXT communication. They are **not matchable** via IOServiceGetMatchingServices from userspace (IOServiceMatching("IOUserUserClient") returns 0 results).

Observed in IORegistry (all `!registered, !matched`):

| UserClient Class | Parent Service | Count |
|-----------------|---------------|-------|
| AirshipCentauriHelperInterfaceUserClient | AirshipDriverDKBeta | 7 |
| AirshipCentauriHelperInterfaceUserClient | AirshipDriverDKAlpha | 1 |
| AirshipCentauriHelperInterfaceUserClient | AirshipDriverDKControl | 1 |
| AirshipCentauriHelperTimesyncUserClient | AirshipDriverDKBeta | 1 |
| AirshipCentauriHelperMemregionUserClient | (not instantiated — defined in personality only) | 0 |
| AirshipCentauriHelperBootUserClient | AirshipDriverDKControl | (defined, not seen instantiated) | 0 |

---

## 2. Error Code Analysis

Two distinct IOKit error codes were returned, revealing the internal architecture:

### 0xe00002e2 — kIOReturnNoResources
**Meaning:** The service *has* a `CentauriUserClientProperties` or similar UserClient class defined in its personality, but the IOKit DEXT framework **denied creation** because the calling process lacks the required entitlement.

**Services returning this:** CentauriBeta, CentauriAlpha, CentauriControl, AirshipDriverDKControl(type=0), AirshipDriverDKAlpha(type=1), AirshipDriverDKBeta(type=1)

**Significance:** These are the services that *would* be accessible if the caller had the `com.apple.developer.driverkit.userclient-access` entitlement with the appropriate DEXT server name.

### 0xe00002bc — kIOReturnNotPermitted
**Meaning:** The service does **not** define any UserClient class at all, so IOServiceOpen is not applicable.

**Services returning this:** All CentauriDebug*, CentauriSubsystemPCI, CoProcBinaryLogger, IO80211ReporterProxy, AppleWLANDriver, CentauriControlRemoteInterface, AirshipDriverDK{Alpha,Beta}(type=0)

**Significance:** These are purely internal services with no UserClient interface. They cannot be opened from userspace under any entitlement configuration.

---

## 3. Entitlement Analysis

### 3.1 DEXT Entitlements (driver-side)

**AppleCentauriBeta.dext:**
- `com.apple.developer.driverkit` = true
- `com.apple.developer.driverkit.transport.pci` = true
- `com.apple.driver.centauri.publish` = true
- `com.apple.private.corecaptureclient.driverkit` = true
- `com.apple.private.driverkit.driver-launch-configuration` = true
- `com.apple.security.app-sandbox` = true
- **NO** `allow-any-userclient-access`
- **NO** `com.apple.developer.driverkit.allow-any-userclient-access`

**AppleCentauriAlpha.dext:** (same as Beta, plus `com.apple.private.wifi.driverkit`)

**AppleCentauriControl.dext:** (same base, plus `com.apple.private.coprocessor-logging`, `com.apple.private.driverkit.allows-publish`)

### 3.2 Client Entitlements (bluetoothd)

`/usr/sbin/bluetoothd` (PID varies) holds:
- **`com.apple.developer.driverkit.userclient-access`** with values:
  - `com.apple.driver.driverkit.serial`
  - `com.apple.driver.AppleCentauriBeta`
- `com.apple.bluetooth.iokit-user-access` = true
- `com.apple.centaurid.xpc` = true
- `com.apple.private.driverkit.driver-access` with multiple IOUserClient class names including:
  - `IOUserUserClient`
  - `AppleConvergedIPCUserClient`
  - `AppleTrustedAccessoryManagerUserClient`
  - `AppleBluetoothModuleUserClient`
  - `IOHIDLibUserClient`
  - `IO80211APIUserClient`

### 3.3 Key Finding: Entitlement Gating is Effective

`bluetoothd` is the only daemon entitled to open `com.apple.driver.AppleCentauriBeta` user clients. The DEXT framework correctly enforces this — our probe tool (unsigned, no entitlements) received `kIOReturnNoResources` for services with UserClient definitions and `kIOReturnNotPermitted` for services without.

---

## 4. UserClient Types Defined in Centauri Stack

| UserClient IOUserClass | Defined In | Purpose | Reachable? |
|----------------------|-----------|---------|-----------|
| CentauriBetaUserClient | AppleCentauriBeta.dext | Primary BT UserClient | bluetoothd only |
| AirshipCentauriHelperMemregionUserClient | All 3 DEXTs | Memory region mapping (HIGH VALUE) | DEXT-to-DEXT only |
| AirshipCentauriHelperTimesyncUserClient | All 3 DEXTs | Time synchronization | DEXT-to-DEXT only |
| AirshipCentauriHelperInterfaceUserClient | All 3 DEXTs | Control interface | DEXT-to-DEXT only |
| AirshipCentauriHelperBootUserClient | AppleCentauriControl.dext | Boot/firmware loading | DEXT-to-DEXT only |
| CCDataPipeUserClient | CoreCapture framework | Debug data pipe | CoreCapture clients |
| CCLogPipeUserClient | CoreCapture framework | Debug log pipe | CoreCapture clients |

---

## 5. Architecture Observations

### 5.1 Three-DEXT Architecture
The Centauri BT+WiFi chip runs three cooperating DEXTs:
- **AppleCentauriControl** — Multi-function controller, coprocessor management, boot sequencing
- **AppleCentauriAlpha** — WiFi subsystem (802.11, WLAN driver)
- **AppleCentauriBeta** — Bluetooth subsystem (the primary target)

All three share the same PCI device (`0x1903106b` / `0x1181106b`) via `IOMatchCategory` partitioning.

### 5.2 Airship Framework
The "Airship" framework is Apple's internal DEXT helper infrastructure for coprocessor management:
- `AirshipDriverDK` — Base class for per-subsystem drivers
- `AirshipCentauriHelper*UserClient` — Inter-DEXT communication channels
- `CentauriSubsystemPCI` — PCI subsystem abstraction per DEXT

### 5.3 Target Name
`TargetName = "J813AP"` confirms this is the MacBook Air M5 board.
`AirshipDriverConfigName = "t2026-CentauriBeta"` — firmware config reference.

---

## 6. Attack Surface Assessment

### 6.1 From Unprivileged Userspace: BLOCKED
- All 22 Centauri IOUserService instances return error on IOServiceOpen
- No IOUserUserClient instances are matchable from userspace
- No `allow-any-userclient-access` is set on any DEXT

### 6.2 From Entitled Process (bluetoothd compromise):
If an attacker compromises `bluetoothd`, they gain access to:
- `CentauriBetaUserClient` — the primary attack surface
- Selector probing would be meaningful from this context
- `bluetoothd` also has access to `IOUserUserClient` class generally

### 6.3 Inter-DEXT Attack Surface:
- `AirshipCentauriHelperMemregionUserClient` — Memory region mapping between DEXTs. If a WiFi DEXT (Alpha) is compromised, it could potentially access BT memory regions via this interface
- `AirshipCentauriHelperInterfaceUserClient` — 7 instances on Beta alone suggests rich command interface between DEXTs

### 6.4 CoreCapture Debug Surface:
- CCDataPipe and CCLogPipe user clients exist for diagnostic data extraction
- These may be accessible to CoreCapture-entitled processes (sysdiagnose, etc.)

---

## 7. Recommendations for Further Research

1. **bluetoothd as pivot:** Compromise of bluetoothd (e.g., via malicious BLE device) would unlock CentauriBetaUserClient selector probing. Priority: enumerate selectors from entitled context.

2. **Inter-DEXT interface:** The AirshipCentauriHelperMemregionUserClient is the highest-value target — memory region mapping between WiFi and BT subsystems. A WiFi exploit could chain into BT.

3. **Firmware analysis:** `AirshipDriverConfigName = "t2026-CentauriBeta"` — the firmware blob should be extractable and reversible.

4. **CoreCapture pipes:** CCDataPipe/CCLogPipe may leak sensitive BT state to debug infrastructure.

5. **centauri-boot-args NVRAM:** The NVRAM key `centauri-boot-args` (seen in NVRAM stats) may allow boot-time configuration injection if writable.

---

## 8. Tool Output Reference

Probe tool: `~/code/apple-vuln-research/tools/custom/centauri-probe/centauri_bt_probe.c`
Compiled binary: `~/code/apple-vuln-research/tools/custom/centauri-probe/centauri_bt_probe`

Build: `clang -o centauri_bt_probe centauri_bt_probe.c -framework IOKit -framework CoreFoundation`

---

## Appendix: Raw Error Codes

| Error Code | Symbolic Name | Meaning |
|-----------|--------------|---------|
| 0xe00002e2 | kIOReturnNoResources | UserClient class defined, creation denied (entitlement) |
| 0xe00002bc | kIOReturnNotPermitted | No UserClient class defined on service |
| 0xe00002c1 | kIOReturnNotPrivileged | Privilege check failed (not seen in this probe) |
| 0x00000000 | KERN_SUCCESS | Service opened successfully (not seen — all blocked) |
