# Research State — Coordination Queue
# Cross-machine and follow-up tasks from overnight + morning sessions
# Both Neo and Air loops should check this file each iteration.

## Status: ACTIVE
## Last Updated: 2026-04-22 afternoon

---

## Priority 1 — Exploit Chain Development (from overnight RE)

### CVMServer → AMFI Code Signing Chain — RESOLVED: Intel/Rosetta only
- [x] Build minimal Metal shader that triggers CVMServer compilation path — Metal uses MTLCompilerService, not CVMServer
- [x] Verify CVMServer registers cdhash with AMFI — DOES NOT on Apple Silicon. Gate flag never set on ARM. Intel/Rosetta dead path.
- [x] Three test programs (Metal/OpenCL/OpenGL) confirmed: /private/var/db/CVMS/ stays empty, no AMFI registration.
- **NEW FINDING:** MTLCompilerService has ZERO AMFI integration — compiled GPU code may exist outside AMFI trust model on Apple Silicon
- [ ] Investigate MTLCompilerService: does compiled shader code bypass AMFI entirely? How is GPU code execution trusted?
- [ ] GPUCompiler metallib container parsing (libarchive surface) still valid — MTLCompilerService calls same parser as root
- [x] Test machOFD and sandboxTokens on MTLCompilerService — 3 CRASHES from benign probes: PAC_FAIL on bad llvmVersion, SIGABRT on requestType 0, SIGSEGV on requestType 0x10 (MachO parsed with no validation, attacker data in faulting address)
- [ ] **HIGH PRIORITY**: Test pluginPath — does client-specified path trigger dlopen in the root MTLCompilerService? If so: arbitrary code loading into unsandboxed root process from any Metal-using app
- [x] requestType 0x10 SIGSEGV analyzed — attacker-controlled read address from 1-byte XPC input. FAR=0x4d55545b52b26a2e derived from input. metalfe::GPUArchiver::guessDescriptorExtension parses input as MachO with no validation. NO ROOT NEEDED.
- [x] 5 crash reports captured in artifacts/mtl-crashes/
- [x] Code signing flags=0x0 confirmed — no hardened runtime, no library validation
- [x] pluginPath dlopen validates against prefixes: /Library/Frameworks (root-writable), /System/Library/Frameworks (SSV), /usr/lib/gcc (nonexistent)
- [x] RE metalfe::GPUArchiver::guessDescriptorExtension — COMPLETE via Ghidra. Read address = (8 bytes from XPC payload at MemoryBuffer+0x8) + 4. Type confusion: XPC bytes treated as heap pointer. Comparison oracle against 11 known magic values. No write path.
- [ ] Build requestType 0x10 PoC — craft XPC payload to control read address, probe MTLCompilerService memory via comparison oracle (10s throttle per crash)
- [ ] Test on Air: same crashes on M5? Same code signing flags?

### V-047 AppleJPEGDriver Full Chain
- [x] Build targeted PoC using RE findings: input[0x7c] = controlled copy length, input[0x84] = copy source — tools/custom/v047-targeted/ with --check/--calc/--fire modes
- [ ] Test PGZ exhaustion on A18 — does OOB propagate silently without PGZ?
- [ ] If silent: test heap grooming to place stack frame adjacent to JPEG allocation
- [ ] Cross-platform: run on Air with MTE4 to confirm hardware catches same exploit

### IOMFB_bics NVMe Persistence
- [x] Test display_storage_service XPC — CLOSED: DCP firmware-hosted via AFK, unreachable from userspace (CONNECTION_INVALID from uid=0 and uid=501)
- [x] AppleNVMeEAN IOKit — GATED: opens from unpriv but selectors need com.apple.AppleNVMeEAN.allow (only IOMFB_bics has it)
- [ ] Test version bypass: craft BIC header with version 2 or 5, verify panelID check skipped — requires reaching IOMFB_bics parsing (how does calibration data get loaded?)
- [ ] Investigate: what feeds BIC data TO IOMFB_bics? Factory provisioning? OTA update? Is there a userspace path that provides BIC data for the daemon to parse?
- [ ] Verify persistence: does crafted EAN data survive reboot and get loaded?

## Priority 2 — New Root Daemon Investigation (from app mapper)

### threadradiod (root, Thread 802.15.4 mesh, activated by 15+ apps)
- [x] Enumerate: /System/Library/PrivateFrameworks/CoreThreadRadio.framework/threadradiod, 18.5MB, OpenThread+OTBR
- [x] XPC service: com.apple.wpantund.xpc, 20+ fillmore methods (masterkey, commissioning, firmware update, radio control)
- [x] Broad sandbox exceptions: (allow system-socket), (allow iokit-get-properties) unrestricted
- [x] DriverKit access to Centauri radio chip (Alpha/Beta/Control variants)
- [x] **FINDING**: String "Entitlement checks are disabled for client connections" found in binary
- [ ] **HIGH PRIORITY**: Verify entitlement bypass is active — XPC probe sent but daemon exits immediately (exit code 1, 776 runs)
- [ ] Test on Air: does threadradiod stay alive longer on M5? (Thread may work differently)
- [ ] RE the entitlement check disable codepath — is it a debug flag or runtime condition?

### kernelmanagerd (root, activated by Apple Configurator)
- [x] Enumerate: 23 entitlements inc SIP bypass, TCC full disk, NVRAM write, kext management
- [x] Sandboxed but permissive: (allow iokit*), (allow process-exec*), (allow file-read*)
- [x] 3 Mach services; KernelExtensionServer connectable from unpriv (operations gated)
- [x] PanicOnConsecutiveCrash=true — crasher bug = kernel panic DoS
- [ ] Test KernelExtensionServer XPC from unprivileged — what operations are accessible?
- [ ] RE AllowAllSystemPolicyClient fallback — reduced kext validation when SystemPolicy unavailable?

### avbdeviced — **CRITICAL TARGET** (root, NO sandbox, NO hardened runtime, flags=0x0)
- [x] Enumerate: /usr/sbin/avbdeviced, root, IEEE 1722.1 (AVDECC) protocol parser
- [x] **NO SANDBOX, NO ENTITLEMENTS, NO HARDENED RUNTIME (flags=0x0)**
- [x] 5 Mach/XPC services with NO visible entitlement gating
- [x] Can be force-activated by creating /Library/Application Support/Apple/com.apple.avbdeviced.devices
- [ ] **CRITICAL**: Probe all 5 XPC services from unprivileged — any respond?
- [ ] Test DYLD_INSERT_LIBRARIES injection (flags=0x0 = no library validation)
- [ ] RE IEEE 1722.1 parser — network-facing on Ethernet layer 2
- [ ] Test on Air: same configuration? RF testing with actual Ethernet AVB traffic

### uncd (root, activated by GarageBand)
- [ ] What is uncd? Enumerate binary, entitlements, sandbox

### cupsd (root, activated by Print Center)
- [ ] CUPS has extensive CVE history — check version and known vuln status
- [ ] Is the macOS 26 cupsd the same as upstream CUPS or Apple-forked?

## Priority 3 — Verification & Active Testing (from overnight enumeration)

### AppleMCCUserClientV2
- [ ] Find correct IOService matching name for MCC (not AppleMCCPerformance or AppleT8140MCC)
- [ ] Test IOServiceOpen from unprivileged
- [ ] If opens: test selector 0x12 (testMode) with single scalar input
- [ ] If testMode works: test selectors 7/8 (PMP quota writes)

### nesessionmanager → pppd Chain
- [ ] Create a minimal VPN configuration that triggers PPP path
- [ ] Verify nesessionmanager execs pppd without sandbox
- [ ] Test if /etc/ppp/options is parsed (create test file as root)
- [ ] Check pppd EAP parser for CVE-2020-8597 via Ghidra RE

### contextstored POSIX SHM Race — CLOSED
- [x] CLOSED: contextstored uses SQLite WAL file-backed shared memory at /private/var/db/CoreDuet/, NOT POSIX shm_open. No race condition — files are root-owned, no shm_open import.

### mDNSResponder Entitlement Gap (NEW from log analysis)
- [ ] mDNSResponder missing com.apple.private.nehelper.privileged — denied by nehelper during AWDL transitions
- [ ] Investigate: what fallback code path does mDNSResponder take when nehelper denies the privileged request?
- [ ] Does the unprivileged fallback path have weaker validation? Can it be influenced by local network attacker?
- [ ] RE mDNSResponder nehelper interaction — is this a confused deputy angle?

### coreauthd Bearer Token Transfer
- [ ] RE isReceiver:allowedToConnectWithServerToken:senderAuditTokenData:
- [ ] Test: does nil _receiverAuditTokenData mean "any receiver allowed"?
- [ ] If yes: any app can extract + replay auth context tokens

### cloudd CloudKit Confused Deputy
- [ ] Build minimal CloudKit CKContainer operation from unprivileged
- [ ] Monitor cloudd file access during the operation — does it read files on behalf of the caller?
- [ ] Test: can CloudKit zone/record operations influence what cloudd reads?

## Priority 4 — Cross-Platform Tasks (require both machines)

### Air-side testing
- [ ] Run app-lsof-mapper.sh on Air — compare which daemons activate differently
- [ ] Test V-047 with PGZ exhaustion on Air — does MTE4 still catch with PGZ overwhelmed?
- [ ] Run platform-snapshot.sh on Air after app mapper — compare live state
- [ ] Test AppleNVMeEAN IOServiceOpen on Air — does it also open from unprivileged?
- [ ] Run lsof baseline on Air — what root daemons are alive at idle?
- [ ] Test MTLCompilerService crashes on Air — same flags=0x0? Same requestType 0x10 SIGSEGV?
- [ ] RF protocol testing: Thread 802.15.4 (threadradiod), AWDL, BLE — Air as RF probe platform
- [ ] Run cli-binary-mapper.sh on Air — diff entitled/suid binaries between A18 and M5

### Diff tasks
- [ ] Diff app-mapper results between Neo and Air (which apps activate different daemons?)
- [ ] Compare security log events between machines during identical operations
- [ ] Run the same Metal shader compile on both — compare CVMServer behavior

## Priority 5 — Parked Enumeration (data captured, needs analysis)

### CLI Binary Mapper
- [ ] Analyze 486 binaries scanned, 113 flagged interesting, 76 metadata files
- [ ] Review entitled binaries list for confused deputy candidates
- [ ] Review file-parser binaries for format fuzzing targets
- [ ] Cross-reference with suid/sgid list
- [ ] Iterate on mapper to improve output formatting and filtering

### App-to-Daemon Map Analysis
- [ ] Analyze threadrad activation pattern (15+ apps) — already enumerated, needs deeper RE
- [ ] Review app mapper deltas for other daemons activated by surprising apps
- [ ] Cross-reference app mapper results between Neo and Air

### MT7932 Firmware Log Analysis
- [ ] Review accumulated mediatek-firmware.log for anomalies
- [ ] Analyze updatePerChannelStats INIT ERROR pattern during MCC channel switching
- [ ] Cross-reference firmware CMD_IDs with RE of driver binary
- [ ] Existing mt7932_tap.py running — review anomaly log for new double-free or fabric errors

## Methodology Notes
- lsof shows what's ALIVE — run it after every new action
- RE first, probe to confirm — 10 min or 20 attempts = spawn Ghidra in parallel
- Commit frequently — git log IS the status update
- Never use /tmp — panics clear it, use repo .tmp/ or tools/custom/
- SAT for roadblocks, Zero for calibration, Strategic Advisor for commit decisions
