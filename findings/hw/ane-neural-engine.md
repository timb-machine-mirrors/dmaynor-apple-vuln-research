# Apple Neural Engine (ANE) — IORegistry Enumeration
## MacBook Neo / A18 Pro (t8140) — macOS 26 Tahoe

**Date:** 2026-03-12
**Method:** IORegistry enumeration via `ioreg` across IOService, IODeviceTree, IOPower planes

---

## 1. ANE Device Node Tree

```
IODeviceTree / IOService hierarchy:

arm-io
  +-- ane@F0000000           (class: AppleARMIODevice)
  |     +-- H11ANE           (class: H11ANEIn, driver: com.apple.driver.AppleH16ANEInterface)
  |           +-- ANEClientHints  (class: ANEClientHints)
  +-- dart-ane@F1800000      (class: AppleARMIODevice)
        +-- AppleT8110DART   (class: AppleT8110DART, driver: com.apple.driver.AppleT8110DART)
              +-- mapper-ane@0        (IODARTMapperNub) — primary, with iomd cache
              +-- mapper-ane-iso1@1   (IODARTMapperNub) — isolation domain 1
              +-- mapper-ane-iso2@2   (IODARTMapperNub) — isolation domain 2
              +-- mapper-ane-iso3@3   (IODARTMapperNub) — isolation domain 3
              +-- mapper-ane-iso4@4   (IODARTMapperNub) — isolation domain 4
              +-- mapper-ane-iso5@5   (IODARTMapperNub) — isolation domain 5
              +-- mapper-ane-iso6@6   (IODARTMapperNub) — isolation domain 6
              +-- mapper-ane-iso7@7   (IODARTMapperNub) — isolation domain 7
              +-- mapper-ane-mpm@B    (IODARTMapperNub) — MPM (memory performance monitor), with iomd cache

Root-level (IOResources):
  +-- ANEDriverRoot          (class: H1xANELoadBalancer, driver: com.apple.driver.AppleH16ANEInterface)
  +-- AppleT8140ANEHAL       (class: AppleT8140ANEHAL, driver: com.apple.driver.AppleT8140ANEHAL)
```

## 2. ANE Device Properties

| Property | Value |
|---|---|
| compatible | `ane,t8132exclave` |
| device_type | `ane` |
| ane-type | 0x200 (512) |
| Architecture | `h17` |
| ANE Version | 224 (0xe0) |
| ANE Minor Version | 17 |
| Num ANE Cores | **16** |
| Board Type | 512 |
| Board SubType | 0 |
| CPU SubType | 9 |
| Num ANEs | 1 |
| Firmware Loaded | Yes |
| Pre-loaded | Yes |
| Exclave Assigned | Yes (empty tag = assigned) |
| IOExclaveProxy | Yes |
| Exclave Service | `com.apple.service.ANEExclave` |
| Exclave EDK Service | `com.apple.service.ANEExclave_EDK` |
| UUID | `256BF95F-9DE9-3738-8FDF-AB5D04EA409E` |
| PMP Virt Notify | 1 (enabled) |
| AOT Power | 1 (enabled) |

## 3. MMIO Regions

### 3.1 ANE Device `reg` Property (Device Tree Physical Addresses)

| Region | DT Address | Size | Description |
|---|---|---|---|
| 0 | `0x0001_F000_0000` | 32.00 MB (0x200_0000) | Main ANE register block |
| 1 | `0x0000_F070_0000` | 96 KB (0x1_8000) | ANE control registers |
| 2 | `0x0000_F072_4000` | 16 KB (0x4000) | ANE config registers |
| 3 | `0x0000_F03C_0000` | 192 KB (0x3_0000) | ANE PMGR/power registers |
| 4 | `0x0000_0100_0000` | 15.95 MB (0xFF_4000) | ANE firmware/SRAM region |
| 5 | `0x0000_F82C_8000` | 16 KB (0x4000) | ANE misc registers |

### 3.2 ANE IODeviceMemory (Mapped Physical Addresses)

| Region | Physical Address | Size | Description |
|---|---|---|---|
| 0 | `0x0004_0000_0000` | 32.00 MB | Main ANE MMIO |
| 1 | `0x0003_0070_0000` | 96 KB | ANE control |
| 2 | `0x0003_0072_4000` | 16 KB | ANE config |
| 3 | `0x0003_003C_0000` | 192 KB | ANE PMGR/power |
| 4 | `0x0002_1100_0000` | 15.95 MB | ANE firmware/SRAM |
| 5 | `0x0003_082C_8000` | 16 KB | ANE misc |

**Total ANE MMIO:** ~48.2 MB

### 3.3 ANE Exclave Register Region

| Physical Address | Size |
|---|---|
| `0x0004_41C0_0000` | 544 KB (0x8_8000) |

### 3.4 DART-ANE `reg` Property (Device Tree)

| Region | DT Address | Size | Description |
|---|---|---|---|
| 0 | `0x0001_F180_0000` | 48 KB | DART main registers |
| 1 | `0x0001_F182_0000` | 128 KB | DART translation table instance 1 |
| 2 | `0x0001_F184_0000` | 128 KB | DART translation table instance 2 |
| 3 | `0x0001_F181_0000` | 16 KB | DART config registers |
| 4 | `0x0000_F079_C000` | 16 KB | DART DAPF/filter registers |

### 3.5 DART-ANE IODeviceMemory (Mapped Physical)

| Region | Physical Address | Size |
|---|---|---|
| 0 | `0x0004_0180_0000` | 48 KB |
| 1 | `0x0004_0182_0000` | 128 KB |
| 2 | `0x0004_0184_0000` | 128 KB |
| 3 | `0x0004_0181_0000` | 16 KB |
| 4 | `0x0003_0079_C000` | 16 KB |

## 4. DART/IOMMU Configuration

| Property | Value |
|---|---|
| DART Type | `dart,t8110` |
| DART ID | 20 (0x14) |
| DART Driver | `AppleT8110DART` (com.apple.driver.AppleT8110DART) |
| Page Size | 16 KB (0x4000) |
| SID Count | 16 |
| VM Base | `0x0001_0000_0000_0000` |
| VM Size | `0x0003_0000_0000_0000` |
| Flush by DVA | Yes |
| Manual Availability | Yes |

### 4.1 Stream IDs (SIDs)

| SID | Value | Purpose |
|---|---|---|
| 0 | 0x00 | Default/primary ANE |
| 1 | 0x0B | ANE MPM |
| 2 | 0x0F | Unknown |
| 3 | 0x0A | Unknown |
| 4 | 0x0D | Unknown |

### 4.2 Exclave SIDs (7 isolation domains)

SIDs 1-7 map to `mapper-ane-iso1` through `mapper-ane-iso7`

### 4.3 DART Mapper Allocation

| Mapper | SID Index | IOMD Cache | Translation |
|---|---|---|---|
| mapper-ane@0 | 0 | 128KB, TTL=2000 | Yes (primary) |
| mapper-ane-iso1@1 | 1 | None | No |
| mapper-ane-iso2@2 | 2 | None | No |
| mapper-ane-iso3@3 | 3 | None | No |
| mapper-ane-iso4@4 | 4 | None | No |
| mapper-ane-iso5@5 | 5 | None | No |
| mapper-ane-iso6@6 | 6 | None | No |
| mapper-ane-iso7@7 | 7 | None | No |
| mapper-ane-mpm@B | 11 | 128KB, TTL=2000 | Yes |

**Note:** `bypass-10` and `bypass-13` are set (empty = enabled), meaning SIDs 10 and 13 bypass DART translation entirely.

### 4.4 IOMMU Parent Phandles

ANE references two IOMMU parents:
- phandle `0x104` -> `mapper-ane@0` (primary data path)
- phandle `0x10c` -> `mapper-ane-mpm@B` (MPM path)

### 4.5 Clock Protection Slices

DART instances are protected by clock protection slices: 17, 18, 19

## 5. Interrupt Assignments

| IRQ | Number | Description |
|---|---|---|
| 0 | 655 (0x28F) | ANE primary interrupt |
| 1 | 668 (0x29C) | ANE secondary interrupt |
| DART | 656 (0x290) | DART-ANE fault interrupt |

- Interrupt controller: `IOInterruptController00000045`
- Interrupt parent: phandle `0x45`

## 6. Power Domain

### 6.1 Clock Gates
- Gate 0: PMGR index 0x123 (291)
- Gate 1: PMGR index 0x152 (338)

### 6.2 Power Gates
- Gate 0: PMGR index 0x123 (291) — same as clock gate 0
- Gate 1: PMGR index 0x152 (338) — same as clock gate 1

### 6.3 Clock IDs
- Clock 0: 0x147 (327)
- Clock 1: 0x146 (326)
- Clock 2: 0x145 (325)

### 6.4 Power State (at enumeration time)
- DevicePowerState: 0
- CurrentPowerState: 0
- MaxPowerState: 1
- CapabilityFlags: 0

(ANE was idle/powered down at enumeration time)

## 7. Driver Stack

```
Kernel Extensions:
  com.apple.driver.AppleH16ANEInterface  — H11ANEIn (main driver), H1xANELoadBalancer
  com.apple.driver.AppleT8140ANEHAL      — Hardware abstraction layer
  com.apple.driver.AppleT8110DART        — DART/IOMMU driver
  com.apple.driver.IODARTFamily          — DART mapper framework
```

## 8. Exclave Integration

The ANE on t8140 runs as an **exclave** — firmware executes in a hardware-isolated domain:
- Compatible string: `ane,t8132exclave` (note: t8132 compatible, not t8140)
- Exclave service: `com.apple.service.ANEExclave`
- Exclave EDK service: `com.apple.service.ANEExclave_EDK`
- 7 exclave-specific isolation SIDs (1-7)
- Separate exclave register region at `0x0004_41C0_0000` (544 KB)
- IOExclaveProxy = Yes (kernel proxies requests to exclave)

## 9. Security-Relevant Observations

1. **DART Bypass SIDs:** SIDs 10 and 13 bypass DART translation (`bypass-10`, `bypass-13` properties present). These represent DMA paths that skip IOMMU protection — potential vectors if ANE firmware is compromised.

2. **16 Total SID Slots:** The DART supports 16 SIDs but only 5 are explicitly listed + 7 exclave SIDs. The mapping of all 16 slots and which bypass is significant for understanding DMA isolation.

3. **Exclave Architecture:** The ANE runs in an exclave with its own firmware, separate from the main kernel. The `IOExclaveProxy` flag means the kernel driver (H11ANEIn) acts as a proxy. Vulnerabilities in the exclave<->kernel interface are high-value targets.

4. **Large MMIO Surface:** 32 MB main register block + ~16 MB firmware/SRAM region = substantial attack surface if accessible.

5. **Pre-loaded Firmware:** ANE firmware is loaded before the kernel (`pre-loaded` = 1), meaning it runs in a trusted boot chain context.

6. **h17 Architecture:** Device properties report `h17` architecture despite the chip being t8140, suggesting the ANE IP block version is independent of the SoC revision.

7. **16 ANE Cores:** The t8140 has 16 neural engine cores, consistent with iPhone 16 Pro specifications (A18 Pro).

8. **DAPF Protection:** The DART has a Device Address Protection Filter (`dapf-instance-0` property with detailed filter rules), restricting which physical address ranges the ANE can DMA to/from.

---

## Raw Command Outputs

### ioreg -r -l -n ane (IOService plane)
```
ane@F0000000:
  compatible = "ane,t8132exclave"
  device_type = "ane"
  name = "ane"
  ane-type = 0x00020000
  aot-power = 0x01
  pre-loaded = 0x01
  pmp-virt-notify = 0x01
  exclave-assigned = (empty)
  exclave-service = "com.apple.service.ANEExclave"
  exclave-edk-service = "com.apple.service.ANEExclave_EDK"
  exclave-reg = addr=0x000441c00000 size=0x88000
  iommu-parent = [0x104, 0x10c]
  uuid = "256BF95F-9DE9-3738-8FDF-AB5D04EA409E"
  reg = (6 entries decoded above)
  interrupts = [655, 668]
  interrupt-parent = 0x45
  clock-gates = [0x123, 0x152]
  power-gates = [0x123, 0x152]
  clock-ids = [0x147, 0x146, 0x145]
  segment-names = "__TEXT;__DATA"
  function-mcc_dataset = "D$MSD" (0x440000005344244d)
```

### dart-ane@F1800000 key properties
```
  compatible = "dart,t8110"
  dart-id = 20
  sid-count = 16
  page-size = 16384 (16 KB)
  sid = [0, 11, 15, 10, 13]
  exclave-sid = [1, 2, 3, 4, 5, 6, 7]
  bypass-10 = (present)
  bypass-13 = (present)
  vm-base = 0x0001000000000000
  vm-size = 0x0003000000000000
  flush-by-dva = 1
  manual-availability = 1
  dart-options = 0x25
  clock-protection-slice-index = [17, 18, 19]
  3 DART tunables instances (binary config blobs)
  1 DAPF instance (address protection filter rules)
```

### H11ANE DeviceProperties
```
  ANEDevicePropertyANECPUSubType = 9
  ANEDevicePropertyIsInternalBuild = No
  ANEDevicePropertyANEVersion = 224
  ANEDevicePropertyANEMinorVersion = 17
  ANEDevicePropertyANEHWBoardType = 512
  ANEDevicePropertyANEHWBoardSubType = 0
  ANEDevicePropertyNumANECores = 16
  ANEDevicePropertyTypeANEArchitectureTypeStr = "h17"
```
