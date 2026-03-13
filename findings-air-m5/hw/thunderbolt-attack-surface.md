# Thunderbolt 4 Attack Surface Analysis -- MacBook Air M5 (T8142)

**Date:** 2026-03-12
**Target:** MacBook Air M5 (Apple Silicon T8142)
**Severity:** HIGH -- New DMA-capable external attack surface not present on prior Air models

---

## Executive Summary

The MacBook Air M5 introduces Thunderbolt 4 / USB4 via two external USB-C ports, each
backed by a dedicated Apple-custom PCIe tunneling controller (`apciec,t8142`). This is a
**new external DMA attack surface** -- prior MacBook Air models (M1/M2/M3 Neo) lacked
Thunderbolt entirely and only offered USB 3.x, which has no DMA capability.

Critical findings:
1. **DART bypass SIDs are present** on both Thunderbolt PCIe DARTs (dart-apciec0 and dart-apciec1)
2. **`relaxed-rw-protections`** flag is set on both TB DART instances
3. **511 GB virtual address space** per TB controller -- massive DMA window
4. **4 MB page granularity** on TB DARTs (vs 16KB standard) -- coarse protection
5. **XDomain networking** is active with a live bridge interface (en1) at 80 Gbps
6. **No explicit SecurityLevel property** found in ioreg -- TB4 spec mandates USB-C auth but Apple's implementation details are opaque

---

## 1. Thunderbolt Controller Topology

### 1.1 Controller Hardware

```
IOClass Hierarchy:
  AppleThunderboltNHIType7          (Native Host Interface -- x2 instances)
    IOThunderboltControllerType7    (Controller -- x2 instances)
      IOThunderboltLocalNode
        IOThunderboltSwitchType7    (USB4 router / switch)
          IOThunderboltPort@1..8    (Lane adapters)

HAL: AppleThunderboltHALType7 (Type7 = USB4/TB4 generation)
```

- **Two independent NHI controllers** (one per physical USB-C port)
- Each controller has its own domain UUID
- Controller User Client: `IOThunderboltFamilyUserClient` (version 6)
- JTAG Device Count: 0 (no debug devices enumerated)
- TMU Mode: 0 (Time Management Unit -- for time sync over TB)

### 1.2 Switch Details (IOThunderboltSwitchType7)

| Property              | Value                          |
|-----------------------|--------------------------------|
| Device Vendor ID      | 1 (Apple)                      |
| Device Vendor Name    | Apple Inc.                     |
| Device Model Name     | iOS                            |
| Vendor ID             | 1452 (0x05AC -- Apple USB VID) |
| Device ID             | 8208 (0x2010)                  |
| Thunderbolt Version   | 64 (USB4 v2 / TB4)            |
| Max Port Number       | 8                              |
| Upstream Port Number  | 7                              |
| Depth                 | 0 (root switch)                |

### 1.3 Port Configuration

Two physical USB-C receptacles, each dual-lane capable:

| Port   | Supported Link Speed | Supported Link Width | Max Hop ID | Socket |
|--------|---------------------|---------------------|------------|--------|
| Port 1 | 12 (40 Gbps)       | 3 (dual-lane)       | 22         | 1      |
| Port 2 | 12 (40 Gbps)       | 3 (dual-lane)       | 22         | 1      |

### 1.4 Adapter Types Present

| Adapter Type | Hex Value  | Description                              |
|-------------|-----------|------------------------------------------|
| 0           | 0x000000  | Lane adapter (upstream)                   |
| 1           | 0x000001  | Lane adapter (downstream)                 |
| 2           | 0x000002  | Host interface adapter                    |
| 1048833     | 0x100101  | PCIe down adapter (Type 5)               |
| 2097409     | 0x200101  | DisplayPort IN adapter (OS2)             |
| 917761      | 0x0E0101  | USB3 down adapter                         |

**Attack-relevant adapters:**
- `AppleThunderboltPCIDownAdapterType5` -- PCIe tunneling to external devices
- `AppleThunderboltDPInAdapterOS2` -- DisplayPort tunneling
- `AppleThunderboltUSBDownAdapter` -- USB tunneling
- `AppleThunderboltIPService` -- Network (IP over TB) tunneling

---

## 2. System Profiler View

```
Thunderbolt/USB4 Bus 0:
  Vendor: Apple Inc. | Device: MacBook Air
  UID: 0x05AC88EE1033E880 | Speed: Up to 40 Gb/s
  Receptacle: 1 | Status: No device connected

Thunderbolt/USB4 Bus 1:
  Vendor: Apple Inc. | Device: MacBook Air
  UID: 0x05AC88EE1033E881 | Speed: Up to 40 Gb/s
  Receptacle: 2 | Status: No device connected
```

---

## 3. PCIe Tunneling and DMA Attack Surface

### 3.1 PCIe Controllers (apciec0 / apciec1)

Both Thunderbolt ports are backed by dedicated Apple PCIe complex controllers:

| Property                  | apciec0 (Port 1)       | apciec1 (Port 2)       |
|--------------------------|------------------------|------------------------|
| Compatible               | `apciec,t8142`         | `apciec,t8142`         |
| Port Type                | 2 (external/tunnel)    | 2 (external/tunnel)    |
| Domain ID                | 1                      | 2                      |
| PIODMA SID               | 0xFE (254)             | 0xFE (254)             |
| Bus Range                | 0x00-0x80              | 0x00-0x80              |
| PCI-Thunderbolt           | Yes (marked)           | Yes (marked)           |
| IOPCITunnelLinkChange    | Yes (hot-plug capable) | Yes (hot-plug capable) |
| IOPCITunnelCompatible    | Yes                    | Yes                    |

**Key finding:** `IOPCITunnelLinkChange` is present on both bridge nodes, confirming
hot-plug support. External PCIe devices can be connected and enumerated at runtime
without reboot.

### 3.2 PCIe Devices Behind TB Bridges

The `pcic0-bridge` and `pcic1-bridge` nodes have `PCI-Thunderbolt` markers and host:
- `centauri-control` (0x1901106b / 0x1900106b) -- Multi-function manager (WiFi/BT)
- `centauri-alpha` (0x1902106b) -- WiFi (CentauriAlpha)
- `centauri-beta` (0x1903106b / 0x1181106b) -- Bluetooth (CentauriBeta)

All are marked `IOPCITunnelCompatible = Yes`.

**Note:** On this M5, Apple's WiFi/BT chips are on the same PCIe fabric as the
Thunderbolt controllers. This means a DMA attack via Thunderbolt could potentially
target the WiFi/BT subsystem's memory mappings on the same PCIe root complex.

---

## 4. DART (IOMMU) Configuration -- CRITICAL FINDINGS

### 4.1 DART Instances for Thunderbolt PCIe

Three relevant DART instances protect PCIe DMA:

| DART Instance    | Compatible   | Purpose                        |
|-----------------|-------------|--------------------------------|
| dart-apcie0     | dart,t8110  | Internal PCIe (WiFi/BT/NVMe)  |
| dart-apciec0    | dart,t8110  | TB PCIe Controller 0 (Port 1) |
| dart-apciec1    | dart,t8110  | TB PCIe Controller 1 (Port 2) |

### 4.2 dart-apcie0 (Internal PCIe Bridge)

| Property                 | Value                              |
|-------------------------|------------------------------------|
| SIDs                    | 0x10 (16), 0x11 (17), 0x12 (18)   |
| SID Count               | 19 (0x13)                          |
| **Bypass SIDs**         | **bypass-16, bypass-18**           |
| First Bypass SID        | 16 (0x10)                          |
| **Protection Granularity** | **2 GB (0x80000000)**           |
| VM Size                 | 255 GB                             |

**CRITICAL:** The internal PCIe DART has bypass SIDs with **2 GB protection granularity**.
This matches the pattern found on prior Apple Silicon -- bypass SIDs allow DMA without
full page-table translation, and the 2 GB granularity means protections can only be
applied at 2 GB boundaries. This is the same class of issue previously identified.

### 4.3 dart-apciec0 (Thunderbolt PCIe Controller 0)

| Property                    | Value                             |
|----------------------------|-----------------------------------|
| SIDs                       | 0xFD (253), 0xFE (254), 0xFF (255)|
| SID Count                  | 256 (0x100)                       |
| **Bypass SIDs**            | **bypass-253, bypass-255**        |
| PIODMA SID                 | 0xFE (254) -- NOT bypassed        |
| Page Size                  | **4 MB (0x400000)**               |
| VM Size                    | **511 GB (0x7FF0000000)**         |
| **relaxed-rw-protections** | **PRESENT (empty key = enabled)** |
| noncompliant-dead-mappings | Present                           |
| Manual Availability        | 1 (manually managed)              |

### 4.4 dart-apciec1 (Thunderbolt PCIe Controller 1)

| Property                    | Value                             |
|----------------------------|-----------------------------------|
| SIDs                       | 0xFD (253), 0xFE (254), 0xFF (255)|
| SID Count                  | 256 (0x100)                       |
| **Bypass SIDs**            | **bypass-255**                    |
| PIODMA SID                 | 0xFE (254) -- NOT bypassed        |
| Page Size                  | **4 MB (0x400000)**               |
| VM Size                    | **511 GB (0x7FF0000000)**         |
| **relaxed-rw-protections** | **PRESENT (empty key = enabled)** |
| noncompliant-dead-mappings | Present                           |
| Manual Availability        | 1 (manually managed)              |

### 4.5 DART Mapper Nubs

```
dart-apcie0:
  mapper-apcie0-control    (control plane)
  mapper-apcie0-alpha      (WiFi DMA)
  mapper-apcie0-beta       (Bluetooth DMA)
  mapper-apcie0-piodma@11  (PIO DMA, SID 0x11)

dart-apciec0:
  mapper-apciec0-piodma@FE (PIO DMA for TB controller 0)

dart-apciec1:
  mapper-apciec1-piodma@FE (PIO DMA for TB controller 1)
```

**Note:** The TB DART instances only have a single piodma mapper each. There are no
per-device mappers for externally connected TB devices -- this suggests all external
device DMA shares a single translation context per port.

---

## 5. Bypass SID Analysis -- HIGH SEVERITY

### 5.1 What Bypass SIDs Mean

A DART "bypass" SID allows a Stream ID to perform DMA **without IOMMU page-table
translation**. The device using that SID gets direct physical memory access, constrained
only by the `protection-granularity` or `page-size` of the DART instance.

### 5.2 Thunderbolt DART Bypass SIDs

**dart-apciec0:** bypass-253 and bypass-255
- SID 253 (0xFD) and SID 255 (0xFF) are bypass-capable
- SID 254 (0xFE) is the PIODMA SID and is NOT bypassed (this is the one used for
  controller-initiated DMA)
- With 4 MB page granularity across a 511 GB address space, a device claiming SID 253
  or 255 could perform DMA to physical memory

**dart-apciec1:** bypass-255
- SID 255 (0xFF) is bypass-capable
- SID 254 (0xFE) PIODMA is NOT bypassed

### 5.3 Comparison with Internal PCIe DART

The internal dart-apcie0 has bypass SIDs at 2 GB granularity -- same pattern as
previously documented on M-series chips. The Thunderbolt DARTs use 4 MB page size
which is smaller but still very coarse compared to the standard 16 KB page size used
by CPU-side DARTs.

### 5.4 `relaxed-rw-protections` Flag

Both dart-apciec0 and dart-apciec1 have the `relaxed-rw-protections` empty key present.
This likely means the DART does not strictly enforce read vs write permissions on
page table entries. An attacker with DMA access could both read and write to mapped
regions regardless of intended permission bits.

---

## 6. XDomain and Network Tunneling

### 6.1 XDomain Service

```
IOThunderboltXDomainServiceClientManager  (active, registered)
IOThunderboltConfigXDomainResponseCommand (12 instances allocated)
IOThunderboltXDomainPath                  (0 instances -- no peer connected)
```

XDomain allows peer-to-peer communication between Thunderbolt hosts. The service
manager is active and listening even with no device connected.

### 6.2 Thunderbolt IP Networking

```
AppleThunderboltIPService
  AppleThunderboltIPPort (en1)
    MAC: 36:86:c8:cf:a2:00
    Link Speed: 80 Gbps (80000000000)
    Max Packet Size: 65536
    MTU: 1500
    Link Status: 1 (up)
    IOBuiltin: Yes
    AVBControllerState: 1
```

**Attack implications:**
- The `en1` interface is created at boot and marked as built-in
- 80 Gbps link speed (TB4 bidirectional aggregate)
- A malicious TB device could present as a network peer via XDomain
- This enables network-layer attacks (ARP spoofing, MITM) over the TB cable
- Max packet size of 65536 bytes could be used for fragmentation attacks

---

## 7. TRM (Thunderbolt Route Manager) Security

### 7.1 TRM Policy

```
TRM Policy = "Root"
TRM Hash Set = No
TRM Transport Active 0 = No
TRM Transport Active 1 = No
TRM Transport Restricted = 0
TRM Identification Restricted = 0
```

**Analysis:**
- **TRM Policy "Root"** -- this host is the root of the TB topology
- **TRM Hash Set = No** -- no device authentication hash has been configured
- **TRM Transport Restricted = 0** -- transport (PCIe/DP/USB tunneling) is NOT restricted
- **TRM Identification Restricted = 0** -- device identification is NOT restricted

### 7.2 Missing Security Properties

No `SecurityLevel`, `SecurityMode`, or `TBSecurityLevel` properties were found anywhere
in ioreg. On Intel Thunderbolt controllers, these properties control whether devices
require user approval. Their absence on the M5 suggests either:
1. Apple uses a different security mechanism (likely SEP-based approval)
2. Security is managed entirely in firmware/iBoot and not exposed to IOKit
3. The TB4 spec's mandatory USB-C authentication is handled at a lower layer

---

## 8. UserClient Attack Surface

### 8.1 Exposed UserClients

| UserClient                          | Purpose                    |
|------------------------------------|----------------------------|
| IOThunderboltFamilyUserClient (v6) | TB controller management   |
| IONetworkStackUserClient           | Network stack (via en1)    |
| CentauriControlUserClient          | WiFi/BT multi-function mgr |
| CentauriAlphaUserClient            | WiFi direct control        |
| CentauriBetaUserClient             | Bluetooth direct control   |

The `IOThunderboltFamilyUserClient` is the primary target -- it provides userspace
access to TB controller operations via the `IOThunderboltLib.plugin` (CFPlugIn UUID:
3A0F596B-5D02-41D3-99D4-E27D4F218A54).

---

## 9. Attack Scenarios

### 9.1 DMA Attack via Malicious TB Device

1. Attacker connects a malicious TB/USB4 device to either USB-C port
2. Device enumerates as a PCIe device via the tunnel bridge
3. If device can claim a bypass SID (253 or 255), it gets direct physical memory access
4. With `relaxed-rw-protections`, attacker can read AND write
5. 511 GB VM space at 4 MB granularity provides access to most of physical memory

**Mitigating factor:** It is unclear whether an external device can actually claim
a bypass SID. The bypass may be reserved for Apple's internal use (e.g., the NHI
controller itself). This requires further testing with actual hardware.

### 9.2 Network-Layer Attack via XDomain

1. Attacker connects a malicious TB device that negotiates XDomain
2. Device appears as a network peer on en1
3. Attacker can inject traffic, perform ARP poisoning, or exploit network services
4. 80 Gbps bandwidth enables high-throughput data exfiltration

### 9.3 PCIe Hot-Plug Confusion

1. `IOPCITunnelLinkChange` enables hot-plug without reboot
2. Rapid connect/disconnect cycles could trigger race conditions in the PCIe subsystem
3. The `noncompliant-dead-mappings` flag on both TB DARTs suggests Apple is already
   aware of issues with stale DMA mappings during hot-plug events

### 9.4 Cross-Domain WiFi/BT Attack

1. On this M5, WiFi (CentauriAlpha) and BT (CentauriBeta) are behind the same
   PCIe root complex as the Thunderbolt controllers
2. A TB DMA attack could potentially target WiFi/BT PCIe BAR regions
3. This could enable WiFi firmware compromise via physical access

---

## 10. Key Differences from Prior Models

| Feature                    | MacBook Air M1-M3 (Neo) | MacBook Air M5 (T8142) |
|---------------------------|-------------------------|------------------------|
| Thunderbolt Support       | **None**                | **TB4 / USB4 (2 ports)** |
| External DMA Capable      | No                      | **Yes**                |
| PCIe Tunnel               | N/A                     | **apciec,t8142 x2**   |
| DART Bypass SIDs (TB)     | N/A                     | **bypass-253, bypass-255** |
| DART Page Size (TB)       | N/A                     | **4 MB (coarse)**      |
| Relaxed RW Protections    | N/A                     | **Enabled on both**    |
| XDomain Networking        | N/A                     | **Active (en1, 80Gbps)** |
| Hot-Plug PCIe             | N/A                     | **Yes**                |
| TB Controller Generation  | N/A                     | **Type7 (USB4 v2)**    |

---

## 11. Active Probing Results (Phase 6)

### IOThunderboltControllerType7 UserClient: OPEN TO UNPRIVILEGED

**CRITICAL FINDING:** Both TB controllers (2 instances) accept IOServiceOpen from
unprivileged processes with ANY user client type (0-4). This gives unprivileged code
direct access to the Thunderbolt controller's UserClient methods.

**Selector map (consistent across all 10 controller+type combinations):**

| Selector | Result | Interpretation |
|----------|--------|----------------|
| 0 | 0xe00002e3 (custom) | Operation attempted but state/config error |
| 1 | NotPrivileged | Needs privilege — interesting: something IS behind this gate |
| 2 | NotPrivileged | Needs privilege |
| 3 | NotPrivileged | Needs privilege |
| 4 | BadArg | Needs valid arguments — may be reachable with correct format |
| 5 | 0xe00002e3 (custom) | Same as sel 0 |
| 6 | NotPrivileged | Needs privilege |
| 7 | NotPrivileged | Needs privilege |
| 8 | Unsupported | Not implemented |
| 9 | NotPrivileged | Needs privilege |

**Fuzzing (5000 iterations, seed 42):** No crashes, no timing anomalies. The
0xe00002e3 return code on sel 0/5 is uniform regardless of mutation strategy.
The NotPrivileged selectors are properly gated.

**Security implication:** While the privilege-gated methods prevent the most
dangerous operations (likely DMA configuration, device enumeration, power management),
the fact that the UserClient opens at all from unprivileged code is notable.
The 0xe00002e3 code on sel 0 suggests the controller attempts some operation
before failing — this path may have exploitable state if the controller is in
a specific configuration (e.g., device connected).

**Compared to other TB implementations:** Intel Thunderbolt controllers typically
restrict UserClient access to root or entitled processes. Apple's implementation
opens the controller but gates individual methods — a weaker security model.

---

## 12. Recommendations for Further Research

1. **Hardware testing:** Connect a Thunderbolt/PCIe analysis device (e.g., Screamer PCIe)
   to determine if external devices can claim bypass SIDs
2. **DART bypass validation:** Attempt DMA reads from an external TB device using SID 253
   and SID 255 to confirm bypass behavior
3. **XDomain fuzzing:** Fuzz the XDomain protocol handler via a malicious TB peer
4. **UserClient reversing:** Reverse `IOThunderboltFamilyUserClient` external methods
   for privilege escalation vectors
5. **Hot-plug race conditions:** Rapid plug/unplug testing to trigger DART mapping races
6. **`relaxed-rw-protections` impact:** Determine exact semantics -- does this disable
   all R/W permission checking or just relax certain edge cases?
7. **PIODMA SID (0xFE) analysis:** Though not bypassed, the PIODMA path may have its
   own vulnerabilities in the programmed I/O DMA handling
8. **Firmware-level TB security:** Investigate iBoot/SEP role in TB device authentication
   since no IOKit-level security properties are exposed

---

## Appendix A: Raw Enumeration Data

### TB Controller IDs
```
NHI Instance 0: AppleThunderboltNHIType7 (id 0x1000008d6)
NHI Instance 1: AppleThunderboltNHIType7 (id 0x1000008e4)
Controller 0:   IOThunderboltControllerType7 (id 0x1000008e7)
Controller 1:   IOThunderboltControllerType7 (id 0x1000008fc)
```

### Domain UUIDs
```
Bus 0: CAAF5090-0D5D-40CF-9952-5FF0EFBCFE68
Bus 1: 230DBA33-BE40-4000-941F-A93010EF14A0
```

### TB Network UUID
```
9528B574-09BA-40C9-BF88-49AE324993D2
```

### PCIe Tunnel Controller IDs
```
apciec0 IOPCITunnelControllerID: 4294968704 (0x100000780)
apciec1 IOPCITunnelControllerID: 4294968092 (0x10000050C)
```

### DART SID Allocation Table (dart-apcie0)
```
sat-dtf-sid: 0x00-0x0B, 0x10-0x1B
sat-dtf-bypass-2: present (SID 2 has bypass)
bypass-15: present
bypass-16: present
bypass-18: present
```
