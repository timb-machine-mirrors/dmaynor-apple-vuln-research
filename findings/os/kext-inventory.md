# Phase 2.1: Kernel Extension Inventory — MacBook Neo (A18 Pro / t8140)

**Date:** 2026-03-12
**Target:** MacBook Neo (Mac17,5), macOS 26 Tahoe, kernel 25.3.0

## Summary

| Category | Count |
|----------|-------|
| Loaded kexts (with kernel addresses) | 242 |
| KPI (kernel programming interfaces) | 7 |
| Total loaded (including KPIs) | 249 |
| On-disk kexts (/System/Library/Extensions/) | 748 |
| DriverKit extensions (/System/Library/DriverExtensions/) | 16 |
| Third-party kexts (/Library/Extensions/) | 2 |
| Apple system kexts (/Library/Apple/System/Library/Extensions/) | 2 |
| System extensions (systemextensionsctl) | 0 |

## Loaded Kext Inventory (by category)

### Kernel Programming Interfaces (KPIs)
All at version 25.3.0, UUID 8365D670:
- `com.apple.kpi.bsd` — BSD subsystem (201 refs)
- `com.apple.kpi.dsep` — DSEP (11 refs)
- `com.apple.kpi.iokit` — IOKit (237 refs)
- `com.apple.kpi.libkern` — libkern (240 refs — most referenced)
- `com.apple.kpi.mach` — Mach (221 refs)
- `com.apple.kpi.private` — Private (176 refs)
- `com.apple.kpi.unsupported` — Unsupported (149 refs)

### Kernel Extension Collections (kec)
- `com.apple.kec.corecrypto` (26.0) — 18 refs, 0x1eb80 bytes — core crypto, most depended-upon kec
- `com.apple.kec.AppleEncryptedArchive` (1)
- `com.apple.kec.Compression` (1.0)
- `com.apple.kec.InvalidateHmac` (1)
- `com.apple.kec.Libm` (1) — 6 refs
- `com.apple.kec.XrtHostedXnu` (1) — XR/visionOS support in XNU
- `com.apple.kec.pthread` (1)

### Security & Integrity
- `com.apple.kext.CoreTrust` (1) — code signing trust evaluation
- `com.apple.security.AppleImage4` (7.0.0) — Image4 manifest verification (boot chain)
- `com.apple.driver.AppleMobileFileIntegrity` (1.0.5) — AMFI, code signing enforcement
- `com.apple.security.sandbox` (300.0) — sandbox kernel extension
- `com.apple.security.quarantine` (4) — file quarantine
- `com.apple.AppleSystemPolicy` (2.0.0) — system policy (Gatekeeper backend)
- `com.apple.security.BootPolicy` (1) — boot policy enforcement
- `com.apple.iokit.EndpointSecurity` (1) — endpoint security framework
- `com.apple.driver.AppleLockdownMode` (1) — Lockdown Mode enforcement
- `com.apple.driver.AppleEpochManager` (1) — anti-rollback epoch tracking

### SoC Platform — T8140-Specific (loaded)
- `com.apple.driver.AppleT8140` (1) — SoC platform driver
- `com.apple.driver.AppleT8140ANEHAL` (9.300.3) — ANE hardware abstraction
- `com.apple.driver.AppleT8140CLPC` (1) — CPU/cluster power controller
- `com.apple.driver.AppleT8140MCC` (1) — memory controller
- `com.apple.driver.AppleT8140PCIe` (1) — PCIe controller
- `com.apple.driver.AppleT8140PMGR` (1) — power manager
- `com.apple.driver.AppleEverestErrorHandler` (1) — CPU error handler (Everest = A18 P-core)
- `com.apple.driver.AudioDMAController-T8140` (530.10) — audio DMA
- `com.apple.driver.AppleT8030SOCTuner` (1) — SoC tuning

### T8140-Specific on disk (not loaded — for T8142 variant)
- `AppleT8142.kext` — T8142 SoC (likely A18 non-Pro)
- `AppleT8142ANEHAL.kext` — T8142 ANE
- `AppleT8142CLPC.kext` / `AppleT8142CLPCServer.kext`
- `AppleT8142MCC.kext`, `AppleT8142PCIe.kext`, `AppleT8142PCIeC.kext`
- `AppleT8142PMGR.kext`, `AppleT8142SOCTuner.kext`
- `AudioDMAController_T8142.kext`
- `AudioDMACLLTEscalationDetector_T8142_macOS.kext`

### GPU (G17P = A18 Pro GPU)
- `com.apple.AGXG17P` (345.20.4) — 0x1741a bytes — GPU driver
- `com.apple.AGXFirmwareKextRTBuddy64` (345.20.4) — GPU firmware loader
- `com.apple.AGXFirmwareKextG17PRTBuddy` (1) — G17P-specific firmware
- `com.apple.iokit.IOGPUFamily` (129.3.2) — GPU family framework
- `com.apple.iokit.IOGraphicsFamily` (599) — graphics framework

On disk: G17G (non-Pro), G17X (variant) also present.

### ANE (Neural Engine)
- `com.apple.driver.AppleH16ANEInterface` (9.300.0) — 0x463df bytes (283KB) — **largest ANE kext**
- `com.apple.driver.AppleT8140ANEHAL` (9.300.3) — HAL layer

On disk: `AppleH11ANEInterface.kext`, `AppleT8132ANEHAL.kext`, `AppleT6030ANEHAL.kext` etc.

### Camera / ISP
- `com.apple.driver.AppleH16CameraInterface` (5.311) — 0x26500 bytes (153KB)

### Display / DCP
- `com.apple.driver.AppleDCP` (1) — Display Coprocessor
- `com.apple.iokit.IOMobileGraphicsFamily` (343.0.0) — mobile graphics (shared with iOS)
- `com.apple.iokit.IOMobileGraphicsFamily-DCP` (343.0.0) — DCP variant
- `com.apple.driver.AppleMobileDispH17P-DCP` (140.0) — H17P display pipe
- `com.apple.driver.EXDisplayPipeH17P` (1.0.0) — Exclave display pipe
- `com.apple.driver.AppleDisplayCrossbar` (1.0.0) — display crossbar routing
- `com.apple.iokit.IODisplayPortFamily` (1.0.0)
- `com.apple.driver.DCPAVFamilyProxy` (1)
- `com.apple.driver.DCPDPFamilyProxy` (1)
- `com.apple.driver.AppleDCPDPTXProxy` (1.0.0)
- `com.apple.driver.AppleM2ScalerCSCDriver` (265.0.0) — image scaler

### Video Encode/Decode
- `com.apple.driver.AppleAVE2` (905.29.1) — video encoder, **0xd4c6c bytes (873KB) — largest loaded kext**
- `com.apple.driver.AppleAVD` (908) — video decoder, 0xb8389 bytes (737KB)
- `com.apple.driver.AppleProResHW` (526.5) — ProRes hardware codec
- `com.apple.driver.AppleJPEGDriver` (7.7.2) — JPEG hardware codec

### SEP (Secure Enclave)
- `com.apple.driver.AppleSEPManager` (1.0.1) — 0xd67c bytes — SEP management
- `com.apple.driver.AppleSEPKeyStore` (2) — key storage via SEP
- `com.apple.driver.AppleSEPHDCPManager` (1.0.1) — HDCP via SEP
- `com.apple.driver.AppleCredentialManager` (1.0) — credential management
- `com.apple.iokit.AppleSEPGenericTransfer` (1) — generic SEP transfer
- `com.apple.driver.ExclaveSEPManagerProxy` (1) — Exclave-SEP bridge
- `com.apple.driver.SEPHibernation` (1) — SEP hibernate support
- `com.apple.driver.AppleMesaSEPDriver` (100.99) — biometric (Touch ID) SEP

### Exclave Framework (new isolation model)
- `com.apple.ExclaveKextClient` (1.0.0) — Exclave client interface
- `com.apple.driver.ExclavesAudioKext` (300.59) — Exclave audio, 5 refs
- `com.apple.driver.ExclaveSEPManagerProxy` (1) — Exclave-SEP proxy
- `com.apple.driver.AudioSharedDARTMapperProxy` (300.59) — shared DART for Exclave audio
- `com.apple.EXBrightCalibrationConsumer` (1.0.0) — brightness calibration
- `com.apple.EXBrightKext` (1.0.0) — brightness control
- `com.apple.driver.EXDisplayPipeH17P` (1.0.0) — display pipe
- `com.apple.driver.IISAudioIsolatedStreamECProxy` (520.2) — isolated audio stream

### Coprocessor Framework (RTBuddy / A7IOP)
- `com.apple.driver.RTBuddy` (1.0.0) — 18 refs — RTKit coprocessor framework
- `com.apple.driver.SecureRTBuddyProxy` (1.0.0) — secure RTKit proxy
- `com.apple.driver.IOSlaveProcessor` (1) — 25 refs — slave processor management
- `com.apple.driver.AppleA7IOP` (1.0.2) — A7 IOP framework, 11 refs
- `com.apple.driver.AppleA7IOP-ASCWrap-v6` (1.0.2) — ASC wrap v6

### Audio
- `com.apple.driver.AppleEmbeddedAudio` (930.11)
- `com.apple.driver.AppleCSEmbeddedAudio` (930.11) — Cirrus Logic audio
- `com.apple.driver.AppleCS42L83Audio` (930.11) — CS42L83 codec
- `com.apple.driver.AppleMAX98360Amp` (930.11) — MAX98360 amplifier
- `com.apple.driver.AOPAudio2` (300.4) — AOP audio
- `com.apple.driver.AppleEmbeddedAudioLibs` (500.4)
- `com.apple.driver.AppleAudioClockLibs` (500.4)
- `com.apple.iokit.IOPAudioDriverFamily` (300.4)
- `com.apple.driver.AudioDMAFamily` (530.10)
- `com.apple.driver.AudioDMAController-T8140` (530.10) — T8140 DMA
- `com.apple.driver.DMAChannelProxy` (530.10)
- `com.apple.iokit.IOAudio2Family` (1.0) / `com.apple.iokit.IOAudioFamily` (700.2)
- `com.apple.iokit.AppleARMIISAudio` (520.2) — I2S audio

### USB
- `com.apple.iokit.IOUSBHostFamily` (1.2) — 16 refs — USB host framework
- `com.apple.driver.usb.AppleUSBXHCI` (1.2) — XHCI controller
- `com.apple.driver.usb.AppleSynopsysUSBXHCI` (1) — Synopsys IP USB3
- `com.apple.driver.AppleUSBXDCI` (1.0) / `AppleUSBXDCIARM` (1.0) — USB device controller
- `com.apple.iokit.IOUSBDeviceFamily` (2.0.0)
- `com.apple.driver.usb.AppleUSBHub` (1.2)
- `com.apple.driver.usb.AppleUSBHostCompositeDevice` (1.2)
- `com.apple.driver.AppleEmbeddedUSBHost` (1)
- `com.apple.driver.usb.AppleUSBHostPacketFilter` (1.0)
- `com.apple.driver.usb.AppleUSBUserHCI` (1)
- `com.apple.driver.AppleUSBAudio` (830.32)
- `com.apple.driver.usb.AppleUSBCommon` (1.0)
- `com.apple.iokit.IOUSBMassStorageDriver` (272.80.3)
- `com.apple.driver.AppleUSBMassStorageInterfaceNub` (557)
- `com.apple.driver.AppleUSBTDM` (557)
- `com.apple.driver.usb.cdc` (5.0.0) / `com.apple.driver.usb.networking` (5.0.0)

### Thunderbolt / Type-C
- `com.apple.iokit.IOThunderboltFamily` (9.3.3) — 0x85bd4 bytes (549KB) — 2nd largest kext
- `com.apple.driver.AppleTypeCPhy` (1) — Type-C physical layer
- `com.apple.driver.AppleT8130TypeCPhy` (1) — T8130 Type-C (reused on T8140)
- `com.apple.driver.AppleHPM` (3.4.4) — HPM power delivery
- `com.apple.driver.AppleUVDM` (1.0.0) / `AppleUVDMDriver` (1.0.0) — USB VDMA
- `com.apple.driver.AppleAuthCP` (1.0.0) — authentication for accessories

### Storage
- `com.apple.filesystems.apfs` (2632.80.1) — 0x55bec bytes (351KB), APFS
- `com.apple.iokit.IONVMeFamily` (2.1.0) — NVMe
- `com.apple.iokit.IOStorageFamily` (2.1)
- `com.apple.driver.AppleNANDConfigAccess` (1.0.0)
- `com.apple.driver.AppleEffaceableStorage` (1.0)
- `com.apple.driver.AppleFDEKeyStore` (28.30) — FileVault
- `com.apple.filesystems.hfs.kext` (704.60.4), `hfs.encodings.kext` (1)
- `com.apple.filesystems.lifs` (1) — Log-structured Integrated File System (new)
- `com.apple.filesystems.nfs` (1), `com.apple.filesystems.autofs` (3.0), `com.apple.filesystems.tmpfs` (1)

### Networking
- `com.apple.iokit.IONetworkingFamily` (3.4)
- `com.apple.iokit.IOSkywalkFamily` (1.0) — Skywalk networking stack
- `com.apple.driver.mDNSOffloadUserClient` (1.0.1b8) — mDNS offload
- `com.apple.driver.AppleIPAppender` (1.0)
- `com.apple.iokit.IOUserEthernet` (1.0.1)
- `com.apple.nke.ppp` (1.9) / `com.apple.nke.l2tp` (1.9) — VPN

### Bluetooth
- `com.apple.iokit.IOBluetoothFamily` (9.0.0) — Bluetooth framework

### HID / Input
- `com.apple.iokit.IOHIDFamily` (2.0.0) — 27 refs — HID framework
- `com.apple.driver.AppleHIDKeyboard` (9410.2)
- `com.apple.driver.AppleHIDTransport` (9420.1) — transport layer
- `com.apple.driver.AppleHIDTransportFIFO` (9420.1) — FIFO transport
- `com.apple.driver.AppleHIDTransportSCMCommon` (9420.1)
- `com.apple.driver.AppleInputDeviceSupport` (9420.1)
- `com.apple.driver.AppleMultitouchDriver` (9430.5) — trackpad
- `com.apple.driver.AppleTopCaseHIDEventDriver` (9430.1) — top case
- `com.apple.driver.AppleM68Buttons` (1.0.0d1) — power button
- `com.apple.driver.AppleSyntheticGameController` (13.3.1)

### Biometrics (Touch ID)
- `com.apple.driver.AppleBiometricSensor` (2) — biometric sensor
- `com.apple.iokit.IOBiometricFamily` (1) — biometric framework
- `com.apple.driver.AppleBiometricServices` (1) — biometric services
- `com.apple.driver.AppleMesaSEPDriver` (100.99) — Touch ID via SEP

### Power Management
- `com.apple.driver.AppleSMC` (3.1.9) — System Management Controller, 13 refs
- `com.apple.driver.AppleARMPMU` (1.0) — ARM PMU
- `com.apple.driver.AppleDialogPMU` (1.0.1) — Dialog Semiconductor PMU
- `com.apple.driver.AppleSPMIPMU` (1.0.1) — SPMI PMU
- `com.apple.driver.ApplePMGR` (1) — power manager, 5 refs
- `com.apple.driver.ApplePPMCPMS` (3.0) — performance/power management
- `com.apple.driver.AppleSmartBatteryManager` (161.0.0)
- `com.apple.driver.AppleBTM` (1.0.1) — battery thermal management
- `com.apple.driver.AppleCallbackPowerSource` (1)
- `com.apple.driver.IOHIDPowerSource` (1)

### DRM / Content Protection
- `com.apple.driver.FairPlayIOKit` (72.14.0) — FairPlay DRM, 0x3eb50 bytes (257KB)
- `com.apple.iokit.IOHDCPFamily` (1.0.0) — HDCP
- `com.apple.IOTextEncryptionFamily` (1.0.0) — text encryption

### DMA / IOMMU
- `com.apple.driver.IODARTFamily` (1) — DART (IOMMU) framework
- `com.apple.driver.AppleT8110DART` (1) — T8110 DART implementation (reused on T8140)
- `com.apple.driver.AppleSART` (1) — SART (System Address Region Table)
- `com.apple.driver.ApplePIODMA` (1) — programmed I/O DMA

### Platform / Bus
- `com.apple.driver.AppleARMPlatform` (1.0.2) — 105 refs — ARM platform, most depended-upon
- `com.apple.iokit.IOPCIFamily` (2.9) — PCI framework, 11 refs
- `com.apple.driver.AppleEmbeddedPCIE` (1) — embedded PCIe
- `com.apple.driver.AppleSPMI` (1.0.1) — SPMI bus
- `com.apple.driver.AppleS5L8940XI2C` (1.0.0d2) — I2C bus
- `com.apple.driver.AppleSPIMC` (1) — SPI bus
- `com.apple.driver.AppleQSPIMC` (1) — quad-SPI
- `com.apple.driver.AppleDockChannel` (1) — dock channel interface
- `com.apple.driver.AppleDockConnect` (1)
- `com.apple.driver.AppleGPIOICController` (1.0.2) — GPIO controller
- `com.apple.driver.AppleS8000AES` (1) — AES hardware acceleration
- `com.apple.driver.AppleS8000DWI` (1.0.0d1) — DWI bus
- `com.apple.driver.AppleS5L8920XPWM` (1.0.0d1) — PWM
- `com.apple.driver.AppleS5L8960XNCO` (1) — NCO
- `com.apple.driver.AppleIISController` (500.2) — I2S controller, 6 refs

### Miscellaneous
- `com.apple.iokit.IOAccessoryManager` (1.0.0) — 18 refs — accessory framework
- `com.apple.iokit.IOAVFamily` (1.0.0) — AV framework, 10 refs
- `com.apple.iokit.IOAVBFamily` (1400.10) — AVB (Audio Video Bridging)
- `com.apple.iokit.IOCECFamily` (1) — CEC (HDMI control)
- `com.apple.driver.AppleStockholmControl` (1.0.0) — NFC/SE controller (Stockholm = JCOP SE)
- `com.apple.driver.AppleProcessorTrace` (1.0.0) — processor trace
- `com.apple.driver.AppleSmartIO2` (1) — Smart IO
- `com.apple.driver.AppleSSE` (1.0) — storage security engine
- `com.apple.driver.AppleSPU` (1) — signal processing unit, 5 refs
- `com.apple.driver.AppleSecureRepair` (1.0.0)
- `com.apple.driver.AppleFirmwareKit` (1) / `AppleFirmwareUpdateKext` (1)
- `com.apple.iokit.IOTimeSyncFamily` (1420.2) / `com.apple.plugin.IOgPTPPlugin` (1420.2) — PTP time sync
- `com.apple.driver.AppleSerialShim` (1) — serial shim
- `com.apple.driver.AppleSamsungSerial` (1.0.0d1) — Samsung serial IP
- `com.apple.driver.AppleOnboardSerial` (1.0)
- `com.apple.iokit.IOSerialFamily` (11)
- `com.apple.driver.AppleEmbeddedLightSensor` (1.0.0d1) — ambient light sensor
- `com.apple.driver.AppleEmbeddedTempSensor` (1.0.0) — temperature sensors
- `com.apple.driver.AppleARMWatchdogTimer` (1) — watchdog
- `com.apple.driver.ApplePTD` (1.0.0)
- `com.apple.driver.CoreKDL` (1) — kernel debug logging
- `com.apple.driver.AppleEventLogHandler` (1)
- `com.apple.driver.AppleDiagnosticDataAccessReadOnly` (1.0.0)
- `com.apple.driver.AppleMobileApNonce` (1) — ApNonce (anti-replay)
- `com.apple.driver.AppleTrustedAccessory` (1) — MFi accessory authentication
- `com.apple.driver.AppleRSMChannel` (1) / `AppleRSMDevice` (1) — RSM
- `com.apple.iokit.IORSMFamily` (1) — RSM family
- `com.apple.driver.AppleXsanScheme` (3) — Xsan partition scheme
- `com.apple.BootCache` (40) — boot cache
- `com.apple.driver.AppleFileSystemDriver` (3.0.1)
- `com.apple.kext.AppleMatch` (1.0.0d1)
- `com.apple.kext.triggers` (1.0)
- `com.apple.driver.AppleBSDKextStarter` (3)
- `com.apple.iokit.IOKitRegistryCompatibility` (1)
- `com.apple.driver.DiskImages` (493.0.0) and variants
- `com.apple.driver.driverkit.serial` (6.0.0)
- `com.apple.driver.AppleInterruptControllerV3` (1.0.0d1)
- `com.apple.driver.AppleT6020PCIePIODMA` (1) — PIO DMA (reused from T6020)

## DriverKit Extensions (Userspace Drivers)

16 DriverKit extensions in `/System/Library/DriverExtensions/`:

**Wireless (MediaTek Sunrise — unique to A18 Mac):**
- `com.apple.AppleSunriseWLAN.dext` — MediaTek MT7932 WiFi (DriverKit, userspace)
- `com.apple.AppleSunriseBluetooth.dext` — MediaTek MT7932 Bluetooth

**Broadcom WiFi (legacy, on disk but NOT active on this machine):**
- `com.apple.DriverKit-AppleBCMWLAN.dext`

**Other DriverKit extensions:**
- `AppleCentauriAlpha.dext`, `AppleCentauriBeta.dext`, `AppleCentauriControl.dext` — Centauri interface
- `com.apple.AppleUserHIDDrivers.dext` — HID
- `com.apple.DriverKit-Apple16X50PCI.dext` — serial
- `com.apple.DriverKit-AppleEthernetE1000.dext` — Intel E1000 Ethernet
- `com.apple.DriverKit-AppleEthernetIXGBE.dext` — Intel 10GbE
- `com.apple.DriverKit-AppleEthernetIXL.dext` — Intel XL710
- `com.apple.DriverKit-AppleEthernetMLX5.dext` — Mellanox ConnectX
- `com.apple.DriverKit-AppleUSBCHCOM.dext` — USB serial
- `com.apple.DriverKit-AppleUSBFTDI.dext` — FTDI USB serial
- `com.apple.DriverKit-AppleUSBPLCOM.dext` — Prolific USB serial
- `com.apple.DriverKit-AppleUSBSLCOM.dext` — Silicon Labs USB serial
- `com.apple.DriverKit-AppleUSBSerial.dext`
- `com.apple.DriverKit-IOUserDockChannelSerial.dext`
- `com.apple.DriverKit-UVCUserService.dext` — UVC camera
- `IOUserBluetoothSerialDriver.dext`
- `XboxGamepad.dext` — Xbox controller support

## Third-Party Kexts

**/Library/Extensions/ (2):**
- `HighPointIOP.kext` — HighPoint RAID IOP driver
- `HighPointRR.kext` — HighPoint RocketRAID driver

**/Library/Apple/System/Library/Extensions/ (2):**
- `AppleKextExcludeList.kext` — kext exclusion list
- `AppleMobileDevice.kext` — mobile device support

## Largest Loaded Kexts (by size)

| Kext | Size | Notes |
|------|------|-------|
| AppleAVE2 (video encoder) | 873KB | Largest, complex media codec |
| AppleAVD (video decoder) | 737KB | Second largest |
| IOThunderboltFamily | 549KB | Thunderbolt stack |
| APFS | 351KB | Filesystem |
| AppleH16ANEInterface | 283KB | ANE interface |
| FairPlayIOKit | 257KB | DRM |
| AppleM2ScalerCSCDriver | 562KB | Image scaler |
| AppleH16CameraInterface | 153KB | Camera |
| corecrypto | 126KB | Crypto |
| AGXG17P (GPU) | 95KB | GPU driver |

## Security-Relevant Observations

### 1. MediaTek Sunrise WiFi/BT in DriverKit
The `AppleSunriseWLAN.dext` and `AppleSunriseBluetooth.dext` are **userspace DriverKit drivers** for the MediaTek MT7932. This is architecturally more secure than in-kernel Broadcom drivers (which historically had numerous kernel-level vulns). However:
- Broadcom kexts are still on disk (`AppleBCMWLANCore.kext`, `AppleBCMWLANCoreMac.kext`, firmware hashstores) — these are inactive but present
- The MediaTek DriverKit driver is less battle-tested than Broadcom
- DriverKit provides privilege separation but the driver still has DMA access via DART

### 2. Exclave Framework is Pervasive
8 loaded Exclave-related kexts indicate the Exclave isolation model is actively used for:
- Audio pipeline (ExclavesAudioKext, AudioSharedDARTMapperProxy, IISAudioIsolatedStreamECProxy)
- Display (EXDisplayPipeH17P, EXBrightKext, EXBrightCalibrationConsumer)
- SEP proxy (ExclaveSEPManagerProxy)
- Generic client (ExclaveKextClient)

### 3. IOMobileGraphicsFamily Present
`IOMobileGraphicsFamily` (343.0.0) and its DCP variant are loaded — this is the **iOS/iPadOS graphics stack** running on macOS. This shared codebase means iOS GPU vulns may apply.

### 4. Video Codecs are Huge Attack Surface
AppleAVE2 (873KB) and AppleAVD (737KB) are the largest loaded kexts. These parse complex media formats in the kernel. The `AppleJPEGDriver` and `AppleProResHW` add to this surface.

### 5. 105 References to AppleARMPlatform
The `AppleARMPlatform` kext has 105 downstream dependencies. A vulnerability here would be extremely high-impact.

### 6. T8110-era Code Reused
`AppleT8110DART` (IOMMU) and `AppleT8130TypeCPhy` (Type-C) are T8110/T8130 kexts loaded on T8140. This means DART vulnerabilities from the A16/M2 family may carry forward.

### 7. XrtHostedXnu Present
`com.apple.kec.XrtHostedXnu` suggests visionOS (XR) hosting support compiled into this kernel. Potential cross-device code path.

### 8. lifs Filesystem
`com.apple.filesystems.lifs` (1) — "Log-structured Integrated File System" is a new filesystem. Minimal version number suggests early development.

### 9. No Third-Party System Extensions Active
`systemextensionsctl` shows 0 extensions. The HighPoint RAID kexts in /Library/Extensions/ are likely legacy and probably not loaded.

## A18-Unique and Generation-Specific Analysis

### CPU Microarchitecture — Everest (A18 P-cores)
The loaded error handler is `AppleEverestErrorHandler` — **Everest is the A18 P-core codename**. All known Apple CPU error handlers on disk:

| Kext | CPU Core | Chip(s) |
|------|----------|---------|
| AppleCycloneErrorHandler | Cyclone | A7 |
| AppleTwisterErrorHandler | Twister | A9 |
| AppleVortexErrorHandler | Vortex | A12 |
| AppleLightningErrorHandler | Lightning | A13 |
| AppleAvalancheErrorHandler | Avalanche | A15/M2 |
| AppleFireStormErrorHandler | Firestorm | A14/M1 |
| **AppleEverestErrorHandler** | **Everest** | **A18/A18 Pro** |

### T8140-Specific Kexts (loaded on this machine)
These 14 kexts are specific to the A18 Pro or its immediate generation:

| Kext | Category | Notes |
|------|----------|-------|
| AppleT8140 | SoC platform | A18 Pro platform driver |
| AppleT8140ANEHAL | ANE | Neural Engine HAL |
| AppleT8140CLPC | Power | CPU/cluster power controller |
| AppleT8140MCC | Memory | Memory controller — **new vs T8132** |
| AppleT8140PCIe | Bus | PCIe controller |
| AppleT8140PMGR | Power | Power manager |
| AudioDMAController-T8140 | Audio | DMA controller |
| AppleEverestErrorHandler | CPU | P-core error handler |
| AGXG17P | GPU | A18 Pro GPU driver |
| AGXFirmwareKextG17PRTBuddy | GPU | GPU firmware |
| AppleH16ANEInterface | ANE | ANE interface (H16 generation) |
| AppleH16CameraInterface | Camera | ISP interface (H16 generation) |
| AppleMobileDispH17P-DCP | Display | H17P display pipe |
| EXDisplayPipeH17P | Display | Exclave display pipe |

### T8142 Kexts (on disk, not loaded — A18 non-Pro variant)
The T8142 has 10 kexts on disk including `CLPCServer` — suggesting a potential server/desktop variant:
- `AppleT8142CLPCServer.kext` — server CLPC (interesting: no T8140 server variant)
- `AppleT8142SOCTuner.kext` — has its own SOCTuner (T8140 uses T8030SOCTuner)

### Future Chip References Found on Disk
- `AppleT8310ANEHAL.kext` — T8310 likely = next-gen ANE (A19?)
- `AppleT8150PMGR.kext` — T8150 likely = next-gen power manager

### Novel Kexts (not present on older Apple Silicon generations)
These kexts represent new subsystems or architectures:

| Kext | Category | Significance |
|------|----------|-------------|
| **ExclaveKextClient** | Exclave | New coprocessor isolation framework |
| **ExclavesAudioKext** | Exclave | Audio in Exclave isolation |
| **ExclaveSEPManagerProxy** | Exclave | SEP-Exclave bridge |
| **EXBrightKext/Calibration/PIL** | Exclave | Brightness in Exclave |
| **EXDisplayPipeH17P** | Exclave | Display pipe in Exclave |
| **SharedDARTMapperProxy** | DMA | Shared IOMMU mapping |
| **IISAudioIsolatedStreamECProxy** | Audio | Isolated I2S audio stream |
| **AppleLockdownMode** | Security | Lockdown Mode kernel enforcement |
| **lifs** | Filesystem | Log-structured Integrated FS (v1) |
| **XrtHostedXnu** | XR | visionOS hosting in XNU |
| **AppleCentauriManager** | Interface | Centauri management |
| **AppleConvergedIPCOLYBTControl** | Wireless | Olympus BT control (converged) |
| **AppleConvergedPCI** | Bus | Converged PCI |
| **AppleOLYHAL/Mac** | Wireless | Olympus HAL (on disk, not loaded) |

### MediaTek Sunrise — Unique to A18 Mac
The `AppleSunriseWLAN.dext` and `AppleSunriseBluetooth.dext` are **exclusive to A18 Mac** — no other Mac has used MediaTek wireless. The kext-level architecture:
- `AppleSunrise.kext` (kernel, loaded) — Sunrise PCI-level driver (links to corecapture, AppleEmbeddedPCIE)
- `com.apple.AppleSunriseWLAN.dext` (DriverKit, userspace) — WLAN driver
- `com.apple.AppleSunriseBluetooth.dext` (DriverKit, userspace) — BT driver
- Meanwhile, Broadcom `IO80211Family.kext`, `AppleBCMWLANCore.kext`, `WLANDriver.kext` remain on disk (for other Mac models in this build)

### Key Differences: T8140 vs T8132 (A18 Pro vs A17 Pro)
1. **MCC kext**: T8140 has `AppleT8140MCC` — T8132 does NOT have a dedicated MCC kext
2. **Error handler**: Everest (T8140) vs unnamed (T8132 likely uses Avalanche or similar)
3. **SOCTuner**: T8140 reuses `AppleT8030SOCTuner` — T8132 has its own `AppleT8132SOCTuner`
4. **PCIe**: T8140 has one PCIe kext — T8132 has PCIe + PCIeC (dual controller?)
5. **GPU**: G17P (T8140) vs G16G/G16X (T8132)
6. **Camera**: H16CameraInterface (T8140) vs H13CameraInterface (older)
7. **ANE**: Both H16ANEInterface — same generation ANE interface
8. **Display**: H17P-DCP (T8140) vs H16G-DCP (T8132 equivalent)

## iOS/iPadOS-Shared Kexts (Cross-Platform Attack Surface)

The following loaded kexts share code lineage with iPhone/iPad. Vulnerabilities in these kexts on iOS may apply to this Mac (same t8140 silicon as iPhone 16 Pro).

### Security-Critical iOS-Shared Kexts
| Kext | Version | iOS Role | Security Relevance |
|------|---------|----------|-------------------|
| AppleMobileFileIntegrity (AMFI) | 1.0.5 | Code signing enforcement | Bypass = arbitrary code execution |
| CoreTrust | 1 | Trust evaluation | Root of code signing trust |
| AppleImage4 | 7.0.0 | Boot manifest verification | Boot chain integrity |
| AppleSEPManager | 1.0.1 | Secure Enclave communication | Keys, biometrics, DRM |
| AppleSEPKeyStore | 2 | Key storage | Keychain, FileVault |
| FairPlayIOKit | 72.14.0 | DRM enforcement | Content protection |
| AppleCredentialManager | 1.0 | Credential management | Auth tokens |

### GPU & Graphics (iOS-shared)
| Kext | Version | Notes |
|------|---------|-------|
| IOMobileGraphicsFamily | 343.0.0 | iOS graphics stack, also used on Mac |
| IOMobileGraphicsFamily-DCP | 343.0.0 | DCP variant |
| AppleMobileDispH17P-DCP | 140.0 | Display coprocessor pipe |
| AGXG17P | 345.20.4 | Same GPU IP as iPhone 16 Pro |
| AppleDCP | 1 | Display Coprocessor |

### Coprocessor Framework (iOS-shared)
| Kext | Version | Notes |
|------|---------|-------|
| RTBuddy | 1.0.0 | RTKit coprocessor framework (all Apple devices) |
| AppleA7IOP | 1.0.2 | A7-era IOP framework, still in use |
| AppleA7IOP-ASCWrap-v6 | 1.0.2 | ASC mailbox wrapper |
| SecureRTBuddyProxy | 1.0.0 | Secure RTKit proxy |
| IOSlaveProcessor | 1 | Slave processor management |

### Biometrics & Authentication (iOS-shared)
| Kext | Version | Notes |
|------|---------|-------|
| AppleBiometricSensor | 2 | Touch ID sensor |
| IOBiometricFamily | 1 | Biometric framework |
| AppleMesaSEPDriver | 100.99 | Mesa = Touch ID SEP driver |
| AppleStockholmControl | 1.0.0 | Stockholm = NFC/JCOP SE controller |

### Bus Drivers (iOS heritage, legacy naming)
| Kext | Version | Original SoC | Notes |
|------|---------|-------------|-------|
| AppleS5L8920XPWM | 1.0.0d1 | iPhone 3GS era | PWM still using S5L naming |
| AppleS5L8940XI2C | 1.0.0d2 | iPhone 4S era | I2C bus driver |
| AppleS5L8960XNCO | 1 | iPhone 5s era | NCO (numerically controlled oscillator) |
| AppleS8000AES | 1 | iPhone 6s era | AES hardware acceleration |
| AppleS8000DWI | 1.0.0d1 | iPhone 6s era | DWI bus |
| AppleM68Buttons | 1.0.0d1 | Pre-iPhone | M68 = power button controller |

### Other iOS-Shared Kexts
| Kext | Version | Notes |
|------|---------|-------|
| IOAccessoryManager | 1.0.0 | MFi/Lightning/USB-C accessory framework |
| AppleHIDTransport | 9420.1 | HID transport (SPI/I2C for embedded inputs) |
| AppleEmbeddedAudio | 930.11 | Embedded audio stack |
| AppleEmbeddedPCIE | 1 | PCIe for embedded devices |
| AppleEmbeddedTempSensor | 1.0.0 | Temperature monitoring |
| AppleEmbeddedLightSensor | 1.0.0d1 | ALS |
| AppleEmbeddedUSBHost | 1 | Embedded USB |
| AppleMobileApNonce | 1 | Anti-replay nonce |
| AppleEffaceableStorage | 1.0 | Effaceable storage (secure erase keys) |
| AppleSmartIO2 | 1 | Smart IO coprocessor |
| AppleSPU | 1 | Signal processing unit |
| AppleSSE | 1.0 | Storage security engine |
| ApplePMP | 1 | PMP coprocessor |
| AppleNANDConfigAccess | 1.0.0 | NAND config |

### Security Implications
1. **Same silicon (t8140)**: iPhone 16 Pro and MacBook Neo share the same SoC. Kernel kext vulns that work on one likely work on the other.
2. **IOMobileGraphicsFamily**: This is the primary GPU interface. It has been the target of numerous iOS jailbreak exploits. The same code runs here.
3. **S5L/S8000-era code**: Bus drivers dating back to iPhone 3GS-6s era are still loaded. This legacy code has had years of exposure but may also carry deep assumptions.
4. **AMFI + CoreTrust + Image4**: The iOS code signing stack is identical. AMFI bypasses from iOS research directly apply.
5. **SEP stack**: AppleSEPManager is the same codebase. SEP communication channel attacks from iOS apply.
6. **~42 iOS-shared kexts** out of 242 loaded (**17%** of loaded kexts share code with iOS).

## Kext Entitlements and Sandbox Analysis

### Kernel Kexts: No Separate Entitlements
Kernel kexts in the Boot Kernel Collection (BKC) are **not individually signed with entitlements**. They are validated as part of the BKC via Image4 manifest — `codesign` reports "code object is not signed at all" because the trust comes from the boot chain, not individual code signatures. This means:
- All loaded kexts have **full kernel privilege** by virtue of being in the BKC
- Access control is at the **UserClient level** — determining which userspace processes can open IOKit connections
- The kext matching/loading policy is enforced by `kmutil` and the boot policy

### DriverKit Extensions: Userspace Entitlements
DriverKit extensions run in userspace with restricted entitlements. Key findings:

**MediaTek Sunrise WLAN (AppleSunriseWLAN.dext):**
- `com.apple.developer.driverkit` — base DriverKit
- `com.apple.developer.driverkit.allow-any-userclient-access` — **any UserClient can access**
- `com.apple.developer.driverkit.family.networking` — networking family
- `com.apple.developer.driverkit.transport.pci` + `.bridge` — PCI transport with bridge access
- `com.apple.private.wifi.driverkit` — private WiFi entitlement
- `com.apple.private.enable-coredump-on-panic` — crash dumps to `/cores/`
- `com.apple.security.exception.files.absolute-path.read-write: /cores/` — filesystem write exception

**MediaTek Sunrise Bluetooth (AppleSunriseBluetooth.dext):**
- Same base entitlements as WLAN
- `com.apple.private.bluetooth.driverkit` — private BT entitlement
- **`com.apple.private.driverkit.test-driver`** — **test driver entitlement present in production!**

**Centauri (Alpha/Beta/Control):**
- `com.apple.driver.centauri.publish` — publish capability
- `com.apple.private.corecaptureclient.driverkit` — core capture
- `com.apple.private.coprocessor-logging` (Control only)
- `com.apple.private.driverkit.allows-publish` (Control only)

**BCM WLAN (inactive but present):**
- `com.apple.developer.hardened-process` — hardened process (Sunrise lacks this!)

### Security-Notable Entitlement Findings

1. **Sunrise BT has `test-driver` entitlement in production** — `com.apple.private.driverkit.test-driver` is a development/testing entitlement. Its presence in a production driver is unusual and may indicate incomplete cleanup or intentionally reduced restrictions.

2. **Sunrise WLAN allows any UserClient access** — `driverkit.allow-any-userclient-access` means any process can potentially open a UserClient to this driver, not just those with specific DriverKit entitlements.

3. **Sunrise lacks `hardened-process`** — The BCM WLAN driver has `com.apple.developer.hardened-process` but Sunrise does not. This means Sunrise may have weaker memory protections.

4. **Both Sunrise drivers can write to `/cores/`** — filesystem write exception for crash dumps. This is normal but provides a known writable path.

### Sandbox Profiles for ANE/Camera

**aned (ANE daemon):**
- Deny-default profile
- Opens: `H11ANEInUserClient`, `H1xANELoadBalancerClient`, `IOSurfaceRootUserClient`
- Cache at: `/Library/Caches/com.apple.aned`
- Mach-lookup: `com.apple.powerlog.plxpclogger.xpc`, PerfPowerTelemetry
- No dynamic code generation, no file-map-executable

**appleh16camerad (H16 camera daemon):**
- Deny-default profile
- Opens: `AGXDeviceUserClient`, `AppleH16CamInUserClient`, `IOSurfaceRootUserClient`, `H11ANEInDirectPathClient`, `H1xANELoadBalancerClient`, `AppleAVE2UserClient`, `AppleKeyStoreUserClient`, `IOSurfaceAcceleratorClient`
- **Camera can access GPU, ANE, video encoder, AND keystore** — wide IOKit surface
- Mach-lookup: TCC, neural engine, power management, window server
- Can map AGXMetal bundles as executable
- Writes to `/private/var/folders/zz` and preference domains
- Internal-only: can read firmware from `/usr/local/share/firmware/isp`

### Key Sandbox Observations
1. **Camera daemon has extremely wide IOKit access** — GPU + ANE + video encoder + keystore in one sandbox profile. This is a high-value compromise target.
2. **ANE daemon sandbox is relatively tight** — only ANE and IOSurface UserClients.
3. **No dedicated WiFi/Sunrise sandbox profile found** — DriverKit manages its own sandboxing.

## Artifacts
- `artifacts/kext-inventory/loaded-kexts-raw.txt` — full kmutil showloaded output
- `artifacts/kext-inventory/ondisk-kexts.txt` — all 748 on-disk kexts
- `artifacts/kext-inventory/driverkit-extensions.txt` — DriverKit extension listing
- `artifacts/kext-inventory/driverkit-entitlements.txt` — all DriverKit extension entitlements
- `artifacts/kext-inventory/com.apple.aned.sb` — ANE daemon sandbox profile
- `artifacts/kext-inventory/com.apple.aneuserd.sb` — ANE user daemon sandbox profile
- `artifacts/kext-inventory/com.apple.ANECompilerService.sb` — ANE compiler sandbox
- `artifacts/kext-inventory/com.apple.appleh16camerad.sb` — H16 camera daemon sandbox (A18-specific)
