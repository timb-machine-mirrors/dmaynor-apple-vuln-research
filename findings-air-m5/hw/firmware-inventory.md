# Firmware Inventory: MacBook Air M5 (Mac17,3 / J813AP)

**Date:** 2026-03-12
**Platform:** t8142 (Apple M5) / macOS 26.3.1 (25D2128)
**Raw Data:** `../../artifacts/air-m5/chip-id/firmware-raw.txt`

---

## 1. Boot Chain / iBoot

| Property | Value |
|---|---|
| iBoot Stage 1 | `iBoot-13822.81.10` |
| iBoot Stage 2 | `iBoot-13822.81.10` |
| System Firmware Version | `iBoot-13822.81.10` |
| Boot UUID | `FEE2CB9D-802C-45F8-8943-ED385654B6AB` |
| Boot Nonce | `ddd330e6e2473bdc` |
| Boot Manifest Hash | `f48fcdd0...bce95ade` (48 bytes) |
| Trusted Boot Policy | `fc4d93e0...e306f5d9` (48 bytes) |
| Boot Type | `local` |

**Note:** iBoot version 13822.81.10 is identical to the Neo (Mac16,1) build. This indicates the M5 Air shipped with the same iBoot release train, likely tied to macOS 26.3.x. The boot chain is two-stage with identical tags for both stages.

---

## 2. SEP (Secure Enclave Processor)

| Property | Value |
|---|---|
| Driver | `AppleSEPManager` (com.apple.driver.AppleSEPManager) |
| Provider | `AppleA7IOPNub` (iop-nub,sep) |
| SEP Booted | Yes |
| HasXART | Yes |
| Camera Disable | No |

**Endpoints (13):** cntl, hibe, stac, xars, xarm, pnon, hdcp, sbio, skdl, sse, scrd, sks

Key services: XART (anti-replay, x2), HDCP (x8 interfaces), biometrics (sbio).

SEP firmware version is not directly exposed via ioreg. It is embedded in the boot manifest and updated as part of the OS restore image.

---

## 3. AOP (Always-On Processor)

| Property | Value |
|---|---|
| RTBuddy(AOP) | Route 0xa5 |
| RTBuddy(AOP2) | Route 0xba |
| Base Address | `aop@80600000` |
| Sub-devices | aop-spmi0@80914000, aop-gpio@80824000 |
| Audio | AOPAudioService (via AOPEndpoint3) |

AOP handles always-on audio (Hey Siri), ambient light sensor, and motion coprocessor functions. Two RTBuddy instances suggest primary + secondary AOP cores. Firmware is loaded via RTBuddy and versioned within the boot manifest.

---

## 4. ISP (Image Signal Processor)

| Property | Value |
|---|---|
| ISP Firmware Version | `5.311` |
| ISP Firmware Link Date | `Feb 2 2026 - 22:19:08` |
| Compatible | `isp,isp-generic-ex`, `isp,s5l8960x` |
| Base Address | `isp@90000000` |
| Camera Driver | `AppleH16CamIn` |
| Exclave Service | `com.apple.service.ISPEngine` |

The ISP runs in an Exclave (hardware-isolated execution environment). The camera driver class `AppleH16CamIn` indicates the H16-generation ISP pipeline. Version 5.311 was linked Feb 2, 2026.

---

## 5. ANE (Apple Neural Engine)

| Property | Value |
|---|---|
| Clusters | 1 |
| Performance Counter | function-ane_perf_ctr present |
| BW DVFS Filters | ane-dcs-bw-dvfs-filter, ane-af-bw-dvfs-filter |
| Bandwidth Constraints | DCS + AF constraint tables present |

ANE firmware version is not directly exposed. The ANE controller class was not found as a named ioreg entry (typical for M5 -- it may be managed entirely via Exclave or kernel-internal paths). The `ane-type` NVRAM variable was queried 52 times but not readable from userspace.

---

## 6. DCP (Display Coprocessor)

| Property | Value |
|---|---|
| Driver | `com.apple.driver.AppleMobileDispH17G-DCP` |
| RTBuddy(DCP) | Primary display controller |
| RTBuddy(DCPEXT0) | External display 0 |
| RTBuddy(DCPEXT1) | External display 1 |
| Display Crossbar | `AppleT8142DisplayCrossbar` |
| DCP Power State | 4 |
| Internal Panel | 2560x1664 @ ~39Hz (variable refresh) |

The DCP driver identifier `H17G` indicates the 17th-generation display pipeline. Three RTBuddy instances support the internal panel plus two external display outputs.

---

## 7. Bluetooth

| Property | Value |
|---|---|
| Chipset | **Apple N1** |
| Transport | **PCIe** |
| MAC FW Version | `1.515.221.0` |
| PHY FW Version | `2.1.507.102` |
| Vendor ID | 0x004C (Apple) |
| Product ID | 0x4A46 |
| Address | FC:B2:14:7C:95:A5 |
| Supported Services | HFP, AVRCP, A2DP, HID, Braille, LEA, AACP, GATT, SerialPort |

---

## 8. WiFi

| Property | Value |
|---|---|
| Chipset | **Apple Centauri** |
| Transport | **PCIe** |
| SPMI Device | spmi-wifibt@E |
| PCIe Endpoint | centauri-control@0 |
| Hardware Healthy | Yes |

WiFi firmware version is loaded dynamically and not exposed via ioreg properties. The Centauri chip shares the SPMI bus with Bluetooth (spmi-wifibt).

---

## 9. NVMe Storage

| Property | Value |
|---|---|
| Model | APPLE SSD AP1024Z |
| Controller | Apple SSD Controller |
| Firmware Revision | `2914.80.` |
| Capacity | 1 TB |
| NAND Vendor | **Toshiba** |
| NAND Type | TLC 3D G8 4P 1024 |
| NAND Chip ID | **S6E** |
| Cell Type | 3 (TLC) |
| MSP Version | `62.10.4.0.7.0` |
| SMART | Verified |
| RTBuddy(ANS2) | NVMe coprocessor |

---

## 10. Other Coprocessors

| RTBuddy Instance | Function |
|---|---|
| RTBuddy(PMP) | Power Management Processor |
| RTBuddy(SIO) | Serial I/O |
| RTBuddy(SMC) | System Management Controller |
| RTBuddy(GFX) | GPU Firmware (primary) |
| RTBuddy(GFX1) | GPU Firmware (secondary) |
| RTBuddy(ACIO0) | Thunderbolt/USB4 Port 0 |
| RTBuddy(ACIO1) | Thunderbolt/USB4 Port 1 |
| RTBuddy(ANS2) | NVMe Storage Controller |
| RTBuddy(MTP) | Multi-Touch Processor |

### MTP (Multi-Touch Processor)
- Firmware: `AppleMTPFirmwareMac-5330.61.16~30`

### Thunderbolt
- Controller: `IOThunderboltControllerType7`
- Firmware: `0x990bfe27`

### USB-C
- Port Firmware: `003.0099` (x2)

### Battery Gas Gauge
- Firmware Version: 2

---

## 11. Comparison: MacBook Air M5 vs. Neo (Mac16,1)

| Component | MacBook Air M5 (Mac17,3) | Neo (Mac16,1) |
|---|---|---|
| **SoC** | Apple M5 (t8142) | Apple M4 Pro (t6031) |
| **iBoot** | 13822.81.10 | 13822.81.10 |
| **WiFi** | **Apple Centauri (PCIe)** | **MediaTek MT7932 (PCIe)** |
| **Bluetooth** | **Apple N1 (PCIe)** | **MediaTek MT7932 (USB/PCIe)** |
| **BT MAC FW** | 1.515.221.0 | N/A (MediaTek stack) |
| **BT PHY FW** | 2.1.507.102 | N/A (MediaTek stack) |
| **NVMe Model** | APPLE SSD AP1024Z | APPLE SSD AP2048Z |
| **NVMe FW** | 2914.80. | 2914.80. |
| **NAND Vendor** | Toshiba | SanDisk |
| **NAND Chip ID** | S6E | S5E |
| **ISP Version** | 5.311 | (not collected) |
| **MTP FW** | 5330.61.16~30 | (not collected) |
| **DCP Driver** | H17G | (not collected) |
| **Display** | 2560x1664 | 3024x1964 |

### Key Architectural Differences

1. **WiFi/BT Stack Overhaul:** The M5 Air uses Apple's first-party wireless silicon (Centauri for WiFi, N1 for Bluetooth), replacing the MediaTek MT7932 used in the Neo and earlier M4-generation Macs. This is a significant attack surface change:
   - The MediaTek firmware was a third-party binary blob with its own vulnerability history
   - Apple Centauri/N1 runs Apple-controlled firmware over PCIe with SPMI management
   - The shared `spmi-wifibt` bus suggests tighter hardware integration between WiFi and BT
   - BT now uses PCIe transport (Neo used USB-based transport for MediaTek BT)

2. **NAND Supplier Change:** Toshiba S6E vs. SanDisk S5E. Different NAND vendor, same Apple NVMe controller firmware (2914.80.). MSP firmware differs at the flash translation layer.

3. **Same iBoot Version:** Both devices run iBoot 13822.81.10, confirming this is a shared boot firmware across the macOS 26.3.x release train regardless of SoC generation.

4. **Platform Generation:** t8142 (M5) vs. t6031 (M4 Pro). The T8142 platform uses `apple,sawtooth` CPU cores, AppleT8142 PCIe controller, and AppleT8110 DART (DMA Address Remap Table).

---

## 12. Security Research Notes

- **Exclave ISP:** The ISP runs in a hardware Exclave, limiting kernel-level attack surface against the camera pipeline
- **SEP HDCP:** 8 HDCP interfaces suggest support for multiple simultaneous protected display outputs
- **14 RTBuddy Coprocessors:** Each represents an independent firmware blob and potential attack surface
- **Centauri/N1 are new attack surfaces:** First-generation Apple wireless silicon -- firmware update mechanisms, PCIe DMA behavior, and SPMI management interfaces are all novel and under-researched
- **DCP H17G:** New generation display coprocessor firmware, distinct from prior H16-era DCP
- **ANE opacity:** Neural Engine firmware is not version-enumerable from userspace, complicating vulnerability tracking
