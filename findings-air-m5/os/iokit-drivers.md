# IOKit Driver & UserClient Enumeration -- MacBook Air M5

**Device:** MacBook Air (Mac17,3), Apple M5, 10 cores (4S+6E), 24 GB RAM
**SoC Identifier:** AppleT8142 (DART class: AppleT8110DART)
**Date:** 2026-03-12
**Artifact directory:** `artifacts/air-m5/iokit-drivers/`

---

## Summary Counts

| Metric                        | Air M5   | Neo (ref) | Delta     |
|-------------------------------|----------|-----------|-----------|
| IOService tree lines          | 36,030   | 26,000    | +10,030   |
| Total IOService nodes         | 2,214    | 1,685     | +529      |
| Unique IOClass values         | 445      | 381       | +64       |
| UserClient node types         | 56       | 48        | +8        |
| Total UserClient instances    | 547      | 240       | +307      |
| DART instances (AppleT8110DART) | 29     | 21        | +8        |
| IODARTMapper instances        | 109      | --        | --        |
| IOUserService (DEXT) nodes    | 24       | --        | --        |
| IOUserUserClient instances    | 27       | --        | --        |
| DEXT entitlement entries      | 29       | --        | --        |
| IORegistry planes responding  | 4 active | 8         | -4 (*)    |

(*) Only IOService (2214), IOPower (724), IODeviceTree (453), and IOUSB (3) returned meaningful trees. IOACPIPlane, IOFireWire, IOAudio, IOGraphics returned root-only (1 node each) -- expected on Apple Silicon.

---

## Top IOClass by Instance Count

| Count | IOClass                |
|-------|------------------------|
| 80    | IODARTMapper           |
| 39    | DCPEndpointV2          |
| 29    | AppleT8110DART         |
| 29    | IODARTMapper (nested)  |
| 20    | CCLogStream            |
| 14    | RTBuddy                |
| 12    | AppleASCWrapV6         |
| 12    | AppleSPU               |
| 10    | IOUserUserClient       |
| 10    | AppleARMCPU            |

Top class: **IODARTMapper** (80 instances) -- the IOMMU page table mapper, reflecting the large number of isolated DMA domains on M5.

---

## IOProviderClass Distribution (Driver Matching)

| Count | IOProviderClass           |
|-------|---------------------------|
| 91    | AppleARMIODevice          |
| 80    | IODARTMapperNub           |
| 57    | RTBuddyEndpointService    |
| 36    | AppleARMIODevice (nested) |
| 31    | IOResources               |
| 29    | RTBuddyEndpointService    |
| 29    | IODARTMapperNub           |
| 15    | AppleA7IOPNub             |
| 14    | AFKEndpointInterface      |
| 13    | IOPlatformDevice          |

---

## UserClient Classes (56 distinct types, 547 total instances)

### High-Instance UserClients (attack surface priority)

| Count | UserClient Class                        |
|-------|-----------------------------------------|
| 141   | IOHIDEventServiceUserClient             |
| 102   | RootDomainUserClient                    |
| 100   | AppleKeyStoreUserClient                 |
| 39    | IOSurfaceRootUserClient                 |
| 35    | AGXDeviceUserClient                     |
| 12    | IO80211APIUserClient                    |
| 11    | IOReportUserClient                      |
| 8     | IONetworkStackUserClient                |
| 8     | IOMobileFramebufferUserClient           |
| 8     | IOAudio2DeviceUserClient                |
| 8     | BootPolicyUserClient                    |
| 8     | AirshipCentauriHelperInterfaceUserClient|
| 6     | AppleCredentialManagerUserClient        |

### Full UserClient Type List

```
AFKEndpointInterfaceUserClient
AGXDeviceUserClient
AirshipCentauriHelperInterfaceUserClient
AirshipCentauriHelperTimesyncUserClient
AppleActuatorDeviceUserClient
AppleAuthCPUserClient
AppleBiometricServicesUserClient
AppleCLPCUserClient
AppleCredentialManagerUserClient
AppleGCResourceDeviceUserClient
AppleH16CamInUserClient
AppleHPMUserClient
AppleImage4UserClient
AppleJPEGDriverUserClient
AppleKeyStoreUserClient
AppleLIFSUserClient
AppleMultitouchDeviceUserClient
ApplePPMUserClient
AppleSEPUserClient
AppleSMCSensorDispatcherUserClient
AppleSPUHIDDeviceUserClient
AppleSPUHIDDriverUserClient
AppleSSEUserClient
AppleSystemPolicyUserClient
AppleWLANWDUserClient
BootPolicyUserClient
CentauriBetaUserClient
CentauriControlUserClient
com_apple_driver_FairPlayIOKitUserClient
CoreAnalyticsUserClient
CoreKDLUserClient
IO80211APIUserClient
IOAccessoryManagerUserClient
IOAudio2DeviceUserClient
IOBluetoothHCIUserClient
IOHIDEventServiceUserClient
IOHIDEventSystemUserClient
IOHIDLibUserClient
IOHIDParamUserClient
IOHIDResourceDeviceUserClient
IOHIDUserClient
IOMobileFramebufferUserClient
IONetworkStackUserClient
IOPAudioClientManagerDeviceUserClient
IOPAudioIsolatedIOBufferDeviceUserClient
IOPAudioLPMicDeviceUserClient
IOPAudioVoiceTriggerDeviceUserClient
IOPortFeatureLDCMUserClient
IOReportUserClient
IOSurfaceRootUserClient
IOTimeSyncDaemonUserClient
IOUserBluetoothSerialClient
IOUserDockChannelSerialClient
IOUserPseudoSerialUserClient
IOWatchdogUserClient
RootDomainUserClient
```

---

## UserClient Protection Analysis

| Protection Mechanism              | Count |
|-----------------------------------|-------|
| IOServiceDEXTEntitlements present | 29    |
| IOUserClientEntitlementsRequired  | 0     |
| allow-any-userclient-access       | 0     |
| IOUserUserClient (DEXT-based)     | 27    |
| IOUserService (DEXT endpoints)    | 24    |

**Key observation:** No `allow-any-userclient-access` properties found. This is a security improvement -- all UserClients require some form of gating. However, `IOUserClientEntitlementsRequired` is also 0, meaning entitlement checks are enforced at a different layer (likely sandbox profile or DEXT entitlement matching via `IOServiceDEXTEntitlements`).

The 27 `IOUserUserClient` instances are DriverKit (DEXT) UserClients. These run in userspace and have a different (generally smaller) attack surface than kernel-mode kext UserClients, but still expose Mach port-based IPC.

---

## DART / IOMMU Analysis

| Class                | Count |
|----------------------|-------|
| AppleT8110DART       | 29    |
| IODARTMapper         | 109   |
| SharedDARTMapperProxy| 1     |

29 DART instances (vs 21 on Neo) indicates 8 additional isolated DMA domains on M5. This is consistent with M5's expanded coprocessor set. Each DART enforces hardware-level memory isolation for a peripheral's DMA engine.

---

## SoC-Specific Classes (AppleT8142)

These classes are specific to the M5 SoC and are priority targets for variant analysis against prior generations:

```
AppleT8142USBXHCI         (2 instances) -- USB host controller
AppleT8142USBXDCI         (2 instances) -- USB device controller
AppleT8142PCIeC           (2 instances) -- PCIe controller
AppleT8142ATCDPXBAR        (2 instances) -- Type-C DisplayPort crossbar
AppleT8132TypeCPhy         (2 instances) -- Type-C PHY
AppleT8142PMGR             (1 instance)  -- Power manager
AppleT8142PCIe             (1 instance)  -- PCIe root
AppleT8142DisplayCrossbar  (1 instance)  -- Display crossbar
AppleT8142SOCTuner         (1 instance)  -- SoC tuner
AppleT8142MemCacheController (1 instance) -- Memory/cache controller
AppleT8142ANEHAL           (1 instance)  -- Neural Engine HAL
```

Note: DART class remains `AppleT8110DART` (shared with M4 family), not `AppleT8142DART`.

---

## Notable / New Classes vs Neo

### New on Air M5 (not expected on Neo)

- **ExclaveSEPManagerProxy** / **IOExclaveProxy** -- Exclave subsystem (secure execution enclaves outside SEP). New architectural feature.
- **AppleH16CamInUserClient** -- Camera input UserClient (H16 generation).
- **AGXAcceleratorG17G** / **AGXFirmwareKextG17RTBuddy** -- GPU generation G17 (M5).
- **AppleT8142**** family -- All SoC-specific drivers listed above.
- **DCPEndpointV2** (39 instances) -- Display Coprocessor v2 endpoints, high count.
- **CentauriBetaUserClient** / **CentauriControlUserClient** -- Centauri subsystem (wireless coprocessor interface).
- **IOPAudio*UserClient** variants (4 types) -- Expanded audio pipeline UserClients.
- **AppleLIFSUserClient** -- LIFS (likely related to flash storage / filesystem).
- **CoreKDLUserClient** -- Kernel Debug Logging UserClient.

### Security-Relevant Subsystems

| Subsystem         | Classes Found                                  | Notes                          |
|-------------------|------------------------------------------------|--------------------------------|
| GPU (AGX G17)     | AGXAcceleratorG17G, AGXDeviceUserClient (35)   | Major attack surface           |
| Neural Engine     | H11ANEIn, H1xANELoadBalancer, AppleT8142ANEHAL| ML inference hardware          |
| SEP               | AppleSEPManager, AppleSEPXARTService (2), ExclaveSEPManagerProxy | Key material, biometrics |
| Exclave           | IOExclaveProxy, ExclaveSEPManagerProxy         | New isolation domain           |
| DCP (Display)     | 39x DCPEndpointV2, multiple proxy classes      | Complex coprocessor interface  |
| Thunderbolt/USB4  | AppleThunderboltHALType7, multiple adapters    | DMA-capable external interface |
| Camera            | AppleH16CamInUserClient                        | Sensor data access             |
| HID               | 141x IOHIDEventServiceUserClient               | Input event injection surface  |
| KeyStore          | 100x AppleKeyStoreUserClient                   | Credential access              |

---

## Priority Attack Surface Ranking

1. **AGXDeviceUserClient** (35 instances) -- GPU UserClient, historically rich in bugs, complex serialization
2. **IOSurfaceRootUserClient** (39 instances) -- Shared memory surface management, frequent CVE target
3. **IOMobileFramebufferUserClient** (8 instances) -- Framebuffer control, past exploitation history
4. **IOHIDEventServiceUserClient** (141 instances) -- Input subsystem, high instance count
5. **AppleKeyStoreUserClient** (100 instances) -- Cryptographic key operations
6. **IO80211APIUserClient** (12 instances) -- WiFi driver interface (DEXT-based on M5)
7. **AppleJPEGDriverUserClient** (2 instances) -- Image codec, data parsing attack surface
8. **AppleH16CamInUserClient** (1 instance) -- New camera driver, less audited
9. **IOExclaveProxy** (1 instance) -- New architecture, likely under-audited
10. **BootPolicyUserClient** (8 instances) -- Boot security policy, high-value target

---

## Artifacts

| File | Description |
|------|-------------|
| `ioservice-full.txt` | Complete `ioreg -l` output (36,030 lines) |
| `iokit-classes.txt` | All IOClass values with frequency counts (445 entries) |
| `userclient-classes.txt` | UserClient IOClass grep output |
| `userclient-nodes.txt` | UserClient node names with counts (56 types) |
| `provider-classes.txt` | IOProviderClass distribution (top 20) |
