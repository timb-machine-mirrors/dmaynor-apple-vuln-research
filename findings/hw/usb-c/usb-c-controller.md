# USB-C Controller and Capabilities — MacBook Neo (A18 Pro / T8140)

**Date:** 2026-03-12
**Phase:** 3.1 External Interfaces
**Target:** Mac17,5 (J700AP), Apple A18 Pro (t8140), macOS 26 Tahoe

---

## Summary

The MacBook Neo has **2 USB-C ports** (USB 3.1 + DP Alt Mode) with **no Thunderbolt hardware**. A single Synopsys DWC3 XHCI controller (`AppleT8140USBXHCI`) serves both ports through one ATC PHY complex. USB-C Power Delivery is managed by two Apple SN201202x PD controllers on SPMI. A single DART (ID 7, `dart,t8110`) protects all USB DMA.

## Hardware Topology

```
USB-C Port 1 (front-left) ──┐
                              ├──> ATC PHY (atc-phy,t8130) ──> USB DRD (usb-drd,t8140) ──> DART-USB (dart,t8110, ID 7)
USB-C Port 2 (back-left) ───┘         │
                                       └──> DP Crossbar (atc-dpxbar,t602x) + DP PHY (atc-dpphy,t8140)

MagSafe (Inductive) ──> AppleDockConnectAIC (dock,connect,aic)

SPMI Bus:
  hpm0@C (SN201202x) ──> Port 1 PD controller
  hpm1@A (SN201202x) ──> Port 2 PD controller
  spmi-allAce@E ──> Broadcast SPMI to all ACE controllers
```

## Controller Details

### USB DRD Controller
- **Compatible:** `usb-drd,t8140` (T8140-specific)
- **Driver:** `AppleT8140USBXHCI` (Synopsys DesignWare IP)
- **MMIO base:** `0x40A280000` (9 MMIO regions, primary 71KB)
- **Ports:** 1 HS + 1 SS (multiplexed across both physical ports)
- **USB tier limit:** 6
- **Device mode:** Explicitly disabled (`usb-device-disable = 1`)
- **NCM:** Network Control Model enabled with ECID-based MAC

### ATC PHY
- **Compatible:** `atc-phy,t8130` (reused from A17 Pro / iPhone 15 Pro)
- **MMIO base:** `0x40AA90000` (33 regions, largest 16MB at `0x408000000`)
- **Lanes:** 2 (Lane 0, Lane 1)
- **Modes:** USB2, USB3, DisplayPort
- **Driver:** `AppleT8130TypeCPhy` (106KB kext)

### DART/IOMMU
- **Compatible:** `dart,t8110` (reused from M3)
- **DART ID:** 7
- **MMIO:** `0x40AF00000` (2 instances, 48KB each)
- **Stream IDs:** 0x01 and 0x0E (2 of 16 max)
- **Page size:** 16KB
- **VM space:** ~4GB

### USB-C PD Controllers (ACE)
- **Chip:** Apple SN201202x (custom PD IC)
- **Bus:** SPMI
- **Instances:** 2 (hpm0@C = port 1, hpm1@A = port 2)
- **HPM class type:** 0x12
- **Firmware update:** Supported (`usbc-update-protocol = 1`)
- **Port 1 transport modes:** 4 (USB/DP/CIO/TBT?)
- **Port 2 transport modes:** 2 (USB/DP)
- **LDCM:** Hardware v3, Architecture v4

## IP Reuse / Silicon Provenance

| Component | Compatible | Origin | Implication |
|-----------|-----------|--------|-------------|
| USB DRD | `usb-drd,t8140` | **T8140-specific** | New driver, less tested |
| XHCI driver | AppleT8140USBXHCI | **T8140-specific** | 46KB, new |
| DP PHY | `atc-dpphy,t8140` | **T8140-specific** | New |
| ATC PHY | `atc-phy,t8130` | A17 Pro (iPhone 15 Pro) | Bugs may port |
| DP crossbar | `atc-dpxbar,t602x` | M2 Ultra era | Mature IP |
| DART | `dart,t8110` | M3 | M3 DART research applies |

## Thunderbolt

**No Thunderbolt hardware present.** `system_profiler SPThunderboltDataType` reports "No hardware was found." IOThunderboltFamily kext is loaded (549KB) but has zero active instances. This means:
- No external PCIe DMA tunneling attack surface
- No TBT-based device authentication bypass vectors
- Significantly reduced attack surface vs M-series MacBooks

## Loaded Kexts (20 USB-related)

| Kext | Size | Purpose |
|------|------|---------|
| AppleSynopsysUSBXHCI | 46KB | T8140 XHCI driver |
| AppleUSBXHCI | 44KB | Base XHCI framework |
| IOUSBHostFamily | 81KB | Core USB host stack |
| AppleUSBXDCIARM | 48KB | Device-mode controller (ARM) |
| AppleUSBXDCI | 35KB | Base device controller |
| AppleT8130TypeCPhy | 106KB | TypeC PHY (reused IP) |
| AppleTypeCPhy | 12KB | TypeC PHY base |
| AppleHPM | 82KB | USB-C PD port manager |
| IOAccessoryManager | 140KB | Accessory framework |
| IOThunderboltFamily | 549KB | TB family (inactive) |
| AppleEmbeddedUSBHost | 6KB | Internal USB devices |
| AppleUSBUserHCI | 16KB | Virtual HCI for userspace |
| AppleTrustedAccessory | 32KB | Accessory trust/auth |

## DriverKit Extensions (5 DEXTs)

All are serial-over-USB adapters with pinned VID/PID pairs:
1. **AppleUSBCHCOM.dext** — WCH USB-serial (VID 6790)
2. **AppleUSBFTDI.dext** — FTDI (VID 1027) + Saleae (VID 8448) + others
3. **AppleUSBPLCOM.dext** — Prolific (VID 1659)
4. **AppleUSBSerial.dext** — Single device (VID 6353)
5. **AppleUSBSLCOM.dext** — Silicon Labs CP210x (VID 4292)

## UserClients (Attack Surface)

### High-Interest UserClients

| UserClient | Instances | Gate | Notes |
|-----------|-----------|------|-------|
| AppleHPMUserClient | 2 | `com.apple.security.iokit-user-client-class` | PD controller access, held by UARPUpdaterServiceUSBPD |
| IOPortFeatureLDCMUserClient | 2 | `com.apple.iokit.IOPort.user-access` | LDCM on each port |
| IOAccessoryManagerUserClient | ? | entitlement | Accessory management |
| AppleUSBUserHCIUserClient | 0 | unknown | Virtual USB HCI — could create virtual devices |
| AppleARMSPMIDeviceUserClient | ? | unknown | SPMI bus access |

### Standard USB UserClients (9 classes)
AppleUSBHostDeviceUserClient, AppleUSBHostInterfaceUserClient, AppleUSBHostUserClient, AppleUSBUserHCIUserClient, IOUSBDeviceInterfaceUserClient, IOUSBDeviceUserClient, IOUSBInterfaceUserClient, IOUSBMassStorageResourceUserClient, IOUSBMassStorageUserClient

## Active Daemons

| Daemon | PID | User | Role |
|--------|-----|------|------|
| accessoryd | 498 | root | 6 IOKit UserClients, accessory management |
| UARPUpdaterServiceUSBPD | 607 | _accessoryupdater | Holds 2 AppleHPMUserClient (PD firmware) |
| accessoryupdaterd | 384 | ? | UARP orchestration |
| uarpd | 798 | ? | UARP protocol |
| uarpassetmanagerd | 385 | ? | Firmware update assets |

## Security-Relevant Findings

### 1. UARPUpdaterServiceUSBPD Sandbox in Training Wheels (HIGH)
The daemon that holds direct PD controller access (`AppleHPMUserClient`) runs with a **permissive sandbox** (`(allow (with report) default)`). This means it logs violations but doesn't enforce them. Compromising this daemon grants PD controller firmware update capability.

### 2. Single DART for All USB (HIGH)
DART ID 7 (`dart,t8110`) is the sole IOMMU protecting all USB DMA. A bypass here exposes the entire USB subsystem. Only 2 of 16 stream IDs are active (0x01, 0x0E).

### 3. Apple UVDM Protocol (MEDIUM-HIGH)
`IOPortTransportProtocolAppleUVDM` and `AppleUVDMAceInterface` are active on Port 1. Apple Vendor Defined Messages over USB-C CC line — used for DFU, diagnostics, and Apple-proprietary communication. The `AppleUVDM.kext` is on disk.

### 4. SN201202x PD Controller Firmware (MEDIUM-HIGH)
Firmware updates to the PD controller are supported via UARP. The PD controller runs its own firmware on the SPMI bus. Bugs could enable USB-C charging attacks or port manipulation.

### 5. No Thunderbolt = No DMA (POSITIVE)
No external PCIe tunneling eliminates a major attack class present on M-series MacBooks.

### 6. USB Device Mode Disabled (POSITIVE)
`usb-device-disable = 1` — no USB gadget mode attack surface from the host side.

### 7. AppleUSBUserHCI Virtual HCI (MEDIUM)
Loaded kext (16KB) allows userspace to create virtual USB devices. Entitlement gating needs verification.

### 8. MagSafe/Inductive Port (LOW-MEDIUM)
`AppleDockConnectAIC` on the inductive port — Apple's proprietary accessory interface. Physical proximity attack vector.

### 9. Synopsys DWC3 IP (MEDIUM)
Well-known USB controller IP with historical CVEs. Apple-customized but core Synopsys DesignWare.

## SIP Blocks
- No SIP blocks encountered for this task — all USB enumeration is accessible from userspace.

## Comparison Notes
- **vs M-series:** M-series MacBooks have Thunderbolt (USB4 + PCIe tunneling). MacBook Neo has USB-C only — drastically reduced external DMA attack surface.
- **vs iPhone 16 Pro:** Same T8140 SoC. iPhone uses Lightning/USB-C with different port count and likely different ACE configuration. ATC PHY is shared (`atc-phy,t8130`).
- **DART reuse:** `dart,t8110` is the same DART IP as M3 — M3 DART research directly applies.

## Artifacts
- `findings/hw/usb-c/ioreg-usb-c-raw.txt` — Raw IORegistry output (64K+ lines)
- `findings/hw/usb-c/usb-c-ioreg-enumeration.md` — Detailed enumeration notes
