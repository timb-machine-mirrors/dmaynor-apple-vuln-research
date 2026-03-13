# Device Tree Analysis: MacBook Air M5 (T8142)

**Date:** 2026-03-12
**Target:** MacBook Air 13-inch, M5 (Mac17,3 / J813AP)
**Kernel:** Darwin 25.3.0 (xnu-12377.91.3~2/RELEASE_ARM64_T8142)
**Build:** 25D2128

---

## 1. SoC Identification

| Property | Value |
|----------|-------|
| Platform name | `t8142` |
| Chip ID | `0x8142` (33090) |
| Board ID | `0x24` (36) |
| Model | `Mac17,3` |
| Target type | `J813` |
| Product name | MacBook Air (13-inch, M5) |
| DRAM | 24 GB LPDDR5 |
| Security domain | 1 (production) |
| Crypto hash method | sha2-384 |

The M5 SoC uses chip designator **T8142**, continuing the Apple Silicon naming convention (M4 = T8132, A18 Pro = T8140). The `arm-io` bus compatible string is `arm-io,t8142`.

## 2. Device Tree Topology

| Metric | M5 (T8142) | A18 Pro (T8140) | Delta |
|--------|-----------|-----------------|-------|
| Top-level nodes | **23** | 27 | -4 |
| arm-io child nodes | **181** | ~130 | +51 |
| DART units | **29** | 21 | +8 |
| Compatible strings (total) | **358** | ~300 (est.) | +~58 |
| t-chip compatible entries | **42** (t8142) | — | — |

### Top-Level Nodes (23)

```
aliases              arm-io@10F00000      backlight
buttons              chosen               cpus
defaults             dynamic-pil          exbrightpil
exclaves-test        filesystems-props    hibernate@1
iboot-syscfg         memory@0             options
port-t818-1          port-usb-c-1         port-usb-c-2
pram@DA278000        product              sacm
socd-trace-ram       vram@D5644000
```

### CPU Topology (10 cores: 6E + 4P)

| Cores | Cluster | Compatible | Type |
|-------|---------|------------|------|
| cpu0-cpu5 | E-cluster (Sawtooth) | `apple,sawtooth`, `ARM,v8` | Efficiency |
| cpu6-cpu9 | P-cluster (Everest) | `apple,everest`, `ARM,v8` | Performance |

The E-cores use the "Sawtooth" microarchitecture and the P-cores use "Everest" -- these are the M5-generation core names.

## 3. DART (DMA Address Remapping Table) Inventory

29 DART units identified. All use `dart,t8110` compatible (shared DART IP revision across M4/M5 generation).

| DART Unit | Base Address | Subsystem |
|-----------|-------------|-----------|
| dart-acio0@1A80000 | 0x01A80000 | ACIO (Thunderbolt) port 0 |
| dart-acio1@9A80000 | 0x09A80000 | ACIO (Thunderbolt) port 1 |
| dart-ane@11800000 | 0x11800000 | Apple Neural Engine |
| dart-aop@80FC0000 | 0x80FC0000 | Always-On Processor |
| dart-apcie0@78000000 | 0x78000000 | PCIe (internal NVMe) |
| dart-apciec0@F4000000 | 0xF4000000 | PCIe controller 0 |
| dart-apciec1@FC000000 | 0xFC000000 | PCIe controller 1 |
| dart-apr@91020000 | 0x91020000 | Audio Processing |
| dart-avd@F1020000 | 0xF1020000 | Video Decoder |
| dart-ave@71080000 | 0x71080000 | Video Encoder |
| dart-dcp@76340000 | 0x76340000 | Display Coprocessor |
| dart-dcpext0@F6340000 | 0xF6340000 | External Display 0 |
| dart-dcpext1@9A340000 | 0x9A340000 | External Display 1 |
| dart-disp0-isoc@76180000 | 0x76180000 | Display 0 isochronous |
| dart-disp0@76300000 | 0x76300000 | Display 0 |
| dart-dispext0-isoc@F6180000 | 0xF6180000 | External display 0 isoc |
| dart-dispext0@F6300000 | 0xF6300000 | External display 0 |
| dart-dispext1-isoc@9A180000 | 0x9A180000 | External display 1 isoc |
| dart-dispext1@9A300000 | 0x9A300000 | External display 1 |
| dart-isp@928C0000 | 0x928C0000 | Image Signal Processor |
| dart-jpeg@F1020000 | 0xF1020000 | JPEG codec |
| dart-mtp@84800000 | 0x84800000 | Multitouch Processor |
| dart-pmp@70300000 | 0x70300000 | Performance Monitor |
| dart-scaler@F5260000 | 0xF5260000 | Display scaler |
| dart-scdc@91040000 | 0x91040000 | SoC debug controller |
| dart-sep@F8B80000 | 0xF8B80000 | Secure Enclave |
| dart-sio@95060000 | 0x95060000 | Serial I/O |
| dart-usb0@2F00000 | 0x02F00000 | USB port 0 |
| dart-usb1@AF00000 | 0x0AF00000 | USB port 1 |

**New DARTs vs A18 Pro (T8140):** The M5 adds 8 DART units, notably:
- `dart-dcpext1` / `dart-dispext1-isoc` / `dart-dispext1` -- third display output pipeline
- `dart-apciec0` / `dart-apciec1` -- dedicated PCIe controller DARTs
- Additional display isochronous and scaler DARTs

## 4. Coprocessor Nodes

### 4.1 SEP (Secure Enclave Processor)

| Property | Value |
|----------|-------|
| Node | `sep@FA600000` |
| Compatible | `iop-sep,ascwrap-v6` |
| MMIO regions | 0x30A600000 (544 KB), 0x30A050000 (384 KB) |
| DART | `dart-sep@F8B80000` |
| Interrupts | 445, 446, 447, 448 |
| Features | SIKA support, aarch64, exclave-capable |

### 4.2 ANE (Apple Neural Engine)

| Property | Value |
|----------|-------|
| Node | `ane@10000000` |
| Compatible | `ane,t8132exclave` |
| MMIO regions | 0x420000000 (32 MB), 0x380700000 (96 KB), 0x380724000 (16 KB), 0x3803C0000 (256 KB), 0x211000000 (16 MB), 0x3882C8000 (16 KB) |
| DART | `dart-ane@11800000` |
| Interrupts | 751, 764 |
| ANE type | 0x210 (528) |
| Features | Exclave-assigned, PMP virtual notify, pre-loaded firmware |

Note: ANE uses `ane,t8132exclave` compatible -- shared with M4, indicating the Neural Engine IP block is carried over.

### 4.3 ISP (Image Signal Processor)

| Property | Value |
|----------|-------|
| Node | `isp@90000000` |
| Compatible | `isp,isp-generic-ex`, `isp,s5l8960x` |
| MMIO regions | 0x4A0000000 (64 MB), 0x380700000 (96 KB), 0x380724000 (16 KB) |
| DART | `dart-isp@928C0000` |
| Interrupts | 425, 426, 427, 428, 438 |
| Features | Exclave-assigned, front camera, mobile defect correction |

### 4.4 AOP (Always-On Processor)

| Property | Value |
|----------|-------|
| Node | `aop@80600000` |
| Compatible | `iop,ascwrap-v6` |
| MMIO regions | 0x390600000 (544 KB), 0x390050000 (16 KB), 0x390C00000 (1,920 KB), 0x3882A8000 (8 B), 0x39062C000 (240 KB) |
| DART | `dart-aop@80FC0000` |
| Interrupts | 490, 491, 492, 493 |
| Features | AOT power, PLL off-mode control, NMI external IRQ support |

### 4.5 DCP (Display Coprocessor)

| Property | Value |
|----------|-------|
| Node | `dcp@76E00000` |
| Compatible | `iop,ascwrap-v6` |
| MMIO regions | 0x286E00000 (544 KB), 0x286850000 (16 KB), 0x286E2C000 (240 KB) |
| DART | `dart-dcp@76340000` |
| Interrupts | 776, 777, 778, 779 |
| Features | HDCP channels (5, 6), SEP-backed HDCP |

Additional display coprocessors: `dcpext0@F6E00000`, `dcpext1@9AE00000` for external displays.

### 4.6 MTP (Multitouch Processor)

| Property | Value |
|----------|-------|
| Node | `mtp@84600000` |
| Compatible | `iop,ascwrap-v6` |
| MMIO regions | 0x394600000 (544 KB), 0x394050000 (16 KB) |
| DART | `dart-mtp@84800000` |
| Interrupts | 1299, 1300, 1301, 1302 |

## 5. Nodes Potentially Unique to M5 (T8142)

Compared to A18 Pro (T8140) and prior M-series:

| Node / Feature | Significance |
|----------------|-------------|
| `port-t818-1` | New port reference (t818 sub-designator), not present on T8140 |
| `exbrightpil` | Extended brightness PIL -- new display brightness pipeline |
| `exclaves-test` | Exclave testing infrastructure exposed in production DT |
| `dispext1` / `dcpext1` pipeline | Full third display output (T8140 had 2 display pipelines) |
| `dart-apciec0` / `dart-apciec1` | PCIe controller-level DARTs (finer-grained isolation) |
| `hib-exclave-watchdog@C82B0000` | Hibernation exclave watchdog -- new power management node |
| `aop2@81600000` | Secondary AOP instance |
| `exclave-memory-map` | Exclave memory mapping (expanded from M4) |
| CPU: Sawtooth + Everest | New microarchitecture names (M4 used Sawtooth + Everest too, but different steppings) |
| 181 arm-io nodes | Significant increase from ~130 on T8140 |
| `audio-shared-dart-proxy` | Shared audio DART proxy (new isolation model) |
| `isp-exclave-s-proxy@E1800000` | ISP secure exclave proxy -- new secure camera pipeline node |

## 6. T8142-Specific Compatible Strings (42 entries)

Key t8142-tagged IP blocks indicating new/updated silicon:
- `arm-io,t8142` -- bus fabric
- `gpu,t8142` -- GPU (G17G generation, AGXAcceleratorG17G)
- `mcc,t8142` -- memory controller
- `clpc,t8142` -- cluster power controller
- `apcie,t8142` / `apciec,t8142` -- PCIe
- `usb-drd,t8142` -- USB
- `disp0,t8142` / `dispext0,t8142` / `dispext1,t8142` -- display
- `admac,t8142` / `admac-evolution,t8142` -- audio DMA
- `atc-phy,t8142` / `atc-dpin,t8142` / `atc-dpxbar,t8142` -- Thunderbolt/USB-C PHY
- `error-handler,t8142` -- SoC error handler
- `wdt,t8142` -- watchdog timer
- `soc-tuner,t8142` -- SoC performance tuner
- `pmgr1,t8142` -- power manager

## 7. Security-Relevant Observations

1. **DART coverage expansion:** 29 DARTs (vs 21 on T8140) provides broader DMA isolation. The addition of per-PCIe-controller DARTs (`dart-apciec0/1`) is notable for peripheral isolation.

2. **Exclave proliferation:** Multiple exclave-related nodes (ANE, ISP, SEP, AOP all have exclave services). The `exclaves-test` top-level node and `exclave-memory-map` suggest Apple is expanding the exclave security model significantly on T8142.

3. **ISP secure proxy:** The `isp-exclave-s-proxy` node indicates the camera pipeline now has a dedicated secure exclave path, potentially for secure indicator / privacy features.

4. **SEP SIKA support:** `sika-support = 1` indicates the Secure Indicator of Key Activity feature is present, used for biometric authentication confirmation.

5. **Three display pipelines:** The addition of `dcpext1`/`dispext1` gives T8142 three independent display outputs, each with its own DART isolation. More display pipelines = more DCP attack surface.

6. **Shared audio DART proxy:** New `audio-shared-dart-proxy` suggests changes to audio DMA isolation model that warrant further analysis.

7. **Chosen node exposes:** `unique-chip-id`, `mac-address-wifi0`, `mac-address-bluetooth0`, `boot-uuid` -- standard but useful for device fingerprinting from userland via `ioreg`.

## 8. Artifacts

```json
{
  "artifact_type": "device-tree-analysis",
  "target": "MacBook Air M5 (T8142)",
  "model": "Mac17,3",
  "board": "J813AP",
  "chip_id": "0x8142",
  "board_id": "0x24",
  "platform": "t8142",
  "kernel": "xnu-12377.91.3~2/RELEASE_ARM64_T8142",
  "build": "25D2128",
  "cpu_topology": {
    "total_cores": 10,
    "e_cores": 6,
    "p_cores": 4,
    "e_uarch": "Sawtooth",
    "p_uarch": "Everest"
  },
  "dram": {
    "size_gb": 24,
    "type": "LPDDR5"
  },
  "topology": {
    "top_level_nodes": 23,
    "arm_io_children": 181,
    "dart_units": 29,
    "compatible_string_lines": 358,
    "t8142_specific_compatibles": 42
  },
  "coprocessors": {
    "SEP": {"node": "sep@FA600000", "compatible": "iop-sep,ascwrap-v6", "dart": "dart-sep@F8B80000", "mmio_base": "0x30A600000", "interrupts": [445,446,447,448]},
    "ANE": {"node": "ane@10000000", "compatible": "ane,t8132exclave", "dart": "dart-ane@11800000", "mmio_base": "0x420000000", "interrupts": [751,764]},
    "ISP": {"node": "isp@90000000", "compatible": "isp,isp-generic-ex", "dart": "dart-isp@928C0000", "mmio_base": "0x4A0000000", "interrupts": [425,426,427,428,438]},
    "AOP": {"node": "aop@80600000", "compatible": "iop,ascwrap-v6", "dart": "dart-aop@80FC0000", "mmio_base": "0x390600000", "interrupts": [490,491,492,493]},
    "DCP": {"node": "dcp@76E00000", "compatible": "iop,ascwrap-v6", "dart": "dart-dcp@76340000", "mmio_base": "0x286E00000", "interrupts": [776,777,778,779]},
    "MTP": {"node": "mtp@84600000", "compatible": "iop,ascwrap-v6", "dart": "dart-mtp@84800000", "mmio_base": "0x394600000", "interrupts": [1299,1300,1301,1302]}
  },
  "delta_vs_a18pro": {
    "soc": "t8142 vs t8140",
    "arm_io_delta": "+51 nodes",
    "dart_delta": "+8 units",
    "top_level_delta": "-4 nodes",
    "new_features": ["third display pipeline", "PCIe controller DARTs", "ISP secure exclave proxy", "hibernation exclave watchdog", "secondary AOP", "audio shared DART proxy"]
  },
  "artifacts_path": "artifacts/air-m5/device-tree/",
  "files": [
    "iodevicetree-full.txt",
    "compatible-strings.txt",
    "dart-inventory.txt",
    "arm-io-children.txt"
  ]
}
```
