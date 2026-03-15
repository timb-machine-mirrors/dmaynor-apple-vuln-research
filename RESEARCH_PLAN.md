# Apple Silicon Vulnerability Research — Master Plan (V1, Pre-Research)

> **Note:** This is the v1 research plan, written before the campaign began on 2026-03-12.
> A hindsight-optimized **RESEARCH_PLAN_V2.md** will be auto-generated after Phase 40
> (the autonomous loop phase cap). V2 will incorporate lessons learned from 36+ phases
> of execution, including which attack surfaces yielded results, which were dead ends,
> and the optimal ordering for future campaigns.

## Overview

**Goal:** Systematic security research of Apple Silicon Macs (A18 Pro + M5) as a proxy for iPhone 16 Pro vulnerability discovery. Develop and test IOKit/Mach/kernel primitives on Mac where we have visibility, then assess iPhone applicability.

**Targets:**
- MacBook Neo — Apple A18 Pro (t8140), 8GB, macOS 26 Tahoe (25D2140) — PRIMARY
- MacBook Air — Apple M5 (T8142), 24GB, macOS 26.3.1 (25D2128) — BASELINE/COMPARISON (**Original bricked by TXM panic; replacement acquired, not yet set up**)

**Key insight:** A18 Pro is identical silicon to iPhone 16 Pro. MacBook Neo removes guardrails (no app sandbox, dtrace/lldb available, SIP can be disabled, DriverKit debuggable in userspace).

---

## Phase 1: Hardware Fingerprinting ✅ COMPLETE (Neo)

Establish what hardware we're working with.

### 1.1 Chip Identification ✅
- Silicon revision, chip-id, board-id extraction
- Core topology mapping (P-cores, E-cores, frequencies)
- Compare chip-id against known A18 Pro variants (iPhone 16 Pro)
- Identify Mac-specific silicon features or fuses

### 1.2 Device Tree ✅
- Dump IODeviceTree plane
- Extract and analyze device tree properties
- Identify nodes unique to A18 (not present on M-series)
- Document coprocessor nodes (SEP, ANE, ISP, AOP, DCP)

### 1.3 Firmware Inventory ✅
- All firmware versions: iBoot, SEP, AOP, ISP, ANE, DCP, BT/WiFi, NVMe
- Compare against iPhone 16 Pro known versions

### 1.4 Boot Chain ✅
- Secure boot policy, local policy status, boot mode, recovery environment

**Key findings:**
- t8140, J700AP, B1 rev, 2P+4E, SME2/FPAC enabled, no MTE
- 130 arm-io nodes, 27 top-level, 9 major coprocessors
- MediaTek MT7932 WiFi/BT (NOT Broadcom — first MTK in Mac)
- Full security boot, SHA-384 chain, SPTM+TXM

---

## Phase 2: OS Enumeration ✅ COMPLETE (Neo)

Map everything accessible from userspace.

### 2.1 Kernel Extensions ✅
- 249 loaded, 748 on disk, 16 DriverKit, 14 T8140-specific, 42 iOS-shared (17%)

### 2.2 IOKit Drivers ✅
- 1685 IOService nodes, 381 unique classes, 48 UserClient classes
- **240 unprotected UserClient instances (only 7 entitlements gate any)**

### 2.3 System Services ✅
- 2,007 Mach services, 380 XPC services, 422 daemons, 460 agents

### 2.4 Entitlements ✅
- 813 binaries with entitlements, 2,377 unique keys, 1,223 private
- 42 new keys (Exclave 6, Intelligence 28+, Generative 9)

### 2.5 Frameworks ✅
- 2,454 total (302 public, 2,152 private), 26 new public, 234 new private

### 2.6 Security Configuration ✅
- Full SIP, SSV, CTRR, FileVault, FPAC+FPACCOMBINE (strongest PAC), BTI
- 501 sandbox profiles, 320 with IOKit, TCC fully hardened in macOS 26
- 22 DARTs, CSV2+CSV3, 12 MAC policies; NO MTE/SSBS/SPECRES

### 2.7 System Daemons ✅
- 422 daemons (350 root/83%), 55 high-value targets scored

---

## Phase 3: Attack Surface Mapping ✅ COMPLETE (Neo)

Identify all reachable interfaces.

### 3.1 External Interfaces ✅
- USB-C (Synopsys DWC3, no Thunderbolt), WiFi (MT7932), BT (MT7932 PCIe)
- NFC present (Apple Pay), UWB absent
- 14+ sensor subsystems, liquid detection new on USB-C

### 3.2 Internal Boundaries ✅
- SEP: 12 endpoints, DART ID 3, 34MB TZ0, 106+ KeyStore UserClients
- DART: 21 units all dart,t8110, **9 have bypass SIDs** (critical: PCIe 2GB granularity)
- MMIO: 426 regions, 2.3GB total, shared 16K DART control page
- IPC: 12 ASCWrap coprocessors, 51 RTBuddy endpoints, 30 Exclave services
- Shared memory: 104 DART carveouts (14GB), **GPU carveout enforcement DISABLED**

### 3.3 Kernel Attack Surface ✅
- 459 BSD syscalls, ~60 Mach traps, 3 A18-specific traps
- _exclaves_ctl_trap (19 opcodes) — new attack surface
- 98 UserClient classes, 21 open unprivileged
- 15 network interfaces, 12 Skywalk syscalls, NO active firewall

### 3.4 ANE Deep Dive ✅
- **ANY APP can access ANE** via DirectPathClient (no entitlement, no TCC)
- 48MB MMIO, DART ID 20 with bypass SIDs 10/13
- 34 ObjC classes, 149 C exports, sparse validation

---

## Phase 4: Cross-Platform Diff ✅ COMPLETE

### 4.1 Set up M5 Air for comparison ✅
- macOS 26.3.1 (25D2128), Apple M5 (T8142), 24GB, SIP enabled

### 4.2 Run same enumeration on M5 ✅
- Full Phases 1-3 equivalent completed on Air
- 80 files committed: artifacts, findings, tools
- Results in `findings-air-m5/` and `artifacts/air-m5/`

### 4.3 Automated diff of all findings ✅
- Cross-platform diff: `findings-air-m5/analysis/cross-platform-diff.md`

### 4.4 Unique attack surfaces identified ✅

**CRITICAL CORRECTION:** BT bugs are **MediaTek Sunrise-specific**, NOT cross-platform.
- M5 Air uses **Apple Centauri N1** BT chip with **AppleCentauriBeta.dext** (different driver)
- AppleSunriseBluetooth.dext is on disk (universal macOS) but NOT loaded on M5
- CentauriBeta has NO allow-any-userclient-access, NO test-driver, HAS app-sandbox
- All 3 Neo BT bugs are in Sunrise-specific code paths

**Neo-only surfaces:**
- MediaTek MT7932 BT — 3 bugs, unprivileged crash→kernel panic, firmware upload
- MediaTek MT7932 WiFi debug — JTAG, ATE, MFG code in production
- TLSF custom allocator in BT DEXT
- allow-any-userclient-access on BT (IOUserService, no client gating)

**Air-only surfaces:**
- Apple Centauri WiFi 7 (802.11be) — first Apple-designed wireless, zero prior research
- Apple N1 BT (CentauriBeta) — first Apple-designed BT driver, 132KB clean binary
- Thunderbolt 4 — PCIe tunneling, 40 Gb/s DMA, Neo has none
- MTE4 — hardware memory tagging (store-only, async disabled), Neo lacks MTE entirely
- Third display pipeline (dcpext1)
- HelloDrivers exclave (biometric processing)

**Shared surfaces (both platforms, likely on iPhone too):**
- Apple Intelligence (identical stack: 540 auto-execute tools, prompt injection vectors)
- Exclave framework (same conclave-host daemons, alwaysonexclavesd unsandboxed)
- IOKit UserClients (AppleKeyStore, IOSurfaceRoot, APFS all open on both)
- DART architecture (same dart,t8110 IP block)
- SPTM/TXM trust hierarchy

### 4.5 Hardware comparison summary

| Property | Neo (A18 Pro) | Air (M5) |
|----------|--------------|----------|
| Chip | T8140 | T8142 |
| Cores | 2P+4E (6) | 4P+6E (10) |
| RAM | 8GB | 24GB |
| MTE | NO | **MTE4** |
| Thunderbolt | NO | **TB4 (40 Gb/s)** |
| WiFi | MediaTek MT7932 (6E) | **Apple Centauri (WiFi 7)** |
| BT | MediaTek MT7932 | **Apple N1 (Centauri)** |
| BT bugs | 3 (unprivileged) | 0 (different driver) |
| DARTs | 21 | 29 |
| IOService nodes | 1,685 | 2,214 |
| ANE access | ANY APP (DirectPath) | Entitlement-gated |

---

## Phase 5: Deep Dives ✅ COMPLETE (Neo)

### 5.1 MediaTek MT7932 WiFi/BT ✅
- 486 WiFi IOCTLs, 11 BT selectors + 4 IPC channels
- test-driver entitlement in production BT DEXT
- allow-any-userclient-access on both WiFi and BT
- JTAG detect enable exported, ATE test functions present

### 5.2 Apple Intelligence IPC ✅
- 29+ daemons, 100+ Mach services, tool-calling framework
- **540/930 tools auto-execute** at risk level 2 (no confirmation)
- disableToolBoxAllowList preference bypass
- 10 prompt injection vectors (3 CRITICAL)
- No input sanitization or injection detection

### 5.3 Exclave Framework ✅
- 7 ExclaveOS kernel services, 9 conclave-host daemons
- 100MB arm64e ExclaveOS shared cache
- alwaysonexclavesd unsandboxed root (should be sandboxed)
- SPTM GL2 → TXM GL0 → ExclaveOS GL1 hierarchy

### 5.4 Unprivileged IOKit UserClient Fuzzing ✅
- 17/21 opened unprivileged, 12 have succeeding selectors
- AppleKeyStore: 424 reachable selectors
- IOSurfaceRoot: 512 catch-all
- AppleAPFSContainer: 73 reachable

### 5.5 _exclaves_ctl_trap ✅
- All opcodes return ECONNABORTED — task-context-gated
- Tightbeam hash collision infeasible (full 64-bit range)
- Attack requires daemon compromise (alwaysonexclavesd best target)

### 5.6 Extended IOKit Fuzzing ✅
- AppleKeyStore: sel 19 unique NotPermitted, sel 1 timing resolved (init overhead)
- APFS: well-hardened, 0 interesting in 20K iterations
- IOSurface: 2GB allocs succeed, framework fully operational

### 5.7 AppleKeyStore Struct-Aware ✅
- 201 live selectors, historical selector map recovered
- 102 BadArgument selectors need kernel-private protocol structures

### 5.8 IOSurface Memory/Property ✅
- Dual-storage model: typed APIs read immutable descriptors, NOT user properties
- Property injection to GPU path NOT viable (reads protected CreationProperties)
- Custom properties DO survive Mach port transfer (info leak: process name)
- Jetsam monitoring may miss IOSurface memory pressure (separate accounting)

---

## Phase 6: PoC Development & Active Probing 🔄 IN PROGRESS

### 6.1 MT7932 BT UserClient Active Probing ✅
**3 bugs found, 2 crash vectors, all unprivileged:**

| Bug | Type | Trigger | Impact |
|-----|------|---------|--------|
| NULL deref | SIGSEGV | HCI IPC write(empty) → OSData::getLength() on NULL | DEXT crash → kernel panic (repeated) |
| SendImage assert | SIGABRT | SendImage(any input) → __assert_rtn at +1064 | DEXT crash → kernel panic (repeated) |
| Unprotected control | Logic | sel 3/4/5: powerCycle/coredump/functionReset | Hardware reset, firmware dump, device disconnect |

**Confirmed on M5 Air:** Same DEXT, same entitlements, same IOUserService. Expected to reproduce.

**Ghidra RE confirms root causes:**
- hci_ipc_send_frame: OSData::getLength() called on NULL param (no NULL check)
- SendImage: maps IOMemoryDescriptor → _fw_img_download() with no size validation
- Full TLSF allocator embedded for firmware DMA buffers
- jtag_detect_enable present in binary

### 6.2 MT7932 WiFi IOCTL Probing ✅
- WiFi properly kernel-gated by IOUserNetworkWLAN despite allow-any-userclient-access
- 486 IOCTLs unreachable from unprivileged
- Stark contrast: same team, same entitlement, different security model

### 6.3 ANE DirectPathClient Probing ← NEXT (Neo)
- [ ] Build ANE DirectPath probe — open client, enumerate methods
- [ ] Test model submission via _ANEClient
- [ ] Test IOSurface-backed DMA with crafted surfaces
- [ ] Document findings

### 6.4 Apple Intelligence Tool Execution PoC ← NEXT (Neo)
- [ ] Build prompt injection PoC via crafted email/message content
- [ ] Test disableToolBoxAllowList preference bypass
- [ ] Test auto-execute tool chain (risk level 2 tools)
- [ ] Document findings

---

## Phase 7: BT Vulnerability Deep Analysis (NEW)

Focus on fully understanding the BT bugs before any disclosure decision.

### 7.1 Crash Trigger Isolation
- [ ] Minimal reproduction for Bug 1 (NULL deref) — exact selector + minimal input
- [ ] Minimal reproduction for Bug 2 (SendImage assert) — exact state dependency
- [ ] Determine crash threshold (how many DEXT crashes → kernel panic)
- [ ] Test on M5 Air for cross-platform confirmation

### 7.2 SendImage Firmware Upload Path
- [ ] Deeper Ghidra RE of _fw_img_download() — what happens with the mapped memory?
- [ ] TLSF allocator analysis — can we control allocation sizes/layout?
- [ ] Determine if firmware code injection is possible via SendImage
- [ ] Map DMA path from SendImage → PCIe BAR → BT chip

### 7.3 HCI IPC Channel Analysis
- [ ] Map all HCI command types accepted via IPC write
- [ ] Test vendor-specific HCI commands (MediaTek extensions)
- [ ] Can we inject arbitrary HCI frames to the BT controller?
- [ ] Can we read HCI events from the IPC read channel?

### 7.4 BT Attack Chain Development
- [ ] Assess: unprivileged code execution on BT chip via firmware injection?
- [ ] Assess: DMA attack from compromised BT firmware → host memory?
- [ ] Assess: BT chip → WiFi chip lateral movement (shared DART)?
- [ ] Document complete attack chain (if viable)

---

## Phase 8: Cross-Platform Validation (REVISED)

### 8.1 ~~Reproduce BT Bugs on M5 Air~~ — NOT APPLICABLE
BT bugs are MediaTek Sunrise-specific. M5 uses Apple Centauri N1 (different driver).
See `findings-air-m5/hw/bt-m5-critical-correction.md`.

### 8.2 iPhone Applicability Assessment
- [x] Compare IOKit service tree (Air data confirms BT is driver-specific)
- [x] Identify which bugs are silicon-level vs driver-level — **driver-level** (Sunrise DEXT)
- [ ] Assess iPhone sandbox impact on BT access — iPhones use Broadcom, NOT affected
- [ ] Identify which iPhones/iPads (if any) use MediaTek MT7932

### 8.3 Apple Centauri Deep Dive (Air — NEW)
- [ ] Extract and RE AppleCentauriBeta.dext arm64e binary
- [ ] Enumerate CentauriBeta UserClient methods and access gating
- [ ] Test IOServiceOpen from unprivileged (expect blocked, verify)
- [ ] RE AppleCentauriAlpha.dext — WiFi 7 frame parsing, new 802.11be features
- [ ] Investigate AirshipCentauriHelperMemregionUserClient (memory region mapping)
- [ ] Investigate AirshipCentauriHelperBootUserClient (firmware boot control)
- [ ] Map 32MB PCI BAR1 on Centauri Control function

### 8.4 Thunderbolt 4 DMA Surface (Air — NEW)
- [ ] Enumerate TB4 DART configuration and bypass SIDs
- [ ] Test DMA protection for hot-plugged TB devices
- [ ] Assess PCIe tunneling trust boundaries
- [ ] Document TB4-specific attack surface vs USB-C only (Neo)

---

## Phase 9: Report & Disclosure Preparation ✅ PARTIALLY COMPLETE

**4 reports submitted to Apple Security Research on 2026-03-14:**
1. TXM kernel panic via AMFI sel 16 (CVSS 7.7) — bricked M5 Air
2. BT DEXT kernel panic, 3 vectors (CVSS 7.5) — MT7932 only
3. Apple Intelligence preference injection (CVSS 3.3) — debug keys in prod
4. Siri XPC crash DoS, 3 services (CVSS 4.0)

### 9.1 Technical Write-up
- [ ] Full vulnerability descriptions with root cause analysis
- [ ] Reproduction steps for each bug
- [ ] Impact assessment (DoS, code execution, lateral movement)
- [ ] Affected devices and OS versions

### 9.2 Recommendations
- [ ] BT DEXT should use IOUserNetworkBluetooth (kernel-gated class)
- [ ] Remove allow-any-userclient-access from BT DEXT
- [ ] Remove test-driver entitlement from production builds
- [ ] Add NULL check in hci_ipc_send_frame
- [ ] Add input validation in SendImage before assertion

---

## Priority Attack Surfaces (Ranked, Post-Diff)

### Neo (A18 Pro) — exploit depth on known bugs

| Rank | Surface | Why | Next Phase |
|------|---------|-----|------------|
| 1 | MT7932 BT SendImage | Firmware upload with no size validation, TLSF allocator | Phase 7.2 |
| 2 | MT7932 BT HCI IPC | Raw HCI frame injection unprivileged, bidirectional | Phase 7.3 |
| 3 | Apple Intelligence | 540 auto-execute tools, no input sanitization (BOTH platforms) | Phase 6.4 |
| 4 | ANE DirectPathClient | Any app access on Neo (gated on Air), bypass SIDs | Phase 6.3 |
| 5 | BT attack chain | Firmware injection → DMA → host memory? | Phase 7.4 |

### Air (M5) — explore new, unstudied surfaces

| Rank | Surface | Why | Next Phase |
|------|---------|-----|------------|
| 1 | Apple Centauri BT (N1) | First Apple-designed BT driver, zero prior research, 132KB | Phase 8.3 |
| 2 | Apple Centauri WiFi 7 | First WiFi 7 driver, new 802.11be frame types, new protocol | Phase 8.3 |
| 3 | Thunderbolt 4 DMA | PCIe tunneling, 40 Gb/s, Neo has none | Phase 8.4 |
| 4 | MTE4 gaps | Store-only mode, async disabled — potential bypass | New |
| 5 | Apple Intelligence | Same stack as Neo — PoC can run on either machine | Phase 6.4 |

### Shared (both platforms)

| Rank | Surface | Why | Status |
|------|---------|-----|--------|
| 1 | Apple Intelligence | Identical on both, 540 auto-execute tools | Phase 6.4 |
| 2 | 240 unprotected UserClients | Same on both (except BT) | Phase 5.4-5.8 done |
| 3 | alwaysonexclavesd | Unsandboxed root on both | Documented |
| 4 | DART bypass SIDs | Same IP block, same bypass SIDs 10/13 | Documented |
| 5 | IOSurface cross-process | Properties survive Mach port transfer on both | Documented |

---

## Suggested Next Steps

### Neo — run this:
```bash
cd ~/apple-vuln-research
claude -p "Read RESEARCH_PLAN.md. Execute Phase 7.1-7.3: BT deep analysis. Focus on SendImage firmware path (_fw_img_download, TLSF allocator) and HCI command injection via IPC channels. Use Ghidra analysis in artifacts/bt-dext-re/ghidra_analysis.txt. Commit findings after each subtask." --allowedTools "Bash,Read,Write,Edit,Grep,Glob,Agent"
```

### Air — run this:
```bash
cd ~/apple-vuln-research
claude -p "Read RESEARCH_PLAN.md and findings-air-m5/hw/wifi-centauri-analysis.md. Execute Phase 8.3: Apple Centauri deep dive. Extract AppleCentauriBeta.dext arm64e binary, enumerate UserClient methods, test IOServiceOpen access from unprivileged, RE the WiFi 7 driver (AppleCentauriAlpha). Commit findings after each subtask." --allowedTools "Bash,Read,Write,Edit,Grep,Glob,Agent"
```

### Either machine — Intelligence PoC:
```bash
claude -p "Read RESEARCH_PLAN.md and findings/os/apple-intelligence-ipc.md. Execute Phase 6.4: Apple Intelligence tool execution PoC. Craft a prompt injection via email content, test disableToolBoxAllowList preference, test auto-execute tool chain. Commit findings." --allowedTools "Bash,Read,Write,Edit,Grep,Glob,Agent"
```
