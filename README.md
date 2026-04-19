# Apple Silicon Vulnerability Research — A18 Pro (MacBook Neo)

Systematic security research targeting Apple's A18 Pro chip (MacBook Neo / Mac17,5) — the first A-series SoC shipped in a Mac laptop. The MacBook Neo is used as an authorized Apple Security Research Device (SRD) and doubles as a high-visibility proxy for iPhone 16 Pro research, since A18 Pro is identical silicon across both product lines.

**Status (2026-04-15):** Post-Phase-36 verification/synthesis is active, with live MT7932 firmware observability captures and ongoing vulnerability triage.

## Research Highlights

- **47 confirmed vulnerabilities** across kernel, drivers, coprocessors, and userspace services
- **Severity distribution:** 5 CRITICAL, 8 HIGH (from current confirmed set)
- **6 formal security reports** prepared for Apple Security Research (4 submitted; 2 pending submission)
- **88 custom tool directories** in `tools/custom/` (**73 registered** in `tools/registry/TOOL_REGISTRY.md`)
- **729+ completed research tasks** across 36+ phases and post-phase verification iterations
- **Cross-platform coverage**: 42 kexts shared between macOS and iOS (17% of total), enabling Mac-developed primitives to be assessed for iPhone applicability

### Latest Findings (2026-04-15)

- **V-047 (CRITICAL):** AppleJPEGDriver kernel panic reachable from unprivileged processes (`findings/os/V-047-applejpegdriver-kernel-panic.md`)
- **MT7932 firmware symbolication breakthrough:** world-readable idxlog with 3,312 entries enabling direct source-file:line mapping, including V-053 neighborhood (`findings/hw/wifi/mt7932-firmware-static-analysis.md`)
- **Kernel log exposure survey:** 30+ subsystems leaking security-relevant state, including camera-use observation and SEP operation metadata (`findings/os/dmesg-kernel-log-leak-survey-2026-04-15.md`)
- **Cross-cutting synthesis:** MT7932 observability primitive formalized as observe→symbolicate→correlate workflow (`findings/analysis/mt7932-firmware-observability-primitive.md`)

### Filed Reports

| # | Finding | CVSS | Status |
|---|---------|------|--------|
| 1 | TXM kernel panic via AMFI UserClient sel 16 — bricked M5 Air | 7.7 High | Submitted 2026-03-14 |
| 2 | MT7932 BT DEXT kernel panic (3 vectors) | 7.5 High | Submitted 2026-03-14 |
| 3 | Apple Intelligence preference injection (19 injectable prefs, debug keys in prod) | 3.3 Low | Submitted 2026-03-14 |
| 4 | Siri XPC crash DoS (3 services) | 4.0 Medium | Submitted 2026-03-14 |
| 5 | `networksetup` confused deputy — unprivileged DNS/proxy/WiFi hijack | 7.1 High | Pending submission |
| 6 | IOAESAccelerator uninterruptible kernel hang — unkillable zombie, reboot required | 7.5 High | Pending submission |

## Hardware

| Role | Device | Chip | OS |
|------|--------|------|----|
| Primary target | MacBook Neo (Mac17,5) | Apple A18 Pro (t8140) | macOS 26 Tahoe (25D2140) |
| Cross-platform baseline | MacBook Air M3 | Apple M3 | macOS 26 |
| New baseline (in setup) | MacBook Air M5 | Apple M5 (T8142) | macOS 26 |

Lab equipment: Saleae Logic 16, Rigol oscilloscope, Tigard, Bus Pirate v3/v5, Dreamscope.

## Repository Structure

```
findings/          — Research findings organized by layer
  hw/              — Hardware-layer findings (MMIO, clocks, DART, JTAG)
  os/              — OS-layer findings (kexts, userspace, IPC, sandbox)
  analysis/        — Cross-cutting analysis and diffs
artifacts/         — Raw dumps, binary artifacts, exported data
reports/           — Formal vulnerability reports ready for submission
tools/             — Custom tools and tool registry
  registry/        — Tool documentation and metadata
  custom/          — Custom-built research tools (88 directories; 73 registry-tracked)
docs/              — Design docs, specs, research plans
scripts/           — Automation and orchestration scripts
findings-air-m5/   — Parallel findings track for M5 Air baseline
baseline-26.4.1-20260414_194030/ — Timestamped baseline capture snapshots and comparison artifacts (example naming format)
```

State files:
- `RESEARCH_STATE.md` — machine-readable task tracking
- `PROGRESS.md` — human-readable timeline of all completed work
- `RESEARCH_PROMPT.md` — prompt injected at the start of each research loop iteration

## Research Approach

- **Software-first**: exhaust OS-level attack surface before hardware probing
- **Document everything**: every finding, dead end, and decision is committed
- **Restart-with-state loop**: each iteration reads `RESEARCH_STATE.md`, picks the next pending task, researches and commits findings, then exits cleanly — the loop restarts with fresh context
- **Parallel agents**: an orchestration agent dispatches sub-agents for parallel research; a document agent writes structured findings
- **Build tools first**: when a capability is needed, build a reusable tool and register it in `tools/registry/TOOL_REGISTRY.md`

## Attack Surface Priorities

**Confirmed high-value (bugs found):**
1. MediaTek MT7932 Bluetooth — 3 kernel panic vectors; firmware upload path lacks signature validation
2. Apple Intelligence preferences — 19 injectable debug prefs in production build
3. AMFI / TXM — sel 16 panic, bricked one Air during research
4. Siri XPC services — 3 crashable services
5. `networksetup` confused deputy — 7/7 attack vectors confirmed with no auth prompt
6. IOAESAccelerator — unkillable zombie DoS, confirmed on A18 Pro and M5

**Under active investigation:**
- 240 unprotected UserClients (only 7 gated by entitlement)
- Exclave framework (16+ services; `alwaysonexclavesd` runs unsandboxed as root)
- 21 DART units (all use `dart,t8110` IP block — same IOMMU silicon as A16/M2 generation; a single driver bug affects all coprocessors)
- ANE DirectPathClient (any-app access on Neo; entitlement-gated on Air)

## Cross-Platform iPhone Research Strategy

A18 Pro is identical silicon to iPhone 16 Pro. The Mac research environment provides capabilities unavailable on iPhone:

| Mac advantage | Detail |
|---------------|--------|
| No app sandbox by default | Direct IOServiceOpen without entitlement restrictions |
| dtrace / lldb / kperf | Full kernel and userspace observability |
| SIP can be disabled | Kext loading, kernel extensions, boot-arg tuning |
| DriverKit debuggable in userspace | DEXT attach without special profiles |

Porting primitives to iPhone requires assessing sandbox entitlement requirements per service. Shared kexts (42 identified) are the highest-value porting targets.

## Safety Rules

- Do not brick the machine. Observe first, modify carefully.
- No SIP disabling, kernel modifications, or firmware writes without explicit human approval.
- Flag risky operations and skip if running autonomously.
- `/Volumes/r_d` is excluded from all research — backup drive only.

## Compliance

All research is conducted under the Apple Security Research Device program. Confirmed vulnerabilities are reported promptly per SRD program requirements. See `docs/srd-compliance.md` for full compliance tracking including pending submissions and required MediaTek third-party disclosure.
