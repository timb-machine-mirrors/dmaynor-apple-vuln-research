# Bluetooth Attack Surface Analysis — MacBook Neo (A18 Pro) with MediaTek MT7932

**Date:** 2026-03-12
**Target:** MacBook Neo (Mac17,5) — A18 Pro (t8140), macOS 26 Tahoe (25D2140)
**Chipset:** MTK_7932 (MediaTek), Transport: PCIe
**Firmware:** HCI Revision 0914, LMP Subrevision 5101

## Executive Summary

The MacBook Neo is the **first Mac to use a MediaTek Bluetooth chipset** (MT7932, codename "Sunrise"), replacing the Broadcom BCM chips used in all prior Macs. This represents a completely new BT attack surface with:

1. **A production DEXT with the `test-driver` entitlement** — the most significant single finding
2. **Four separate IPC protocol interfaces** (HCI, ACL, SCO, ISO) exposed as UserClients
3. **PCIe-attached BT** (not USB like Broadcom) with DMA implications
4. **MediaTek "connac3" firmware stack** with WMT command interface
5. **`allow-any-userclient-access`** entitlement on the DEXT — no entitlement gate for UserClient connections

---

## 1. Architecture: MediaTek vs Broadcom

### Key Differences

| Aspect | Broadcom (prior Macs) | MediaTek MT7932 (MacBook Neo) |
|--------|----------------------|-------------------------------|
| Transport | USB | **PCIe** |
| Driver type | Kext (AppleBCM) | **DEXT (AppleSunriseBluetooth)** |
| Firmware loading | USB bulk transfer | **PCIe DMA** |
| Combo chip | WiFi+BT on same die | WiFi+BT on same die (MT7932) |
| Vendor HCI | Broadcom VSC | **MediaTek WMT commands** |
| Coredump mechanism | Limited | **Full coredump via DMA** with checksum verification |
| Reset model | USB reset | **FLR (Function Level Reset) + subsystem reset** |

### PCIe Device IDs
The DEXT matches three PCI device IDs:
- `0x792a14c3` — MT7922 variant
- `0x792b14c3` — MT7922 variant
- `0x793b14c3` — MT7932 variant (this machine)

Vendor ID `0x14c3` = MediaTek Inc.

### Driver Stack
```
IOPCIDevice (PCIe bus)
  └── AppleSunriseBluetooth (DEXT, userspace)
        ├── AppleSunriseHALClient (kext: com.apple.driver.AppleSunrise)
        ├── HCIInterface (Protocol: hci)
        ├── ACLInterface (Protocol: acl)
        ├── SCOInterface (Protocol: sco)
        ├── ISOInterface (Protocol: iso)
        ├── CCPipe "FwLogs" (CoreCapture firmware logs)
        ├── CCPipe "DriverLogs" (CoreCapture driver logs)
        ├── CCCapture x2 (crash capture)
        └── UserClientProperties → AppleSunriseBluetoothClient
              └── IOBluetoothHCIController (kext)
                    ├── IOBluetoothACPIMethods
                    ├── IOBluetoothHCIUserClient (pid 440, bluetoothd)
                    └── IOBluetoothDevice (paired devices)
                          └── IOUserBluetoothSerialDriver (DEXT)
                                └── IOSerialBSDClient (/dev/cu.Bluetooth-Incoming-Port)
```

---

## 2. CRITICAL: Test-Driver Entitlement in Production

The AppleSunriseBluetooth DEXT has:

```
com.apple.private.driverkit.test-driver = true
```

**This is a production binary signed by Apple with a test/debug entitlement.** Implications:

- Test-driver entitlement typically allows **bypassing certain DriverKit validation checks**
- Combined with `com.apple.developer.driverkit.allow-any-userclient-access = true`, **any process can open a UserClient** to this DEXT without needing a specific entitlement
- The DEXT also has `EnableCoreDumps = true` and a custom coredump location: `bt-sunrise-dextcrash-%P.%T.core` written to `/cores/`
- Read-write access to `/cores/` directory

### Full DEXT Entitlements
```
com.apple.developer.driverkit = true
com.apple.developer.driverkit.allow-any-userclient-access = true
com.apple.developer.driverkit.family.networking = true
com.apple.developer.driverkit.transport.pci = true
com.apple.developer.driverkit.transport.pci.bridge = true
com.apple.private.bluetooth.driverkit = true
com.apple.private.custom-coredump-location = "bt-sunrise-dextcrash-%P.%T.core"
com.apple.private.driverkit.test-driver = true
com.apple.private.driverkit.driver-launch-configuration = true
com.apple.private.enable-coredump-on-panic = "bt-sunrise-dext"
com.apple.security.exception.files.absolute-path.read-write = ["/cores/"]
```

---

## 3. UserClient Attack Surface

### Exposed UserClient Classes (6 total)

1. **AppleSunriseBluetoothClient** — Main DEXT UserClient
2. **AppleSunriseBluetoothIPCClient** — IPC for HCI/ACL/SCO/ISO protocols
3. **CCLogPipeUserClient** — CoreCapture log pipe (2 instances, owned by corecaptured pid 500)
4. **CCDataPipeUserClient** — CoreCapture data pipe
5. **IOUserBluetoothSerialClient** — BT serial port
6. **IOUserPseudoSerialUserClient** — Pseudo-serial for BT incoming port

### bluetoothd IOKit UserClient Access
The `bluetoothd` daemon has entitlements to access these IOKit UserClient classes:
```
AppleBTHciUC
AppleBTMgmtUC
AppleConvergedIPCUserClient
AppleTrustedAccessoryManagerUserClient
AppleBluetoothModuleUserClient
AppleConvergedIPCControlUserClient
AppleSPUFastpathDriverUserClient
AppleSPUUserClient
IOHIDLibUserClient
IOUserClient
```

Plus temporary exceptions for:
```
IOUserUserClient
IO80211APIUserClient
```

### bluetoothd DriverKit UserClient Access
```
com.apple.driver.driverkit.serial
com.apple.IOUserBluetoothSerialDriver
com.apple.AppleSunriseBluetooth
com.apple.driver.AppleCentauriBeta
```

Note: **AppleCentauriBeta** — this is a beta/development driver reference in production bluetoothd.

---

## 4. Firmware Analysis

### Firmware Files
| File | Size | Description |
|------|------|-------------|
| `BT_RAM_CODE_MT7922_1_1_hdr.bin` | 576,079 bytes | MT7922 BT firmware |
| `BT_RAM_CODE_MT7923_1_1_hdr_ipc.bin` | 437,344 bytes | MT7923 IPC firmware |

### MT7922 Firmware Header Structure
```
Offset 0x00: "20230420002154" (build timestamp: 2023-04-20)
Offset 0x10: "ALPS" (MediaTek ALPS platform identifier)
Offset 0x18: Section markers (0x8a, 0x8a)
Offset 0x20: "VERS" (version section)
Offset 0x28: "FEAT" (feature section, value 0x03)
```

### Firmware Loading Mechanism (from strings)
- Uses MediaTek **connac3** firmware loading protocol
- Firmware loaded via **DMA** (`btmtk_load_fw_patch_using_dma`) or **WMT commands** (`btmtk_load_fw_patch_using_wmt_cmd`)
- ROM patch system with section-based format
- Checksum verification on firmware patches

### Coredump Capability
The driver has a full **firmware coredump mechanism**:
- Triggered on firmware crashes, checksum mismatches, or fabric errors
- Collected via MMIO reads as fallback
- Includes BGF MCU PC log data
- Timer-based coredump with timeout handling
- Coredumps go to `/cores/bt-sunrise-dextcrash-*.core`

---

## 5. IPC Protocol Interfaces

The DEXT exposes **four separate Bluetooth protocol channels**, each as a distinct IOUserService personality:

| Protocol | UserClass | Purpose |
|----------|-----------|---------|
| HCI | AppleSunriseBluetoothIPC | Host Controller Interface commands |
| ACL | AppleSunriseBluetoothIPC | Asynchronous Connection-Less data |
| SCO | AppleSunriseBluetoothIPC | Synchronous Connection-Oriented audio |
| ISO | AppleSunriseBluetoothIPC | Isochronous data (BLE Audio / LE Audio) |

Each protocol has its own `AppleSunriseBluetoothIPCClient` UserClient.

The DEXT uses dedicated serial dispatch queues per protocol:
```
AppleSunriseBluetooth_serial_queue_hci
AppleSunriseBluetooth_serial_queue_acl
AppleSunriseBluetooth_serial_queue_sco
AppleSunriseBluetooth_serial_queue_iso
```

---

## 6. HAL Events (Attack Surface Indicators)

From strings analysis, the AppleSunrise HAL layer generates these events:
```
kAppleSunriseHALEventAttached
kAppleSunriseHALEventDetached
kAppleSunriseHALEventLinkDown
kAppleSunriseHALEventAER            — Advanced Error Reporting (PCIe)
kAppleSunriseHALEventCplTimeout     — Completion Timeout (PCIe)
kAppleSunriseHALEventBadRequest
kAppleSunriseHALEventPortError
kAppleSunriseHALEventPortUnknown
kAppleSunriseHALEventInvalidCTE     — Invalid Channel Tracking Entry
kAppleSunriseHALEventInvalidSTE     — Invalid Stream Tracking Entry
kAppleSunriseHALEventInvalidTTBR    — Invalid Translation Table Base Register
kAppleSunriseHALEventNotifySoCResetStart
kAppleSunriseHALEventNotifySoCResetEnd
```

The **InvalidTTBR** event is particularly interesting — TTBR is an IOMMU/DART-related concept, suggesting the MT7932 has or interacts with address translation hardware.

---

## 7. bluetoothd Entitlement Analysis

### AOP (Always-On Processor) Access
bluetoothd has deep AOP integration:
```
com.apple.aop.durant.user-client:
  - crash-info, gen-boot-nonce, get-property, load-firmware
  - perform-commands, raw-memory, reset, set-property, tx-request
com.apple.aop.fastpath.user-client:
  - GatheringBleCache (read)
com.apple.aop.hid-device.user-client:
  - orientation (send-command)
```

The `raw-memory` and `load-firmware` AOP entitlements mean bluetoothd can **read raw AOP memory** and **load firmware** to the Always-On Processor. Combined with `perform-commands`, this is a significant privilege escalation path if bluetoothd is compromised.

### CoreCapture Access
```
com.apple.corecapture.manager-access = true
```
Can access CoreCapture framework to read firmware logs from the BT chip.

### NVRAM Access
```
com.apple.private.iokit.nvram-bluetooth = true
```
Can read/write Bluetooth-specific NVRAM variables.

### File System Access
bluetoothd has read access to:
- `/private/var/log/CoreCapture/com.apple.KalBluetooth_driver/FwLogs/`
- `/private/var/log/CoreCapture/com.apple.driver.AppleCentauriBeta/BetaFirmwareLogs/`

Read-write access to:
- `/tmp/FTABHarvest/`
- `/private/var/mobile/Library/Logs/Bluetooth/FWlogBackup/`

### Network Services
bluetoothd is both a network client and server:
```
com.apple.security.network.client = true
com.apple.security.network.server = true
com.apple.private.network.socket-delegate = true
com.apple.private.skywalk.register-user-pipe = true
```

### Mach Service Surface
bluetoothd can reach 45+ Mach services including sensitive ones:
- `com.apple.server.bluetooth.le.pipe.xpc`
- `com.apple.server.bluetooth.le.att.xpc`
- `com.apple.server.bluetooth.classic.xpc`
- `com.apple.server.bluetooth.general.xpc`
- `com.apple.centaurid.xpc`
- `com.apple.nfcd.hwmanager`
- `com.apple.DeviceAccess.xpc`
- `com.apple.mobile.keybagd.UserManager.xpc`
- `com.apple.appprotectiond.read`

---

## 8. CoreCapture Logging Infrastructure

### Firmware Logs
- **Owner:** `com.apple.KalBluetooth_driver`
- **Pipe:** FwLogs, PipeSize=1MB, FileSize=4MB, 2 files
- **Filename pattern:** `SunriseBT_FWlog`
- **Stream:** `fwloggerstream` with CoreCaptureFlag=1

### Driver Logs
- **LogIdentifier:** `bt-sunrise`
- **Pipe:** DriverLogs, PipeSize=512KB, FileSize=2MB, 2 files
- **Filename pattern:** `SunriseBT_DriverLogs`
- **Stream:** `loggerstream` with LogIdentifier=`bt-logstream-sunrise`

### Log Location
```
/private/var/log/CoreCapture/com.apple.KalBluetooth_driver/FwLogs/
```
Currently contains an `EventLogs` subdirectory.

---

## 9. Connected/Paired Devices

### Currently Registered Device
- **BD_ADDR:** `10:A1:DA:21:B3:8C` (this is the controller's own address)
- **Device Type:** Serial
- **TTY:** `/dev/cu.Bluetooth-Incoming-Port`, `/dev/tty.Bluetooth-Incoming-Port`
- **Serial DEXT:** IOUserBluetoothSerialDriver

### Paired Devices (from System Profiler)
8 paired devices including Apple Watch, iPad, MacBook Air, MacBook Pro, AirPods (2 pairs), HomePod, and Mac mini.

### Supported Services
```
HFP, AVRCP, A2DP, HID, Braille, LEA, AACP, GATT, SerialPort
```

Note: **LEA (LE Audio)** support — this corresponds to the ISO interface in the DEXT and enables new BLE audio attack surface.

---

## 10. BT Preferences

```
defaults read /Library/Preferences/com.apple.Bluetooth:
  move3PPLEMSToLegacyModeSerial = 1
```

This setting forces third-party BLE mouse/stylus devices to legacy serial mode. Minimal configuration found — most BT config is likely in NVRAM or bluetoothd's private databases.

---

## 11. Priority Research Vectors

### P0: Test-Driver Entitlement Exploitation
- The `com.apple.private.driverkit.test-driver` entitlement on a production DEXT is exceptional
- Combined with `allow-any-userclient-access`, any sandboxed app may be able to connect to the BT DEXT UserClient
- **Next step:** Attempt to open `AppleSunriseBluetoothClient` UserClient from an unprivileged process; enumerate ExternalMethod selectors

### P1: UserClient ExternalMethod Fuzzing
- The DEXT has `_ExternalMethod` with selector-based dispatch (`selector:%llu`)
- Four separate IPC protocol UserClients (HCI/ACL/SCO/ISO) each potentially with different method tables
- **Next step:** Reverse engineer the arm64e DEXT binary to enumerate selectors and input structure sizes

### P2: Firmware Patch Injection
- Firmware loaded via PCIe DMA with connac3 protocol
- Section-based format with ALPS/VERS/FEAT headers
- WMT command interface for firmware management
- **Next step:** Analyze firmware patch format, check if patch verification can be bypassed via WMT commands

### P3: AOP Raw Memory via bluetoothd
- If bluetoothd is compromised, `raw-memory` AOP access enables reading Always-On Processor memory
- `load-firmware` enables AOP firmware replacement
- **Next step:** Assess AOP memory layout accessible from bluetoothd's entitlement scope

### P4: PCIe DMA Surface
- MT7932 is PCIe-attached (not USB like Broadcom)
- `IOPCITunnelCompatible = true` in the DEXT personality
- InvalidTTBR HAL event suggests DART/IOMMU interaction
- **Next step:** Identify DART unit protecting the MT7932 PCIe device; check if DMA is constrained

### P5: Coredump Information Disclosure
- DEXT writes coredumps to `/cores/` with `EnableCoreDumps = true`
- Firmware coredump includes full MCU state, PC logs, memory
- `/cores/` may be world-readable depending on system configuration
- **Next step:** Trigger a controlled BT firmware crash and examine coredump contents

### P6: CoreCapture Log Harvesting
- Firmware logs are captured via CoreCapture with `com.apple.KalBluetooth_driver` owner
- bluetoothd has `corecapture.manager-access`
- FW log backups go to `/private/var/mobile/Library/Logs/Bluetooth/FWlogBackup/`
- **Next step:** Access CoreCapture BT logs for firmware-level debugging data

### P7: BLE Audio (ISO/LEA) New Surface
- ISO interface is new for LE Audio support
- Separate dispatch queue and UserClient
- Less mature than HCI/ACL paths
- **Next step:** Test ISO channel creation and data paths for input validation issues

### P8: AppleCentauriBeta Reference
- bluetoothd has DriverKit access to `com.apple.driver.AppleCentauriBeta`
- File path reference to `AppleCentauriBeta/BetaFirmwareLogs/`
- Beta driver reference in production suggests development artifacts
- **Next step:** Check if AppleCentauriBeta DEXT/kext is present on system

---

## 12. Binary Details

| Binary | Path | Architecture | Size |
|--------|------|-------------|------|
| DEXT | `/System/Library/DriverExtensions/com.apple.AppleSunriseBluetooth.dext/com.apple.AppleSunriseBluetooth` | Universal (x86_64 + arm64e) | 1.16 MB |
| FW (MT7922) | `BT_RAM_CODE_MT7922_1_1_hdr.bin` | Data | 576 KB |
| FW (MT7923 IPC) | `BT_RAM_CODE_MT7923_1_1_hdr_ipc.bin` | Data | 437 KB |
| bluetoothd | `/usr/sbin/bluetoothd` | System binary | -- |
| BT Serial DEXT | `/System/Library/DriverExtensions/IOUserBluetoothSerialDriver.dext` | DEXT | -- |

### Related DEXTs
- `com.apple.AppleSunriseBluetooth.dext` — BT controller driver
- `com.apple.AppleSunriseWLAN.dext` — WiFi controller driver (same MT7932 combo chip)
- `IOUserBluetoothSerialDriver.dext` — BT serial port driver

### DEXT Build Info
- Built with Xcode 2600 (DTXcodeBuild: 17A6264l)
- DriverKit SDK: driverkit.macosx25.3.internal (internal SDK build)
- Source path: `AppleSunriseBluetooth_driverkit/Sunrise/dale/gl_device.cpp`
- ROM version: B1

---

## 13. Comparison: What Makes This Unique

1. **First MediaTek BT in any Mac** — completely new driver, firmware, and protocol stack
2. **PCIe transport** — DMA-capable, higher bandwidth than USB, different failure modes
3. **Test-driver entitlement in production** — extremely unusual, suggests incomplete hardening
4. **DEXT (userspace driver)** — crashes are non-fatal to kernel, but DEXT runs with elevated IOKit privileges
5. **Shared silicon with WiFi** — MT7932 is a combo chip; BT compromise may enable WiFi attacks
6. **connac3 firmware stack** — MediaTek's latest connectivity firmware architecture, well-documented in Linux kernel sources
7. **Four protocol-level IPC channels** — granular separation increases attack surface area
8. **AOP integration** — BT controller talks to Always-On Processor for low-power BLE scanning
