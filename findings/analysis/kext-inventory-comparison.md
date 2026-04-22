# Kernel Extension Inventory Comparison: Neo (A18 Pro) vs Air (M5)

**Date:** 2026-04-22
**Neo snapshot:** `artifacts/snapshots/neo-sip-on-20260422/kmutil-showloaded.txt`
**Air snapshot:** `artifacts/snapshot-Davids-MacBook-Air-20260422T075452Z/kmutil-showloaded.txt`

**Summary:** Neo loaded 249 kexts, Air loaded 258 kexts. All shared kexts have identical versions (kernel 25.4.0). Zero version mismatches. The differences are entirely platform-specific drivers tied to SoC identity, display pipeline, audio codec, PCIe topology, and Thunderbolt/USB subsystems.

---

## A. Kexts on Neo (A18 Pro) but NOT on Air (30 kexts)

### SoC / Platform Identity (T8140 = A18 Pro)

| Bundle ID | Version | Purpose |
|-----------|---------|---------|
| `com.apple.driver.AppleT8140` | 1 | A18 Pro top-level SoC driver |
| `com.apple.driver.AppleT8140ANEHAL` | 9.511.3 | A18 Pro Neural Engine HAL |
| `com.apple.driver.AppleT8140CLPC` | 1 | A18 Pro cluster power controller |
| `com.apple.driver.AppleT8140MCC` | 1 | A18 Pro memory controller |
| `com.apple.driver.AppleT8140PCIe` | 1 | A18 Pro PCIe controller |
| `com.apple.driver.AppleT8140PMGR` | 1 | A18 Pro power manager |
| `com.apple.driver.AppleT8030SOCTuner` | 1 | SoC performance tuner (T8030-lineage) |
| `com.apple.driver.AppleT8130TypeCPhy` | 1 | A18 Pro USB-C PHY layer |
| `com.apple.driver.ApplePPMCPMS` | 3.0 | Platform power management (PMS variant) |

### GPU

| Bundle ID | Version | Purpose |
|-----------|---------|---------|
| `com.apple.AGXG17P` | 350.38 | A18 Pro GPU driver (G17P = "Pro" GPU) |
| `com.apple.AGXFirmwareKextG17PRTBuddy` | 1 | A18 Pro GPU firmware loader |

### Display Pipeline

| Bundle ID | Version | Purpose |
|-----------|---------|---------|
| `com.apple.driver.AppleMobileDispH17P-DCP` | 140.0 | A18 Pro display controller processor |
| `com.apple.driver.EXDisplayPipeH17P` | 1.0.0 | A18 Pro external display pipe |
| `com.apple.EXBrightKext` | 1.0.0 | Brightness control (external display variant) |
| `com.apple.driver.AppleSunrise` | 1 | Display-related "Sunrise" controller |

### Audio

| Bundle ID | Version | Purpose |
|-----------|---------|---------|
| `com.apple.driver.AppleCS42L83Audio` | 940.17 | Cirrus Logic CS42L83 headphone codec |
| `com.apple.driver.AppleMAX98360Amp` | 940.17 | Maxim MAX98360 speaker amplifier |
| `com.apple.driver.AppleUSBAudio` | 841.2 | USB Audio class driver |
| `com.apple.iokit.IOAudioFamily` | 740.1 | Legacy IOAudio framework |
| `com.apple.driver.AudioDMACLLTEscalationDetector-Stub` | 540.26 | Audio DMA escalation detector (stub) |
| `com.apple.driver.AudioDMAController-T8140` | 540.26 | T8140-specific audio DMA controller |

### Sensors / Peripherals

| Bundle ID | Version | Purpose |
|-----------|---------|---------|
| `com.apple.driver.AppleEmbeddedLightSensor` | 1.0.0d1 | Ambient light sensor driver |
| `com.apple.driver.AppleDockConnect` | 1 | Dock connector interface |
| `com.apple.driver.AppleRSMDevice` | 1 | Remote System Management device |

### Low-level Bus / Misc

| Bundle ID | Version | Purpose |
|-----------|---------|---------|
| `com.apple.driver.AppleS5L8960XNCO` | 1 | Numerically controlled oscillator |
| `com.apple.driver.AppleS8000DWI` | 1.0.0d1 | DWI bus (power rail communication) |
| `com.apple.driver.XSPMI` | 1.0 | Extended SPMI bus controller |
| `com.apple.driver.AppleUSBMassStorageInterfaceNub` | 562 | USB mass storage interface nub |
| `com.apple.driver.usb.cdc` | 5.0.0 | USB CDC (serial/modem) class driver |
| `com.apple.iokit.SCSITaskUserClient` | 545.100.10 | SCSI task user client |

---

## B. Kexts on Air (M5) but NOT on Neo (39 kexts)

### SoC / Platform Identity (T8142 = M5)

| Bundle ID | Version | Purpose |
|-----------|---------|---------|
| `com.apple.driver.AppleT8142` | 1 | M5 top-level SoC driver |
| `com.apple.driver.AppleT8142ANEHAL` | 9.511.3 | M5 Neural Engine HAL |
| `com.apple.driver.AppleT8142CLPC` | 1 | M5 cluster power controller |
| `com.apple.driver.AppleT8142MCC` | 1 | M5 memory controller |
| `com.apple.driver.AppleT8142PCIe` | 1 | M5 PCIe controller |
| `com.apple.driver.AppleT8142PCIeC` | 1 | M5 PCIe controller (secondary/companion) |
| `com.apple.driver.AppleT8142PMGR` | 1 | M5 power manager |
| `com.apple.driver.AppleT8142SOCTuner` | 1 | M5 SoC performance tuner |
| `com.apple.driver.AppleT8132TypeCPhy` | 1 | M5 USB-C PHY layer |
| `com.apple.driver.ApplePassthroughPPM` | 3.0 | Passthrough platform power management |

### GPU

| Bundle ID | Version | Purpose |
|-----------|---------|---------|
| `com.apple.AGXG17G` | 350.38 | M5 GPU driver (G17G = non-Pro GPU) |
| `com.apple.AGXFirmwareKextG17GRTBuddy` | 1 | M5 GPU firmware loader |

### Display Pipeline

| Bundle ID | Version | Purpose |
|-----------|---------|---------|
| `com.apple.driver.AppleMobileDispH17G-DCP` | 140.0 | M5 display controller processor |
| `com.apple.driver.AppleDPTX` | 1.0.0 | DisplayPort TX controller |
| `com.apple.driver.AppleDPDisplayTCON` | 1 | DisplayPort timing controller |
| `com.apple.EXBrightPILKext` | 1.0.0 | Brightness PIL (platform integration layer) |

### Thunderbolt (Air has Thunderbolt; Neo does NOT)

| Bundle ID | Version | Purpose |
|-----------|---------|---------|
| `com.apple.driver.AppleThunderboltNHI` | 7.2.81 | Thunderbolt native host interface |
| `com.apple.driver.AppleThunderboltDPAdapterFamily` | 8.5.1 | Thunderbolt DisplayPort adapter family |
| `com.apple.driver.AppleThunderboltDPInAdapter` | 8.5.1 | Thunderbolt DP input adapter |
| `com.apple.driver.AppleThunderboltPCIDownAdapter` | 4.1.1 | Thunderbolt PCIe downstream adapter |
| `com.apple.driver.AppleThunderboltUSBDownAdapter` | 1.0.4 | Thunderbolt USB downstream adapter |
| `com.apple.driver.AppleThunderboltIP` | 4.0.3 | Thunderbolt networking (IP over TB) |
| `com.apple.driver.AppleTypeCRetimer` | 1.0.0 | USB-C/TB retimer (signal integrity) |

### Audio

| Bundle ID | Version | Purpose |
|-----------|---------|---------|
| `com.apple.driver.AppleCS42L84Audio` | 940.17 | Cirrus Logic CS42L84 headphone codec |
| `com.apple.driver.AppleSN012776Amp` | 940.17 | SN012776 speaker amplifier |
| `com.apple.driver.AudioDMACLLTEscalationDetector-T8142` | 540.26 | Audio DMA escalation detector (T8142-specific) |
| `com.apple.driver.AudioDMAController-T8142` | 540.26 | T8142-specific audio DMA controller |

### USB / PCIe

| Bundle ID | Version | Purpose |
|-----------|---------|---------|
| `com.apple.driver.usb.AppleSynopsysUSB40XHCI` | 1 | USB4/USB 40Gbps XHCI controller |
| `com.apple.driver.AppleUSBDeviceNCM` | 5.0.0 | USB NCM networking |
| `com.apple.driver.AppleT6020PCIeCPIODMA` | 1 | PCIe cache-coherent PIO DMA |

### Wireless / Connectivity

| Bundle ID | Version | Purpose |
|-----------|---------|---------|
| `com.apple.driver.AppleBluetoothModule` | 1 | Bluetooth module driver |
| `com.apple.driver.AppleMultiFunctionManager` | 1 | Multi-function device manager (WiFi/BT combo) |
| `com.apple.driver.AppleCentauriManager` | 1.0.0d1 | "Centauri" wireless manager (likely WiFi 7) |

### Sensors / Peripherals

| Bundle ID | Version | Purpose |
|-----------|---------|---------|
| `com.apple.driver.AppleALSColorSensor` | 1.0.0d1 | Ambient light + color sensor |
| `com.apple.driver.AppleActuatorDriver` | 9440.9 | Haptic actuator (Force Touch trackpad) |
| `com.apple.driver.ApplePMUFirmwareDriver` | 1.0.0 | PMU firmware update driver |
| `com.apple.driver.AppleAOP2` | 1.0 | Always-On Processor v2 driver |

### Low-level / Misc

| Bundle ID | Version | Purpose |
|-----------|---------|---------|
| `com.apple.driver.AppleA7IOP-MXWrap-v1` | 1.0.2 | A7 IOP mailbox wrapper v1 |
| `com.apple.AppleEmbeddedSimpleSPINORFlasher` | 1 | SPI NOR flash programmer |

---

## C. Kexts with Different Versions

**None.** All 219 shared kexts have identical versions across both platforms. This is consistent with both machines running the same macOS 26.4 build.

---

## D. Security-Relevant Analysis

### Security kexts present on BOTH platforms (identical versions)

| Kext | Version | Role |
|------|---------|------|
| `com.apple.driver.AppleMobileFileIntegrity` (AMFI) | 1.0.5 | Code signing enforcement |
| `com.apple.security.sandbox` | 300.0 | Sandbox policy enforcement |
| `com.apple.security.AppleImage4` | 7.0.0 | Secure boot chain validation |
| `com.apple.kext.CoreTrust` | 1 | Code trust evaluation |
| `com.apple.kec.corecrypto` | 26.0 | Kernel crypto primitives |
| `com.apple.driver.AppleSEPManager` | 1.0.1 | Secure Enclave management |
| `com.apple.driver.AppleSEPKeyStore` | 2 | SEP key storage |
| `com.apple.driver.AppleSEPHDCPManager` | 1.0.1 | SEP HDCP key management |
| `com.apple.driver.IODARTFamily` | 1 | Device Address Resolution Table (IOMMU) |
| `com.apple.driver.AppleCredentialManager` | 1.0 | Credential management |
| `com.apple.driver.AppleLockdownMode` | 1 | Lockdown Mode enforcement |
| `com.apple.iokit.EndpointSecurity` | 1 | Endpoint Security framework |
| `com.apple.security.quarantine` | 4 | File quarantine |
| `com.apple.security.BootPolicy` | 1 | Boot policy enforcement |
| `com.apple.AppleSystemPolicy` | 2.0.0 | System policy (Gatekeeper) |
| `com.apple.driver.FairPlayIOKit` | 72.14.0 | DRM / FairPlay |
| `com.apple.iokit.IOCryptoAcceleratorFamily` | 1.0.1 | Hardware crypto accelerator |

### Security-relevant differences

1. **DART (IOMMU):** Both platforms load `IODARTFamily` and `AppleT8110DART` at the same versions. The IOMMU enforcement layer is consistent.

2. **Thunderbolt attack surface (Air only):** The Air loads 6 Thunderbolt-specific kexts that the Neo lacks entirely. Thunderbolt is a high-privilege DMA-capable bus. This represents a **significant additional attack surface** on the Air that does not exist on the Neo:
   - `AppleThunderboltNHI` -- native host interface, direct PCIe/DMA path
   - `AppleThunderboltPCIDownAdapter` -- PCIe tunneling
   - `AppleThunderboltUSBDownAdapter` -- USB tunneling
   - `AppleThunderboltIP` -- network stack over Thunderbolt
   - `AppleThunderboltDPAdapterFamily` + `DPInAdapter` -- display tunneling

3. **USB4 controller (Air only):** `AppleSynopsysUSB40XHCI` indicates the Air has a USB4/40Gbps controller not present on Neo. USB4 shares the Thunderbolt protocol, extending the DMA-capable attack surface.

4. **Wireless stack (Air only):** `AppleCentauriManager` and `AppleBluetoothModule` suggest the Air has a different (newer?) wireless chipset with its own kernel-level management kext. Different WiFi/BT firmware = different attack surface.

5. **GPU driver divergence:** Neo runs `AGXG17P` (Pro variant), Air runs `AGXG17G` (standard variant). Same driver version (350.38) but different GPU configurations. GPU drivers are historically a rich source of kernel vulnerabilities -- any bug in one variant may not exist in the other.

6. **PCIe topology:** Air has `AppleT8142PCIeC` (secondary PCIe controller) that Neo lacks. More PCIe endpoints = more DART mappings to audit.

---

## E. Key Takeaways

1. **The Air has a strictly larger kernel attack surface** than the Neo (258 vs 249 kexts), driven primarily by Thunderbolt and USB4 support.

2. **All security enforcement kexts are identical** across platforms -- AMFI, sandbox, DART, SEP, CoreTrust, corecrypto, Lockdown Mode. The security *policy* layer is the same; differences are in the *hardware interface* layer.

3. **Thunderbolt is the critical delta.** The 6 Thunderbolt kexts on Air represent kernel code that handles DMA-capable external devices. If M-series MTE/PAC defenses have gaps (per neo2 research thesis), Thunderbolt DMA is one of the most direct paths to test them on Air.

4. **SoC identity:** Neo = T8140 (A18 Pro), Air = T8142 (M5). Despite different SoC families (A-series vs M-series), they share the same kernel version, security stack versions, and many common drivers. The T8142 appears to be a derivative with additional I/O (Thunderbolt, USB4).

5. **No version skew** means both platforms are running the exact same macOS build. Any behavioral differences are due to hardware capability, not software divergence.
