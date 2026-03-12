# Chip Identification — Apple A18 Pro (MacBook Neo)

**Date:** 2026-03-12
**Target:** MacBook Neo (Mac17,5 / J700AP)

## Summary

The MacBook Neo contains an Apple A18 Pro SoC (internal codename **t8140**), the first A-series chip used in a Mac laptop. This is the same silicon used in iPhone 16 Pro, adapted with Mac-specific firmware and device tree configuration.

## Identification Data

| Property | Value | Source |
|----------|-------|--------|
| Chip Name | Apple A18 Pro | `machdep.cpu.brand_string` |
| SoC Codename | t8140 | IOPlatformExpertDevice `platform-name` |
| Board ID | J700AP | IOPlatformExpertDevice `target-sub-type` |
| Model Identifier | Mac17,5 | system_profiler |
| Model Name | MacBook Neo | system_profiler |
| Model Number | MHFG4 | IOPlatformExpertDevice `model-number` |
| Regulatory Model | A3404 | IOPlatformExpertDevice `regulatory-model-number` |
| Compatible | J700AP, Mac17,5, AppleARM | IOPlatformExpertDevice `compatible` |
| CPU Family | 0x75D4ACB9 (1976872121) | `hw.cpufamily` |
| CPU Subfamily | 1 | `hw.cpusubfamily` |
| CPU Type | 16777228 (ARM64) | `hw.cputype` |
| CPU Subtype | 2 | `hw.cpusubtype` |
| Chip Revision | 0x11 (B1) | IORegistry `chip-revision` |
| Fuse Revision | 1 | IORegistry `fuse-revision` |
| Product ID | 0x12A0 | IORegistry `product-id` |
| Device Tree Tag | EmbeddedDeviceTrees-11156.81.3 | IOPlatformExpertDevice |
| System Firmware | 13822.81.10 | system_profiler |
| Device Type | bootrom | IOPlatformExpertDevice |

## Core Topology

| Parameter | Value |
|-----------|-------|
| Total Cores | 6 (2 Performance + 4 Efficiency) |
| P-core Cluster | 2 cores sharing 16 MB L2 |
| E-core Cluster | 4 cores sharing 4 MB L2 |
| P-core L1D Cache | 128 KB |
| P-core L1I Cache | 192 KB |
| E-core L1D Cache | 64 KB |
| E-core L1I Cache | 128 KB |
| Cache Line Size | 128 bytes |
| Page Size | 16384 (16 KB) |
| Memory | 8 GB (8,589,934,592 bytes) |

### DVFS States (P-core, voltage-states5)

P-core DVFS table has 17 operating points. Using frequency multiplier analysis (highest raw value 88,086 maps to ~4.05 GHz based on known A18 Pro specs), the P-cores scale from **~0.75 GHz to ~4.05 GHz** across a voltage range of **585–995 mV**.

| Raw Freq | Est. Frequency | Voltage (mV) |
|----------|---------------|---------------|
| 88,086 | ~4.05 GHz | 585 |
| 52,012 | ~2.39 GHz | 630 |
| 40,454 | ~1.86 GHz | 670 |
| 33,711 | ~1.55 GHz | 680 |
| 29,843 | ~1.37 GHz | 705 |
| 26,511 | ~1.22 GHz | 740 |
| 16,205 | ~0.75 GHz | 995 |

*Note: DVFS table is sorted highest-frequency-first with lowest-voltage-first (inverted — high freq = low voltage entry). This is the typical Apple PMGR encoding where high-performance states are voltage-optimized.*

### DVFS States (E-core, voltage-states9)

E-core DVFS table uses a different encoding (values appear to be in Hz directly). 16 entries with paired states at each voltage level, max ~1.47 GHz.

| Frequency | Voltage (mV) |
|-----------|--------------|
| 1,470 MHz | 925 |
| 1,338 MHz | 855 |
| 1,278 MHz | 840 |
| 1,170 MHz | 805 |
| 1,056 MHz | 755 |
| 952 MHz | 755 |
| 928 MHz | 720 |
| 796 MHz | 675 |
| 618 MHz | 630 |
| 492 MHz | 610 |
| 338 MHz | 590 |

## ARM Feature Flags (Security-Relevant)

### Pointer Authentication (PAC)
- **FEAT_PAuth:** Enabled
- **FEAT_PAuth2:** Enabled
- **FEAT_PACIMP:** Enabled (implementation-defined algorithm)
- **FEAT_FPAC:** Enabled (faulting PAC — invalid PAC causes fault immediately)
- **FEAT_FPACCOMBINE:** Enabled

PAC is fully hardened with FPAC — a failed PAC check generates an immediate fault rather than corrupting the pointer. This is the strongest PAC configuration available.

### Memory Tagging Extension (MTE)
- **FEAT_MTE through MTE4:** All disabled (0)
- **No MTE support** — This means hardware-assisted memory safety tagging is not available.

This is notable: MTE is available in Armv8.5-A and later, and the A18 Pro has many v8.5+ features. Apple has consistently chosen not to enable MTE.

### Speculation Barriers
- **FEAT_CSV2:** Enabled (cache speculation variant 2)
- **FEAT_CSV3:** Enabled (cache speculation variant 3)
- **FEAT_SB:** Enabled (speculation barrier)
- **FEAT_DIT:** Enabled (data-independent timing)
- **FEAT_SSBS:** Disabled (speculative store bypass safe)
- **FEAT_SPECRES/SPECRES2:** Disabled

### Scalable Matrix Extension (SME)
- **FEAT_SME:** Enabled
- **FEAT_SME2:** Enabled
- **SME max SVL:** 64 bytes (512 bits)
- SME sub-features: F64F64, I16I64, B16F32, BI32I32, F16F32, F32F32, I16I32, I8I32

SME/SME2 is significant — this is a relatively new ARM extension for matrix operations. The attack surface of SME context management (particularly around context switches and lazy save/restore) could be interesting.

### Branch Target Identification
- **FEAT_BTI:** Enabled (forward-edge CFI)

### Other Notable Features
- **FEAT_WFxT:** Enabled (WFE/WFI with timeout)
- **FEAT_ECV:** Enabled (enhanced counter virtualization)
- **FEAT_CSSC:** Disabled (common short sequence compression)
- **FEAT_HBC:** Disabled (hinted conditional branches)

## Comparison: A18 Pro in MacBook Neo vs iPhone 16 Pro

| Aspect | MacBook Neo | iPhone 16 Pro (known) |
|--------|------------|----------------------|
| SoC | t8140 | t8140 |
| P-cores | 2 | 2 |
| E-cores | 4 | 4 |
| P-core Max Freq | ~4.05 GHz | ~4.04 GHz |
| E-core Max Freq | ~1.47 GHz | ~2.42 GHz* |
| RAM | 8 GB | 8 GB |
| Board | J700AP | D94AP |
| GPU Cores | TBD | 6 |
| Neural Engine | TBD | 16-core |

*\*The E-core frequency difference is notable and needs further investigation. The MacBook Neo may use a different thermal/power profile that constrains E-core frequency, or the DVFS table encoding may differ.*

## Security Implications

1. **FPAC enabled**: Strongest PAC config — attackers cannot silently forge PAC signatures. Any PAC bypass must be a direct FPAC fault bypass or requires finding a signing gadget.

2. **No MTE**: Hardware memory tagging is unavailable, so memory corruption bugs remain exploitable through traditional techniques. Software mitigations (ASan in debug, malloc hardening) are the only defense.

3. **SME/SME2 presence**: New architectural state that must be correctly managed across context switches, sandboxes, and VM boundaries. Potential for state leakage between security domains.

4. **BTI enabled**: Combined with PAC, provides both forward-edge (BTI) and backward-edge (PAC) control flow integrity in hardware.

5. **Same silicon as iPhone**: Vulnerabilities found in A18 Pro on iPhone are directly applicable to MacBook Neo and vice versa. The Mac environment may provide a more permissive research surface (no SEP-enforced code signing for userspace research tools).

6. **No SPECRES**: Speculation resource management is not available, meaning software mitigations are needed for any speculation-based attacks.

## Raw Artifacts

- `artifacts/chip-id/sysctl-hw.txt` — Full hardware sysctl dump
- `artifacts/chip-id/ioplatform-expert.txt` — IOPlatformExpertDevice properties
- `artifacts/chip-id/arm-features.json` — Structured ARM feature flag data
