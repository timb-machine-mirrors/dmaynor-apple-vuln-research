# Research Progress

## Timeline

### 2026-03-12 — Project Setup
- Created research repository and directory structure
- Established research methodology: restart-with-state loop
- Defined 5-phase research plan
- Set up tooling: Claudeception for skill extraction, research loop for autonomy
- Initial hardware profile captured via system_profiler

### 2026-03-12 — Phase 1.1: Chip Identification Complete
- Identified SoC as t8140 (A18 Pro), board J700AP, silicon revision B1 (0x11)
- Mapped core topology: 2P-cores (~4.05 GHz max, 128KB/192KB L1, 16MB L2) + 4E-cores (~1.47 GHz max, 64KB/128KB L1, 4MB L2)
- Extracted full DVFS tables: 17 P-core states (585–995 mV), 16 E-core states (590–925 mV)
- Confirmed same silicon as iPhone 16 Pro (t8140) — cross-device vulnerability applicability
- **Key security findings:**
  - FPAC enabled (strongest PAC — faults on invalid signatures)
  - No MTE (memory tagging disabled despite Armv8.5+ feature support)
  - SME/SME2 present (new attack surface for state leakage)
  - BTI enabled (forward-edge CFI)
  - No SSBS, no SPECRES (limited speculation mitigation hardware)
- E-core max frequency (~1.47 GHz) significantly lower than iPhone 16 Pro (~2.42 GHz) — needs investigation
- Artifacts saved: sysctl dump, IOPlatformExpertDevice properties, structured ARM features JSON

## Key Findings
- **A18 Pro = t8140**: Same silicon in MacBook Neo and iPhone 16 Pro. Mac provides more permissive research surface.
- **FPAC + BTI + PAC2**: Full hardware CFI stack. Exploitation requires signing gadgets or architectural bypasses.
- **No MTE**: Apple continues to not enable hardware memory tagging despite silicon support in the ARM spec.
- **SME/SME2 enabled**: New matrix extension with 512-bit SVL. Context management is a potential attack surface.
- **E-core underclocking**: Mac E-cores appear capped at ~1.47 GHz vs ~2.42 GHz on iPhone — thermal/power profile difference.

## Decisions Log
| Date | Decision | Reasoning |
|------|----------|-----------|
| 2026-03-12 | Software-first approach | Exhaust OS-level research before hardware probing |
| 2026-03-12 | Restart-with-state loop | Fresh context per iteration beats one long degrading session |
| 2026-03-12 | Build tools as needed | Custom tools get registered and documented for reuse |

## Dead Ends
(Documented so we don't revisit them)
