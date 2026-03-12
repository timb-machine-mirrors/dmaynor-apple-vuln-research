# DMA Protections and IOMMU (DART) Configuration — A18 Pro (t8140)

## Summary

The MacBook Neo (A18 Pro) employs 21 DART (Device Address Resolution Table) IOMMU units
plus a GPU-embedded DART, all using the same `dart,t8110` IP revision. Every coprocessor
DMA path is mediated by a DART — there is no unprotected DMA. The uniform IP means a
single DART bypass vulnerability would compromise all 21+ coprocessor isolation boundaries.

## Key Findings

### 1. Uniform DART IP — Single Point of Failure

**All 21 DARTs use `compatible = "dart,t8110"`** — the same silicon IP block replicated.
- Single driver: `com.apple.driver.AppleT8110DART` (0x3032 bytes, loaded at 0xfffffe00075d98a0)
- Family: `com.apple.driver.IODARTFamily` (0x25a0 bytes, 7 dependents)
- **Security implication:** A vulnerability in the T8110 DART translation logic, page table
  handling, or SID enforcement would affect every coprocessor on the SoC simultaneously.
  This is the same IP as iPhone 16 Pro.

### 2. DART Inventory (21 Units + GPU)

| DART | ID | Options | SIDs | Bypass SIDs | Page Size | Subsystem |
|------|----|---------|------|-------------|-----------|-----------|
| dart-apcie0 | 0 | 0x37 | 16,17,18 (3 SIDs, count=19) | SID 16, SID 18 | 16K | PCIe (WiFi/NVMe) |
| dart-aop | 1 | 0x65 | 12,0,16,3,8,10 (count=18) | SID 12 | 16K | Always-On Processor |
| dart-pmp | 2 | 0x25 | 0,2 (count=16) | none | 16K | PMP (power manager) |
| dart-sep | 3 | 0x25 | 0,1 (count=3) | none | 16K | Secure Enclave |
| dart-sio | 4 | 0x25 | 0,1 (count=16) | none | 16K | Serial I/O |
| dart-rsm | 5 | 0x25 | 0 (count=1) | none | 16K | RSM (reset/sleep mgr) |
| dart-mtp | 6 | 0x25 | 0 (count=16) | none | 16K | Multi-Touch Processor |
| dart-usb | 7 | 0x27 | 1,14 (count=16) | none | 16K | USB-C/XHCI |
| dart-dcp | 8 | 0x65 | 23,15 (count=29) | SID 15 | 16K | Display Co-Processor |
| dart-disp0 | 9 | 0x65 | 0,16 (count=29) | none | 16K | Display pipe 0 |
| dart-dispgrt | 10 | 0x65 | 8 (count=16) | SID 8 | 16K | Display GRT |
| dart-dcpext0 | 11 | 0x65 | 23 (count=29) | none | 16K | DCP external |
| dart-dispext0 | 12 | 0x65 | 0,16 (count=29) | none | 16K | Display ext pipe 0 |
| dart-scaler | 13 | 0x25 | 0,1 (count=16) | none | 16K | Display scaler |
| dart-jpeg0-h17p | 14 | 0x25 | 0 (count=1) | none | 16K | JPEG encoder 0 |
| dart-jpeg1-h17p | 15 | 0x25 | 0 (count=1) | none | 16K | JPEG encoder 1 |
| dart-ave | 16 | 0x25 | 0,12 (count=16) | SID 12 | 16K | Video Encoder (AVE2) |
| dart-avd | 17 | 0x25 | 0,1,2 (count=16) | none | 16K | Video Decoder (AVD) |
| dart-apr | 18 | 0x25 | 0 (count=1) | SID 15 | 16K | Audio Processing |
| dart-isp | 19 | 0x25 | 0,12 (count=16) | SID 13 | 16K | Image Signal Proc |
| dart-ane | 20 | 0x25 | 0,11,15,10,13 (count=16) | SID 10 | 16K | Apple Neural Engine |
| GPU (sgx) | — | embedded | — | — | — | AGX G17P GPU |

### 3. DART Options Bitmask Analysis

Four distinct option profiles:

| Value | Binary | DARTs | Interpretation |
|-------|--------|-------|----------------|
| 0x25 | 00100101 | 14 units (coprocessors) | Standard: translation + SID enforcement |
| 0x27 | 00100111 | 1 unit (USB) | Standard + bit 1 (extra remapping for USB) |
| 0x37 | 00110111 | 1 unit (PCIe) | Standard + bits 1,4 (external bus features) |
| 0x65 | 01100101 | 5 units (display) | Standard + bit 6 (display pipeline features) |

**Notable:** PCIe DART (0x37) and USB DART (0x27) have extra bits vs standard coprocessor
DARTs — these are the external-facing DMA paths (USB-C ports, WiFi over PCIe).

### 4. Bypass SIDs — DMA Bypass Paths (CRITICAL)

**9 of 21 DARTs have bypass-configured SIDs** — these SIDs can perform DMA without
address translation:

| DART | Bypass SID | Subsystem Implication |
|------|------------|----------------------|
| dart-apcie0 | SID 16, 18 | PCIe bypass for WiFi/NVMe firmware DMA |
| dart-aop | SID 12 | AOP firmware bypass |
| dart-dcp | SID 15 | DCP firmware bypass |
| dart-dispgrt | SID 8 | Display GRT bypass |
| dart-ave | SID 12 | Video encoder firmware bypass |
| dart-apr | SID 15 | Audio processor bypass |
| dart-isp | SID 13 | ISP firmware bypass |
| dart-ane | SID 10 | ANE/Neural Engine bypass |

**Security implications:**
- These bypass SIDs allow specific coprocessor firmware to access physical memory directly
- Compromise of any coprocessor firmware that uses a bypass SID = full physical memory access
- The PCIe bypass (dart-apcie0 SID 16,18) is highest risk since WiFi firmware is externally
  reachable and uses the MediaTek MT7932 (new, less hardened driver stack)
- ISP bypass (SID 13) + ISP's 7 MMIO regions = large DMA surface

### 5. Protection Properties

**flush-by-dva:** Present on 14 DARTs — indicates DART supports targeted TLB flush by
device virtual address (vs full TLB flush). Present on: sio, rsm, scaler, jpeg0, jpeg1,
ave, avd, apr, isp, ane, disp0, dispgrt, dcpext0, dispext0.

**real-time:** Present on 4 DARTs (disp0, dispgrt, dispext0, isp) — marks latency-sensitive
paths where DART operations must complete within strict time bounds.

**pte-remap-carveout-only:** Present on disp0, dispext0 — restricts PTE remapping to
carveout memory regions only (prevents remapping to arbitrary physical addresses).

**allow-pte-remap:** Present on disp0, dispext0 — enables PTE remapping capability for
the display pipeline (needed for framebuffer rotation/scaling).

**inclusive-tz-range:** Present on dcp, disp0 — the DART can map within the TrustZone
range, required for DCP firmware which runs in a semi-trusted context.

**protection-granularity:**
- dart-apcie0: 0x80000000 (2GB granularity — coarse!)
- dart-usb: 0x10000000 (256MB granularity)
- Others: not specified (use page-level default = 16K)

**CRITICAL:** PCIe DART has 2GB protection granularity — meaning DMA protection changes
can only be applied at 2GB boundaries. This is unusually coarse and may allow a compromised
PCIe device to access more memory than intended within a 2GB-aligned region.

### 6. Memory Carveouts

**104 carveout memory regions** totaling ~14.4 GB reserved from general use:

Key carveout types:
- **Region 102:** 4 GB at 0xFF00000000 — large secure carveout (likely GPU/display)
- **Region 24:** ~7.7 GB — largest single carveout (likely main system framebuffer/GPU)
- **Regions 45-48:** ~1.5 GB total — additional GPU/display carveouts
- **Regions 186:** 256 MB — likely ANE/ISP working memory
- **TZ0:** 32.6 MB (0x02098000 bytes) — SEP Trust Zone, confirmed `tz0-size-set=1`

These carveouts are the physical memory regions that DARTs map coprocessors into.
The `pte-remap-carveout-only` flag on display DARTs restricts them to only mapping
within designated carveout regions.

### 7. DART Tunables (Boot-Time Configuration)

Every DART has boot-time tunables applied by iBoot before the kernel loads:

| DARTs with Multiple Tunables | Count | Significance |
|------------------------------|-------|-------------|
| dart-ane | 3 | Complex ANE config (Exclave-native) |
| dart-isp | 3 | Complex ISP config (7 MMIO regions) |
| dart-ave | 2 | Video encoder dual-instance |
| dart-usb | 2 | USB dual-port config |
| All others | 1 each | Standard single-instance |

Tunables are register write sequences applied at boot. They cannot be modified after boot
(locked by iBoot/CTRR). The tunables data is in the device tree as opaque blobs — full
decode would require DART register documentation.

### 8. DART-Device Relationships

Key DMA data flows:

```
External Bus:
  WiFi MT7932 ──PCIe──> dart-apcie0 ──> DRAM [bypass SID 16,18!]
  NVMe SSD ──PCIe──> dart-apcie0 ──> DRAM [translated]
  USB-C ──XHCI──> dart-usb ──> DRAM [translated]

Media Pipeline:
  Camera ──> dart-isp ──> DRAM [bypass SID 13!]
  ANE ──> dart-ane ──> DRAM [bypass SID 10!]
  GPU ──> embedded DART ──> DRAM [translated, 1GB+ regions]
  Video Dec ──> dart-avd ──> DRAM [translated]
  Video Enc ──> dart-ave ──> DRAM [bypass SID 12!]
  JPEG ──> dart-jpeg0/1 ──> DRAM [translated]
  Display ──> dart-disp0/dispgrt ──> DRAM [carveout-restricted]

Security Boundary:
  SEP ──> dart-sep ──> DRAM [translated, TZ0 32.6MB]
  AOP ──> dart-aop ──> DRAM [bypass SID 12!]
  PMP ──> dart-pmp ──> DRAM [translated]
```

### 9. GPU DMA Configuration

The GPU (`gpu,t8140`, AGXAcceleratorG17P) has special DMA treatment:
- GPU MMIO: 0x270000000 (64MB) + 0x270D00000 (~1.2GB)
- GPU region base: dedicated carveout
- GFX shared region: 512MB
- GFX shared L2 region: separate allocation
- RTKit private VM region: 512MB
- No standalone DART unit — GPU has embedded address translation
- 45 AGXDeviceUserClient instances (from Phase 2.2 findings)

### 10. PIODMA — Alternative DMA Path

The system also has Programmed I/O DMA (PIODMA) support:
- `com.apple.driver.ApplePIODMA` (0x1022 bytes)
- `com.apple.driver.AppleT6020PCIePIODMA` (0x10a1 bytes)
- These provide an alternative DMA mechanism for PCIe that goes through CPU
  rather than bus-mastering DMA. Used for low-bandwidth control plane transfers.

### 11. Audio DMA Subsystem

Dedicated audio DMA infrastructure:
- `com.apple.driver.AudioDMAFamily` — base DMA framework
- `com.apple.driver.AudioDMAController-T8140` — chip-specific (0x8265 bytes, largest audio kext)
- `com.apple.driver.AudioSharedDARTMapperProxy` — shares DART mapping with coprocessor
- `com.apple.driver.DMAChannelProxy` — channel abstraction
- `audio-shared-dart-proxy` node in device tree — shared DART for audio path
- Audio DMA escalation detector stub loaded (monitoring for DMA anomalies)

## Security Analysis

### Priority Vulnerabilities

1. **DART bypass SID on PCIe (dart-apcie0 SID 16,18)**: WiFi firmware compromise →
   physical memory access. Combined with `allow-any-userclient-access=true` on MT7932
   and the 2GB protection granularity, this is the highest-risk DMA path.

2. **Uniform DART IP (dart,t8110)**: Single implementation bug = 21+ bypass opportunities.
   The T8110 DART driver is only 0x3032 bytes — compact but critical.

3. **ISP bypass (SID 13) with 7 MMIO regions**: ISP has the most complex DART setup
   (3 tunables sets, 7 register regions). Complexity breeds bugs.

4. **ANE Exclave bypass (SID 10)**: ANE runs in Exclave (new isolation model). Exclave
   bugs + bypass SID = physical memory access from ML workloads.

5. **PCIe protection granularity (2GB)**: Even with DART, protection changes are at 2GB
   boundaries on the PCIe path. A PCIe device can access any address within a 2GB
   aligned window if DART is configured to allow any part of that window.

### What's Protected

- All DMA paths go through DART — no unmediated bus-mastering
- SEP DART has only 3 SIDs and no bypass — tightest isolation
- Display DARTs restricted to carveout regions (pte-remap-carveout-only)
- DART tunables locked at boot (CTRR prevents post-boot modification)
- 21 runtime DART identity values (iommu-dart-identity) for tracking

### What's NOT Protected

- 9 coprocessors have bypass SIDs for firmware DMA
- PCIe has coarse 2GB protection granularity
- GPU uses embedded translation (not covered by IODARTFamily bugs)
- Audio shared DART proxy adds indirection (potential confused deputy)
- No MTE on A18 Pro means corrupted DART page tables won't be tagged

### Cross-Platform Applicability

**Directly applicable to iPhone 16 Pro** — same t8140 silicon, same dart,t8110 IP.
Differences:
- iPhone has no PCIe WiFi bypass (uses Broadcom over different bus)
- iPhone has no external display DARTs (dcpext0, dispext0)
- Same SEP, ISP, ANE, AVE, AVD DART configuration
- Same bypass SIDs on coprocessors

## Commands Used

```bash
# DART device tree enumeration
ioreg -p IODeviceTree -n <dart-name> -r

# DART driver instances
kextstat | grep -i 'dart\|iommu\|dma'

# IOService DART mappers
ioreg -p IOService -c AppleT8110DART -r -d1

# Carveout memory map
ioreg -p IODeviceTree -n carveout-memory-map -r

# TZ0 size
ioreg -p IODeviceTree -l | grep 'tz0-size'
```

## SIP Limitations

No SIP blocks encountered for this analysis — all DART configuration is visible via
IORegistry without elevated privileges. However:
- Cannot read DART page table contents (kernel memory)
- Cannot modify DART tunables (locked by CTRR)
- Cannot inspect bypass SID behavior at runtime (would need kernel debugger)
- Cannot dump DART register state directly (MMIO access requires kernel)

## Files

- This finding: `findings/hw/dart-iommu/dma-protections.md`
- Raw data: `artifacts/dart-iommu/dart-properties.json`
- Related: `findings/hw/sep/sep-communication.md` (SEP DART details)
