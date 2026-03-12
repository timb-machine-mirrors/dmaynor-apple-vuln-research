# Apple Silicon Vulnerability Research — A18 Pro (MacBook Neo)

## Project Purpose
Systematic security research of the MacBook Neo (A18 Pro) — the first A-series chip in a Mac laptop.
This is a dedicated R&D machine. All research is authorized.

## Research Approach
- Research drives skills, not the other way around. Extract skills at natural pause points.
- Software-first: exhaust OS-level research before hardware probing.
- Document everything. Every finding, dead end, and decision gets recorded.
- When we need a tool, build it first if practical. Register it in `tools/registry/TOOL_REGISTRY.md`.

## Repository Structure
```
findings/          — Research findings organized by layer
  hw/              — Hardware-layer findings
  os/              — OS-layer findings
  analysis/        — Cross-cutting analysis and diffs
artifacts/         — Raw dumps, binary artifacts, exported data
tools/             — Custom tools and tool registry
  registry/        — Tool documentation and metadata
  custom/          — Custom-built research tools
docs/              — Design docs, specs, research plans
scripts/           — Automation scripts (loop, orchestration)
```

## Research Loop
This project uses a restart-with-state research loop:
1. Read `RESEARCH_STATE.md` for current progress
2. Pick next pending task
3. Research, document findings, commit
4. Update `RESEARCH_STATE.md` and `PROGRESS.md`
5. Exit cleanly — loop restarts with fresh context

State files:
- `RESEARCH_STATE.md` — machine-readable task tracking (what's done, what's next)
- `PROGRESS.md` — human-readable summary of all work done
- `RESEARCH_PROMPT.md` — the prompt fed to each loop iteration

## Conventions
- Findings are markdown with structured JSON artifacts where machine-parseable data is needed
- Commit frequently with descriptive messages
- Use agents for parallel research — orchestration agent dispatches, document agent writes
- Skill family namespace: `apple-vuln-research-*` with `{chip}-{os}-{hw|os}` qualifiers
- Custom tools go in `tools/custom/<tool-name>/` with docs in `tools/registry/`

## Hardware
- **Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), 6 cores (2P+4E), 8GB RAM, macOS 26 Tahoe (25D2140)
- **Baselines:** MacBook Air M5 (clean, unopened), MacBook Air M3
- **Lab equipment:** Saleae 16/16, Rigol oscilloscope, Tigard, Bus Pirate v3/v5, Dreamscope

## Cross-Platform Research Strategy
The A18 Pro (t8140) is identical silicon to iPhone 16 Pro. MacBook Neo serves as an iPhone research proxy:
- **Shared**: kernel, IOKit, DART, SEP, ANE, GPU, ISP silicon and drivers (42 iOS-shared kexts = 17%)
- **Mac advantages**: no app sandbox by default, dtrace/lldb/kperf available, SIP can be disabled, DriverKit debuggable in userspace
- **Porting barriers**: iPhone has stricter entitlement checks, app sandbox limits service reach, no permissive boot
- **Mac-only surfaces**: MediaTek MT7932 WiFi/BT (iPhone uses Broadcom)
- **Strategy**: develop and test IOKit/Mach/kernel primitives on Mac where you have visibility, then assess iPhone applicability

## Priority Attack Surfaces
1. 240 unprotected UserClients (only 7 entitlements gate any)
2. MediaTek MT7932 WiFi/BT (first MTK in Mac, test-driver entitlement in prod BT)
3. Apple Intelligence (29+ services, 12+ daemons, tool-calling framework)
4. Exclave framework (16+ services, active development)
5. 21 DART units (all `dart,t8110` — single bug affects all coprocessors)
6. ISP (67MB MMIO, 7 DARTs, firmware loads pre-kernel)
7. Video codecs AVE2+AVD (1.6MB combined, historical targets)
8. AGXDeviceUserClient (45 instances, complex GPU interface)

## Safety Rules
- Don't brick the machine. Observe first, modify carefully.
- No SIP disabling, kernel modifications, or firmware writes without explicit human approval.
- Flag risky operations and skip them if running autonomously.
- **EXCLUDE /Volumes/r_d from all research.** That drive is for backups only — not a research target.
