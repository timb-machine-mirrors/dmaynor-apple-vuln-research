# External Interfaces & Attack Surface: MacBook Air M5 (T8142)

**Device:** MacBook Air (Mac17,3) - Model MDHK4LL/A
**SoC:** Apple M5 (T8142) - 10 cores (4 Super + 6 Efficiency), 24 GB RAM
**Firmware:** 13822.81.10
**Date:** 2026-03-12

---

## 1. USB-C / Thunderbolt 4

### Findings
- **2x USB-C ports** with full **Thunderbolt 4 / USB4** support at **40 Gb/s**
- USB controller: **AppleT8142USBXHCI** (Synopsys DWC USB 4.0 XHCI)
  - Driver: `com.apple.driver.usb.AppleSynopsysUSB40XHCI`
  - Two controller instances: `usb-drd0` (Port 1) and `usb-drd1` (Port 2)
  - Each port exposes USB 2.0 (HS) and USB 3.x (SS) endpoints
- Thunderbolt controller: **IOThunderboltControllerType7** (Apple native, Type 7)
  - Driver: `com.apple.driver.AppleThunderboltNHI`
  - HAL: AppleThunderboltHALType7 -> AppleThunderboltNHIType7
  - Thunderbolt Version: 64 (TB4)
  - Two buses: Bus 0 (Receptacle 1) and Bus 1 (Receptacle 2)
  - XDomain services active (Thunderbolt networking/IP bridging)
  - SRAM logging enabled (2 instances)
- DisplayPort Alt Mode: Supported via `AppleDCPDPTXController`
  - Transports per port: CC, USB2, USB3, CIO, DisplayPort
  - DP/HDMI adapter detection present ("DP or HDMI Adapter" descriptors)
  - HDCP interface present (`dcpdptx-hdcp-interface`)
  - DFP endpoints: atc0, atc1, atc2, atc3, lpdptx, dptx
- MagSafe 3 port: Present (AppleHPMInterfaceType11, Port-MagSafe 3@1)
  - MagSafe auth enabled (`magsafe-auth = 1`)
  - Transports: CC, Power In

### Attack Surface
- **CRITICAL:** Thunderbolt 4 DMA access -- TB4 includes IOMMU but historical bypass vectors exist
- USB protocol stack: Synopsys DWC4 XHCI -- large codebase, firmware-level attack surface
- USB-C Power Delivery / Type-C negotiation via HPM (AppleHPMARMSPMI / AppleHPMDeviceHALType3)
- DisplayPort Alt Mode parsing (DPCD, EDID injection via malicious monitors)
- Thunderbolt XDomain protocol (peer-to-peer networking stack)
- MagSafe 3 authentication mechanism (potential for spoofing/bypass)

---

## 2. WiFi (N1 Silicon - Apple Custom)

### Findings
- **Apple N1 WiFi silicon** (chip id: 0x11, N1B1 stepping, devFused=0)
- Firmware: Rev 72.11.260 N1B1, PHY 17.1.17.0, core80211 324.10.260 N1_silicon_b
- IO80211 Family: 12.0 (1200.13.1)
- Driver framework: **CentauriAlpha** (DriverKit userspace driver)
  - Bundle: `com.apple.driver.AppleCentauriAlpha`
  - Config: `t2026-CentauriAlpha`
  - PCI Match: `0x1902106b` (Apple vendor)
  - Runs as IOUserService in userspace (DriverKit sandbox)
  - CoreCapture enabled for diagnostics
- **Supported PHY Modes:** 802.11 a/b/g/n/ac/ax/**be** (WiFi 7!)
- **Bands:** 2.4 GHz (ch 1-13), 5 GHz (ch 36-165), **6 GHz** (ch 1-233, full UNII-5 through UNII-8)
- AWDL interface (awdl0) present -- AirDrop, Sidecar, etc.
- Interface: en0 (primary), awdl0 (AWDL)
- Locale: FCC, Country: US

### Attack Surface
- **WiFi 7 (802.11be):** New protocol, immature implementation -- MLO, 4096-QAM, 320 MHz channels
- **6 GHz band:** Full spectrum support expands RF attack surface significantly
- CentauriAlpha DriverKit driver: userspace isolation is good, but PCI DMA still possible
- N1 silicon firmware: proprietary Apple WiFi firmware blob -- potential for RCE via crafted frames
- AWDL protocol: historically vulnerable (CVE-2020-3843, CVE-2020-9906 era bugs on older chips)
- Management frame parsing across three bands
- CoreCapture diagnostic interface may leak information

---

## 3. Bluetooth (N1 Chipset)

### Findings
- **Chipset: N1** (Apple custom, integrated with WiFi N1 silicon)
- Transport: **PCIe** (not USB -- eliminates USB-HCI attack surface)
- Address: FC:B2:14:7C:95:A5
- Firmware: MAC FW 1.515.221.0, PHY FW 2.1.507.102
- Vendor: Apple (0x004C), Product: 0x4A46
- Driver: **AppleBluetoothModule** (`com.apple.driver.AppleBluetoothModule`)
- Supported services: HFP, AVRCP, A2DP, HID, Braille, **LEA** (LE Audio), AACP, GATT, SerialPort
- Discoverable: Off (default)

### Attack Surface
- **LE Audio (LEA):** New Bluetooth 5.2+ feature -- LC3 codec, broadcast audio, relatively new attack surface
- PCIe transport: firmware bugs could enable DMA-based attacks
- N1 shared silicon with WiFi: single firmware blob may allow WiFi<->BT lateral movement
- GATT server/client: standard BLE attack surface for characteristic fuzzing
- HID profile: keyboard/mouse injection via spoofed pairing
- AACP (Apple Accessory Protocol): proprietary, limited public analysis
- Bluetooth firmware update mechanism

---

## 4. NFC (Stockholm)

### Findings
- **NFC controller: Present** (Stockholm via SPMI)
  - Device tree: `stockholm-spmi@9`
  - Compatible: `nfc,primary,spmi`
  - Driver: **AppleStockholmSPMI** / **AppleStockholmControl** (`com.apple.driver.AppleStockholmControl`)
  - nfccModel: 0x60000000
  - NFC daemon active: `nfcd` (pid observed)
  - Logging enabled: `nfc.log = Yes`
  - GPIO control interface present (`nfc,primary,gpio`)
  - Data socket: `stockholm-spmi-data-socket = Yes`

### Attack Surface
- NFC reader/writer capability: potential for malicious tag attacks (NDEF parsing, type confusion)
- SPMI bus interface: low-level hardware bus, shared with other components
- nfcd userspace daemon: IPC attack surface, XPC services
- Stockholm firmware: proprietary, limited public analysis
- Express Transit / Apple Pay interactions: financial transaction attack surface

---

## 5. UWB (Ultra-Wideband)

### Findings
- **AOP firmware references `aop_rose_ctrl` present** in AOP endpoint telemetry
- Rose is Apple's internal codename for the UWB/U1 subsystem
- The AOP (Always-On Processor) has a Rose control channel registered
- **No dedicated IORegistry Rose/UWB device node found** unlike iPhone
- Likely present at hardware level but may have limited software exposure on MacBook Air

### Attack Surface
- If active: UWB ranging protocol (IEEE 802.15.4z) -- spatial proximity spoofing
- AOP-mediated: attack surface through AOP firmware layer
- Find My network integration potential
- Limited compared to iPhone where UWB is fully exposed

---

## 6. Sensors

### Findings
- **Touch ID (Mesa):** Present
  - Compatible: `biosensor,mesa`
  - Sensor ID: V3 (0x00003356 = 13142)
  - Self-test: OK
  - Drivers: AppleBiometricSensor, AppleMesaSEPDriver, AppleMesaShim
  - Calibration: FDR3 (Factory Data Restore)
  - SEP-backed biometric processing
  - UserClient: `AppleMesaUserClient`
- **Ambient Light Sensor (ALS):** Present (AOP-managed, `aop_threshold_als` channel)
- **Accelerometer:** Present (BMI284 IMU, AOP-managed, `accel` reporting channel)
- **Gyroscope:** Present (BMI284 IMU, AOP-managed, `gyro` reporting channel)
- **Lid sensor (Clamshell):** Present
  - `AppleClamshellCausesSleep = Yes`
  - `AppleClamshellState = No` (open)
- **Camera:** Present (`cameracaptured` daemon observed)

### Attack Surface
- Touch ID / Mesa: SEP isolation is strong, but SPI bus and userspace client are potential targets
- BMI284 IMU via AOP: motion data side-channel attacks (keystroke inference)
- ALS: ambient light side-channel (screen content inference via reflected light timing)
- Camera: privacy indicator bypass research, ISP firmware
- Lid sensor: clamshell state manipulation for sleep/wake timing attacks

---

## 7. Display

### Findings
- **Built-in:** Liquid Retina Display, 2560x1664 Retina
- GPU: Apple M5 integrated, 10 cores, Metal 4
- Connection: Internal
- External display: Supported via USB-C/Thunderbolt (DP Alt Mode + HDMI adapter)
- Display controller: IOMobileFramebufferAP
- TCON: AppleDPDisplayTCON
- IOAVDisplayMemory interface with UserClient

### Attack Surface
- External monitor EDID/DisplayID parsing (malicious display payloads)
- HDCP implementation in DPTX path
- IOAVDisplayMemoryConcreteUserClient: memory mapping interface
- Metal 4 GPU: shader-based attacks, GPU memory isolation

---

## 8. Audio

### Findings
- **Headphone codec:** Cirrus Logic CS42L84 (`audio-control,cs42l84`)
  - Driver: `com.apple.driver.AppleCS42L84Audio`
  - Connected via I2C
- **Headphone jack:** 3.5mm (implied by CS42L84 presence)
- Built-in speakers and microphones (system audio volume active)
- Audio accessory daemon: `audioaccessoryd`

### Attack Surface
- CS42L84 codec: I2C bus accessible, potential for audio injection/eavesdropping research
- 3.5mm jack: TRRS protocol, potential for juice-jacking style attacks via audio port
- audioaccessoryd: XPC service attack surface

---

## Comparison: MacBook Air M5 (T8142) vs Neo (Previous Findings)

| Feature | Neo (Previous) | MacBook Air M5 (T8142) | Delta |
|---|---|---|---|
| **SoC** | (Neo platform) | Apple M5 (T8142) | Different generation |
| **USB-C Ports** | 2x USB-C | 2x USB-C | Same count |
| **Thunderbolt** | No Thunderbolt | **Thunderbolt 4 (40 Gb/s)** | **MAJOR: TB4 adds DMA attack surface** |
| **USB Controller** | (USB 3.x) | AppleT8142USBXHCI (USB 4.0/Synopsys DWC4) | USB4 controller |
| **WiFi Chip** | MT7932 (MediaTek) | **Apple N1 silicon** | **MAJOR: First-party vs third-party** |
| **WiFi Standard** | 802.11ax (WiFi 6E) | **802.11be (WiFi 7)** | **WiFi 7 new protocol surface** |
| **WiFi Driver** | MediaTek MT7932 kext | CentauriAlpha (DriverKit) | **Different driver stack entirely** |
| **WiFi 6 GHz** | Supported | Supported (full UNII-5 to UNII-8) | Both have 6 GHz |
| **Bluetooth Chip** | MT7932 (MediaTek combo) | **Apple N1 (integrated)** | **First-party silicon** |
| **BT Transport** | (likely USB) | **PCIe** | Different transport |
| **BT LE Audio** | Unknown | **Yes (LEA supported)** | New protocol surface |
| **NFC** | Present (Stockholm) | Present (Stockholm, SPMI) | Both present |
| **UWB** | Not present | **AOP Rose references found** | Possible addition |
| **Touch ID** | Present (Mesa) | Present (Mesa V3, SEP-backed) | Both present |
| **MagSafe** | Unknown | **MagSafe 3 with auth** | Charging port |
| **Display** | (integrated) | Liquid Retina 2560x1664, Metal 4 | Metal 4 new |
| **Audio Codec** | Unknown | Cirrus Logic CS42L84 | Headphone jack |
| **IMU** | Unknown | BMI284 (accel + gyro) | Motion sensors |

---

## Key Security Differences from Neo

### 1. Thunderbolt 4 -- NEW MAJOR ATTACK SURFACE
The M5 Air has Thunderbolt 4, which Neo lacked entirely. This is the single largest attack surface difference:
- Direct PCIe tunneling allows DMA to host memory (mitigated by IOMMU/VT-d but bypass research is active)
- Thunderbolt XDomain peer-to-peer networking adds protocol-level attack surface
- Thunderbolt firmware (NHI Type 7) is a separate code base to audit
- Hot-plug device enumeration creates race conditions

### 2. Apple N1 WiFi vs MediaTek MT7932
Entirely different WiFi stack:
- **N1 is Apple's first custom WiFi silicon** -- less public security research exists
- CentauriAlpha DriverKit driver vs MediaTek kernel extension -- different isolation model
- WiFi 7 (802.11be) support is new and adds MLO, 320 MHz channels, 4096-QAM
- N1 firmware is Apple-proprietary with no public firmware analysis tools (unlike some MediaTek chips)

### 3. Bluetooth via PCIe (not USB)
- PCIe-attached Bluetooth changes the transport attack model
- Shared N1 silicon means WiFi/BT firmware is unified -- a WiFi bug could impact BT and vice versa
- LE Audio is a new protocol with limited security auditing

### 4. Potential UWB Presence
- AOP Rose control channel suggests UWB hardware may be present
- If active, adds IEEE 802.15.4z ranging attack surface not present on Neo

---

## Priority Attack Surface Ranking

1. **Thunderbolt 4 / USB4** -- DMA, PCIe tunneling, hot-plug, XDomain (highest impact, physical access required)
2. **WiFi N1 (CentauriAlpha)** -- Remote, no physical access needed, new silicon, WiFi 7 protocol stack
3. **Bluetooth N1 (PCIe)** -- Proximity-based, LE Audio new surface, shared firmware with WiFi
4. **NFC (Stockholm)** -- Close proximity, NDEF/tag parsing, Express Transit
5. **Touch ID (Mesa/SEP)** -- Biometric bypass, SPI bus, SEP isolation boundary
6. **USB-C Power Delivery** -- Malicious charger/cable, HPM protocol negotiation
7. **Display/HDMI** -- EDID parsing, HDCP, malicious monitor
8. **Audio (CS42L84)** -- I2C codec, headphone jack signals
9. **Sensors (BMI284/ALS)** -- Side-channel only, low direct impact

---

## Raw Data References

### USB Controller Classes
```
AppleT8142USBXHCI (com.apple.driver.usb.AppleSynopsysUSB40XHCI)
```

### Thunderbolt Stack
```
AppleThunderboltHALType7 -> AppleThunderboltNHIType7 -> IOThunderboltControllerType7
IOThunderboltSwitchType7, IOThunderboltLocalNode, AppleThunderboltIPService
```

### WiFi Stack
```
CentauriAlpha (com.apple.driver.AppleCentauriAlpha) - IOUserService/DriverKit
PCI Match: 0x1902106b
IO80211 Family 12.0, core80211 324.10.260
```

### Bluetooth Stack
```
AppleBluetoothModule (com.apple.driver.AppleBluetoothModule)
N1 chipset, PCIe transport
```

### NFC Stack
```
AppleStockholmSPMI -> AppleStockholmControl -> AppleStockholmControlConfig
nfcd daemon, stockholm-spmi-data-socket
```

### Biometric Stack
```
AppleBiometricSensor -> AppleMesa -> AppleMesaShim + AppleMesaSEPDriver
Mesa V3, SensorID 13142, FDR3 calibration
```
