# Kernel Extension Inventory — MacBook Air M5 (T8142)

**Date:** 2026-03-12
**Machine:** MacBook Air M5
**SoC:** Apple M5 (T8142)
**macOS:** 26.3.1 (Build 25D2128)
**Kernel:** Darwin 25.3.0

---

## Summary Counts

| Metric | Air M5 | Neo (T8140) | Delta |
|--------|--------|-------------|-------|
| Loaded kexts (total) | 256 | 249 | +7 |
| Loaded with addresses | 249 | 242 | +7 |
| Loaded without addresses (KPI) | 7 | 7 | 0 |
| Kexts on disk | 898 | 748 | +150 |
| DriverKit extensions (DEXTs) | 22 | 16 | +6 |
| SoC-specific kexts (loaded) | 10 | 14 (T8140) | -4 |
| SoC-specific kexts (on disk) | 11 | 14 (T8140) | -3 |
| Exclave kexts (loaded) | 3 | 8 | -5 |
| Exclave kexts (on disk) | 3 | 8 | -5 |
| Centauri kexts (loaded) | 1 | 1 | 0 |

## Key Observations

### 1. Significant Growth in On-Disk Kexts (+150)
The Air M5 ships with 898 kexts on disk vs 748 on Neo. This is a 20% increase. The M5 likely includes additional hardware support kexts for the new chip generation, plus macOS 26.3.1 may bundle kexts not present in the Neo's 26.x build.

### 2. Six New DriverKit Extensions
The Air M5 has 22 DEXTs vs 16 on Neo. New DEXTs include:
- **AppleCentauriAlpha.dext** — WiFi data path (Alpha radio)
- **AppleCentauriBeta.dext** — WiFi data path (Beta radio)
- **AppleCentauriControl.dext** — WiFi control plane
- **AppleSunriseBluetooth.dext** — New BT stack (Sunrise = new wireless silicon?)
- **AppleSunriseWLAN.dext** — New WLAN stack (Sunrise)
- These suggest the M5 may use **different wireless silicon** than Neo's MediaTek MT7932

### 3. Sunrise Wireless Stack (NEW — Not Seen on Neo)
Two new DEXTs reference "Sunrise":
- `com.apple.AppleSunriseBluetooth.dext`
- `com.apple.AppleSunriseWLAN.dext`

Both have notable entitlements:
- `com.apple.developer.driverkit.allow-any-userclient-access` (broad attack surface)
- `com.apple.developer.driverkit.family.networking`
- `com.apple.developer.driverkit.transport.pci`
- `com.apple.developer.driverkit.transport.pci.bridge`
- `com.apple.private.driverkit.test-driver` (Bluetooth only — test entitlement in production!)

**Security Note:** The `test-driver` entitlement on `AppleSunriseBluetooth.dext` mirrors the same finding on Neo's MediaTek BT DEXT. This is a recurring pattern of test entitlements shipping in production wireless drivers.

### 4. Fewer Exclave Kexts Than Neo
Only 3 Exclave kexts loaded (vs 8 on Neo):
- `com.apple.ExclaveKextClient` (1.0.0)
- `com.apple.driver.ExclavesAudioKext` (300.59)
- `com.apple.driver.ExclaveSEPManagerProxy` (1)

This could indicate the M5 has a different Exclave architecture, or that some Exclave functionality has been consolidated/moved to userspace on this platform.

### 5. GPU: AGXG17G (New Generation)
The M5 uses GPU generation **G17G** (vs G16G/G15G on earlier chips):
- `com.apple.AGXG17G` (345.20.4) — 97KB loaded
- `com.apple.AGXFirmwareKextG17GRTBuddy` (1) — firmware loader
- `com.apple.AGXFirmwareKextRTBuddy64` (345.20.4) — shared firmware framework

### 6. H16-Generation Coprocessor Interfaces
- `com.apple.driver.AppleH16ANEInterface` (9.300.0) — Neural Engine, 288KB (large attack surface)
- `com.apple.driver.AppleH16CameraInterface` (5.311) — ISP interface, 157KB

---

## T8142-Specific Kexts (M5 SoC)

### Loaded (10 kexts)
| Kext | Version | Size |
|------|---------|------|
| com.apple.driver.AppleT8142 | 1 | 0x5148 (21KB) |
| com.apple.driver.AppleT8142MCC | 1 | 0x7e91 (32KB) |
| com.apple.driver.AppleT8142PCIe | 1 | 0x3dc8 (16KB) |
| com.apple.driver.AppleT8142ANEHAL | 9.300.3 | 0x1196 (4KB) |
| com.apple.driver.AudioDMACLLTEscalationDetector-T8142 | 530.10 | 0xec4 (4KB) |
| com.apple.driver.AudioDMAController-T8142 | 530.10 | 0x8265 (33KB) |
| com.apple.driver.AppleT8142PMGR | 1 | 0x22c0 (9KB) |
| com.apple.driver.AppleT8142PCIeC | 1 | 0xbbac (48KB) |
| com.apple.driver.AppleT8142CLPC | 1 | 0x4968 (19KB) |
| com.apple.driver.AppleT8142SOCTuner | 1 | 0x907 (2KB) |

### On Disk Only (1 additional)
- `/System/Library/Extensions/AppleT8142CLPCServer.kext`

---

## Shared iPhone/iPad Kexts (Cross-Platform Attack Surface)

These kexts are shared with iOS and represent surfaces exploitable on both platforms:

| Kext | Version | Size | iOS Relevance |
|------|---------|------|---------------|
| com.apple.driver.AppleMobileFileIntegrity (AMFI) | 1.0.5 | 125KB | Code signing enforcement |
| com.apple.iokit.IOMobileGraphicsFamily | 343.0.0 | 39KB | GPU user interface |
| com.apple.iokit.IOMobileGraphicsFamily-DCP | 343.0.0 | 31KB | Display coprocessor |
| com.apple.driver.AppleSEPManager | 1.0.1 | 55KB | Secure Enclave manager |
| com.apple.driver.AppleSEPKeyStore | 2 | 22KB | Key storage via SEP |
| com.apple.iokit.AppleSEPGenericTransfer | 1 | 5KB | SEP data transfer |
| com.apple.driver.AppleSEPHDCPManager | 1.0.1 | 5KB | HDCP via SEP |
| com.apple.driver.SEPHibernation | 1 | 4KB | SEP hibernate state |
| com.apple.driver.ExclaveSEPManagerProxy | 1 | 4KB | Exclave-SEP bridge |
| com.apple.driver.AppleMesaSEPDriver | 100.99 | 37KB | Mesa (Touch ID) via SEP |
| com.apple.security.AppleImage4 | 7.0.0 | 70KB | Secure boot chain |
| com.apple.iokit.IOSurface | 393.3.2 | 26KB | Shared memory surfaces |
| com.apple.driver.AppleSPU | 1 | 24KB | Secure processor unit |
| com.apple.kec.corecrypto | 26.0 | 126KB | Crypto primitives |
| com.apple.driver.AppleH16ANEInterface | 9.300.0 | 288KB | Neural Engine |
| com.apple.driver.AppleProResHW | 526.5 | 53KB | ProRes hardware codec |

---

## Top 20 Largest Loaded Kexts (Attack Surface Priority)

| Rank | Size | Kext |
|------|------|------|
| 1 | 851KB | com.apple.driver.AppleAVE2 (video encoder) |
| 2 | 737KB | com.apple.driver.AppleAVD (video decoder) |
| 3 | 548KB | com.apple.driver.AppleM2ScalerCSCDriver |
| 4 | 535KB | com.apple.iokit.IOThunderboltFamily |
| 5 | 343KB | com.apple.filesystems.apfs |
| 6 | 288KB | com.apple.driver.AppleH16ANEInterface |
| 7 | 251KB | com.apple.driver.FairPlayIOKit |
| 8 | 240KB | com.apple.driver.AppleThunderboltNHI |
| 9 | 178KB | com.apple.driver.AppleThunderboltIP |
| 10 | 165KB | com.apple.security.sandbox |
| 11 | 157KB | com.apple.driver.AppleH16CameraInterface |
| 12 | 148KB | com.apple.iokit.IOAVFamily |
| 13 | 146KB | com.apple.plugin.IOgPTPPlugin |
| 14 | 137KB | com.apple.iokit.IOAccessoryManager |
| 15 | 126KB | com.apple.kec.corecrypto |
| 16 | 125KB | com.apple.driver.AppleMobileFileIntegrity |
| 17 | 109KB | com.apple.driver.AppleT8132TypeCPhy |
| 18 | 103KB | com.apple.driver.AppleCredentialManager |
| 19 | 97KB | com.apple.AGXG17G |
| 20 | 80KB | com.apple.driver.AppleHPM |

---

## DriverKit Extensions (22 DEXTs)

### Wireless/Networking (7)
| DEXT | Notable Entitlements |
|------|---------------------|
| AppleCentauriAlpha.dext | PCI transport, wifi.driverkit, centauri.publish |
| AppleCentauriBeta.dext | PCI transport, wifi.driverkit (via Alpha), centauri.publish |
| AppleCentauriControl.dext | PCI transport, coprocessor-logging, allows-publish |
| AppleSunriseBluetooth.dext | **allow-any-userclient, test-driver**, PCI bridge, bluetooth.driverkit |
| AppleSunriseWLAN.dext | allow-any-userclient, PCI bridge, wifi.driverkit |
| DriverKit-AppleBCMWLAN.dext | **nvram-write-access, system-nvram-allow**, PCI bridge, hardened-process |
| DriverKit.AppleUserECM.dext | USB networking, system-thread-group |

### Ethernet (4)
- DriverKit-AppleEthernetE1000.dext
- DriverKit-AppleEthernetIXGBE.dext
- DriverKit-AppleEthernetIXL.dext
- DriverKit-AppleEthernetMLX5.dext

### USB Serial (6)
- DriverKit-AppleUSBCHCOM.dext
- DriverKit-AppleUSBFTDI.dext
- DriverKit-AppleUSBPLCOM.dext
- DriverKit-AppleUSBSerial.dext
- DriverKit-AppleUSBSLCOM.dext
- DriverKit-Apple16X50PCI.dext

### HID/Input (2)
- AppleUserHIDDrivers.dext (builtin)
- XboxGamepad.dext (builtin)

### Other (3)
- DriverKit-IOUserDockChannelSerial.dext
- DriverKit-UVCUserService.dext (USB video, builtin)
- IOUserBluetoothSerialDriver.dext

---

## Centauri WiFi Stack

The AppleCentauriManager kext is loaded in-kernel:
- `com.apple.driver.AppleCentauriManager` (1.0.0d1) — 23KB loaded

Three companion DEXTs run in userspace (Alpha, Beta, Control). The "d1" version suffix suggests this is still early/development-phase code. All three Centauri DEXTs have:
- `com.apple.private.enable-coredump-on-panic` — crash dump support
- `com.apple.private.custom-coredump-location` — named crash dump paths
- PCI transport entitlements

---

## Security-Relevant Findings

### HIGH: Sunrise Bluetooth test-driver Entitlement
`com.apple.AppleSunriseBluetooth.dext` ships with `com.apple.private.driverkit.test-driver` in production. This may relax validation or enable debug interfaces.

### HIGH: Dual Wireless Stacks Present
Both Centauri (3 DEXTs + 1 kext) and BCM WLAN (1 DEXT) ship on disk. The BCM WLAN DEXT has NVRAM write access. If both stacks can be activated, this doubles the wireless attack surface.

### MEDIUM: AGXG17G — New GPU Generation
G17G is a new GPU core not present on Neo (which had G16G). New silicon generation means new firmware, new register maps, and potentially new bugs in the AGX UserClient interface.

### MEDIUM: 150 More On-Disk Kexts Than Neo
898 vs 748 kexts on disk. Many may be for hardware not present on this machine but could potentially be force-loaded or represent code-sharing surfaces.

### LOW: Fewer Exclave Kexts
Only 3 Exclave kexts vs 8 on Neo. This may indicate architectural changes in how M5 handles Exclave workloads, or that some Exclave kexts have been consolidated.

---

## Raw Data Files

- `artifacts/air-m5/kext-inventory/kextstat.txt` — Full kextstat output (256 loaded kexts)
- `artifacts/air-m5/kext-inventory/kext-paths.txt` — All 898 kext paths on disk
- `artifacts/air-m5/kext-inventory/dext-paths.txt` — All 22 DEXT paths
- `artifacts/air-m5/kext-inventory/dext-entitlements.txt` — DEXT entitlement dumps
