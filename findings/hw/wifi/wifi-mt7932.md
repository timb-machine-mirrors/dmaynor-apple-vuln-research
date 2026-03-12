# WiFi Chipset and Driver Analysis — MediaTek MT7932 "Sunrise"

**Date:** 2026-03-12
**Phase:** 3.1 External Interfaces
**Target:** Mac17,5 (J700AP), Apple A18 Pro (t8140), macOS 26 Tahoe

---

## Summary

The MacBook Neo uses a **MediaTek MT7932** WiFi chipset — the first MediaTek WiFi in any Mac (all prior Macs used Broadcom). Internal codename "Sunrise" (driver family) / "IZUBA" (module). WiFi 6E (802.11ax) on 2.4/5/6 GHz. The entire driver runs in **DriverKit (userspace)** as `com.apple.AppleSunriseWLAN.dext` — a major architectural shift from kernel-based Broadcom drivers. However, the DEXT has `allow-any-userclient-access = true`, meaning **any process on the system can open a UserClient** to the WiFi driver without entitlements.

## Hardware

### Chipset
- **Model:** MediaTek MT7932 (Apple codename: "Sunrise" / "IZUBA")
- **Silicon revision:** A1 (`ModuleDictionary.ChipInfo = "s=A1"`)
- **Module info:** `P=IZBA r=1.0.10`, ManufacturerID=0x14C3, ProductID=0x7932
- **PCIe:** Vendor 0x14C3, Device 0x7932, Rev 0x00, Class 0x028000 (Network: Other)
- **PCIe link:** Gen2 x1, MSI enabled, L1PM substates, ASPM L1

### MMIO Regions
| BAR | Address | Size |
|-----|---------|------|
| BAR0 | `0x0B80100000` | 1 MB |
| BAR1 | `0x0B80208000` | 32 KB |

### DART/IOMMU
- WiFi: IOMMU parent `0x40` — separate DART domain
- Bluetooth: IOMMU parent `0x41` — separate DART domain
- WiFi and BT have **independent DART isolation** — compromise of one doesn't grant DMA to the other

### Device Tree Quirk
Compatible strings: `"wlan-pcie,bcm4387","wlan-pcie,bcm"` — despite being MediaTek silicon, the device tree uses BCM4387 compatibility strings. Apple reused the Broadcom PCIe/DART infrastructure.

### Protocols Supported
- **802.11 a/b/g/n/ac/ax** (WiFi 6E)
- **No 802.11be** (WiFi 7 not listed)
- **2.4 GHz:** Channels 1-13
- **5 GHz:** Channels 36-165 (including DFS 52-144)
- **6 GHz:** Channels 1-233 (full UNII-5 through UNII-8, 59 channels)
- **WPA3:** Supported

## Driver Architecture

### DriverKit (Userspace) — NOT Kernel

The entire WiFi stack runs as a **DriverKit extension** in userspace:

```
Userspace:
  com.apple.AppleSunriseWLAN.dext (11.2 MB)
    ├── AppleSunriseWLAN (main controller)
    ├── AppleSunriseWLANInfraInterface (en0)
    ├── AppleSunriseWLANAWDLInterface (awdl0)
    ├── AppleSunriseWLANSoftAP (ap1)
    ├── AppleSunriseWLANNANInterface (WiFi Aware discovery)
    ├── AppleSunriseWLANNANDataInterface (WiFi Aware data)
    ├── AppleSunriseWLANLowLatencyInterface (x2: infra + AWDL)
    ├── AppleSunriseWLANConfigManager
    └── AppleSunriseHALClient (bridges to kernel shim)

Kernel:
  com.apple.driver.AppleSunrise (minimal HAL shim)
  com.apple.driver.corecapture (CoreCapture logging)
```

**PCIe match IDs:** `0x792214c3`, `0x792314c3`, `0x793214c3` — covers MT7922/7923/7932 variants.

### Firmware Files (in DEXT bundle)

| File | Size | Purpose |
|------|------|---------|
| IZUBA_W7932_2.bin | 1.19 MB | Main WiFi firmware |
| IZUBA_DEV_W7932_2.bin | 1.19 MB | **Development firmware** (same size!) |
| IZUBA_WIFI_MFG_MT7932_2.bin | 787 KB | **Manufacturing test firmware** |
| IZUBA_WIFI_MT7932_patch_mcu_1_2_hdr.bin | 33 KB | MCU patch |
| IZUBA_WIFI_RAM_CODE_MT7932_1_2_idxlog.bin | 192 KB | RAM code with indexed logging |
| IZUBA_EEPROM_MT7932_1.bin | 2.5 KB | EEPROM data |
| IZUBA_db.dat | 133 KB | Regulatory database |
| IZUBA_TxPwrLimit_MT79x1.dat | 20 MB | 2.4/5 GHz TX power limits |
| IZUBA_TxPwrLimit6G_MT79x1.dat | 14.7 MB | 6 GHz TX power limits |
| IZUBA_wifi.cfg / IZUBA_MFG_wifi.cfg | small | Configuration files |

**Notable:** Both DEV and MFG firmware ship in production. TX power limit files reference "MT79x1" — shared with MT7931.

### Firmware Version
- WiFi: `MTK_driverkit-290.14` (built 2026-03-06)
- IO80211: `IO80211_driverkit-1540.16` (v12.0, build 1200.13.1)

## Network Interfaces

| Interface | MAC | Type | Status |
|-----------|-----|------|--------|
| en0 | 10:a1:da:29:ca:f0 | Infrastructure WiFi | UP, RUNNING |
| awdl0 | 32:a5:14:b7:b0:c4 | AWDL/AirDrop | UP, RUNNING |
| llw0 | 32:a5:14:b7:b0:c4 | Low Latency WLAN | UP, RUNNING |

AWDL uses a randomized MAC separate from infrastructure. AWDL supports 6 GHz — new capability not present on previous Broadcom Macs.

## UserClients and Access Control

### CRITICAL: `allow-any-userclient-access = true`

The DEXT has `com.apple.developer.driverkit.allow-any-userclient-access = true`. This means **IO80211APIUserClient, CCDataPipeUserClient, and CCLogPipeUserClient are not entitlement-gated at the DEXT level**. Any process can open a UserClient to the WiFi driver.

### Active UserClient Consumers

| Daemon | PID | Connections | Role |
|--------|-----|-------------|------|
| airportd | 478 | 10+ | Primary WiFi management |
| wifip2pd | 569 | 3 | AWDL/AirDrop P2P |
| wifianalyticsd | 591 | 1 | Diagnostics |
| sharingd | — | 1 | AirDrop sharing |

### Key Daemon Entitlements

**airportd:**
- `com.apple.private.driverkit.driver-access: ["com.apple.private.wifi.driverkit"]`
- `com.apple.private.security.nvram.wifi-psks` — can read WiFi PSKs from NVRAM
- `com.apple.networkd.modify_settings`, `com.apple.networkd_privileged`
- `com.apple.private.iokit.system-nvram-allow` — NVRAM access

**wifip2pd:**
- `com.apple.security.app-sandbox = true` (sandboxed)
- `com.apple.private.driverkit.driver-access: ["com.apple.private.wifi.driverkit"]`
- `com.apple.private.skywalk.register-user-pipe` — Skywalk networking

### CoreCapture Diagnostics
- `CCDataPipeUserClient` — data pipe for diagnostics capture
- `CCLogPipeUserClient` — log pipe for diagnostics
- **Core dumps enabled:** `EnableCoreDumps = true`, crash pattern: `wifi-sunrise-dextcrash-%P.%T.core` → `/cores/`
- `crash-terminate-self-only` set — DEXT crashes don't take down the system

## Security Findings

### 1. `allow-any-userclient-access = true` (CRITICAL)
Unlike most IOKit drivers that require specific entitlements, **any process** can open an IO80211APIUserClient to the WiFi DEXT. This is the widest possible local attack surface — any sandboxed app could potentially interact with the WiFi driver's UserClient methods. This is a regression from Broadcom kernel drivers which had IOKit class-level entitlement checks.

### 2. First MediaTek WiFi = Unaudited Firmware (HIGH)
All prior Macs used Broadcom. Years of security research (Google Project Zero's broadpwn, etc.) found and fixed many Broadcom bugs. The MT7932 firmware is fresh, less-audited territory. The 1.19 MB firmware binary (`IZUBA_W7932_2.bin`) is an entirely new target.

### 3. DEV and MFG Firmware in Production (HIGH)
Both `IZUBA_DEV_W7932_2.bin` (development) and `IZUBA_WIFI_MFG_MT7932_2.bin` (manufacturing test) ship in the production OS. If there's a mechanism to trigger loading of these alternative firmware images, they likely expose additional debug/diagnostic interfaces.

### 4. WiFi Aware / NAN Interfaces (MEDIUM-HIGH)
NAN (Neighbor Awareness Networking) Discovery and Data interfaces are new — a complex protocol with discovery and data paths. Less mature and less audited than infrastructure WiFi. Each has its own IO80211APIUserClient.

### 5. DriverKit Architecture — Double-Edged (POSITIVE/MEDIUM)
**Positive:** WiFi driver exploit doesn't directly give kernel code execution. The DEXT process crashes don't crash the kernel.
**Negative:** The DEXT process has PCI DMA access (via DART), network control, and NVRAM access. A WiFi firmware → DEXT → kernel chain is possible but requires two bugs instead of one.

### 6. 6 GHz AWDL (MEDIUM)
AWDL on 6 GHz is new — previous Broadcom Macs didn't support 6 GHz AWDL. This expands the over-the-air attack surface to a band with less congestion and potentially less monitoring.

### 7. CoreCapture Data Exfiltration (MEDIUM)
With `allow-any-userclient-access = true`, any process may be able to read WiFi diagnostic data through CCDataPipeUserClient/CCLogPipeUserClient, potentially including sensitive frame captures.

### 8. BCM Compatibility Strings (LOW-MEDIUM)
Device tree declares `"wlan-pcie,bcm4387"` compatibility despite being MediaTek. If any code path checks these strings for security decisions (e.g., DART configuration), the mismatch could be interesting.

## Priority Research Vectors

1. **IO80211APIUserClient method fuzzing** — no entitlement gate, 45+ instances, any app can call
2. **MT7932 firmware reverse engineering** — `IZUBA_W7932_2.bin` (1.19 MB ARM), compare prod vs DEV for debug symbols
3. **MFG firmware activation** — can the manufacturing firmware be loaded? What does it expose?
4. **NAN protocol over-the-air fuzzing** — WiFi Aware is complex and new
5. **CoreCapture diagnostic pipe data extraction** — what leaks through the unauthenticated pipes?
6. **wifip2pd sandbox escape** — sandboxed but has DEXT access and Skywalk pipe registration

## Sandbox Profiles
33 sandbox profiles reference WiFi, including dedicated profiles for:
- `com.apple.wifip2pd.sb`
- `com.apple.wifianalyticsd.sb`
- Plus 31 other daemons (rapportd, sharingd, nearbyd, locationd, etc.)

## SIP Blocks
No SIP blocks encountered — all WiFi enumeration accessible from userspace.

## Comparison Notes
- **vs Broadcom Macs:** Broadcom used kernel kexts (AirPortBrcmNIC.kext). MT7932 uses DriverKit — different exploit chain requirements. Broadcom was extensively audited; MT7932 is fresh.
- **vs iPhone 16 Pro:** iPhone uses Broadcom WiFi despite same T8140 SoC. MT7932 is Mac-only — iPhone WiFi research does NOT transfer.
- **DART:** Separate DART domains for WiFi (0x40) and BT (0x41), independent of each other.
