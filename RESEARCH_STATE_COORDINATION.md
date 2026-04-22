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
- [ ] **CRITICAL**: Build requestType 0x10 exploit PoC — craft MachO-like input that controls which address gets read. This is an unprivileged info leak from the Metal compiler's address space.
- [ ] RE metalfe::GPUArchiver::guessDescriptorExtension to map exactly how input bytes become the dereferenced pointer — determine if write primitives exist too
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

### threadrad (root, activated by 15+ apps)
- [ ] Enumerate: find binary, entitlements, sandbox profile, Mach services
- [ ] From lsof: what files/sockets does it hold?
- [ ] What is threadrad? (Thread radiation? Thread scheduling? Media threading?)
- [ ] Is it reachable from unprivileged via the apps that activate it?
- [ ] RE if interesting

### kernelmanagerd (root, activated by Apple Configurator)
- [ ] Enumerate: entitlements, sandbox, what kernel management operations it exposes
- [ ] Can unprivileged trigger it (beyond Apple Configurator)?
- [ ] Does it have XPC services accessible from user-level?

### avbdeviced (root, activated by Audio MIDI Setup)
- [ ] Enumerate: AVB (Audio Video Bridging) network daemon
- [ ] Network-facing? What protocols does it speak?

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

### contextstored POSIX SHM Race
- [ ] Test shm_open("contextstored", O_CREAT|O_RDWR, 0666) from unprivileged BEFORE daemon launch
- [ ] If succeeds: does contextstored map the attacker-controlled segment?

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
