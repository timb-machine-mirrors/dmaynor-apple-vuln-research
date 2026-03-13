# Apple Silicon Vulnerability Research — Master Plan

## Overview

**Goal:** Systematic security research of Apple Silicon Macs (A18 Pro + M5) as a proxy for iPhone 16 Pro vulnerability discovery. Develop and test IOKit/Mach/kernel primitives on Mac where we have visibility, then assess iPhone applicability.

**Targets:**
- MacBook Neo — Apple A18 Pro (t8140), 8GB, macOS 26 Tahoe (25D2140) — PRIMARY
- MacBook Air — Apple M5 (T8142), 24GB, macOS 26.3.1 (25D2128) — BASELINE/COMPARISON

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

## Phase 4: Cross-Platform Diff 🔄 IN PROGRESS

**Status:** Air M5 is up, baseline data collected, full enumeration starting.

### 4.1 Set up M5 Air for comparison ✅
- macOS 26.3.1 (25D2128), Apple M5 (T8142), 24GB, SIP enabled

### 4.2 Run same enumeration on M5 ← CURRENT (Air)
Run Phases 1-3 equivalent on the Air:
1. Hardware fingerprinting (chip ID, device tree, firmware, boot chain)
2. OS enumeration (kexts, IOKit, services, entitlements, frameworks, security, daemons)
3. Attack surface mapping (external interfaces, internal boundaries, kernel surface)

Save all findings to `findings/analysis/air-m5-*.md` with same structure as Neo findings.

### 4.3 Automated diff of all findings
- Kext inventory diff (loaded and on-disk)
- IOKit class and UserClient diff
- DEXT entitlement comparison
- Firmware version comparison
- Mach service delta
- Entitlement delta
- Security configuration comparison

### 4.4 Identify unique A18 attack surface
- What exists on Neo but not Air (A18-specific)
- What exists on Air but not Neo (M5-specific)
- What's shared (common Apple Silicon surface — likely on iPhone too)

### 4.5 Prioritize targets for deep dive
- Cross-reference unique surfaces with unprotected access
- Rank by: unprivileged reachability × impact × novelty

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

## Phase 8: Cross-Platform Validation

### 8.1 Reproduce BT Bugs on M5 Air
- [ ] Run BT probe tool on Air
- [ ] Confirm all 3 bugs reproduce
- [ ] Compare crash reports between A18 Pro and M5
- [ ] Note any behavioral differences

### 8.2 iPhone Applicability Assessment
- [ ] Compare IOKit service tree (Air data helps triangulate)
- [ ] Identify which bugs are silicon-level vs driver-level
- [ ] Assess iPhone sandbox impact on BT access
- [ ] Document iPhone attack scenario (if applicable)

---

## Phase 9: Report & Disclosure Preparation

**DO NOT START WITHOUT EXPLICIT HUMAN APPROVAL.**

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

## Priority Attack Surfaces (Ranked)

| Rank | Surface | Why | Status |
|------|---------|-----|--------|
| 1 | MT7932 BT DEXT | 3 bugs found, unprivileged, kernel panic | Phase 7 next |
| 2 | Apple Intelligence | 540 auto-execute tools, no input sanitization | Phase 6.4 |
| 3 | ANE DirectPathClient | Any app access, bypass SIDs, sparse validation | Phase 6.3 |
| 4 | 240 unprotected UserClients | Only 7 entitlements gate any | Phase 5.4-5.8 done |
| 5 | alwaysonexclavesd | Unsandboxed root, Exclave bridge | Documented |
| 6 | DART bypass SIDs | PCIe 2GB granularity, 9 DARTs affected | Documented |
| 7 | IOSurface cross-process | Properties survive Mach port, process name leak | Documented |
| 8 | GPU shared memory | 128MB, carveout enforcement disabled | Documented |

---

## Running on the Air (M5)

The Air should run the same Phase 1-3 enumeration, then focus on:

1. **Phase 4.2:** Full enumeration (Phases 1-3 equivalent)
2. **Phase 8.1:** BT bug reproduction
3. **Phase 4.3-4.5:** Cross-platform diff and unique surface identification

### Quick start on the Air:
```bash
git clone git@github.com:dmaynor/apple-vuln-research.git
cd apple-vuln-research
# Run basic data collection:
./scripts/air-m5-enumerate.sh
# Run full enumeration via Claude:
claude -p "Read RESEARCH_PLAN.md and RESEARCH_STATE.md. You are running on the MacBook Air M5. Execute Phase 4.2: run the same Phase 1-3 enumeration that was done on the Neo. Save findings to findings/analysis/air-m5-*.md. Commit and push after each phase." --allowedTools "Bash,Read,Write,Edit,Grep,Glob,Agent"
```
