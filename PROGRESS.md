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

### 2026-03-12 — Phase 1.2: Device Tree Analysis Complete
- Dumped full IODeviceTree plane (7275 lines, ~130 arm-io nodes)
- Documented 9 major coprocessors: SEP, ANE, DCP, AOP (x2), ISP, GPU, SMC, MTP
- Mapped 21 DART (IOMMU) units — all using `dart,t8110` compatible
- Discovered extensive Exclave infrastructure: 16+ Exclave services
- **Key security findings:**
  - ANE runs in Exclave isolation (`ane,t8132exclave`) — newer security model
  - ISP has 7 DART units (most complex DMA topology) and 67MB MMIO region
  - `security-downgradable` = 1 in chosen node — unusual for production device
  - GPU has 32GB shared memory region — potential cross-process leakage vector
  - Dual AOP instances (aop + aop2) — iPhone heritage, both with Exclave services
  - SEP has SIKA support (SEP Integrity Key Architecture)
  - HDCP keys managed by SEP (hdcp-parent points to SEP)
  - `exclaves-test` node present — Exclave framework under active development
  - DRAM at high address (0x100000000000) — 48-bit physical address space
- Wireless: BCM4387 WiFi (PCIe), Bluetooth n88
- Memory: 8GB LPDDR5, Hynix vendor
- Artifacts: full dump, arm-io listing, compatible strings, chosen node, structured JSON

## Key Findings
- **A18 Pro = t8140**: Same silicon in MacBook Neo and iPhone 16 Pro. Mac provides more permissive research surface.
- **FPAC + BTI + PAC2**: Full hardware CFI stack. Exploitation requires signing gadgets or architectural bypasses.
- **No MTE**: Apple continues to not enable hardware memory tagging despite silicon support in the ARM spec.
- **SME/SME2 enabled**: New matrix extension with 512-bit SVL. Context management is a potential attack surface.
- **E-core underclocking**: Mac E-cores appear capped at ~1.47 GHz vs ~2.42 GHz on iPhone — thermal/power profile difference.
- **Exclave framework**: 16+ services in a new coprocessor isolation model. ANE and ISP run natively in Exclaves.
- **21 DART units**: Extensive IOMMU coverage; all share `dart,t8110` IP — single vulnerability affects all.
- **ISP = largest MMIO**: 67MB MMIO region with 7 DARTs — most complex DMA topology on the SoC.
- **security-downgradable = 1**: Chosen node flag allowing security downgrade — needs deeper investigation.
- **GPU shared region**: 32GB shared memory region is a potential inter-process data leakage vector.

### 2026-03-12 — Infrastructure Hardening (human + agent session)
- Built autonomous research loop (`scripts/research-loop.sh`):
  - Restart-with-state pattern: reads RESEARCH_STATE.md each iteration, fresh context
  - caffeinate to prevent sleep, git cleanup before/after iterations
  - Graceful quota handling: 3 consecutive failures → stop with backoff
  - Push to GitHub every 3 successful iterations
  - Heartbeat file (`.research-heartbeat`) for external monitoring
- Cron automation:
  - `check-research-agent.sh` every 5 min — auto-restarts loop in tmux if not running
  - `backup-to-external.sh` every 15 min — rsync ~/code to /Volumes/r_d (4TB ExFAT)
  - `disable-crons.sh` to tear down when research completes
- Installed Claudeception for autonomous skill extraction
- RESEARCH_STATE.md supports inflight task addition (loop picks up new tasks next iteration)
- In-progress marker `[~]` prevents duplicate work across iterations
- Added Phase 3.4: ANE Deep Dive (9 tasks) based on maderix/ANE and eiln/ane prior work

## Decisions Log
| Date | Decision | Reasoning |
|------|----------|-----------|
| 2026-03-12 | Software-first approach | Exhaust OS-level research before hardware probing |
| 2026-03-12 | Restart-with-state loop | Fresh context per iteration beats one long degrading session |
| 2026-03-12 | Build tools as needed | Custom tools get registered and documented for reuse |

## Dead Ends
(Documented so we don't revisit them)
