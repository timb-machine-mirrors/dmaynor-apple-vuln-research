# Phase 2.2: IOKit Drivers — Full IORegistry & UserClient Analysis

**Date:** 2026-03-12
**Target:** MacBook Neo (A18 Pro / t8140), macOS 26 Tahoe (25D2140)
**Kernel:** xnu-12377.91.3 RELEASE_ARM64_T8140

---

## Summary

Complete IORegistry enumeration across all 8 planes, with deep analysis of IOService tree structure, UserClient access requirements, and driver matching properties. Key finding: **240 UserClient instances require NO entitlements** — only 7 unique entitlements protect any UserClients at all.

---

## IORegistry Planes

The system exposes **8 registry planes** (2 more than typical M-series: WiFiDKCoreCapture and CoreCapture are new):

| Plane | Lines | Nodes | Purpose |
|-------|-------|-------|---------|
| IOService | 26,224 | 1,685 | Driver matching and service tree |
| IODeviceTree | 7,275 | ~130 | Hardware device tree (Open Firmware heritage) |
| IOPower | 5,935 | — | Power management hierarchy |
| WiFiDKCoreCapture | 1,354 | — | **New**: MediaTek Sunrise WiFi diagnostic capture |
| IOPort | 487 | — | USB-C/Thunderbolt port topology |
| IOAccessory | 215 | — | Accessory management (Lightning/USB-C) |
| IOUSB | 111 | — | USB device tree |
| CoreCapture | 84 | — | Kernel-side diagnostic capture |
| IOFireWire | 13 | — | Empty (no FireWire hardware) |
| IOAudio | 13 | — | Empty (audio via IOPAudio subsystem instead) |

### Notable: WiFiDKCoreCapture Plane
The WiFiDKCoreCapture plane (1,354 lines) is a DriverKit-side diagnostic capture channel for the MediaTek Sunrise WiFi stack. This is a **new plane not present on Broadcom-based Macs** and represents additional attack surface through diagnostic/logging interfaces.

---

## IOService Tree Analysis

### Scale
- **1,685 total nodes** in IOService plane
- **381 unique IOService classes**
- **48 unique UserClient class types**

### Top IOService Classes (by instance count)

| Class | Count | Role |
|-------|-------|------|
| AppleARMIODevice | 125 | ARM I/O device stubs (hardware nodes) |
| RootDomainUserClient | 110 | Power management clients |
| AppleKeyStoreUserClient | 106 | Keychain/keystore access — nearly every process |
| CCIOService | 66 | CoreCapture diagnostic I/O |
| IODARTMapperNub / IODARTMapper | 58 each | IOMMU mapping instances |
| IOHIDEventServiceUserClient | 55 | HID event access |
| IOSurfaceRootUserClient | 52 | GPU surface sharing |
| RTBuddyEndpointService | 47 | Coprocessor RTKit endpoints |
| AGXDeviceUserClient | 45 | GPU access |
| IOUserUserClient | 37 | DriverKit generic user clients |
| AppleAPFSGraft | 32 | APFS filesystem grafts |
| DCPEndpointV2 | 30 | Display coprocessor endpoints |
| AFKEPInterfaceServiceKextV2 | 30 | Apple Firmware Kit endpoints |
| AppleARMPMUTempSensor | 28 | Temperature sensors |
| AppleT8110DART | 21 | DART (IOMMU) instances |

### Driver Stacking (IOProviderClass relationships)

Most common provider classes (what drivers attach to):

| Provider Class | Drivers Attached | Notes |
|----------------|-----------------|-------|
| AppleARMIODevice | 95 | Primary hardware node provider |
| RTBuddyEndpointService | 70 | Coprocessor firmware endpoints |
| IODARTMapperNub | 58 | IOMMU mapping consumers |
| IOResources | 53 | Virtual/system-level drivers |
| IOMedia | 16 | Storage drivers |
| AFKEndpointInterface | 16 | Firmware Kit interface consumers |
| IOPlatformDevice | 13 | Platform device drivers |
| IOPAudioNode | 13 | Audio subsystem |
| AppleA7IOPNub | 13 | A7-era IOP coprocessor nubs |
| RTBuddy | 12 | RTKit firmware framework |
| AppleAPFSVolume | 12 | APFS volume handlers |
| IOUserService | 11 | DriverKit user-space services |

---

## UserClient Enumeration

### Active UserClient Instances

48 unique UserClient class types with the following actively instantiated:

| UserClient Class | Active Count | Top Consumer |
|------------------|-------------|--------------|
| RootDomainUserClient | 110 | Nearly every process |
| AppleKeyStoreUserClient | 106 | Nearly every process |
| IOHIDEventServiceUserClient | 55 | HID stack |
| IOSurfaceRootUserClient | 52 | WindowServer, apps |
| AGXDeviceUserClient | 45 | WindowServer, GPU apps |
| IOUserUserClient | 37 | DriverKit bridge |
| IOReportUserClient | 11 | Telemetry/monitoring |
| AppleCredentialManagerUserClient | 11 | Security services |
| BootPolicyUserClient | 10 | Boot policy checks |
| IOAudio2DeviceUserClient | 8 | coreaudiod |
| IOMobileFramebufferUserClient | 6 | WindowServer |
| AppleLIFSUserClient | 5 | LIFS filesystem |
| AppleCLPCUserClient | 4 | CLPC power controller |
| IOHIDParamUserClient | 4 | HID parameter access |
| AppleSSEUserClient | 3 | SSE (Secure Storage Engine) |
| ApplePPMUserClient | 3 | Power Performance Manager |
| AppleImage4UserClient | 3 | Image4 verification |
| IOAccessoryManagerUserClient | 3 | Accessory management |
| EndpointSecurityExternalClient | 3 | Endpoint Security |
| AppleAVDUserClient | 2 | Video decoder |
| AppleAuthCPUserClient | 2 | Auth coprocessor |
| AppleBiometricServicesUserClient | 2 | Touch ID |
| AppleHPMUserClient | 2 | HPM (Host Power Manager) |
| AppleSystemPolicyUserClient | 2 | System policy (Gatekeeper) |
| com_apple_driver_FairPlayIOKitUserClient | 2 | DRM |
| IONetworkStackUserClient | 2 | Network stack |
| IOPortFeatureLDCMUserClient | 2 | USB-C port features |
| CoreAnalyticsUserClient | 1 | Analytics |
| CoreKDLUserClient | 1 | Kernel debug logging |
| IOBluetoothHCIUserClient | 1 | Bluetooth HCI |
| IOWatchdogUserClient | 1 | Watchdog timer |
| AFKEndpointInterfaceUserClient | 1 | AFK endpoint |
| AppleH16CamInUserClient | 1 | Camera (H16-specific) |
| AppleGCResourceDeviceUserClient | 1 | Game Controller |
| AppleMultitouchDeviceUserClient | 1 | Trackpad |
| AppleSEPUserClient | 1 | SEP access |
| AppleSMCSensorDispatcherUserClient | 1 | SMC sensors |
| AppleTrustedAccessoryManagerUserClient | 1 | MFi accessories |
| IOHIDEventSystemUserClient | 1 | HID system |
| IOHIDUserClient | 1 | HID |

### Access Requirements

**CRITICAL FINDING: 240 UserClient instances have `IOUserClientEntitlements = No`**

Only **7 unique entitlements** protect any UserClients:

| Entitlement | Protects |
|-------------|----------|
| `com.apple.private.aop-audio.user-access` | AOP audio access |
| `com.apple.private.aop-voicetrigger.user-access` | AOP voice trigger |
| `com.apple.iokit.IOPortFamily` | USB-C port features |
| `com.apple.afk.user` | Apple Firmware Kit user access |
| `com.apple.private.game-controller.GCResource` | Game controller |
| `com.apple.private.AppleRSMChannel.access` | RSM channel |
| `com.apple.private.timesync.clocksync` | Time sync |

This means the vast majority of UserClients rely on other mechanisms (sandbox profiles, TCC, or process entitlements checked at runtime) rather than IOKit-level entitlement gating.

### Top UserClient Consumers (by PID)

| PID | Process | UserClients | Notes |
|-----|---------|-------------|-------|
| 448 | WindowServer | 71 | Highest — GPU, display, framebuffer, HID |
| 500 | corecaptured | 20 | Diagnostic capture |
| 432 | PerfPowerService | 18 | Power performance |
| 478 | airportd | 13 | WiFi management |
| 457 | coreaudiod | 13 | Audio stack |
| 440 | bluetoothd | 9 | Bluetooth stack |
| 1980 | Safari | 8 | Browser (GPU, surfaces, keystore) |
| 1270 | loginwindow | 8 | Login UI |
| 498 | accessoryd | 6 | Accessory manager |
| 388 | powerd | 6 | Power daemon |

---

## DriverKit (DEXT) Analysis

### Active DriverKit User Servers

5 DriverKit servers running in userspace:

| Server Name | Driver | Notes |
|-------------|--------|-------|
| com.apple.AppleSunriseWLAN | MediaTek WiFi | PCIe-attached, multiple virtual interfaces |
| com.apple.AppleSunriseBluetooth | MediaTek Bluetooth | PCIe-attached, HCI/ACL/SCO/ISO interfaces |
| com.apple.driverkit.AppleUserHIDDrivers | HID event drivers | Keyboard/trackpad event processing |
| com.apple.IOUserBluetoothSerialDriver | BT serial | Bluetooth serial port emulation |
| com.apple.IOUserDockChannelSerial | Dock channel serial | Debug/diagnostic serial via dock connector |

### Sunrise WiFi DEXT Detail

The AppleSunriseWLAN DriverKit extension exposes **7 virtual interfaces**:
1. **Infrastructure** (AppleSunriseWLANInfraInterface) — standard WiFi
2. **AWDL** (AppleSunriseWLANAWDLInterface) — AirDrop/AirLink
3. **SoftAP** (AppleSunriseWLANSoftAP) — Personal Hotspot
4. **WiFi-Aware Discovery/NAN** (AppleSunriseWLANNANInterface) — Neighbor Awareness Networking
5. **WiFi-Aware Data/NAN Data** (AppleSunriseWLANNANDataInterface) — NAN data path
6. **Low Latency** (AppleSunriseWLANLowLatencyInterface) — gaming/real-time
7. **AWDL Low Latency** — secondary low-latency

Each creates IO80211APIUserClient instances and CCDataPipe/CCLogPipe UserClients for diagnostic capture.

**Security note:** DEXT entitlement `com.apple.developer.driverkit.family.networking` gates the server, but individual UserClients within the server inherit broader access.

### Sunrise Bluetooth DEXT Detail

Exposes 4 IPC interfaces: HCI, ACL, SCO, ISO — each with its own UserClient (AppleSunriseBluetoothIPCClient). Has `IOPMSystemOffPhase2Allow` = Yes (survives system sleep phase 2).

---

## Driver Matching Properties

### Key Matching Patterns

| Match Type | Count | Example |
|------------|-------|---------|
| IOProviderClass-based | ~300 | Most common — matches parent provider |
| IOPCIMatch | 2 | Sunrise WiFi (0x792214c3), Sunrise BT (0x792a14c3) — MediaTek PCI vendor IDs |
| IOResourceMatch="IOKit" | ~5 | System-level virtual drivers |
| DeviceUsagePairs | ~10 | HID usage page matching |
| IOPropertyMatch | 1 | BT serial — ClassOfDevice=0, DeviceType=Serial |

### CDHash-Based DEXT Verification

All DriverKit servers are verified by CDHash before loading:
- Sunrise WiFi: `21210de28a673b47bf188061f4e1026261d0d94f`
- Sunrise BT: `2e74ac63b179b275cc24bca527d8ba1b05a3d657`
- HID drivers: `cf21e2d5ee9c185986da7cce33cece174b38733e`
- BT serial: `937e444d673809f500798d704ece82d97b9d9fbd`
- Dock serial: `ff108972dc9c4c6d3cb7dfce4e71c95f6d2cbc8d`

---

## Security Implications

### High Priority

1. **240 Unprotected UserClients**: The vast majority of UserClient instances have no IOKit-level entitlement checks. Security relies on sandbox profiles and TCC — if sandbox is bypassed, the entire UserClient surface is exposed.

2. **AppleKeyStoreUserClient (106 instances)**: Nearly every process opens a keystore client. The sheer number means the kernel keystore interface is one of the most exercised attack surfaces.

3. **AGXDeviceUserClient (45 instances)**: GPU UserClient is highly complex with large shared memory regions. Historical source of exploits (CVE-2023-32434, CVE-2023-38606).

4. **WiFiDKCoreCapture plane**: New diagnostic capture channel for MediaTek WiFi. Diagnostic interfaces are historically under-hardened. The plane has 1,354 lines of configuration data.

5. **Sunrise WiFi — 7 virtual interfaces**: Each with its own UserClient. The NAN (Neighbor Awareness Networking) and Low Latency interfaces are less commonly tested than infrastructure WiFi.

### Medium Priority

6. **IOMobileFramebufferUserClient**: iOS-heritage display interface on a Mac. Cross-platform code paths are historically interesting.

7. **AppleLIFSUserClient (5 instances)**: New LIFS filesystem — early maturity means likely less hardened.

8. **CoreKDLUserClient**: Kernel debug logging — information disclosure vector if accessible.

9. **RTBuddyEndpointService (47 instances)**: Coprocessor communication endpoints. Each is a boundary crossing between application processor and a coprocessor.

10. **IOUserDockChannelSerial**: Debug/diagnostic serial access via dock connector. Potential physical attack vector.

### Low Priority

11. **IOFireWire/IOAudio planes empty**: No FireWire hardware, audio uses IOPAudio instead.
12. **IOPort plane (487 lines)**: USB-C topology — interesting for Thunderbolt DMA attacks but entitlement-gated.

---

## Comparison Notes (vs M-series)

- **WiFiDKCoreCapture plane**: New — not present on Broadcom-based Macs
- **CoreCapture plane**: Present on both, but significantly more entries on A18 due to MediaTek stack
- **IOUserNetworkWLAN**: New DriverKit-based WiFi (M-series uses IO80211Controller in-kernel for Broadcom)
- **AppleSunrise* drivers**: Entirely new driver family for MediaTek — not present on any M-series Mac
- **H16CamInUserClient**: New camera UserClient specific to A18 generation
- **IOPAudio subsystem**: Modern audio path used instead of legacy IOAudio plane

---

## Artifacts

- `artifacts/iokit-drivers/ioregistry-IOService.txt` — Full IOService plane dump (26,224 lines)
- `artifacts/iokit-drivers/ioregistry-IODeviceTree.txt` — Device tree plane (7,275 lines)
- `artifacts/iokit-drivers/ioregistry-IOPower.txt` — Power management plane (5,935 lines)
- `artifacts/iokit-drivers/ioregistry-WiFiDKCoreCapture.txt` — WiFi diagnostic capture (1,354 lines)
- `artifacts/iokit-drivers/ioregistry-IOPort.txt` — Port topology (487 lines)
- `artifacts/iokit-drivers/ioregistry-IOAccessory.txt` — Accessory plane (215 lines)
- `artifacts/iokit-drivers/ioregistry-IOUSB.txt` — USB plane (111 lines)
- `artifacts/iokit-drivers/ioregistry-CoreCapture.txt` — CoreCapture (84 lines)
- `artifacts/iokit-drivers/ioservice-tree.txt` — IOService tree structure (1,685 nodes)
- `artifacts/iokit-drivers/ioservice-class-counts.txt` — Class instance counts
- `artifacts/iokit-drivers/userclient-classes.txt` — 48 unique UserClient classes
- `artifacts/iokit-drivers/userclient-creators.txt` — UserClient-to-process mapping
- `artifacts/iokit-drivers/userclient-instances.txt` — Full UserClient instance dump
