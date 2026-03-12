# DART Carveouts, Trust Zones, and Coprocessor Memory Regions — A18 Pro (t8140)

## Summary

The A18 Pro carves out **104 memory regions** from the 8GB DRAM space (0x10000000000–0x10200000000),
totaling approximately 14 GB of address space reservations (overlapping regions counted separately).
A single TrustZone (TZ0) region of 32.6 MB protects SEP/secure memory. Two DARTs (dart-dcp, dart-usb)
have `inclusive-tz-range` flags, meaning they can map into the TZ region — a critical attack surface.
Exclave memory is carved out separately for ExclaveOS integrity and trust cache verification.

## 1. DRAM Layout

| Property | Value |
|----------|-------|
| DRAM base | `0x0000010000000000` (1 TB mark in physical address space) |
| DRAM size | `0x0000000200000000` (8 GB) |
| DRAM end | `0x0000010200000000` |
| TZ0 size | `0x02098000` (32.6 MB) |
| TZ0 size set | Yes (tz0-size-set = 1) |

The DRAM starts at the 1TB physical address boundary — a characteristic of Apple Silicon's address
map where MMIO occupies lower ranges and DRAM is placed high.

## 2. TrustZone (TZ0) Region

- **Size:** 32.6 MB (`0x02098000`)
- **Location:** At the top of DRAM (based on Apple convention, TZ0 carves from DRAM end)
- **Purpose:** Protects SEP firmware, secure credentials, biometric data, DRM keys
- **tz0-size-set = 1:** Indicates iBoot explicitly configured TZ0 size (not using default)

### DARTs with TZ Access (`inclusive-tz-range`)

Only **2 of 21 DARTs** have the `inclusive-tz-range` property:

| DART | ID | SID Count | Purpose |
|------|----|-----------|---------|
| **dart-dcp** | 8 | 29 | Display Co-Processor — needs framebuffer access near TZ |
| **dart-usb** | 7 | 29 | USB-C/XHCI — needs DMA across full address range |

**Security implication:** These two DARTs can create page table entries that map into TZ memory.
A compromised DCP or USB coprocessor firmware could potentially read/write TZ-protected memory
if DAPF (DART Address Protection Filter) rules are not correctly enforced. dart-dcp is especially
concerning because DCP has a large attack surface (display rendering, HDCP, external display).

## 3. DAPF (DART Address Protection Filter) Configuration

**8 DARTs have DAPF instances** — hardware-level address filters that restrict which physical
address ranges a DART can map, independent of page table entries:

| DART | DAPF Instances | Notes |
|------|---------------|-------|
| dart-aop | 1 | Always-On Processor |
| dart-pmp | 1 | Power Manager |
| dart-mtp | 1 | Multi-Touch Processor |
| dart-usb | 1 | USB — has inclusive-tz-range + DAPF filter |
| dart-dcp | 1 | DCP — has inclusive-tz-range + DAPF filter, many range rules |
| dart-dcpext0 | 1 | External DCP |
| dart-ave | 1 | Video Encoder |
| dart-isp | 1 | Image Signal Processor |
| dart-ane | 1 | Neural Engine |

The DAPF instances contain range/permission tuples that define allowed physical address windows.
DARTs without DAPF (dart-sep, dart-sio, dart-rsm, dart-scaler, dart-jpeg*, dart-avd, dart-apr,
dart-dispgrt, dart-apcie0) rely solely on page table enforcement.

### dart-dcp DAPF Analysis (Largest Filter Set)

The dart-dcp DAPF contains **~22 range entries**, protecting regions including:
- Display subsystem ranges (0x300007000–0x300007700)
- Display register ranges (0x3000e00d–0x3000f00d)
- ISP/scaler shared ranges
- Page table remap regions
- Cross-subsystem protection boundaries

This is the most complex DAPF configuration, consistent with DCP's dual role as both a display
controller and an external interface (HDMI/DP via USB-C).

## 4. Carveout Memory Map (104 Regions)

### Region Distribution by Address Range

**Low MMIO/SRAM area (below DRAM):**
- Region 170: `0x220134000` — 16 KB (arm-io device region)
- Region 32: `0x300500000` — 640 KB (AOP2 firmware area)
- Regions 29/36: `0x30bf00000` — 256 KB each (duplicate entries, PMP SRAM)
- Region 31: `0x310c00000` — 3.4 MB (SMC firmware)
- Region 91: `0x314c00000` — 1.2 MB (SMC area)
- Regions 225/226: `0x322680000`–`0x322710000` — 160 KB (RSM/reset controller)

**PCIe aperture:**
- Region 102: `0xff00000000`–`0x10000000000` — **4 GB** (PCIe/PCI device address space)

**DRAM beginning (0x10000000000+):**
- Region 1: Base+0 — 16 KB (boot trampoline / first page)
- Region 26: Base+0x4000 — 25.4 MB (kernel/iBoot handoff area)
- Region 28: Base+0x4000 — 2.1 MB (overlaps with 26, likely sub-allocation)
- Region 49: Base+0x234000 — 5.1 MB (early boot data)
- Region 156: Base+0x870000 — 1.3 MB (kernel text start area)

**Kernel/OS region (0x10001c80000+):**
- Region 25: 23.8 MB (kernel heap/data)
- Region 24: **7.6 GB** — main OS memory pool (0x10003448000–0x101e6e28000)

**Large reserved blocks:**
- Region 45: 512 MB at Base+0x4000000 (GPU carveout)
- Region 46: 480 MB (secondary GPU / display buffer)
- Region 48: 512 MB (framebuffer / display pipeline)
- Region 186: **256 MB** at Base+0x62400000 (ISP / camera buffer pool)
- Region 167: 124 MB (ANE / neural engine working memory)

**Coprocessor firmware regions (0x101e6e28000+):**
- Region 4: 32.6 MB — matches TZ0 size exactly (SEP/TZ carveout)
- Region 74: 12 MB (DCP firmware)
- Region 73: 12.8 MB (DCPext firmware)
- Region 50: 12.8 MB (additional coprocessor firmware)
- Region 14: **87.3 MB** (large firmware staging area)
- Region 57: 12 MB (PRAM region, persistent storage)

**Page table regions (top of DRAM):**
- Regions 229–244, 270: Multiple 128 KB blocks — DART page tables for various coprocessors
- Region 52: 512 KB (consolidated page table area)
- Region 81: 256 KB at very top of DRAM (0x101fffc0000–0x10200000000)

### Notable Large Carveouts

| Region | Base | Size | Likely Purpose |
|--------|------|------|---------------|
| 102 | 0xff00000000 | 4.0 GB | PCIe aperture (WiFi, NVMe BAR space) |
| 24 | 0x10003448000 | 7.6 GB | Main OS memory pool |
| 45 | 0x10004000000 | 512 MB | GPU carveout |
| 46 | 0x10024000000 | 480 MB | GPU/display buffer |
| 48 | 0x10042100000 | 512 MB | Framebuffer / display pipeline |
| 186 | 0x10062400000 | 256 MB | ISP camera buffer pool |
| 167 | 0x10074004000 | 124 MB | ANE working memory |
| 14 | 0x101eb4b8000 | 87.3 MB | Firmware staging |
| 195 | 0x101010096c000 | 60 MB | Unknown large allocation |

## 5. Exclave Memory Map

Two dedicated regions for ExclaveOS (the secure computation framework for Apple Intelligence):

| Region | Base | Size | Purpose |
|--------|------|------|---------|
| ExclaveOSIntegrityCatalog | `0x1000e0dc000` | 0.98 MB | Integrity verification catalog |
| ExclaveOSTrustCache | `0x1000e1d8000` | 1.5 KB | Trust cache for Exclave code signing |

These are small but critical — the integrity catalog validates all Exclave payloads, and the
trust cache controls which code is permitted to run in the Exclave domain.

## 6. Coprocessor Firmware Segment Ranges

Each coprocessor IOP (I/O Processor) has firmware loaded into specific DRAM regions:

| Coprocessor | __TEXT Base | __DATA Size | Notes |
|------------|-----------|------------|-------|
| AOP (Always-On) | `0x100019c0000` | 2.6 MB | Audio/sensor processing |
| AOP2 | `0x300500000` | 16 MB | Low-power SRAM region |
| PMP (Power Mgr) | `0x300500000` | 16 MB | Shared SRAM with AOP2 |
| SEP | `0x100018f8000` | 112 KB data | Minimal exposed segments |
| SIO (Serial I/O) | `0x10000004000` | 2.1 MB | At DRAM start |
| SMC | `0x314c00000` | 16 MB | System Management Controller |
| MTP (Multi-Touch) | `0x101ea7a0000` | 17.8 MB | Trackpad/touch firmware |
| DCP (Display) | `0x101ea7a0000` | 17.8 MB | Same base as MTP (shared?) |
| DCPext | `0x101e9ac0000` | 17.8 MB | External display |
| GFX ASC (GPU) | `0x1000009bc000` | 1.2 MB | GPU microcontroller |

### Shared Memory Observations

- **MTP and DCP share the same firmware base** (`0x101ea7a0000`) — they likely share a
  communication buffer or are loaded sequentially.
- **AOP2 and PMP share SRAM** at `0x300500000` — a low-power always-on region outside DRAM.
- **SEP has minimal exposed segments** — only 112 KB of __DATA, consistent with its locked-down design.
- **1 IODMACommand instance** in the IOService plane indicates minimal explicit DMA buffer management
  beyond DART page tables.
- **AppleSEPSharedMemoryChannel** exists (1 instance) — the single shared memory interface
  between AP and SEP.

## 7. Security-Relevant Observations

### High Priority

1. **dart-dcp and dart-usb `inclusive-tz-range`:** These two DARTs can map TZ memory. DCP is
   particularly concerning because it processes untrusted display content (HDCP, external displays)
   and has 29 SIDs — the most of any DART.

2. **DAPF coverage gaps:** 13 of 21 DARTs lack DAPF hardware filters. Their isolation relies
   entirely on software-managed page tables. If DART page tables can be corrupted or remapped,
   these coprocessors have no secondary protection.

3. **Carveout region 4 = TZ0:** Region ID 4 in the carveout map is exactly 32.6 MB — matching
   TZ0 size. This confirms the TZ carveout is tracked alongside regular memory reservations.

4. **256 MB ISP buffer (region 186):** The camera ISP has a massive 256 MB buffer pool. ISP
   processes raw sensor data before any privacy controls — a compromise here could capture
   images silently.

5. **MTP/DCP shared base address:** The Multi-Touch Processor and Display Co-Processor share
   firmware base addresses, suggesting they may share memory pages. A vulnerability in DCP
   could potentially affect MTP (keyboard/trackpad input).

### Medium Priority

6. **PCIe 4 GB aperture (region 102):** The entire PCIe address space is carved out as a single
   region. WiFi (MediaTek MT7932) and NVMe share this space. A PCIe device could potentially
   DMA into another PCIe device's BAR space.

7. **GPU triple carveout (regions 45+46+48 = 1.5 GB):** The GPU has ~1.5 GB of reserved memory.
   The `uat-enforce-gpu-carveout = 0` flag in defaults suggests GPU carveout enforcement may be
   disabled — needs further investigation.

8. **ExclaveOS tiny trust cache (1.5 KB):** The trust cache for Exclave code signing is only
   1.5 KB. This small size limits the number of trusted Exclave binaries and could be a
   hardcoded allowlist worth dumping.

## 8. Raw Data References

- Full carveout region dump: 104 region-id entries in `carveout-memory-map` node
- DAPF filter data: Available in `dapf-instance-0` properties per DART node
- Segment ranges: Per-IOP `segment-ranges` property in IODeviceTree
- All data collected via `ioreg -l -p IODeviceTree -w0` on macOS 26 Tahoe (25D2140)

---
*Collected: 2026-03-12 on MacBook Neo (Mac17,5), A18 Pro (t8140), macOS 26 Tahoe 25D2140*
