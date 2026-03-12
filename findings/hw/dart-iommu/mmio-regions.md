# MMIO Regions Mapping — A18 Pro (t8140)

## Summary

The A18 Pro SoC exposes **426 MMIO-mapped regions** totaling **~2.3 GB** of physical
address space to kernel drivers, spanning from 0x210050000 to 0x101F1A5C000. The largest
individual mappings belong to MCC/error-handler (752 MB), GPU/SGX (64 MB), ISP (63 MB),
ANE (47 MB), AVD (20 MB), and ATC-PHY/USB (16 MB). A shared 16K DART control register
at 0x30079C000 is mapped by all 21 DARTs — a single-point-of-failure for IOMMU integrity.

## MMIO Address Space Layout

### Physical Address Map (arm-io base: 0x210000000)

| Range | Size | Subsystem | Note |
|-------|------|-----------|------|
| 0x210050000–0x212CD1000 | ~45 MB | PMGR (Power Manager) | 8 sub-ranges, overlapping with ANE |
| 0x211000000–0x211FF4000 | 15 MB | ANE (Neural Engine) block 1 | Overlaps PMGR |
| 0x220000000–0x24F000000 | 752 MB | MCC + error-handler | Memory controller, **largest single mapping** |
| 0x280B80000–0x282688000 | ~30 MB | SEP region (DART + firmware) | Includes 384K + 544K SEP MMIO |
| 0x284000000–0x286000000 | ~28 MB | AVE (video encoder) | 16M + 4M + 8M regions |
| 0x28D000000–0x28D08C000 | ~576 KB | JPEG encoders (×2) | Small but reachable |
| 0x290000000–0x291280000 | ~18 MB | Display scaler | 4 sub-regions |
| 0x294000000–0x295040000 | ~16 MB | APR (audio processor) | 2 regions |
| 0x300000000–0x30F000000 | ~240 MB | System control block | PMGR, event-log, DWI, AIC, DARTs |
| 0x30079C000 | 16 KB | **DART shared register** | All 21 DARTs map this (see below) |
| 0x310000000–0x314B35000 | ~75 MB | AOP + Audio + MTP | AOP dual-instance, audio DMA, trackpad |
| 0x31A000000–0x31A100000 | 1 MB | GPIO | Main GPIO controller |
| 0x320000000–0x323FE8000 | **63 MB** | ISP (Image Signal Proc) | **2nd largest coprocessor** |
| 0x380000000–0x381404000 | 20 MB | AVD (video decoder) | Single contiguous region |
| 0x385000000–0x385E88000 | ~14 MB | SIO + peripherals | I2C, SPI, UART, QSPI, SIO |
| 0x389000000–0x3CDC D0000 | ~17 MB | ANS (NVMe/storage) | 7+ sub-regions incl 16M block |
| 0x390000000–0x397068000 | ~112 MB | PCIe host + PIODMA | Bridge, 3 link ports, PIODMA |
| 0x400000000–0x401978000 | ~32 MB | ANE block 2 | DART tunables + PMGR |
| 0x408000000–0x40B054000 | ~48 MB | ATC-PHY + USB | USB-C PHY, XHCI, DP crossbar |
| 0x410000000–0x417068000 | ~112 MB | Display pipelines | disp0 + dispext0, DCP, DART |
| 0x480000000–0x484000000 | **64 MB** | GPU/SGX | **Largest coprocessor** |
| 0x482050000–0x482E88000 | ~10 MB | GFX ASC (×2) | GPU firmware coprocessors |
| 0x4D267C000 | 16 KB | ESM (Exclave Security Mgr) | Single small region |
| 0xB80000000–0xB80210000 | **2 MB** | WiFi + Bluetooth PCIe BARs | External-facing! |
| 0x1CB0000000 | 256 MB | PCIe outbound window | External PCIe space |
| 0x101EB4B8000 | 87 MB | VRAM | Video memory |
| 0x101F18D4000 | 1 MB | PRAM | Persistent/panic RAM |

### Top 10 Largest MMIO Consumers

| Rank | Device | Total MMIO | Region Count | Security Concern |
|------|--------|-----------|--------------|-----------------|
| 1 | MCC/error-handler | 752 MB | 15 | Memory controller — corruption = system compromise |
| 2 | PMGR | ~100 MB | 30+ | Power management — clock/voltage glitching vector |
| 3 | PCIe subsystem | ~384 MB | 20 | External-facing, includes 256M outbound window |
| 4 | Display (all) | ~120 MB | 40+ | DCP + 2 display pipes + scaler |
| 5 | GPU/SGX | 64 MB | 2 | Complex GPU, 45 UserClients |
| 6 | ISP | 63 MB | 1 | Camera, Exclave-native, 7 DARTs |
| 7 | AOP (dual) | ~75 MB | 15 | Always-on, sensor trust root |
| 8 | ATC-PHY/USB | ~48 MB | 30+ | USB-C PHY, many sub-registers |
| 9 | ANE | ~47 MB | 10 | Neural Engine, Exclave-native |
| 10 | AVE+AVD | ~48 MB | 10 | Video codec, historical CVE target |

## Critical Findings

### 1. Shared DART Control Register (0x30079C000)

**All 21 DARTs map a common 16K page at physical address 0x30079C000.** This is likely the
DART management/configuration register shared across all DART instances.

Devices mapping this address:
- dart-ane, dart-apcie0, dart-apr, dart-avd, dart-ave, dart-dcp, dart-dcpext0
- dart-disp0, dart-dispext0, dart-dispgrt, dart-isp, dart-jpeg0-h17p, dart-jpeg1-h17p
- dart-pmp, dart-scaler, dart-sep, dart-sio, dart-usb (×2)

**Security implication:** A kernel write primitive to this single 16K page could
potentially disable or reconfigure all DART protection simultaneously. The shared
register likely contains global DART policy or coordination state.

### 2. External-Facing MMIO (WiFi/BT PCIe BARs)

WiFi and Bluetooth PCIe BARs are mapped at 0xB80000000:
- `wlan@0`: 0xB80100000 (1 MB) + 0xB80208000 (32K)
- `bluetooth-pcie@0,1`: 0xB80000000 (1 MB) + 0xB80200000 (32K)

These are **directly addressable by WiFi/BT firmware** on the MT7932 PCIe device. Combined
with the dart-apcie0 bypass SIDs (16, 18), compromised firmware has a path to:
1. Read/write its own BAR (normal)
2. Bypass DART on SID 16/18 → access main DRAM
3. Target the shared DART register at 0x30079C000 if DART bypass allows it

### 3. ISP — Largest Single-Region Coprocessor

The ISP maps 63 MB of contiguous MMIO (0x320000000–0x323FE8000) plus 6 additional DART
register regions. With 7 DART instances (the most of any subsystem) and bypass SID 13,
the ISP has the most complex MMIO/DMA configuration.

### 4. MCC (Memory Controller) — 752 MB MMIO

The Memory Controller Complex maps 752 MB (0x220000000–0x24F000000). This enormous
region likely contains DRAM controller registers, ECC configuration, memory scheduling,
and potentially DRAM encryption key material. The error-handler overlaps the same space.

### 5. Overlapping MMIO Regions

Many physical addresses are mapped by multiple drivers:
- PMGR overlaps with ANE, ISP, event-log-handler (power gating coordination)
- error-handler overlaps with MCC, PMGR (error detection/reporting)
- DCP-expert maps many tiny 64B regions within display DART space
- Some overlaps appear intentional (shared mailboxes) but others could indicate
  confused trust boundaries

### 6. PCIe Outbound Window — 256 MB

A 256 MB PCIe outbound window at 0x1CB0000000 provides kernel-to-PCIe device access.
This is where the kernel writes to PCIe device config/memory space. The window size
(256 MB) is relatively constrained compared to Thunderbolt systems.

### 7. VRAM and PRAM Exposure

- VRAM: 87 MB at 0x101EB4B8000 — framebuffer content, potentially contains sensitive
  screen data
- PRAM: 1 MB at 0x101F18D4000 — persistent RAM, contains panic logs and boot state
  that survive reboot

### 8. ESM (Exclave Security Manager) — Minimal MMIO

The ESM at 0x4D267C000 has only a single 16K MMIO region — deliberately small to
minimize the hardware attack surface of the Exclave trust boundary.

## arm-io Address Space

The arm-io node maps 8 distinct physical address ranges (from its `reg` property):
- Base addresses at: 0x10F00000, 0x11F00000, 0x05100000, 0x15100000, 0x25100000,
  0x35100000, 0x05110000, 0x15110000 (all with large sizes)
- These represent the multiple address decode windows for the SoC interconnect

## SIP Limitations

No SIP blocks encountered. All MMIO region metadata is visible through IORegistry
without privileges. However:
- Cannot read/write actual MMIO register contents (requires kernel mode)
- Cannot modify memory maps (fixed at boot)
- Physical address translation details hidden behind kernel VM

## Commands Used

```bash
# IODeviceMemory from all IOService entries
ioreg -p IOService -l | grep -A5 'IODeviceMemory'

# arm-io child devices
ioreg -p IODeviceTree -n arm-io -r | grep '+-o'

# arm-io base address ranges
ioreg -p IODeviceTree -n arm-io -d1 -r | grep '"reg"'
```

## Files

- This finding: `findings/hw/dart-iommu/mmio-regions.md`
- JSON data: `artifacts/dart-iommu/mmio-regions.json` (426 entries)
- Related: `findings/hw/dart-iommu/dma-protections.md` (DART configuration)
