# DART Bypass SID Analysis — A18 Pro (t8140)

## Phase 7.5 — Deep analysis of bypass SIDs, DAPF coverage, and userspace reachability

## Summary

Deep analysis of all 21 DART IOMMU units reveals **7 DARTs with 9 bypass SIDs** that allow
coprocessor firmware to perform DMA without address translation — i.e., direct physical memory
access. **13 of 21 DARTs lack DAPF hardware address filtering**, including the highest-risk
PCIe DART. No userspace-reachable path can directly trigger bypass SID DMA — bypass SIDs are
firmware-only. However, coprocessor firmware compromise (especially WiFi) escalates immediately
to full physical memory access.

**CORRECTION:** Phase 3.2 had 3 errors in the bypass SID map. This analysis re-verified all
bypass properties directly from the IODeviceTree and corrected them.

## Corrected Bypass SID Map

| DART | Bypass SIDs | DAPF | Subsystem | Risk |
|------|-------------|------|-----------|------|
| dart-apcie0 | **16, 18** | **NO** | PCIe (WiFi/NVMe) | **CRITICAL** |
| dart-aop | 12 | YES | Always-On Processor | Medium |
| dart-dcp | 15 | YES | Display Co-Processor | Low |
| dart-dispgrt | 8 | **NO** | Display GRT | Low |
| dart-ave | 12 | YES (inst-1) | Video Encoder (AVE2) | Medium |
| dart-isp | **15** | YES | Image Signal Processor | Medium |
| dart-ane | **10, 13** | YES | Apple Neural Engine | Medium |

### Corrections from Phase 3.2

| Item | Phase 3.2 (incorrect) | Phase 7.5 (verified) | Source |
|------|----------------------|----------------------|--------|
| dart-isp bypass SID | SID 13 | **SID 15** | `ioreg -n dart-isp` shows `"bypass-15"` |
| dart-ane bypass SIDs | SID 10 only | **SID 10 AND 13** | `ioreg -n dart-ane` shows both `"bypass-10"` and `"bypass-13"` |
| dart-apr bypass SID | SID 15 | **NONE** | `ioreg -n dart-apr` has no bypass property |
| Total DARTs with bypass | 9 (incl. dart-apr) | **7** (dart-apr removed) | Direct device tree verification |

## PCIe DART Bypass SID 16/18 — Detailed Analysis

### Mapper-to-SID Mapping

dart-apcie0 has 3 kernel-managed mappers and 2 bypass SIDs:

```
dart-apcie0 (PCIe)
├── mapper-apcie0-wlan   → reg=0x01 → SID 1  → TRANSLATED (kernel-managed)
├── mapper-apcie0-bt     → reg=0x02 → SID 2  → TRANSLATED (kernel-managed)
├── mapper-apcie0-piodma → reg=0x11 → SID 17 → TRANSLATED (kernel-managed)
├── [SID 16]             → BYPASS — no mapper — firmware/hardware direct access
└── [SID 18]             → BYPASS — no mapper — firmware/hardware direct access
```

**Key insight:** Bypass SIDs 16 and 18 are NOT assigned to any IODARTMapper instance.
The kernel does not control these DMA paths. They are configured at boot by iBoot tunables
and used by PCIe hardware or coprocessor firmware for direct physical memory DMA.

### Protection Properties

- **protection-granularity: 0x80000000 (2 GB)** — DMA protection changes can only be applied
  at 2GB boundaries. A device using a bypass SID has unrestricted access.
- **No DAPF** — No hardware address filtering. DART page table enforcement is the only protection,
  and bypass SIDs skip page table translation entirely.
- **vm-offset: 0x0000000800000000** — Virtual address space starts at 32 GB
- **vm-size: 0x0000003FE0000000** — ~255 GB virtual address space available
- **sid-count: 19** — 19 SID slots configured in hardware

### Which Devices Use Bypass SIDs?

The bypass SIDs are NOT used by the named PCIe devices (WiFi/BT/NVMe). They appear to be
reserved for:

1. **PCIe controller DMA** — The AppleT8140PCIeC host bridge may use bypass SIDs for its own
   controller operations (configuration space access, MSI delivery)
2. **NVMe DMA** — The SSD controller (SanDisk S5E) could use bypass SIDs for high-performance
   data path DMA, bypassing DART translation overhead
3. **Firmware boot-time DMA** — iBoot or early firmware may configure bypass SIDs for boot-time
   data transfers that complete before the kernel loads

**Attack scenario:** A compromised WiFi firmware (MT7932) may be able to reconfigure its PCIe
endpoint to assert a bypass SID (16 or 18) instead of its assigned translated SID (1). This
depends on whether the PCIe controller enforces SID assignment per-endpoint or allows endpoint
self-selection. On ARM systems with PCIe, the SID typically comes from the PCIe requester ID
mapping configured in the DART — but bypass SIDs bypass this mapping entirely. If the MT7932
can craft TLPs with a requester ID that maps to SID 16/18, it gets full physical memory access.

### DMA Access Granted by Bypass SIDs

Bypass SIDs skip DART address translation. The device performs DMA using physical addresses
directly. This grants:

- Read/write access to ALL physical memory (including kernel text, page tables, SPTM)
- Access to other coprocessor carveout regions
- Access to SEP TZ0 region (32.6 MB) — though SEP has its own DART enforcement
- Access to DART control registers themselves (potential to reconfigure other DARTs)

The only hardware protection against bypass SID abuse is DAPF (Device Address Protection
Filters) — and dart-apcie0 has **no DAPF**.

## ANE DART Bypass SIDs — Corrected Analysis

dart-ane has **two** bypass SIDs (previously only one was documented):

```
dart-ane (Apple Neural Engine)
├── mapper-ane       → reg=0x00 → SID 0  → TRANSLATED (retain=1039, heavily used)
├── mapper-ane-iso1  → reg=0x01 → SID 1  → TRANSLATED (Exclave isolation)
├── mapper-ane-iso2  → reg=0x02 → SID 2  → TRANSLATED (Exclave isolation)
├── mapper-ane-iso3  → reg=0x03 → SID 3  → TRANSLATED (Exclave isolation)
├── mapper-ane-iso4  → reg=0x04 → SID 4  → TRANSLATED (Exclave isolation)
├── mapper-ane-iso5  → reg=0x05 → SID 5  → TRANSLATED (Exclave isolation)
├── mapper-ane-iso6  → reg=0x06 → SID 6  → TRANSLATED (Exclave isolation)
├── mapper-ane-iso7  → reg=0x07 → SID 7  → TRANSLATED (Exclave isolation)
├── mapper-ane-mpm   → reg=0x0B → SID 11 → TRANSLATED (retain=1032, heavily used)
├── [SID 10]         → BYPASS — firmware direct access
├── [SID 13]         → BYPASS — firmware direct access
└── [SID 15]         → configured but not bypass, not mapped — unused?
```

**Security note:** ANE runs in Exclave (ane,t8132exclave). The 7 isolation mappers (iso1-7)
are Exclave compartments. The bypass SIDs (10, 13) are presumably used by ANE firmware for
direct memory access during ML inference. ANE is accessible to ANY app via DirectPathClient
(no entitlement required) — but app code goes through the translated SID 0 mapper, not the
bypass SIDs. The bypass SIDs would only be exploitable if ANE firmware itself is compromised.
ANE has DAPF, which provides some hardware address filtering as a secondary protection.

## Userspace Reachability Analysis

### Direct DART Access — BLOCKED

All DART and mapper UserClients are privilege-gated:

```
IODARTClient:       21/21 return kIOReturnNotPrivileged (0xe00002c2)
IODARTMapperClient:  5/5 return kIOReturnNotPrivileged (0xe00002c2)
```

No unprivileged process can directly configure DART mappings or trigger bypass SID DMA.

### Indirect Paths — All Use Translated SIDs

| Userspace API | Kernel Path | DART Mapper | SID | Bypass? |
|--------------|-------------|-------------|-----|---------|
| IOSurface framework | IOSurfaceRoot → kernel DART map | Various (per consumer) | Translated | NO |
| Metal framework | AGXDeviceUserClient → GPU DART | Embedded GPU DART | Translated | NO |
| ANE DirectPath | ANEDirectPathClient → aned → DART | mapper-ane (SID 0) | Translated | NO |
| Camera (CoreMedia) | cameracaptured → ISP driver → DART | mapper-isp (SID 0) | Translated | NO |
| Video decode | VTDecompressionSession → AVD → DART | mapper-avd (SID 0) | Translated | NO |
| Audio playback | coreaudiod → AudioDMA → DART | mapper-apr (SID 0) | Translated | NO |

**Conclusion:** No userspace API can trigger DMA through a bypass SID. All userspace-initiated
DMA goes through kernel-managed DART mappers with full address translation.

### Firmware Compromise Paths to Bypass SID DMA

Bypass SIDs become exploitable when coprocessor firmware is compromised:

| Attack Path | Bypass SID | Prerequisite | Difficulty |
|-------------|-----------|--------------|------------|
| WiFi firmware RCE → PCIe bypass | SID 16/18 | Remote WiFi exploit | **HIGH VALUE** — remote, no auth, no DAPF |
| ANE model poisoning → Exclave escape | SID 10/13 | Exclave firmware bug + model | HIGH — requires Exclave escape |
| ISP exploit via camera | SID 15 | Camera access + ISP FW bug | MEDIUM — needs camera entitlement |
| AOP exploit via sensor | SID 12 | Always-on sensor chain bug | MEDIUM — AOP runs always-on |
| Video encoder exploit | SID 12 | Media encoding + AVE2 FW bug | LOW — limited external input |
| DCP/display exploit | SID 15/8 | Display pipeline bug | LOW — limited input surface |

## DAPF (Device Address Protection Filters) Coverage

### What is DAPF?

DAPF provides hardware address range filtering as a secondary protection layer on top of DART
page table translation. Even if a bypass SID skips translation, DAPF can restrict which physical
address ranges are accessible. DAPF rules are configured at boot by iBoot and locked by CTRR.

### DAPF Coverage Map

| DART | Has DAPF | Instances | Has Bypass SID | Risk Assessment |
|------|----------|-----------|----------------|-----------------|
| dart-apcie0 | **NO** | — | YES (16, 18) | **CRITICAL** — bypass + no DAPF |
| dart-aop | YES | 1 | YES (12) | Mitigated — bypass but DAPF present |
| dart-pmp | YES | 1 | NO | Protected |
| dart-sep | **NO** | — | NO | Acceptable — no bypass SID |
| dart-sio | **NO** | — | NO | Acceptable — no bypass SID |
| dart-rsm | **NO** | — | NO | Acceptable — no bypass SID |
| dart-mtp | YES | 1 | NO | Protected |
| dart-usb | **NO** | — | NO | **Notable** — external bus, no DAPF |
| dart-dcp | YES | 1 | YES (15) | Mitigated — bypass but DAPF present |
| dart-disp0 | **NO** | — | NO | Has pte-remap-carveout-only instead |
| dart-dispgrt | **NO** | — | YES (8) | **Moderate** — bypass + no DAPF |
| dart-dcpext0 | YES | 1 | NO | Protected |
| dart-dispext0 | **NO** | — | NO | Has pte-remap-carveout-only instead |
| dart-scaler | **NO** | — | NO | Acceptable — no bypass SID |
| dart-jpeg0 | **NO** | — | NO | Acceptable — no bypass SID |
| dart-jpeg1 | **NO** | — | NO | Acceptable — no bypass SID |
| dart-ave | YES | 1 (inst-1) | YES (12) | Mitigated — bypass but DAPF present |
| dart-avd | **NO** | — | NO | **Notable** — video decoder, no DAPF |
| dart-apr | **NO** | — | NO | Acceptable — no bypass SID |
| dart-isp | YES | 1 | YES (15) | Mitigated — bypass but DAPF present |
| dart-ane | YES | 1 | YES (10, 13) | Mitigated — bypass but DAPF present |

### Summary

- **8 DARTs WITH DAPF:** aop, pmp, mtp, dcp, dcpext0, ave (inst-1), isp, ane
- **13 DARTs WITHOUT DAPF:** apcie0, sep, sio, rsm, usb, disp0, dispgrt, dispext0, scaler, jpeg0, jpeg1, avd, apr

### Critical Gaps

1. **dart-apcie0 (PCIe): bypass SIDs 16/18 + NO DAPF + 2GB granularity**
   - This is the single most dangerous DART configuration on the SoC
   - A compromised WiFi/NVMe firmware using bypass SIDs has ZERO hardware protection
   - No secondary defense (DAPF) and coarse protection granularity
   - The only mitigation is PCIe requester ID → SID mapping enforcement in the DART hardware

2. **dart-dispgrt: bypass SID 8 + NO DAPF**
   - Display GRT uses bypass SID without DAPF
   - Lower risk: DCP is internal, not remotely reachable
   - But DCP compromise via HDCP or display connector → bypass SID 8 → full memory

3. **dart-usb: NO DAPF on external bus**
   - USB DART has no bypass SIDs but also no DAPF
   - USB device DMA is translated but without secondary address filtering
   - USB devices are external/untrusted — DAPF absence is notable

4. **dart-avd: NO DAPF on video decoder**
   - AVD processes untrusted video content from network/files
   - No bypass SIDs, but no DAPF secondary protection either
   - Historical target (Natalie Silvanovich, Ian Beer) — see Phase 7.6

## Security Analysis

### Bypass SID Architecture

The bypass SID design on A18 Pro follows the pattern of all Apple Silicon: coprocessor firmware
needs direct physical memory access for performance (DMA without translation overhead). The
bypass SIDs are:

1. **Not assigned to kernel-managed DART mappers** — they sit alongside translated mappers
2. **Configured at boot** by iBoot tunables and locked by CTRR
3. **Used by coprocessor firmware** for their internal DMA operations
4. **Not triggerable from userspace** — userspace APIs always use translated mappers

### The PCIe Gap

The combination of factors on dart-apcie0 creates the highest-risk DMA path:

```
WiFi MT7932 (untrusted, externally reachable)
    │
    ├── Normal path: SID 1 → DART translation → restricted memory
    │
    └── If firmware compromised:
        └── SID 16/18 → BYPASS → ALL physical memory
            └── No DAPF → no secondary filter
                └── 2GB granularity → no fine-grained restriction
```

Compare with ANE, which has similar bypass SIDs but better protection:

```
ANE (not externally reachable, Exclave-isolated)
    │
    ├── Normal path: SID 0 → DART translation → restricted memory
    │
    └── If Exclave firmware compromised:
        └── SID 10/13 → BYPASS → physical memory
            └── DAPF → hardware address filtering (secondary protection)
```

### Shared DART Control Register

All 21 DARTs map a shared 16KB page at physical address 0x30079C000 (from Phase 3.2).
If a bypass SID grants access to this address, a compromised coprocessor could potentially
reconfigure OTHER DARTs — creating a lateral movement path between coprocessors.

### Cross-Platform Applicability

Identical to iPhone 16 Pro (same t8140 silicon, same dart,t8110 IP), EXCEPT:
- iPhone has no PCIe WiFi (uses Broadcom over different bus) — dart-apcie0 config differs
- iPhone has no external display DARTs
- Same ANE, ISP, AOP, AVE, DCP bypass SID configuration
- Same DAPF coverage/gaps

## Commands Used

```bash
# Verify bypass properties from device tree
ioreg -p IODeviceTree -n dart-apcie0 -r | grep bypass
ioreg -p IODeviceTree -n dart-ane -r | grep bypass

# Check DAPF coverage for all DARTs
ioreg -p IODeviceTree -n <dart-name> -r | grep dapf-instance

# Test DART UserClient access
IOServiceOpen(AppleT8110DART, ..., 0, &conn) → 0xe00002c2 (NotPrivileged)
IOServiceOpen(IODARTMapper, ..., 0, &conn) → 0xe00002c2 (NotPrivileged)

# Map PCIe mapper SID assignments
ioreg -p IOService -n mapper-apcie0-wlan -r | grep reg  → SID 1
ioreg -p IOService -n mapper-apcie0-bt -r | grep reg    → SID 2
ioreg -p IOService -n mapper-apcie0-piodma -r | grep reg → SID 17
```

## SIP Limitations

No SIP blocks for this analysis. However:
- Cannot read DART page table contents or bypass SID register state (kernel memory)
- Cannot verify whether PCIe hardware enforces SID assignment per-endpoint
- Cannot test bypass SID behavior at runtime (would need kernel debugger)
- Cannot dump DAPF filter rules (opaque boot-time blobs)

## Files

- This finding: `findings/hw/dart-bypass-sid-analysis.md`
- Updated artifact: `artifacts/dart-iommu/dart-bypass-sid-corrected.json`
- Probe tool: `/tmp/dart_probe.c` (IODARTClient access test)
- Related: `findings/hw/dart-iommu/dma-protections.md` (Phase 3.2, contains errors corrected here)
