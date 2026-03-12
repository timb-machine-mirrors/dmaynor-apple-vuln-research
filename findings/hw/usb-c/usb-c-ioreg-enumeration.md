# USB-C / Thunderbolt IORegistry Enumeration — MacBook Neo (A18 Pro / t8140)

**Date:** 2026-03-12
**Machine:** Mac17,5 (A18 Pro / t8140), macOS 26 Tahoe (25D2140)
**Raw data:** `ioreg-usb-c-raw.txt` (64,785 lines)

## Summary

The MacBook Neo has **2 USB-C ports** (no Thunderbolt hardware), a single USB DRD (Dual-Role Device) controller with Synopsys XHCI IP, one ATC (Apple Type-C) PHY, and a single DART unit protecting USB DMA. USB-C Power Delivery is handled by two HPM (High Power Manager) controllers on the SPMI bus using the SN201202X ACE chip.

## Architecture Overview

```
Physical Ports
  port-usb-c-1 (back-left)  --> hpm0@C (ACE/PD) --> Port-USB-C@1
  port-usb-c-2 (front-left) --> hpm1@A (ACE/PD) --> Port-USB-C@2
                                    |
                              spmi-allAce@E (broadcast SPMI)

USB Data Path
  usb-drd@A280000 (compatible: usb-drd,t8140)
    --> AppleT8140USBXHCI (Synopsys DWC3 XHCI, USB 3.1)
        --> usb-drd-port-hs@00100000 (USB 2.0 root port)
        |     --> USB2.0 Hub (integrated, VID:8087 PID:8025)
        |           --> hub-port1 (USB-C port 1)
        |           --> hub-port2 (USB-C port 2)
        --> usb-drd-port-ss@00200000 (USB 3.x root port)

ATC PHY Layer
  atc-phy0@AA90000 (compatible: atc-phy,t8130)
    --> atc0-dpxbar@B04C000 (compatible: atc-dpxbar,t602x) -- DP crossbar
    --> atc0-dpphy (compatible: atc-dpphy,t8140) -- DP alt mode PHY

DART/IOMMU
  dart-usb@AF00000 (compatible: dart,t8110)
    --> mapper-usb@1 --> IODARTMapper
```

## Key Components

### 1. USB XHCI Controller — AppleT8140USBXHCI

| Property | Value |
|----------|-------|
| **Class** | AppleT8140USBXHCI |
| **Kext** | com.apple.driver.usb.AppleSynopsysUSBXHCI |
| **IONameMatch** | usb-drd,t8140 |
| **Protocol** | USB 3.1 |
| **Tier Limit** | 6 |
| **USB4 LPM Policy** | 1 |
| **Base Address** | arm-io@10F00000 / usb-drd@A280000 |
| **Interrupt Vectors** | 5 (indices 0xDC04-0xDF04, 0xD004) |

The controller is a **Synopsys DesignWare USB3 DRD** (DWC3) with Apple-specific wrapper (AppleT8140USBXHCI inherits from AppleSynopsysUSBXHCI). Single controller serves both ports through an integrated USB 2.0 hub.

### 2. USB-C Power Delivery — HPM (ACE) Controllers

Two SN201202X USB-C ACE chips on the SPMI bus:

| Property | hpm0@C (Port 1) | hpm1@A (Port 2) |
|----------|-----------------|-----------------|
| **Location** | back-left | front-left |
| **Compatible** | usbc,sn201202x,spmi | usbc,sn201202x,spmi |
| **HPM Class Type** | 0x12 | 0x12 |
| **LDCM Arch Version** | 4 | 4 |
| **LDCM HW Version** | 3 | 3 |
| **Transports Supported** | USB, DP, CIO, TBT(?) (4 entries) | USB, DP (2 entries) |
| **Features** | LDCM, PD | LDCM, PD |
| **IOUserClientClass** | AppleARMSPMIDeviceUserClient | AppleARMSPMIDeviceUserClient |
| **Dock phandle** | 0x149 | 0x14A |

**Port 1 (back-left)** supports 4 transport modes while **Port 2 (front-left)** only supports 2. This suggests Port 1 may support full-feature USB-C (USB+DP+CIO) while Port 2 is USB+DP only.

Each HPM spawns this hierarchy:
```
hpmN -> AppleHPMARMSPMI -> AppleHPMDeviceHALType3
  -> Port-USB-C@N (AppleHPMInterfaceType18)
       -> CC (IOPortTransportStateCC)         -- CC line state machine
       |    -> SOP (IOPortTransportComponentCCUSBPDSOP)  -- USB PD SOP messaging
       |         -> AppleUVDM (IOPortTransportProtocolAppleUVDM)  -- Apple UVDM
       |              -> DataEP1, DataEP2 (AppleUVDMEndpoint)
       -> LDCM (AppleHPMLDCMType2)            -- Liquid Contact Detection/Mitigation
       |    -> IOPortFeatureLDCMUserClient     -- UserClient!
       -> IOAccessoryManagerUserClient         -- UserClient!
       -> USB2 (IOPortTransportStateUSB2)      -- USB2 transport state
```

### 3. ATC PHY — atc-phy0

| Property | Value |
|----------|-------|
| **Compatible** | atc-phy,t8130 |
| **Device Type** | atc-phy |
| **Port Type** | 0x02 |
| **USB Repeater** | 0x31 |
| **MMIO Regions** | 29 register blocks mapped |

The ATC PHY handles USB3, DisplayPort, and CIO (Converged I/O for Thunderbolt tunneling) at the physical layer. It includes extensive tunable registers for:
- USB2 PHY (USB2PHY_HOST, USB2PHY_REG)
- Per-lane TX/RX for USB3 (LN0/LN1)
- CIO3 PLL
- AUS (Apple USB/CIO Subsystem) PLL and common
- ACIOPHY lane and PLL configuration

### 4. ATC DP Crossbar and Alt Mode

| Node | Compatible | Purpose |
|------|-----------|---------|
| atc0-dpxbar@B04C000 | atc-dpxbar,t602x | DisplayPort crossbar switch |
| atc0-dpphy | atc-dpphy,t8140 | DP PHY for alt mode |

The DP alt mode path: `atc0-dpphy -> AppleATCDPAltModePort -> AppleT602XATCDPXBAR`

### 5. DART (IOMMU) — dart-usb@AF00000

| Property | Value |
|----------|-------|
| **Compatible** | dart,t8110 |
| **DART ID** | 7 |
| **SID Count** | 16 |
| **Active SIDs** | 0x01, 0x0E |
| **Page Size** | 16KB (0x4000) |
| **VM Base** | 0x0001000000400000 |
| **VM Size** | 0x00000000FFFF0000 |
| **Protection Granularity** | 0x10000000 (256MB) |
| **MMIO** | 4 register regions |
| **Class** | AppleT8110DART |

Single DART with 2 active Stream IDs (SID 1 and SID 14) protecting USB DMA. Maps to `mapper-usb@1 -> IODARTMapper`.

### 6. Thunderbolt Status

**No Thunderbolt hardware detected.** `system_profiler SPThunderboltDataType` reports "No hardware was found." The IOThunderboltFamily kext (v9.3.3) is loaded but no switch instances are active (IOThunderboltSwitchIntelJHL8440 = 0 instances). This is consistent with A18 Pro lacking a discrete Thunderbolt controller -- USB4/TB tunneling would go through the ATC PHY if supported at all.

### 7. Loaded USB/Related Kexts

| Index | Kext | Version | Purpose |
|-------|------|---------|---------|
| 66 | com.apple.driver.usb.AppleUSBCommon | 1.0 | USB common |
| 67 | com.apple.driver.AppleUSBHostMergeProperties | 1.2 | Property merging |
| 69 | com.apple.iokit.IOUSBHostFamily | 1.2 | USB host framework |
| 71 | com.apple.iokit.IOUSBMassStorageDriver | 272.80.3 | Mass storage |
| 72 | com.apple.driver.AppleUSBTDM | 557 | TDM (Target Disk Mode?) |
| 86 | com.apple.driver.usb.AppleUSBUserHCI | 1 | User-space HCI |
| 103 | com.apple.iokit.IOThunderboltFamily | 9.3.3 | Thunderbolt framework |
| 139 | com.apple.driver.usb.AppleUSBHostCompositeDevice | 1.2 | Composite device |
| 140 | com.apple.driver.usb.AppleUSBHub | 1.2 | Hub driver |
| 141 | com.apple.driver.AppleEmbeddedUSBHost | 1 | Embedded USB host |
| 142 | com.apple.driver.usb.AppleUSBXHCI | 1.2 | XHCI base |
| 143 | com.apple.driver.usb.AppleSynopsysUSBXHCI | 1 | Synopsys XHCI |
| 144 | com.apple.iokit.IOUSBDeviceFamily | 2.0.0 | USB device mode |
| 145 | com.apple.driver.AppleUSBXDCI | 1.0 | USB Device Controller Interface |
| 146 | com.apple.driver.AppleUSBXDCIARM | 1.0 | ARM-specific DCI |
| 253 | com.apple.driver.AppleUSBAudio | 830.32 | USB audio |
| 254 | com.apple.driver.usb.networking | 5.0.0 | USB networking |
| 255 | com.apple.driver.usb.cdc | 5.0.0 | USB CDC |
| 256 | com.apple.driver.AppleUSBMassStorageInterfaceNub | 557 | Mass storage nub |

### 8. Connected USB Devices

Currently connected via USB-C port 2 (front-left):
- **Micron CT4000X10PROSSD9** — USB 3.x mass storage (4TB Crucial X10 Pro SSD)
  - Via USB 2.0 hub port 2, visible as disk4
  - GPT with Microsoft reserved partition + Basic data partition

### 9. Apple UVDM (Unstructured VDM) Interface

Port 1 has an active UVDM stack with two data endpoints:
- `AppleUVDMAceInterface` (1 instance globally)
- `AppleUVDMEndpoint` DataEP1, DataEP2

This is the Apple proprietary Vendor Defined Message protocol over USB-C CC lines, used for:
- DFU/Recovery communication
- Accessory identification
- Apple-specific dock/hub negotiation

## Security-Relevant Observations

### Attack Surface Analysis

1. **Single DART for all USB**: Only `dart-usb@AF00000` with 2 SIDs protects the entire USB subsystem. A DART bypass here compromises all USB DMA.

2. **UserClients exposed (no entitlement gates visible)**:
   - `AppleARMSPMIDeviceUserClient` (on both HPM controllers and spmi-allAce)
   - `AppleHPMUserClient` (on both HPM HAL instances)
   - `IOPortFeatureLDCMUserClient` (liquid detection -- could be abused to trigger false moisture alerts or disable charging)
   - `IOAccessoryManagerUserClient` (accessory authentication/management)
   - `AppleUSBUserHCI` / `AppleUSBUserHCIResources` (user-space USB host controller)

3. **USB Device Controller (DCI/XDCI)**: `AppleUSBXDCI` + `AppleUSBXDCIARM` kexts loaded -- this is the device-mode (gadget) side of the DRD controller. Could potentially be used to make the Mac act as a USB device for USB attacks against other hosts.

4. **SPMI broadcast node**: `spmi-allAce@E` provides broadcast access to all ACE controllers. Has its own `AppleARMSPMIDeviceUserClient`.

5. **Port asymmetry**: Port 1 supports 4 transport modes vs Port 2's 2 modes. Port 1 is the more feature-rich (and thus larger attack surface) port.

6. **ATC PHY tunables**: Extensive tunable register sets exposed in the device tree (USB2PHY, TX/RX per-lane, PLL configurations). If writable via any interface, these could be used to manipulate USB signaling.

7. **No Thunderbolt controller**: Despite IOThunderboltFamily being loaded, there is no TB hardware. This means no external PCIe via USB-C (a significant security advantage -- no DMA attacks via TB).

8. **Integrated USB 2.0 Hub**: Both ports share a single XHCI via an internal hub (VID:8087 = Intel hub IP). This means USB enumeration bugs in the hub driver affect both ports simultaneously.

9. **dart,t8110 compatibility**: The USB DART uses the same `dart,t8110` compatible string as all other DARTs on the SoC. A single DART bypass technique would apply to all 21 DART units.

10. **USB-C PD chip (SN201202X)**: The ACE chip has firmware update capability (`usbc-update-protocol = 1`). If the update path can be triggered from userspace via SPMI UserClient, this could enable ACE firmware manipulation.
