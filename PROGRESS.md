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

### 2026-03-12 — Phase 1.3: Firmware Inventory Complete
- System firmware: iBoot 13822.81.10, single-stage boot
- Decoded boot chain firmware load order from NVRAM breadcrumbs: RSM3 → AVE → ISP → GFX → PMP → kernel
- **CRITICAL: WiFi/BT is MediaTek MT7932, NOT Broadcom** despite `wlan-pcie,bcm4387` compatible string
  - WiFi: MTK_driverkit-290.14 (DriverKit, userspace driver "AppleSunriseWLAN")
  - BT: MT7932, HCI rev 0914, firmware "IzubaA" variant
  - First MediaTek wireless in a Mac — new attack surface
- NVMe: Apple SSD AP0512Z, Sandisk S5E TLC, FW 2914.80., AES-XTS encryption
- Display: DP855 TCON, firmware v300, security level 3
- USB-C: both ports at FW version 0x99
- All coprocessors use ascwrap-v6 mailbox; individual RTKit versions not exposed to userspace
- ISP/ANE firmware loaded in boot chain, not from disk (Exclave-native)
- Product node reveals: `graphics-featureset-class` = APPLE9, `has-virtualization` = 1, `exclaves-enabled` = 1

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
- **MediaTek MT7932 WiFi/BT**: First MediaTek wireless in a Mac. Device tree says BCM4387 but actual HW is MTK. New, less-tested attack surface.
- **Boot chain order**: RSM3 → AVE → ISP → GFX → PMP → kernel. ISP/GFX firmware loaded before kernel.
- **iBoot 13822.81.10**: Single-stage boot. Boot breadcrumbs in NVRAM reveal full firmware load sequence.

### 2026-03-12 — Phase 1.4: Boot Chain Analysis Complete
- Secure Boot: Full Security with all protections enabled (SIP, CTRR, SSV, boot-arg filtering)
- Single-stage iBoot 13822.81.10 with SHA-384 trust chain
- Signed System Volume (SSV) sealed snapshot at /
- Apple Pay Secure Element: JCOP 21.05, NXP hardware (N5E platform), FW 0x82350500
- Recovery partition: 5.37GB Apple_APFS_Recovery, Apple Fabric protocol
- No third-party kexts loaded (panicmedic-auxkc-present = false)
- `bputil` requires root — boot policy details blocked without sudo
- **Key notes:**
  - `security-downgradable` = 1 allows transition to Permissive Security (by design for macOS)
  - Boot-arg whitelist includes `kperf`/`trace` — profiling available
  - JCOP SE is independent security domain from SEP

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

### 2026-03-12 — Phase 2.1: Kernel Extensions Complete
- Full kext inventory: 249 loaded (242 with kernel addresses, 7 KPIs), 748 on disk, 16 DriverKit extensions
- 14 T8140-specific kexts loaded: SoC platform, GPU (G17P), ANE (H16), Camera (H16), Display (H17P), Everest error handler
- 8 Exclave framework kexts in production use (audio, display, SEP proxy, brightness)
- ~42 iOS-shared kexts (17% of loaded) including IOMobileGraphicsFamily, AMFI, CoreTrust, SEP stack
- Legacy S5L-era bus drivers from iPhone 3GS through 6s still loaded on A18
- **Key findings:**
  - Sunrise BT dext has `com.apple.private.driverkit.test-driver` entitlement in production
  - Sunrise WLAN allows any UserClient access, lacks hardened-process (BCM WLAN has it)
  - H16 camera daemon sandbox allows access to GPU, ANE, video encoder, AND keystore — wide IOKit surface
  - ANE daemon sandbox is tighter — only ANE and IOSurface UserClients
  - T8142 (A18 non-Pro variant) has CLPCServer kext — potential server/desktop product
  - T8310 ANEHAL and T8150 PMGR on disk — future chip kexts
  - lifs filesystem v1 — new, early maturity
  - XrtHostedXnu — visionOS hosting compiled into kernel
  - Video codecs (AVE2+AVD) are largest kexts at 1.6MB combined — major attack surface
  - AppleARMPlatform has 105 downstream dependencies — highest-impact target

### 2026-03-12 — Phase 2.2: IOKit Drivers Complete
- Full IORegistry enumeration across all 8 planes (IOService, IODeviceTree, IOPower, WiFiDKCoreCapture, IOPort, IOAccessory, IOUSB, CoreCapture)
- 1,685 IOService nodes, 381 unique classes, 48 UserClient class types
- 5 DriverKit user-space servers active: Sunrise WiFi, Sunrise BT, HID, BT Serial, Dock Serial
- **Key findings:**
  - 240 UserClient instances have NO IOKit-level entitlement checks — security relies entirely on sandbox/TCC
  - Only 7 unique entitlements gate any UserClients at all
  - AppleKeyStoreUserClient (106 instances) — most widely opened kernel interface
  - AGXDeviceUserClient (45 instances) — complex GPU interface, historical exploit target
  - WiFiDKCoreCapture is a NEW registry plane for MediaTek WiFi diagnostics — not present on M-series
  - Sunrise WiFi DEXT exposes 7 virtual interfaces (Infra, AWDL, SoftAP, NAN Discovery, NAN Data, Low Latency x2)
  - WindowServer is the top consumer with 71 active UserClients
  - RTBuddyEndpointService (47 instances) — each is a coprocessor trust boundary crossing
  - CDHash verification gates all DEXT loading — prevents unauthorized driver replacement
  - IOUserDockChannelSerial provides physical debug/diagnostic serial access

### 2026-03-12 — Phase 2.3: System Services Complete
- 2,007 total Mach services: 664 system domain (407 active), 1,343 user domain (885 active)
- 422 LaunchDaemons, 460 LaunchAgents, 87 always-running KeepAlive daemons
- 380 embedded XPC services (96 in public, 284 in private frameworks)
- **Key findings:**
  - Apple Intelligence is the largest new service surface: 29+ Mach services, 12+ dedicated daemons
    - intelligenceplatformd: entity tagging, knowledge graph, inference support
    - generativeexperiencesd: text composition, summarization, RAG retrieval
    - ciphermld: on-device ML inference with 12-hour model rotation
    - ExternalPartnerCredentialStorage: stores third-party AI provider credentials
    - intelligenceflow.toolbox: AI tool-calling framework (confused deputy risk)
  - alwaysonexclavesd: always-on Exclave coordinator with crash recovery, `com.apple.conclave.AlwaysOnExclaves`
  - trustd and securityd.system have DEBUGSCOPE environment variables set in production
  - SecurityAgent runs as `_securityagent` user (separate privilege domain)
  - ANE daemon (aned) has `com.apple.ane.iokit-user-access` entitlement, activates on app registration
  - Push notifications (APS) is largest single namespace (73 services in user domain)
  - WiFiDKCoreCapture is a new registry plane for MediaTek diagnostic capture
  - No third-party LaunchDaemons/Agents installed (clean system)

## Decisions Log
| Date | Decision | Reasoning |
|------|----------|-----------|
| 2026-03-12 | Software-first approach | Exhaust OS-level research before hardware probing |
| 2026-03-12 | Restart-with-state loop | Fresh context per iteration beats one long degrading session |
| 2026-03-12 | Build tools as needed | Custom tools get registered and documented for reuse |

## Dead Ends
(Documented so we don't revisit them)
