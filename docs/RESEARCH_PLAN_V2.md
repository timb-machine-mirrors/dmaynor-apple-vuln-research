# RESEARCH_PLAN_V2.md — Hindsight-Optimized 40-Phase Research Plan

**Date:** 2026-03-15
**Author:** Research campaign retrospective
**Input:** V1 campaign (36 phases, 40+25 vulns, 4 Apple reports)
**Target:** Apple Silicon Mac (A18 Pro or M-series), macOS 26+, SIP enabled
**Philosophy:** Prioritize what actually produced bugs. Verify inline. Dual-machine from day 1.

---

## Design Principles (Learned from V1)

1. **Confused deputy CLIs and writable sysctls had the highest hit rate** — prioritize these early
2. **Apple Intelligence preferences are a confirmed architectural flaw** — deep-dive early, don't discover late
3. **IOKit UserClient scanning causes kernel panics without a blocklist** — blocklist from Phase 1
4. **Autonomous loop generates ~42% HIGH, ~26% MEDIUM, ~32% LOW** — human checkpoints every 10 phases
5. **Dual-machine comparison catches platform-specific vs universal bugs** — run enumeration on both from Phase 1
6. **Verify as you go** — every finding gets a verification step in the same phase, not deferred
7. **SIP is not a significant blocker** — 95%+ of useful research works with SIP enabled
8. **Existing tools save days** — reference `tools/custom/` instead of rebuilding

---

## Safety Constraints (Mandatory)

### IOKit Service Blocklist
Any tool that calls IOServiceOpen MUST skip:
- `AppleSunriseBluetooth`, `AppleBluetoothModule`, `*Sunrise*`, `*HCI_IPC*`
- `AppleMobileFileIntegrity`, `*AMFI*`
- Any service that caused a kernel panic in V1

### Sysctl Blocklist
DO NOT write `vm.panic_ws_crash=1` — this enables kernel panic on memory pressure.

### General
- No SIP disable, kernel mods, or firmware writes without human approval
- Commit after each finding
- Skip and document anything risky

---

## Phase Budget

| Range | Focus | Goal |
|-------|-------|------|
| 1-10 | Enumeration + Quick Wins | Map all surfaces, harvest low-hanging fruit |
| 11-20 | Targeted Deep Probing | Exploit confirmed gaps, fuzz high-value targets |
| 21-30 | Exploitation & Chaining | Build chains, validate E2E, develop PoCs |
| 31-35 | Verification & Cross-Platform | Re-test all findings, Air vs Neo comparison |
| 36-40 | Synthesis, Reporting & V3 Planning | Catalog, chains, summary, Apple reports |

---

## Phases 1-10: Enumeration + Quick Wins

### Phase 1: Hardware Fingerprinting + Baseline (Both Machines)
- [ ] Chip identification: `ioreg`, device tree, ECID, board-id
- [ ] CPU features: MTE status, FPAC, CTRRv, SME version
- [ ] MMIO region mapping: all IODeviceMemory ranges
- [ ] DART enumeration: count, types, bypass SIDs, DAPF status
- [ ] Coprocessor inventory: ASCWrap, RTBuddy, Exclave services
- [ ] **VERIFY:** Compare Neo vs Air hardware deltas (MTE, DARTs, wireless)
- [ ] **OUTPUT:** `findings/hw/chip-comparison.md` with structured JSON

### Phase 2: OS Enumeration (Both Machines)
- [ ] Kext inventory + diff (loaded vs on-disk)
- [ ] IOKit UserClient enumeration — identify all classes, entitlement requirements
- [ ] System services: LaunchDaemons, LaunchAgents, XPC services
- [ ] Sandbox profile inventory: identify (allow default) and (allow (with report) default)
- [ ] Mach services accessible from unprivileged
- [ ] **VERIFY:** Count UserClients open without entitlements on each machine
- [ ] **OUTPUT:** `findings/os/os-baseline-comparison.md`

### Phase 3: Writable Sysctl Sweep (QUICK WIN — V1 found 4 critical)
- [ ] Enumerate all sysctls: `sysctl -a`
- [ ] Automated write test: try writing current value (no state change) to identify writables
- [ ] Categorize by impact: security-relevant vs benign
- [ ] Known high-value targets: `vm.panic_ws_crash`, `security.mac.sandbox.audio_active`, `debug.toggle_address_reuse`, `vfs.nspace.prevent_materialization`, `kern.procname`, `kern.hibernate*`, `kern.monotoniclock_offset_usecs`
- [ ] **VERIFY:** Each writable sysctl on BOTH machines
- [ ] **OUTPUT:** `findings/os/writable-sysctl-audit.md`

### Phase 4: Confused Deputy CLI Audit (QUICK WIN — V1's most productive direction)
- [ ] Inventory all setuid/entitled CLIs in /usr/bin, /usr/sbin, /usr/libexec
- [ ] Check entitlements: `codesign -d --entitlements -` on each
- [ ] Focus on AuthorizationServices entitlements (k-of-n pattern)
- [ ] Known targets: networksetup, scutil, system_profiler, diskutil, pmset
- [ ] Test each for unprivileged fork/exec exploitation
- [ ] **VERIFY:** E2E test for DNS hijack, proxy injection, hostname change
- [ ] **OUTPUT:** `findings/os/confused-deputy-audit.md`

### Phase 5: Apple Intelligence Deep Dive (QUICK WIN — confirmed architectural flaw)
- [ ] Enumerate all preference domains: `com.apple.intelligenceflow`, `com.apple.siri.DialogEngine`, `com.apple.humanunderstanding`
- [ ] Map ALL @Preference keys via binary string extraction
- [ ] Test writability and runtime consumption of each key
- [ ] Reference existing tool: `tools/custom/intelligence-probe/`
- [ ] Map tool framework: all 930 tools, risk levels, auto-execute classification
- [ ] **VERIFY:** Live preference injection → daemon restart → preference consumed
- [ ] **OUTPUT:** `findings/os/intelligence-pref-deep-dive.md`

### Phase 6: IOKit UserClient Access Audit (with blocklist)
- [ ] Open each UserClient class from unprivileged
- [ ] Apply blocklist: skip AMFI, BT Sunrise, any V1 panic-causing service
- [ ] For each open-able: enumerate selectors, test scalar inputs 0-3
- [ ] Reference existing tool: `tools/custom/iokit-uc-scanner/`
- [ ] **VERIFY:** Each successful open is real (not cached/stale)
- [ ] **OUTPUT:** `findings/os/iokit-access-audit.md`

### Phase 7: XPC Service Sweep
- [ ] Connect to all ~2400 Mach services from unprivileged
- [ ] Send empty XPC message, record response/crash
- [ ] Identify: crash-on-connect, info-leak-on-connect, data-returning services
- [ ] Focus on root daemons with (allow default) sandbox
- [ ] **VERIFY:** Each crash is reproducible, not transient
- [ ] **OUTPUT:** `findings/os/xpc-sweep-results.md`

### Phase 8: Privacy Boundary Audit
- [ ] Keychain metadata enumeration (SecItemCopyMatching without TCC)
- [ ] Clipboard monitoring (NSPasteboard continuous read)
- [ ] Spotlight content search (MDQuery kMDItemTextContent)
- [ ] IOReport channel inventory (camera/TouchID/GPU detection)
- [ ] WiFi BSSID/SSID via SCDynamicStore
- [ ] Bonjour service enumeration (MAC leak via RAOP)
- [ ] System_profiler data types (all 49 without TCC)
- [ ] Reference existing tool: `tools/custom/device-fingerprint/`
- [ ] **VERIFY:** Each leak on BOTH machines
- [ ] **OUTPUT:** `findings/os/privacy-boundary-audit.md`

### Phase 9: Kernel Attack Surface Mapping
- [ ] BSD syscall table analysis (459+ calls)
- [ ] Mach trap enumeration (54 active)
- [ ] MIG routine inventory (339 routines, 26 subsystems)
- [ ] Skywalk syscall probing (12 calls)
- [ ] Exotic syscall families: shared_region_check_np, thread_selfcounts, etc.
- [ ] **VERIFY:** Key primitives (NECP open, IOSurface create) on both machines
- [ ] **OUTPUT:** `findings/os/kernel-attack-surface.md`

### Phase 10: Daemon Preference Injection Sweep
- [ ] Identify all daemons reading kCFPreferencesAnyApplication
- [ ] Test which daemon preference domains are writable from unprivileged
- [ ] Map daemon sandbox profiles for `user-preference-read/write` rules
- [ ] Cross-reference with daemon privileges (root, entitlements, TCC access)
- [ ] **VERIFY:** Each writable pref is actually consumed by the daemon
- [ ] **OUTPUT:** `findings/os/daemon-pref-injection-audit.md`

### Human Checkpoint 1 (After Phase 10)
- Review findings, adjust priorities for Phases 11-20
- File Apple reports for any E2E-confirmed high-severity issues
- Update vulnerability catalog

---

## Phases 11-20: Targeted Deep Probing

### Phase 11: NECP Deep Exploitation
- [ ] Heap grooming: characterize allocation rates, content control, timing precision
- [ ] Resource exhaustion: measure kernel wired memory consumption rate
- [ ] Multi-process amplification: fork children, test per-UID limits
- [ ] Info leak: COPY_RESULT content, interface UUIDs, gateway IP
- [ ] Reference existing tool: `tools/custom/necp-probe/`
- [ ] **VERIFY:** All measurements reproducible, artifacts saved
- [ ] **OUTPUT:** `findings/os/necp-exploitation.md`

### Phase 12: IOSurface + Jetsam Exploitation
- [ ] Memory pressure: measure physical memory consumption curve
- [ ] Jetsam daemon kill: identify which daemons die at what threshold
- [ ] Accounting bypass: confirm IOSurface pages not attributed to process
- [ ] Daemon restart behavior: which auto-restart, which are on-demand only
- [ ] Reference existing tool: `tools/custom/iosurface-jetsam/`
- [ ] **VERIFY:** Daemon kills on BOTH machines
- [ ] **OUTPUT:** `findings/os/iosurface-jetsam-exploitation.md`

### Phase 13: writeconfig TCC Manager Exploitation
- [ ] Map all 60+ XPC methods
- [ ] Identify methods WITHOUT `_withAuthorization:` suffix
- [ ] Test client validation bypass vectors
- [ ] If bypass found: test TCC permission grant
- [ ] **VERIFY:** Each tested method documented with exact response
- [ ] **OUTPUT:** `findings/os/writeconfig-exploitation.md`

### Phase 14: MediaTek MT7932 Static Analysis (Neo-only)
- [ ] Ghidra RE of AppleSunriseBluetooth binary
- [ ] Map SendImage state machine — what state allows firmware download?
- [ ] Identify assertion condition at +1064
- [ ] Map selector 0-5 state transitions
- [ ] DO NOT call IOServiceOpen — static analysis ONLY
- [ ] **OUTPUT:** `findings/hw/mt7932-static-re.md`

### Phase 15: ANE VirtANEModel Struct Reverse Engineering
- [ ] Extract ANE kext from kernelcache
- [ ] Ghidra RE of `_ANEVirtualClient.callIOUserClient:inParams:outParams:`
- [ ] Map VirtANEModel struct layout from dispatch function
- [ ] Cross-reference with `doEvaluateWithModel`, `doMapIOSurfacesWithModel`
- [ ] If struct found: test externalMethod calls with correct format
- [ ] **VERIFY:** At least one selector returns non-BadArg
- [ ] **OUTPUT:** `findings/os/ane-struct-re.md`

### Phase 16: AGX GPU Initialization Protocol
- [ ] Map AGXMetalG17P UserClient initialization sequence
- [ ] Identify why all selectors return NotReady
- [ ] Test Metal framework initialization hooks
- [ ] Map IOConnectTrap fast-path (type 7 client)
- [ ] **VERIFY:** Document initialization requirements
- [ ] **OUTPUT:** `findings/os/agx-init-protocol.md`

### Phase 17: securityd Deep Probe
- [ ] Map all 136 operations
- [ ] Test 13 unauthenticated operations for exploitable behavior
- [ ] DER decoder fuzzing (ops 107-108)
- [ ] iCloud Keychain circle API probing
- [ ] **VERIFY:** Each operation response documented
- [ ] **OUTPUT:** `findings/os/securityd-deep-probe.md`

### Phase 18: Exclave Framework Probing
- [ ] Map all Exclave services (3 Neo, 11 Air)
- [ ] Mailbox communication protocol analysis
- [ ] conclave-host daemon probing (4 crash on any XPC — why?)
- [ ] alwaysonexclavesd (unsandboxed root) connection testing
- [ ] **VERIFY:** Crash reproduction, connection acceptance
- [ ] **OUTPUT:** `findings/os/exclave-deep-probe.md`

### Phase 19: Video Codec Exploitation (AVE2/AVD)
- [ ] Map all AppleAVE2Driver selector types (0-10)
- [ ] Session exhaustion characterization
- [ ] VTCompressionSession/VTDecompressionSession fuzzing
- [ ] Hardware encoder format handling (H264, HEVC, AV1)
- [ ] **VERIFY:** Session exhaustion reproducible
- [ ] **OUTPUT:** `findings/os/video-codec-exploitation.md`

### Phase 20: Thunderbolt Attack Surface (Air-only)
- [ ] Map TB4 IOKit services and UserClients
- [ ] Identify DMA-related DART configuration
- [ ] Test for TB4 connection-initiated code paths
- [ ] Map tbt-options NVRAM interaction
- [ ] **VERIFY:** Services accessible from unprivileged
- [ ] **OUTPUT:** `findings/hw/thunderbolt-attack-surface.md`

### Human Checkpoint 2 (After Phase 20)
- Review findings, file reports for verified high-severity
- Assess which targets are productive vs dead ends
- Prioritize chains for Phases 21-30

---

## Phases 21-30: Exploitation & Chaining

### Phase 21: AI Preference Injection E2E Validation
- [ ] Set up injected prefs (disableToolBoxAllowList, etc.)
- [ ] Create payload reminders via EventKit
- [ ] Manual Siri test: "summarize my reminders"
- [ ] Observe: tool execution, data access, exfiltration behavior
- [ ] Test endpoint redirect (agenticPlannerZincUrl)
- [ ] **VERIFY:** Full chain documented with screenshots/logs
- [ ] **OUTPUT:** `findings/os/intelligence-e2e-validation.md`

### Phase 22: Network MitM Chain Exploitation
- [ ] DNS hijack → capture resolved queries
- [ ] Proxy injection → intercept HTTPS (with proxy cert)
- [ ] PAC URL → selective traffic routing
- [ ] Search domain → subdomain takeover testing
- [ ] Persistence measurement (survive reboot?)
- [ ] **VERIFY:** Actual traffic interception demonstrated
- [ ] **OUTPUT:** `findings/os/network-mitm-chain.md`

### Phase 23: IOKit Selector Fuzzing (High-Value Targets)
- [ ] AppleKeyStore: fuzz selectors 0-70 with struct inputs (with blocklist)
- [ ] IOAESAccelerator: characterize hang trigger (selector 2 variants)
- [ ] AppleFDEKeyStore: test all selectors from unprivileged
- [ ] AppleMobileApNonce: test selector surface
- [ ] **VERIFY:** Any crash is reproducible, artifacts saved
- [ ] **OUTPUT:** `findings/os/iokit-fuzzing-results.md`

### Phase 24: Kernel Heap Exploitation Infrastructure
- [ ] NECP heap grooming: refine timing, test zone co-location
- [ ] Enumerate kalloc.2048 type-compatible structures
- [ ] IOSurface deferred allocation timing
- [ ] Kernel zone monitoring via mach_zone_info
- [ ] **VERIFY:** Grooming measurements on both machines
- [ ] **OUTPUT:** `findings/os/kernel-heap-infrastructure.md`

### Phase 25: Surveillance Chain PoC
- [ ] Combine: clipboard read + IOReport + WiFi tracking + BT enumeration
- [ ] Add: IOPMAssertion (prevent lock) + audio_active sysctl (suppress mic indicator)
- [ ] Build single-binary PoC
- [ ] Test duration: can it run for hours without detection?
- [ ] **VERIFY:** PoC runs on both machines
- [ ] **OUTPUT:** `findings/os/surveillance-chain-poc.md`

### Phase 26: Jetsam + secinitd Timing Window
- [ ] Precise measurement: secinitd kill → restart time
- [ ] Test process launch during gap
- [ ] Observe: is sandbox profile applied?
- [ ] AMFI cache flush during gap
- [ ] **VERIFY:** Timing measurements, sandbox state observation
- [ ] **OUTPUT:** `findings/os/jetsam-secinitd-chain.md`

### Phase 27: Cross-Platform Chain Validation
- [ ] Run all confirmed chains on BOTH machines
- [ ] Document: which chains are universal vs platform-specific
- [ ] Neo-specific: BT-related chains
- [ ] Air-specific: Thunderbolt, DCP panic
- [ ] **VERIFY:** Chain status on each machine
- [ ] **OUTPUT:** `findings/analysis/cross-platform-chain-validation.md`

### Phase 28: UARP Firmware Service Probing
- [ ] Map 15 UARP sandbox profiles (all report-only)
- [ ] Test 10/11 unprivileged XPC endpoints
- [ ] accessoryupdaterd: fork/exec capabilities
- [ ] Malicious accessory simulation (if hardware available)
- [ ] **VERIFY:** Service accessibility, sandbox status
- [ ] **OUTPUT:** `findings/os/uarp-probing.md`

### Phase 29: Root Daemon Sandbox Gap Exploitation
- [ ] mediaremoted (report-only sandbox, root): deep protocol probing
- [ ] registerassistantservice (file-read*, root): CIImage file read test
- [ ] remotemanagementd (symlink race in /tmp/rmd_test): if feature enables
- [ ] secinitd ((allow file*), root): restart state analysis
- [ ] **VERIFY:** Each daemon's actual sandbox enforcement
- [ ] **OUTPUT:** `findings/os/root-daemon-gaps.md`

### Phase 30: Automated IOKit Fuzzing Deployment
- [ ] Build/deploy IOKit fuzzer with full blocklist
- [ ] Target: all 240 unprotected UserClients
- [ ] Monitor: crash reporters, panic logs
- [ ] Triage: each crash → minimal reproduction → severity
- [ ] **VERIFY:** Fuzzer runs safely (no panics from blocked services)
- [ ] **OUTPUT:** `findings/os/iokit-fuzzing-campaign.md`

### Human Checkpoint 3 (After Phase 30)
- File all verified high-severity findings
- Assess exploitation chain viability
- Plan remaining verification phases

---

## Phases 31-35: Verification & Cross-Platform

### Phase 31: Re-Verify All CRITICAL Findings
- [ ] V-001: BT kernel panic (static verification only — DO NOT trigger)
- [ ] V-002: AMFI/TXM panic (static verification only — DO NOT trigger)
- [ ] V-003: IOAESAccelerator hang — SAFE to re-test (only process hangs, not kernel)
- [ ] V-004: BT firmware path (static RE verification)
- [ ] V-005: writeconfig architecture (documentation verification)
- [ ] Chain 3: vm.panic_ws_crash existence + NECP availability (DO NOT combine)
- [ ] **OUTPUT:** `findings/analysis/critical-verification-report.md`

### Phase 32: Re-Verify All HIGH Findings
- [ ] V-006: AI pref injection — re-test all 22+ keys
- [ ] V-036: networksetup — re-run E2E on current OS build
- [ ] V-038: device fingerprint — run PoC, check entropy
- [ ] V-012: Bonjour MAC leak — dns-sd enumeration
- [ ] V-014: NECP exhaustion — measure rates
- [ ] V-015: IOSurface jetsam — verify daemon kills
- [ ] All remaining HIGH vulns
- [ ] **OUTPUT:** `findings/analysis/high-verification-report.md`

### Phase 33: Cross-Platform Diff (Neo vs Air)
- [ ] Run all verification tests on BOTH machines
- [ ] Document: identical behavior, different behavior, platform-specific
- [ ] MTE impact: test heap corruption mitigations on Air
- [ ] Wireless comparison: MT7932 vs Centauri
- [ ] Exclave comparison: 3 vs 11 services
- [ ] **OUTPUT:** `findings/analysis/platform-diff-final.md`

### Phase 34: Tool Audit
- [ ] Test each custom tool still compiles and runs
- [ ] Update blocklists with any new dangerous services
- [ ] Document tool capabilities and limitations
- [ ] Archive tools that are no longer needed
- [ ] **OUTPUT:** Update `tools/registry/TOOL_REGISTRY.md`

### Phase 35: Gap Analysis
- [ ] What surfaces were NOT probed?
- [ ] What findings have "NEEDS DEEPER ANALYSIS" notes?
- [ ] What tools exist but were never fully used?
- [ ] What Air findings need Neo verification?
- [ ] **OUTPUT:** `findings/analysis/research-gaps.md`

---

## Phases 36-40: Synthesis, Reporting & V3 Planning

### Phase 36: Vulnerability Catalog Finalization
- [ ] All findings with verification status
- [ ] Correct severity ratings based on E2E testing
- [ ] Cross-platform applicability for each
- [ ] Apple report status and tracking numbers
- [ ] **OUTPUT:** `findings/analysis/vulnerability-catalog-final.md`

### Phase 37: Attack Chain Synthesis
- [ ] All viable chains with step-by-step confirmation status
- [ ] Primitive interaction matrix
- [ ] Feasibility assessment for each chain
- [ ] Priority ranking for exploitation development
- [ ] **OUTPUT:** `findings/analysis/attack-chain-synthesis.md`

### Phase 38: Apple Report Preparation
- [ ] Prepare reports for all verified HIGH+ findings not yet filed
- [ ] Include: PoC code, reproduction steps, impact assessment
- [ ] Package crash logs and artifacts
- [ ] **OUTPUT:** `docs/apple-reports/` directory

### Phase 39: Final Research Summary
- [ ] Full campaign scope and methodology
- [ ] Key insights and lessons learned
- [ ] What worked, what didn't, what to change
- [ ] Platform comparison summary
- [ ] **OUTPUT:** `findings/analysis/final-research-summary.md`

### Phase 40: V3 Research Plan
- [ ] Incorporate V2 learnings
- [ ] Identify new attack surfaces from OS updates
- [ ] Plan hardware probing if approved (Saleae, Tigard, Bus Pirate)
- [ ] Consider SIP-disabled research on dedicated machine
- [ ] **OUTPUT:** `docs/RESEARCH_PLAN_V3.md`

---

## Appendix: V1 → V2 Changes

| V1 Issue | V2 Fix |
|----------|--------|
| IOKit scanning caused 5 kernel panics before blocklist | Blocklist from Phase 1, mandatory for all tools |
| Found bugs in Phase 6, verified in Phase 36 | Verify inline — same phase as discovery |
| Single machine until Phase 31 | Dual-machine from Phase 1 |
| Autonomous loop generated 32% low-value findings | Human checkpoint every 10 phases |
| Confused deputy research started Phase 30 | Moved to Phase 4 (quick win) |
| AI pref injection found Phase 6, fully understood Phase 32 | Deep dive in Phase 5 |
| Writable sysctls found late (Air only) | Phase 3 sweep on both machines |
| 27 autonomous phases with no human review | 3 human checkpoints (Phases 10, 20, 30) |
| Tools rebuilt multiple times | Reference existing tools, build once |
| Findings scattered across 67 files | Structured output per phase |
