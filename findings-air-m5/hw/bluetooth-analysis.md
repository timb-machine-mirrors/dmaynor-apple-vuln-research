# Bluetooth Stack Deep Analysis - MacBook Air M5 (T8142)

**Date:** 2026-03-12
**Host:** MacBook Air M5 (J813AP), macOS 26.3.1 (Build 25D2128)
**Chipset (system_profiler):** N1
**BT Firmware:** MAC FW Version: 1.515.221.0, PHY FW Version: 2.1.507.102
**Transport:** PCIe
**Product ID:** 0x4A46
**Vendor ID:** 0x004C (Apple)

---

## CRITICAL FINDING: M5 Does NOT Use AppleSunriseBluetooth

The MacBook Air M5 (N1 chipset) uses an **entirely different Bluetooth driver stack** than the Neo (which uses AppleSunriseBluetooth for MediaTek MT7922/MT7923). The M5 uses Apple's **Centauri** driver family.

**Active BT driver on this machine:** `AppleCentauriBeta` (com.apple.driver.AppleCentauriBeta)
**AppleSunriseBluetooth:** Present on disk but **NOT loaded** -- zero IORegistry entries.

### Why AppleSunriseBluetooth Is Not Active

The Sunrise DEXT matches PCI vendor 0x14c3 (MediaTek): `IOPCIMatch = "0x792a14c3 0x792b14c3 0x793b14c3"`

The M5's N1 chipset uses PCI vendor 0x106b (Apple): `IOPCIMatch = "0x1903106b 0x1181106b"` (CentauriBeta)

The N1 is **not a MediaTek chip** -- it is Apple's own silicon wireless controller. The Centauri stack (Alpha=WiFi, Beta=Bluetooth, Control=multifunction manager) is a completely different codebase from Sunrise.

---

## 1. AppleSunriseBluetooth DEXT (Present but Inactive)

### Binary Details
- **Path:** `/System/Library/DriverExtensions/com.apple.AppleSunriseBluetooth.dext/com.apple.AppleSunriseBluetooth`
- **Size:** 1,162,304 bytes (1.1 MB) -- significantly larger than Neo's ~200KB
- **Type:** Mach-O universal binary (x86_64 + arm64e)
- **SHA256:** `9d7a555e56268edb9f9d11da1a9f09e9ee0f2bf502bb3a1bf03167dfb7df7e6e`
- **UUID (arm64e):** 0211D443-F6E0-3FC7-A4B3-D0C8CD8306A9
- **Platform:** DriverKit 25.3
- **Source Version:** 100.0
- **Build Version:** 301
- **Xcode:** 2600 (Build 17A6264l)
- **TEXT segment:** 294,912 bytes (194,920 bytes code)
- **Symbol count:** 1,357

### Bundled Firmware
- `BT_RAM_CODE_MT7922_1_1_hdr.bin` (576,079 bytes)
- `BT_RAM_CODE_MT7923_1_1_hdr_ipc.bin` (437,344 bytes)

### Entitlements (SECURITY-CRITICAL)
```
com.apple.developer.driverkit = true
com.apple.developer.driverkit.allow-any-userclient-access = true   <<<< NO CLIENT ENTITLEMENT CHECK
com.apple.developer.driverkit.family.networking = true
com.apple.developer.driverkit.transport.pci = true
com.apple.developer.driverkit.transport.pci.bridge = true
com.apple.private.bluetooth.driverkit = true
com.apple.private.custom-coredump-location = "bt-sunrise-dextcrash-%P.%T.core"
com.apple.private.driverkit.driver-launch-configuration = true
com.apple.private.driverkit.test-driver = true                     <<<< TEST DRIVER FLAG
com.apple.private.enable-coredump-on-panic = "bt-sunrise-dext"
com.apple.security.exception.files.absolute-path.read-write = ["/cores/"]
```

### ExternalMethod Dispatch Tables (from symbols)

**AppleSunriseBluetoothClient::sMethods** (at 0x100048648):
Selectors mapped from symbol analysis:
| Sel | Method | Notes |
|-----|--------|-------|
| 0 | powerModule | Power control |
| 1 | open | Open client connection |
| 2 | close | Close client connection |
| 3 | powerCycle | Power cycle BT module |
| 4 | coredumpModule | Trigger coredump |
| 5 | functionReset | Reset BT function |
| 6 | SendImage | Firmware image upload |
| 7 | TimeSync | Time synchronization |

**AppleSunriseBluetoothIPCClient::sMethods** (at 0x100048588):
| Sel | Method | Notes |
|-----|--------|-------|
| 0 | read | IPC read |
| 1 | write | IPC write |

### Vulnerability-Relevant Strings
- `hci_ipc_send_frame` -- function at 0x10001f3c0 with 3 cold paths (.cold.1/.cold.2/.cold.3)
- `SendImage` -- function at 0x100009774 with 4 cold paths (error handlers)
- `%s: bdev == NULL` -- NULL pointer check (potential deref if check fails)
- `%s: bdev is NULL!` and `[ERR] bdev is NULL` -- multiple NULL checks
- `%s@%d:ivars is NULL` -- ivars NULL check in ExternalMethod path
- `%s@%d:Got a null completion.` -- NULL completion handler
- `%s@%d:skip sendImage in power off state` -- state check bypass potential
- `WMT_ASSERT_CMD` / `FD5B_ASSERT_CMD` -- firmware assert commands
- `btmtk_cif_chip_7922_register` -- confirms MediaTek MT7922 codebase

---

## 2. AppleCentauriBeta DEXT (ACTIVE Bluetooth Driver)

### Binary Details
- **Path:** `/System/Library/DriverExtensions/AppleCentauriBeta.dext/AppleCentauriBeta`
- **Size:** 134,848 bytes (132 KB)
- **Type:** Mach-O universal binary (x86_64 + arm64e)
- **PCI Match:** `0x1903106b 0x1181106b` (Apple vendor)
- **IORegistry:** Registered, matched, active
- **TargetName:** J813AP (MacBook Air M5)
- **AirshipDriverConfigName:** t2026-CentauriBeta
- **UserClient class:** CentauriBetaUserClient
- **UserClient active:** Yes (IOUserUserClient registered in IORegistry)

### Entitlements
```
com.apple.developer.driverkit = true
com.apple.developer.driverkit.transport.pci = true
com.apple.driver.centauri.publish = true
com.apple.private.corecaptureclient.driverkit = true
com.apple.private.custom-coredump-location = "AppleCentauriBeta-dextcrash-%P.%T.core"
com.apple.private.driverkit.driver-launch-configuration = true
com.apple.private.enable-coredump-on-panic = "cent-beta"
com.apple.security.app-sandbox = true
```

### Key Entitlement Differences from Sunrise
| Entitlement | Sunrise | CentauriBeta |
|-------------|---------|--------------|
| allow-any-userclient-access | **YES** | **NO** |
| test-driver | **YES** | NO |
| app-sandbox | NO | **YES** |
| networking family | YES | NO |

**CentauriBeta does NOT have `allow-any-userclient-access`.** This means userclient connections require proper entitlement checks. This is a significant security improvement over the Sunrise driver.

### Centauri Architecture (3-DEXT Stack)
- **CentauriControl** (pci106b,1901 / pci106b,1900) -- Multi-function manager
- **CentauriAlpha** (pci106b,1902) -- WiFi subsystem
- **CentauriBeta** (pci106b,1903 / pci106b,1181) -- Bluetooth subsystem

All three run in separate DEXT processes but share the same Centauri codebase architecture with `CentauriSubsystem` base class.

---

## 3. Firmware on Disk

### MediaTek Bluetooth Firmware (for Sunrise, inactive)
Located in DEXT bundle:
- `BT_RAM_CODE_MT7922_1_1_hdr.bin` (576 KB)
- `BT_RAM_CODE_MT7923_1_1_hdr_ipc.bin` (437 KB)

### MediaTek WiFi/BT Combo Firmware (in /usr/share/firmware/bluetooth/)
- `MT7932B0_OS_TypeB_0.1.44.0_241001003711.bin` (603 KB)
- `MT7932B1_OS_TypeB_0.1.129.0_260112233855.bin` (612 KB)
- `MT7932_PTB_IzubaA_0.1.0.0_20251021141303.ptx` (198 bytes)

These MT7932 firmware files are present but unused on this hardware. They would be used on devices with the MT7932 chipset (a different product line).

### Apple/Broadcom Bluetooth Firmware (legacy, in /usr/share/firmware/bluetooth/)
Extensive collection of BCM4377/4378/4387/4388 firmware for older Macs. Not relevant to N1 chipset.

---

## 4. Neo Bug Applicability Assessment

### Bug 1: NULL deref in hci_ipc_send_frame
- **Sunrise binary:** Function present at 0x10001f3c0 with 3 cold (error) paths
- **Applicable to M5?** **NO.** AppleSunriseBluetooth is not loaded. The `hci_ipc_send_frame` function is MediaTek IPC-specific code. CentauriBeta uses a completely different IPC mechanism.
- **If Sunrise were loaded:** The binary at 1.1MB is a different build from Neo's ~200KB binary. The SHA256 differs. The build version is 301 on DriverKit 25.3. The bug may or may not exist in this version -- static analysis of the arm64e binary would be needed.

### Bug 2: SendImage assert
- **Sunrise binary:** Function at 0x100009774 with 4 cold paths and state checks ("skip sendImage in power off state", "skip sendImage in SoC Reset")
- **Applicable to M5?** **NO.** Same reason -- driver not loaded. CentauriBeta has no SendImage method.
- **If Sunrise were loaded:** The version on this system has additional state validation strings not present in smaller builds. The assert may have been hardened. Needs disassembly to confirm.

### Bug 3: Unprivileged selector 3/4/5 (powerCycle/coredumpModule/functionReset)
- **Sunrise binary:** These selectors exist and the `allow-any-userclient-access` entitlement means any process can open a userclient.
- **Applicable to M5?** **NO.** CentauriBeta does NOT have `allow-any-userclient-access`. Even if CentauriBeta exposed similar selectors, the userclient connection would require proper entitlements.
- **If Sunrise were loaded:** The selectors are present. The DEXT still has `allow-any-userclient-access = true` and `test-driver = true`. These bugs would theoretically apply if the driver matched hardware.

---

## 5. CentauriBeta Attack Surface Assessment

While the Neo bugs do not apply, CentauriBeta presents its own attack surface:

### Positive Security Properties
- No `allow-any-userclient-access` -- userclient requires entitlement
- Has `app-sandbox = true` -- DEXT itself is sandboxed
- No `test-driver` flag
- Smaller binary (132 KB vs 1.1 MB) -- reduced attack surface

### Potential Concerns
- **CentauriBetaUserClient is active** in IORegistry (id 0x100001146) -- something already has a userclient connection open
- The `CentauriUserClientProperties` defines `CentauriBetaUserClient` as the IOUserClass
- No `IODriverKitPublishEntitlementsKey` on CentauriBeta (unlike CentauriControl which requires `com.apple.driver.centauri.publish`)
- The `IOPCITunnelCompatible = Yes` flag means it can operate behind Thunderbolt tunnels

### Research Directions for CentauriBeta
1. What entitlement is required to open CentauriBetaUserClient?
2. What selectors does CentauriBetaUserClient expose?
3. Is there input validation on the BT HCI path through the Centauri stack?
4. The CoreCapture subsystem (CCDataPipeUserClient, CCLogPipeUserClient) may have its own attack surface

---

## 6. Summary

| Property | Neo (AppleSunriseBluetooth) | M5 (AppleCentauriBeta) |
|----------|---------------------------|----------------------|
| Chipset | MediaTek MT7922/MT7923 | Apple N1 |
| PCI Vendor | 0x14c3 (MediaTek) | 0x106b (Apple) |
| Transport | PCIe | PCIe |
| Driver Active | YES (on Neo) | YES (on M5) |
| Binary Size | ~200KB (Neo) / 1.1MB (M5 disk) | 132KB |
| allow-any-userclient | YES | NO |
| test-driver | YES | NO |
| app-sandbox | NO | YES |
| Neo Bug 1 (NULL deref) | Vulnerable | NOT APPLICABLE |
| Neo Bug 2 (SendImage) | Vulnerable | NOT APPLICABLE |
| Neo Bug 3 (unpriv sel) | Vulnerable | NOT APPLICABLE |

**Bottom line:** The MacBook Air M5 with the N1 chipset uses Apple's own Centauri Bluetooth stack, which is architecturally different from and more locked-down than the MediaTek Sunrise stack. The three Neo bugs are not applicable to this hardware. However, CentauriBeta is a new, less-studied driver that warrants its own focused security analysis.

The Sunrise DEXT binary on this system (1.1MB, build 301) appears to be a universal/combined build shipped with macOS for compatibility with other hardware configurations. It is never loaded on N1 hardware.
