# Chip Identification: MacBook Air M5 (J813AP)

**Date:** 2026-03-12
**Target:** MacBook Air M5, 24 GB RAM
**Researcher workstation — not a test device**

---

## 1. Silicon Identification

| Field | Value |
|---|---|
| Brand String | Apple M5 |
| Platform Name | **t8142** |
| Chip ID (internal) | T8142 |
| Target Type | J813 |
| Target Sub-Type | J813AP |
| Model Identifier | Mac17,3 |
| Model Number | MDHK4LL/A |
| Regulatory Model | A3449 |
| Compatible | J813AP, Mac17,3, AppleARM |
| Device Type | bootrom |
| CPU Type | 16777228 (0x100000C = ARM64 + ARM64E) |
| CPU Subtype | 2 (ARM64E, v2 — FPAC) |
| CPU Family | 492472296 (0x1D5A87E8) |
| CPU Subfamily | 2 |
| Firmware Version | 13822.81.10 |
| Kernel | xnu-12377.91.3~2/RELEASE_ARM64_T8142 |
| DeviceTree | EmbeddedDeviceTrees-11156.81.3 |
| Hardware UUID | 304E85A4-3069-5F62-B455-5E364DA58B3F |

## 2. Core Topology

| Property | Value |
|---|---|
| Total Cores | 10 |
| Performance Levels | 2 |
| **P-cores (perflevel0)** | 4 physical / 4 logical ("Super" cores) |
| P-core L1I Cache | 192 KB |
| P-core L1D Cache | 128 KB |
| P-core L2 Cache | 16 MB (shared among 4 cores) |
| **E-cores (perflevel1)** | 6 physical / 6 logical |
| E-core L1I Cache | 128 KB |
| E-core L1D Cache | 64 KB |
| E-core L2 Cache | 6 MB (shared among 6 cores) |
| Threads per Core | 1 (no SMT) |
| Timer Frequency | 24 MHz |
| Cache Line Size | 128 bytes |
| Page Size | 16 KB |
| Packages | 1 |

**Note:** System Profiler labels the P-cores as "Super" rather than "Performance" — this is a naming change from M4 generation onward.

## 3. Comparison: M5 (T8142) vs A18 Pro (T8140)

| Feature | M5 (T8142) | A18 Pro (T8140) |
|---|---|---|
| Chip ID | T8142 | T8140 |
| CPU Family Hex | 0x1D5A87E8 | ~0xDA33D83D |
| Total Cores | 10 (4P + 6E) | 6 (2P + 4E) |
| P-core L2 | 16 MB | 16 MB |
| E-core L2 | 6 MB | 4 MB |
| P-core L1D | 128 KB | 128 KB |
| P-core L1I | 192 KB | 192 KB |
| SME/SME2 | Yes | Yes |
| MTE | Yes (MTE, MTE2, MTE4) | Yes |
| FEAT_SME2p1 | Yes | Likely yes |
| Page Size | 16 KB | 16 KB |
| Cache Line | 128 B | 128 B |

The T8142 (M5) is a Mac-class derivative in the same generation as the T8140 (A18 Pro). The "42" suffix follows Apple's convention where Mac chips get higher chip-id numbers vs their iPhone counterparts (e.g., M3=T8122 vs A17=T8120, M4=T8132 vs A18=T8130). The T8142 doubles the P-core count and increases E-core L2 cache, consistent with the Mac scaling pattern.

## 4. Silicon Features and Fuse State

### Security-Relevant Features

| Feature | State | Security Implication |
|---|---|---|
| `hw.features.allows_security_research` | **0 (disabled)** | Not an SRD (Security Research Device). Fuse not blown. |
| FEAT_PAuth (PAC) | Enabled | Pointer Authentication v1 |
| FEAT_PAuth2 | Enabled | Pointer Authentication v2 |
| FEAT_FPAC | Enabled | Faulting PAC — invalid PAC triggers fault (not silent) |
| FEAT_FPACCOMBINE | Enabled | Combined auth+use instructions with faulting |
| FEAT_PACIMP | Enabled | Implementation-defined PAC algorithm |
| FEAT_BTI | Enabled | Branch Target Identification |
| FEAT_MTE | Enabled | Memory Tagging Extension |
| FEAT_MTE2 | Enabled | MTE with synchronous checking |
| FEAT_MTE4 | Enabled | MTE generation 4 |
| FEAT_MTE3 | **0 (disabled)** | MTE3 asymmetric checking skipped |
| FEAT_MTE_ASYNC | **0 (disabled)** | Async MTE not available |
| FEAT_MTE_STORE_ONLY | Enabled | Store-only tag checking mode available |
| FEAT_MTE_CANONICAL_TAGS | Enabled | Canonical tag form enforced |
| FEAT_MTE_NO_ADDRESS_TAGS | Enabled | Address tags not used (TBI-style) |
| FEAT_DIT | Enabled | Data Independent Timing (constant-time crypto) |
| FEAT_SB | Enabled | Speculation Barrier |
| FEAT_CSV2 | Enabled | Cache Speculation Variant 2 mitigation |
| FEAT_CSV3 | Enabled | Cache Speculation Variant 3 mitigation |
| FEAT_SSBS | **0 (disabled)** | Speculative Store Bypass Safe not present |
| FEAT_SPECRES | **0 (disabled)** | Speculation restriction commands absent |
| FEAT_SPECRES2 | **0 (disabled)** | Speculation restriction v2 absent |

### Matrix/ML Acceleration Features

| Feature | State |
|---|---|
| FEAT_SME | Enabled |
| FEAT_SME2 | Enabled |
| FEAT_SME2p1 | Enabled |
| FEAT_SME_F64F64 | Enabled |
| FEAT_SME_I16I64 | Enabled |
| FEAT_SME_F16F16 | Enabled |
| FEAT_SME_B16B16 | Enabled |
| SME_F32F32 | Enabled |
| SME_BI32I32 | Enabled |
| SME_B16F32 | Enabled |
| SME_F16F32 | Enabled |
| SME_I8I32 | Enabled |
| SME_I16I32 | Enabled |
| SME Max SVL (bytes) | 64 (512 bits) |
| FEAT_BF16 / FEAT_EBF16 | Enabled |
| FEAT_I8MM | Enabled |

### Crypto / General ISA

| Feature | State |
|---|---|
| FEAT_AES | Enabled |
| FEAT_PMULL | Enabled |
| FEAT_SHA1 | Enabled |
| FEAT_SHA256 | Enabled |
| FEAT_SHA3 | Enabled |
| FEAT_SHA512 | Enabled |
| FEAT_CRC32 | Enabled |
| FEAT_LSE (atomics) | Enabled |
| FEAT_LSE2 | Enabled |
| FEAT_LRCPC / LRCPC2 | Enabled |
| FEAT_RPRES | Enabled |
| FEAT_CSSC | Enabled |
| FEAT_HBC | Enabled |
| FEAT_ECV | Enabled |
| FEAT_AFP | Enabled |
| FEAT_WFxT | Enabled |
| FEAT_FRINTTS | Enabled |
| FP_SyncExceptions | Enabled |

### Debug/Watchpoint Capabilities

| Feature | Count |
|---|---|
| Hardware Watchpoints | 4 |
| Hardware Breakpoints | 6 |

## 5. Key Security Research Observations

1. **FPAC is enabled (faulting PAC):** This is the strongest PAC enforcement mode. Invalid pointer authentication codes generate synchronous faults immediately. PAC bypass techniques that relied on brute-forcing or speculative non-faulting auth (pre-FPAC) are mitigated. Research should focus on PAC oracle attacks or signing gadgets.

2. **MTE is present but MTE3/MTE_ASYNC are disabled:** The chip supports MTE and MTE2 (synchronous) plus MTE4, but async checking is off. MTE_STORE_ONLY suggests Apple may be using tag checking selectively. The MTE_NO_ADDRESS_TAGS flag indicates Apple's TBI (Top Byte Ignore) scheme does not embed tags in addresses — tags are metadata-only.

3. **SPECRES/SPECRES2/SSBS all disabled:** The M5 does not expose speculation restriction primitives through sysctl. This may mean Apple relies on microarchitectural mitigations (CSV2, CSV3) rather than software-controlled speculation barriers. Spectre-variant research should focus on CSV2/CSV3 bypass potential.

4. **SME2p1 with 512-bit SVL:** Full Scalable Matrix Extension support. The 512-bit streaming vector length is a significant attack surface for side-channel research on matrix operations.

5. **Not an SRD:** `allows_security_research=0` means no JIT/debugging relaxations. Standard production security policy is enforced.

6. **T8142 kernel tag confirms chip identity:** The kernel version string `RELEASE_ARM64_T8142` in `kern.version` definitively identifies the silicon revision.

---

## Artifacts

Raw data files saved to `artifacts/air-m5/chip-id/`:
- `sysctl-full.txt` — Complete sysctl -a dump
- `ioreg-platform.txt` — IOPlatformExpertDevice registry
- `system-profiler-hw.txt` — System Profiler hardware overview
- `hw-optional-features.txt` — All hw.optional feature flags (sorted)

```json
{
  "chip_identification": {
    "collection_date": "2026-03-12",
    "device": {
      "model_name": "MacBook Air",
      "model_identifier": "Mac17,3",
      "model_number": "MDHK4LL/A",
      "regulatory_model": "A3449",
      "target_type": "J813",
      "target_sub_type": "J813AP",
      "country_of_origin": "VNM"
    },
    "silicon": {
      "brand_string": "Apple M5",
      "platform_name": "t8142",
      "chip_id": "T8142",
      "cpu_type": 16777228,
      "cpu_type_hex": "0x100000C",
      "cpu_subtype": 2,
      "cpu_family": 492472296,
      "cpu_family_hex": "0x1D5A87E8",
      "cpu_subfamily": 2,
      "kernel_release": "xnu-12377.91.3~2/RELEASE_ARM64_T8142",
      "firmware_version": "13822.81.10",
      "device_tree_tag": "EmbeddedDeviceTrees-11156.81.3"
    },
    "topology": {
      "total_cores": 10,
      "perf_levels": 2,
      "p_cores": {
        "count": 4,
        "label": "Super",
        "l1i_cache_kb": 192,
        "l1d_cache_kb": 128,
        "l2_cache_mb": 16,
        "cores_per_l2": 4
      },
      "e_cores": {
        "count": 6,
        "label": "Efficiency",
        "l1i_cache_kb": 128,
        "l1d_cache_kb": 64,
        "l2_cache_mb": 6,
        "cores_per_l2": 6
      },
      "smt": false,
      "cache_line_bytes": 128,
      "page_size_bytes": 16384,
      "timer_frequency_mhz": 24,
      "memory_gb": 24
    },
    "security_features": {
      "allows_security_research": false,
      "pac": {
        "FEAT_PAuth": true,
        "FEAT_PAuth2": true,
        "FEAT_FPAC": true,
        "FEAT_FPACCOMBINE": true,
        "FEAT_PACIMP": true
      },
      "bti": true,
      "mte": {
        "FEAT_MTE": true,
        "FEAT_MTE2": true,
        "FEAT_MTE3": false,
        "FEAT_MTE4": true,
        "FEAT_MTE_ASYNC": false,
        "FEAT_MTE_STORE_ONLY": true,
        "FEAT_MTE_CANONICAL_TAGS": true,
        "FEAT_MTE_NO_ADDRESS_TAGS": true
      },
      "speculation": {
        "FEAT_DIT": true,
        "FEAT_SB": true,
        "FEAT_CSV2": true,
        "FEAT_CSV3": true,
        "FEAT_SSBS": false,
        "FEAT_SPECRES": false,
        "FEAT_SPECRES2": false
      }
    },
    "matrix_extensions": {
      "FEAT_SME": true,
      "FEAT_SME2": true,
      "FEAT_SME2p1": true,
      "sme_max_svl_bits": 512,
      "FEAT_BF16": true,
      "FEAT_EBF16": true,
      "FEAT_I8MM": true
    },
    "debug": {
      "hardware_watchpoints": 4,
      "hardware_breakpoints": 6
    }
  }
}
```
