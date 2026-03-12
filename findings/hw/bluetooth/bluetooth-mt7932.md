# Bluetooth Stack Analysis — MediaTek MT7932 "Sunrise"

**Date:** 2026-03-12
**Phase:** 3.1 External Interfaces
**Target:** Mac17,5 (J700AP), Apple A18 Pro (t8140), macOS 26 Tahoe

---

## Summary

Bluetooth is the second function (1:0:1) on the MediaTek MT7932 combo PCIe device. This is the first PCIe-attached BT in any Mac (all prior used USB-attached Broadcom). The driver is a DriverKit extension (`com.apple.AppleSunriseBluetooth.dext`). Two critical entitlements on the production DEXT: **`test-driver = true`** and **`allow-any-userclient-access = true`**. Combined, these mean a debug-entitled driver with no entitlement gate on UserClient connections ships in production.

## Hardware

### Chipset
- **Model:** MediaTek MT7932 (codename "Sunrise"), silicon revision **B1**
- **PCIe:** Vendor 0x14C3, Device **0x793B**, BDF 1:0:1 (function 1, WiFi is function 0)
- **Match IDs:** 0x792A14C3, 0x792B14C3, 0x793B14C3 (covers A0, B0, B1 revisions)
- **BT Address:** 10:A1:DA:21:B3:8C
- **Apple Vendor ID:** 0x004C, Product ID: 0x4A45

### HCI/LMP Versions
- **HCI Revision:** 0914
- **LMP Subrevision:** 5101
- **Supported Services:** HFP, AVRCP, A2DP, HID, Braille, LEA (LE Audio), AACP, GATT, SerialPort
- **BLE Isochronous Channels:** Supported (ISO IPC interface present — BT 5.2+)

### MMIO Regions
| BAR | Address | Size |
|-----|---------|------|
| BAR0 | (shared PCIe device) | 1 MB |
| BAR1 | (shared PCIe device) | 32 KB |

### DART/IOMMU
- **DART unit:** `dart-apcie0` at `0x90000000`
- **DART type:** `dart,t8110` (shared hardware with WiFi)
- **IOMMU parent:** `0x41` (separate logical domain from WiFi `0x40`)
- **Stream IDs:** 0x10, 0x11, 0x12 (3 SIDs)
- **VM size:** ~1 GB
- **Note:** WiFi and BT share the same `dart-apcie0` DART hardware but use different IOMMU parents. A DART hardware bypass affects both.

## Driver Architecture

### DriverKit Extension (Primary)
```
/System/Library/DriverExtensions/com.apple.AppleSunriseBluetooth.dext
  └── com.apple.AppleSunriseBluetooth (1.16 MB, arm64)
```

**Properties:**
- `IOUserServerOneProcess = true` (single process)
- `IOUserServerPreserveUserspaceReboot = true` (survives userspace reboots)
- `EnableCoreDumps = true` → `/cores/bt-sunrise-dextcrash-*.core`
- `crash-terminate-self-only = Yes` (crash won't take down WiFi or system)

### IPC Interfaces (4 protocol channels)

| Interface | Protocol | UserClient |
|-----------|----------|------------|
| AppleSunriseBluetoothIPC | **hci** | AppleSunriseBluetoothIPCClient |
| AppleSunriseBluetoothIPC | **acl** | AppleSunriseBluetoothIPCClient |
| AppleSunriseBluetoothIPC | **sco** | AppleSunriseBluetoothIPCClient |
| AppleSunriseBluetoothIPC | **iso** | AppleSunriseBluetoothIPCClient |
| AppleSunriseBluetooth | main | AppleSunriseBluetoothClient |

### Kernel Extensions
| Kext | Version | Notes |
|------|---------|-------|
| IOBluetoothFamily | 9.0.0 | Core BT framework (kernel) |
| AppleUSBTDM | 557 | USB transport (legacy, loaded but unused) |
| AppleBTM | 1.0.1 | BT Manager |

### HAL Layer
- **AppleSunriseHALDevice** — kernel-side HAL (shared with WiFi via `com.apple.driver.AppleSunrise`)
- **AppleSunriseHALClient** — DEXT-side HAL client
- `bt-calibration-bcal` blob present (board-specific RF calibration)
- `TimeSyncGPIOEventHandler` — hardware time sync between host and BT controller

## Firmware

### Embedded in DEXT (RAM code)
| File | Size | Purpose |
|------|------|---------|
| BT_RAM_CODE_MT7922_1_1_hdr.bin | 576 KB | MT7922 BT RAM code (B0 silicon?) |
| BT_RAM_CODE_MT7923_1_1_hdr_ipc.bin | 437 KB | MT7923 BT RAM code with IPC (B1?) |

### System Firmware
| File | Size | Notes |
|------|------|-------|
| MT7932B1_OS_TypeB_0.1.129.0_260112233855.bin | 612 KB | **Active** (B1 rev match, dated 2026-01-12) |
| MT7932B0_OS_TypeB_0.1.44.0_241001003711.bin | 603 KB | B0 fallback (dated 2024-10-01) |
| MT7932_PTB_IzubaA_0.1.0.0_20251021141303.ptx | 198 B | Power table / calibration |

Three distinct firmware loading paths: embedded RAM code in DEXT, system firmware in `/usr/share/firmware/bluetooth/`, and calibration data in device tree.

## UserClients (Attack Surface)

### Exposed UserClient Classes (6+)
| UserClient | Type | Notes |
|-----------|------|-------|
| AppleSunriseBluetoothClient | Main | DEXT primary client |
| AppleSunriseBluetoothIPCClient | HCI/ACL/SCO/ISO | 4 protocol-specific instances |
| IOBluetoothHCIUserClient | Kernel | HCI access via IOBluetoothFamily |
| IOUserBluetoothSerialClient | Serial | RFCOMM serial |
| IOUserPseudoSerialUserClient | Serial | Pseudo serial |
| CCLogPipeUserClient | Diagnostics | CoreCapture log pipe (x3) |
| CCDataPipeUserClient | Diagnostics | CoreCapture data pipe |

### Active Consumers
- **bluetoothd** — primary BT daemon, root, 142 entitlements
- **bluetoothuserd** (pid 1818) — user-facing BT daemon
- **BTServer.cloudpairing** (pid 1411) — iCloud BT pairing
- **BTServer.le.agent** (pid 1941) — BLE agent

## CRITICAL: Entitlements on Production DEXT

```
com.apple.developer.driverkit = true
com.apple.developer.driverkit.allow-any-userclient-access = true    ◄◄◄ WIDE OPEN
com.apple.developer.driverkit.family.networking = true
com.apple.developer.driverkit.transport.pci = true
com.apple.developer.driverkit.transport.pci.bridge = true
com.apple.private.bluetooth.driverkit = true
com.apple.private.driverkit.test-driver = true                      ◄◄◄ TEST DRIVER IN PROD
com.apple.private.driverkit.driver-launch-configuration = true
com.apple.private.custom-coredump-location = bt-sunrise-dextcrash-%P.%T.core
com.apple.private.enable-coredump-on-panic = bt-sunrise-dext
com.apple.security.exception.files.absolute-path.read-write = ["/cores/"]
```

## Security Findings

### 1. Test-Driver Entitlement in Production (CRITICAL)
`com.apple.private.driverkit.test-driver = true` on the production BT DEXT. This is a debug/test entitlement that may:
- Relax HCI command validation
- Enable additional debug commands
- Bypass test-mode restrictions in the DriverKit runtime
- Allow operations normally blocked in production

This was previously noted in Phase 2.1 (kext inventory) — now confirmed directly on the DEXT binary.

### 2. Allow-Any-UserClient-Access (CRITICAL)
`com.apple.developer.driverkit.allow-any-userclient-access = true` — any process on the system can open a UserClient to the BT DEXT without needing a specific entitlement. Combined with 6+ UserClient classes exposing HCI, ACL, SCO, ISO, and diagnostic channels, this is an extremely wide local attack surface.

### 3. WiFi+BT Combo Chip — Cross-Function Pivot (HIGH)
BT and WiFi share the same MT7932 silicon and the same `dart-apcie0` DART hardware (different logical domains 0x40/0x41). A BT firmware compromise could potentially pivot to WiFi (or vice versa) at the silicon level.

### 4. bluetoothd Has AOP Memory/Firmware Entitlements (HIGH)
`bluetoothd` (root, 142 entitlements) has `com.apple.private.aop.raw-memory` and firmware-load entitlements. If bluetoothd is compromised, AOP (always-on processor) memory read and firmware load are available — a significant privilege escalation path.

### 5. CoreDumps Enabled (MEDIUM-HIGH)
Crash dumps written to `/cores/` with pattern `bt-sunrise-dextcrash-*.core`. A controlled crash could leak firmware state, HCI command buffers, and encryption keys.

### 6. AppleCentauriBeta in Production (MEDIUM)
`bluetoothd` entitlements include `com.apple.security.app-groups: AppleCentauriBeta` — a development artifact in production, suggesting incomplete cleanup.

### 7. Three Firmware Loading Paths (MEDIUM)
Embedded RAM code in DEXT, system firmware in `/usr/share/firmware/bluetooth/`, and calibration data in device tree — each path is an analysis/manipulation opportunity.

### 8. New Vendor = Unaudited Code (HIGH)
First MediaTek BT in a Mac. The entire "Sunrise" driver stack is new code. Broadcom BT had years of security research and fixes. MT7932 is fresh territory for both DEXT and firmware.

## Priority Research Vectors

| Priority | Target | Approach |
|----------|--------|----------|
| **P0** | UserClient from unprivileged process | Attempt IOServiceOpen to AppleSunriseBluetoothClient, enumerate ExternalMethod selectors |
| **P1** | test-driver entitlement effect | Reverse engineer DEXT binary for test-driver-gated code paths |
| **P1** | DEXT binary reverse engineering | 1.16 MB arm64e binary, find selector dispatch tables |
| **P2** | Firmware analysis | MT7932B1_OS_TypeB (612 KB), compare B0 vs B1, look for debug commands |
| **P3** | bluetoothd → AOP pivot | Assess AOP memory access scope via compromised bluetoothd |
| **P4** | DART unit analysis | Enumerate DART protection boundaries for MT7932 PCIe DMA |
| **P5** | Controlled crash → coredump | Trigger BT firmware crash, examine `/cores/` dump contents |

## Sandbox Profiles
- `bluetoothuserd.sb` — user BT daemon
- `BTLEServer.sb` — BLE server
- `cloudpaird.sb` — cloud pairing
- 44 total `.sb` files reference bluetooth

## SIP Blocks
No SIP blocks encountered — all BT enumeration accessible from userspace.

## Comparison Notes
- **vs Broadcom Macs:** Broadcom BT used USB transport + kernel drivers. MT7932 uses PCIe + DriverKit. Entirely different attack chain.
- **vs iPhone 16 Pro:** iPhone uses Broadcom BT. MT7932 is Mac-only — iPhone BT research does NOT transfer.
- **vs WiFi (same chip):** Same `allow-any-userclient-access` issue. BT additionally has `test-driver` entitlement (WiFi does not).
