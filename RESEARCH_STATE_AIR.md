# Research State — MacBook Air M5 (T8142)

## Status: IN_PROGRESS
## Current Phase: 18 — Unexplored Kernel Syscall Interfaces & Process Manipulation
## Last Updated: 2026-03-13

---

## Phase 4.2: Air M5 Enumeration ✅ COMPLETE
- [x] Hardware fingerprinting (chip ID, device tree, firmware, boot chain)
- [x] OS enumeration (kexts, IOKit, services, entitlements, frameworks, security, daemons)
- [x] Attack surface mapping (external interfaces, internal boundaries, kernel)
- [x] Cross-platform diff with Neo — findings-air-m5/analysis/cross-platform-diff.md
- [x] BT architecture correction — findings-air-m5/hw/bt-m5-critical-correction.md

## Phase 8.3: Apple Centauri Deep Dive
### 8.3.1 CentauriBeta (Bluetooth N1) RE ✅ COMPLETE
- [x] Extract AppleCentauriBeta.dext — 132KB stub + DriverKit shared cache frameworks
- [x] Identify all exported symbols and classes — CentauriSubsystem hierarchy, 6 UserClient classes
- [x] Enumerate UserClient methods — 10 dispatch methods on InterfaceUserClient, sendImage/readRegister/writeRegister on BootUserClient
- [x] Test IOServiceOpen from unprivileged — ALL 24 IOUserService instances BLOCKED
- [x] Compare entitlements and access model vs AppleSunriseBluetooth (Neo) — no allow-any-userclient, no test-driver, has app-sandbox
- [x] Found: WriteMem32/ReadMem32 on Control, TriggerPanic exported, CentauriDebugTransportTest in prod
- [x] Document CentauriBeta attack surface — findings-air-m5/hw/centauri-bt-deep-dive.md

### 8.3.2 CentauriAlpha (WiFi 7) RE ✅ COMPLETE
- [x] Extract AppleCentauriAlpha.dext arm64e binary — 132KB stub, same pattern as Beta
- [x] Identify WiFi 7 (802.11be) specific handlers — 15+ MLO symbols, EHT IE parsing, MLD support, 29 ACI adapter classes (960 symbols)
- [x] Enumerate IOCTL handlers — 578 APPLE80211_IOC entries (vs Neo's 486, 19% more), 41 new WCL IOCTLs, 20 debug commands
- [x] Test IOServiceOpen from unprivileged — ALL WiFi UserClients BLOCKED (IOUserNetworkWLAN gate, same as Neo)
- [x] Map firmware loading path — ftab.bin 34.4MB/47 sections, IMG4-signed, 3-layer validation, ACIPC boot protocol
- [x] Document CentauriAlpha attack surface — findings-air-m5/hw/centauri-wifi-deep-dive.md

### 8.3.3 CentauriControl RE ✅ COMPLETE
- [x] Extract AppleCentauriControl.dext — 132KB stub, tri-function PCI chip (Control/WiFi/BT)
- [x] AirshipCentauriHelperMemregionUserClient — memregion_map/unmap/activate/set_backing_memory, shared memory with firmware
- [x] AirshipCentauriHelperBootUserClient — sendImage + readRegister/writeRegister → WriteMem32/ReadMem32 MMIO, register name gating via getRegisterNameForSelector
- [x] Map PCI BAR — BAR0 config, BAR1 64-bit prefetchable at 0x18200000000, VSEC at 0x298
- [x] Document CentauriControl findings — findings-air-m5/hw/centauri-control-deep-dive.md
- [x] IOServiceOpen probe for Control UserClients — ALL 1,290 attempts BLOCKED (kIOReturnNotPermitted + kIOReturnNotPrivileged), WriteMem32/ReadMem32/sendImage structurally unreachable from userspace

## Phase 8.4: Thunderbolt 4 Attack Surface ✅ COMPLETE
- [x] Enumerate TB4 IOKit service tree — 2x NHIType7, Type7 controllers, USB4 v2
- [x] Map TB4 DART configuration — bypass SIDs 253/255, 4MB granularity, relaxed-rw-protections
- [x] Assess PCIe tunneling — WiFi/BT on same PCIe fabric, XDomain active en1@80Gbps
- [x] Document TB4 attack surface — findings-air-m5/hw/thunderbolt-attack-surface.md
- [ ] Test DMA protection for hot-plugged TB devices (REQUIRES HARDWARE)

## Phase 8.5: MTE4 Analysis ✅ COMPLETE
- [x] Confirm MTE4 mode — store-only, async disabled, FEAT_MTE4 + FEAT_MTE2
- [x] Tags NOT in pointers (FEAT_MTE_NO_ADDRESS_TAGS) — separate tag storage pages
- [x] Kernel-only: ~2.2GB tagged memory (8.9% of RAM), userspace gets no MTE
- [x] UAF write/read both succeed in userspace — no enforcement
- [x] Store-only means read-based exploits bypass MTE entirely
- [x] Document findings — findings-air-m5/os/mte4-analysis.md

## Phase 8.6: ANE Comparison ✅ COMPLETE
- [x] Confirm ANE UserClient requires entitlement on M5 — DOES NOT: type=1 IOServiceOpen OPEN from unprivileged, same as Neo
- [x] Enumerate H1xANELoadBalancerClient methods — accessible via type=1 connection
- [x] Compare ANE DART config (bypass SIDs, mappers) vs Neo — identical: bypass-10, bypass-13, same mapper layout, same exclave SIDs 1-7
- [x] Test if DirectPathClient exists but is hidden — YES: instantiated on-demand via type=1, not visible in static ioreg
- [x] Document ANE comparison — findings-air-m5/os/ane-m5-comparison.md + updated ane-attack-surface.md

## Phase 6.4: Apple Intelligence Tool Execution PoC ✅ COMPLETE
- [x] Craft prompt injection payload — agenticPlannerZincUrl preference redirect identified as more reliable vector than email injection
- [x] Test disableToolBoxAllowList preference bypass — CONFIRMED: writable from unprivileged via `defaults write com.apple.intelligenceflow`, sandbox explicitly allows this domain. Also: bypassTranscriptWriteRedaction, inputValidation=false writable
- [x] Test auto-execute tool chain — Mapped: TriggerDefinition.Flag.isAllowedToRunAutomatically, ToolDialogHandler confirmation bypass via shouldShowPrompt=false
- [x] Test screen capture injection — intelligencecontextd has kTCCServiceScreenCapture+noprompt, screen content fed to context pipeline
- [x] Document findings — findings-air-m5/os/intelligence-tool-execution-poc.md

## Phase 8.7: M5 Comprehensive UserClient Access Audit ✅ COMPLETE
### 8.7.1 Full IOKit UserClient Sweep
- [x] Enumerate ALL IOKit services with UserClient classes on M5 — 114 unique classes with UserClient factories, 109 unique UserClient types
- [x] Test IOServiceOpen from unprivileged (type 0-3) for every matchable service — all 114 tested (sweep + targeted missing probe)
- [x] Identify all services that open without entitlements — **62 unique services open from unprivileged** (vs Neo's 21 — broader test coverage explains difference)
- [x] For opened services, test external method selectors (0-31) — 8 services have succeeding selectors (AKS, FDE, AES, TimeSync x4, AMFI)
- [x] Compare results with Neo Phase 5.4 — core high-value targets identical (AKS, FDE, AES sel 2, AMFI). M5 has TB4 controller + ANS3 + more HID
- [x] Identify M5-only UserClients — IOThunderboltControllerType7, AppleANS3CGv2Controller, AppleDeviceManagementHIDEventService
- [x] Found: IOServiceOpen can cause unkillable process state (kernel deadlock) — potential DoS vector
- [x] Document findings — findings-air-m5/os/userclient-access-audit.md

### 8.7.2 Kernel Hang Isolation ✅ COMPLETE
- [x] Identify which IOKit service causes unkillable process state — **AppleS8000AESAccelerator selector 2**
- [x] Build targeted probe with fork() isolation + 10s timeout per service — hang_isolator.c
- [x] Tested all 52 opened services × 32 selectors — ONLY AppleS8000AESAccelerator sel 2 causes hang
- [x] Fork-sensitive: returns SUCCESS in single process, hangs in forked child → concurrency bug in AES command dispatch
- [x] Unkillable after SIGKILL — kernel-level DoS from unprivileged, zombie accumulation
- [x] Document findings — updated userclient-access-audit.md

## Phase 8.8: High-Value Target Deep Probing ✅ COMPLETE
### 8.8.1 AES Accelerator DoS Reproducibility ✅ COMPLETE
- [x] Build clean PoC — aes_dos_poc.c, 100% reproducible (3/3 children hung)
- [x] Test: zombie accumulation — 3 unkillable processes created, PARENT also hangs after ~2 zombies
- [x] Test: DoS is contagious — after zombies exist, ANY process calling IOKit AES hangs (parent stuck in 'U' state)
- [x] Test: CommonCrypto/OpenSSL AES — UNAFFECTED (uses corecrypto kext, not IOKit UserClient)
- [x] Document PoC and reproducibility — findings-air-m5/os/aes-accelerator-dos-poc.md

### 8.8.2 AppleKeyStore Extended Selector Probing ✅ COMPLETE
- [x] Probe selectors 0-511 with 3 calling conventions — 512 tested, 0 Unsupported (all dispatched)
- [x] 3 selectors succeed (0, 1, 16) — identical to Neo
- [x] 80 selectors return NotPrivileged — have handlers but require entitlements
- [x] 424 selectors return NotReady — dispatch table entries requiring connection state
- [x] 4 selectors DIFFER between scalar/struct: sel 8 (NotReady→NotPermitted), 17 (NotReady→InternalError), 32, 35
- [x] Sel 1 timing: 5,459us (SEP communication) — matches Neo (~5,800us, M5 7.4% faster)
- [x] Compare with Neo — identical selector map, identical access pattern

## Phase 8.9: AGX GPU Deep Probe ✅ COMPLETE
### 8.9.1 AGX Service Enumeration & Access Testing
- [x] Enumerate AGX GPU service tree — AGXAcceleratorG17G, gpu,t8142, 10 cores, AGXG17G 345.20.4
- [x] Test AGXDeviceUserClient IOServiceOpen — ALL types return NotReady (framework-gated, not entitlement-gated)
- [x] Metal framework full access confirmed — compute, 13.6GB buffers, IOSurface textures, all from unprivileged
- [x] GPU memory: lazy-backed unified memory, no DART (uses UAT), 20GB virtual allocation possible
- [x] Direct IOKit selector probing NOT possible — NotReady blocks all IOServiceOpen, framework validates commands
- [x] Compare with Neo — same AGXG17G kext family, 40 vs 45 instances, 10 vs 5 cores, same access model
- [x] Document findings — findings-air-m5/os/agx-gpu-deep-probe.md

## Phase 8.10: DCP Display Coprocessor Deep Probe
### 8.10.1 DCP Service Enumeration & Access Testing
- [x] Enumerate all DCP-related IOKit services and their relationships — 3 pipelines, 10 proxy classes, all open unprivileged, 256 catch-all selectors, WindowServer panic from notification port starvation (CVSS 7.1)
- [x] Test DCP proxy UserClient methods with structured inputs (not just scalar selectors) — 256 selectors all BadArg (check exact EPIC struct format needed)
- [x] Probe DCPAVControllerProxy for display configuration manipulation — all open, 256 catch-all, BadArg on all input formats
- [x] Map DCP firmware communication path (RTBuddy(DCP) → DART → coprocessor) — 9 DARTs, 3 RTBuddy instances, 42 AFK endpoints
- [x] Test dcpext1 (Air-only third display pipeline) accessibility — all 3 pipelines accessible, IOMobileFramebufferShim 6 client types open
- [x] Document findings — findings-air-m5/hw/dcp-display-deep-probe.md
- [x] **PANIC FINDING**: WindowServer kernel panic from DCP notification port interference — unprivileged DoS, CVSS 7.1 — findings-air-m5/hw/windowserver-panic-dcp-probe.md
- [x] Test new DCP proxy classes (DCPAVPowerControllerProxy, DCPAVRemoteSACControllerProxy, AppleDCPDPTXRemotePortProxy) — ALL types 0-10 return BadArgument, properly gated beyond type parameter
- [x] IOMFB selectors 59-65, 70-71 return kIOReturnAborted (display config handlers, need external display). Sel 76 has handler (BadArgument). 29 AFK endpoints across 3 pipelines.

### 8.10.2 IOTimeSync Cross-Device Analysis ✅ COMPLETE
- [x] Extract data from working selectors (5, 6, 8, 9, 15) — sel 5/6 ClockManager and sel 9 gPTPManager return SUCCESS (all zeros, no active PTP session). 23+ BadArgument selectors resist all input formats.
- [x] Test gPTP manipulation — cannot manipulate without TB4 device connected. 3 selectors are NotPrivileged (explicit write gate). REQUIRES HARDWARE for further testing.
- [x] Assess timing attack implications — LocalClockPort leaks sync counter/priorities/accuracy via ioreg. Clock skew injection theoretically possible with TB4 + proper struct formats.
- [x] Document findings — findings-air-m5/os/timesync-exploitation.md

### 8.10.3 Skywalk Network Stack Probing ✅ COMPLETE
- [x] Enumerate Skywalk channel syscalls available from unprivileged — ALL 15 symbols found in libsystem_kernel. __nexus_open returns EOPNOTSUPP (root required). __channel_open returns EINVAL (needs valid nexus UUID).
- [x] Test channel creation and packet injection capabilities — BLOCKED. os_nexus_controller_create() creates userspace wrapper but kernel calls rejected. No packet injection possible from unprivileged.
- [x] Map nexus providers and flowswitch architecture — 4 IOSkywalkEthernetInterface (WiFi: STA/Hotspot/AWDL/LowLatency), 0 FlowSwitch/Controller instances. BSDClient blocked with BadArgument on all types 0-20.
- [x] Document findings — findings-air-m5/os/skywalk-network-probe.md

## Phase 9: Edge Case & XPC Fuzzing (Interactive Session)

### 9.1 XPC Service Crash Bugs ✅ COMPLETE
- [x] Probed 24 Apple Intelligence/Siri XPC services — 21 properly gated, 3 crash
- [x] siriinferenced, siri.context.service, siriknowledged — 100% crash on ANY XPC message (25/25 repeated, 60/60 rapid-fire)
- [x] No message format prevents crash — empty dict, keyed dicts all trigger
- [x] Document findings — findings-air-m5/os/siri-xpc-crash-bugs.md

### 9.2 IOKit Scanner & Fuzzing Results ✅ COMPLETE
- [x] Ran uc_scanner on AppleKeyStore, AppleFDEKeyStore, AMFI, IOAESAccelerator, IOSurfaceRoot, AppleAPFSContainer, AppleSMC
- [x] IOAESAccelerator sel 2: 34s unprivileged crypto op, 100 simultaneous connections (no limit)
- [x] AppleKeyStore confused deputy: struct input reaches key lookup on sel 17/35 (NotFound) before auth — info leak
- [x] DART/RTBuddy/SPMI infrastructure: all 152 instances properly gated
- [x] AppleHPM: 3 instances × 8 types all open (24 connections), but all selectors state-gated (NotReady)
- [x] Document findings — findings-air-m5/os/iokit-uc-scanner-results.md

### 9.3 XPC Mass Sweep & Info Extraction ✅ COMPLETE
- [x] Broad XPC service crash sweep — 2,401 services tested: 1,503 CRASHED (mostly not-running), 86 REPLIED with data, 285 TIMEOUT, 518 INVALID
- [x] Identify services with reply data — 86 services return XPC dicts: authd, securityd, bluetooth.xpc, mDNSResponder, modelmanager (297-byte CodableBody), containermanagerd, analyticsd, diagnosticservicesd, omniSearch (4 svc), ProactiveSummarization, Spotlight (3 svc)
- [x] Extract and analyze reply data — most return error codes in structured format; modelmanager returns largest non-error payload (297 bytes CodableBody with ML model state)
- [x] Document findings — findings-air-m5/os/xpc-mass-sweep-results.md

### 9.4 NECP (Network Extension Control Policy) Attack Surface ✅ COMPLETE
- [x] Discovered necp_open (syscall 501) accessible from unprivileged — returns kernel fd
- [x] NECP client ADD/REMOVE/LIST/COPY all succeed — 31 parameter types accepted without validation
- [x] LIST leaks network policy data: local IP (192.168.0.1), interface UUIDs, routing decisions — 222 bytes per query
- [x] PID impersonation: can create NECP clients for ANY PID (0=kernel, 1=launchd)
- [x] Resource exhaustion: 10,000+ fds, 5,000+ clients/fd, 56,440 clients/sec — no rate limiting
- [x] Action 5 (APPLY policy) blocked (EPERM), Action 25 requires auth — but interface reaches kernel checks
- [x] Document findings — findings-air-m5/os/necp-unprivileged-access.md

### 9.5 Skywalk Deep Probe ✅ COMPLETE
- [x] libnetwork.dylib exports all Skywalk channel/nexus symbols (os_channel_create, __nexus_open etc.)
- [x] IOSkywalkFamily kext loaded, but nexus/channel creation blocked from unprivileged
- [x] utun_control accessible (id=5) but connect blocked (EPERM)
- [x] Syscalls 501-520 probed — 501 (necp_open) SUCCESS, 518-519 EPERM (privileged but present)
- [x] BPF devices all permission denied

### 9.6 Edge Case Probes ✅ COMPLETE
- [x] AppleSMC: sel 0/1 accept struct input (SUCCESS), return zeroed data — need correct SMC key struct format
- [x] AMFI: sel 4/16/17 all return Unsupported (not BadArg) from unprivileged — scanner used different calling convention
- [x] Mach ports: task_for_pid blocked for all targets (kernel, launchd, parent), no host special ports accessible
- [x] New syscalls: range 520-600 all SIGABRT (system kills process attempting deprecated syscall interface)
- [x] IOKit memory mapping: no mappable memory types on any of 6 tested services

### 9.7 IOSurface Systematic Fuzzing ✅ COMPLETE
- [x] 256 selectors × 9 input variations = 2,304 probes — ALL return BadArg/Unsupported
- [x] IOSurfaceRoot type=0 connection has no accessible selectors without framework-created IOSurface handles
- [x] Attack surface requires IOSurface framework (creates object first, then uses selectors on it)

### 9.8 NSXPC Protocol Confusion Testing ✅ COMPLETE
- [x] Built nsxpc_confusion.m probe with 7 message formats (empty, NSXPC skeleton, invalid selector, null args, bogus archive, huge proxy, interface name)
- [x] Tested 29 high-value services (authd, securityd, bluetooth, modelmanager, siriactionsd, Siri crashers, etc.)
- [x] Result: NO differential behavior — all 29 services return identical responses regardless of NSXPC-formatted keys
- [x] Services handle messages at raw XPC layer before NSXPC parsing — protocol confusion is NOT viable
- [x] backupd.xpc generates unique UUID per message (minor: session token generation oracle)
- [x] Siri crashers (3) confirmed: crash on ALL 7 formats, bug is pre-content (connection/receipt layer)
- [x] Document findings — findings-air-m5/os/nsxpc-protocol-confusion.md

### 9.9 Timeout Service Hang Analysis ✅ COMPLETE
- [x] Probed 15 high-impact timeout services (thermald, coreaudiod, cameracaptured, etc.) with 15s timeout × 3 attempts
- [x] 14/15 silently drop messages (proper behavior) — no crash, no data leak, no child hang
- [x] taskgated crashes on empty XPC message (106ms, consistent) — code signing validation DoS vector
- [x] No permanent hang vectors found — all timeout services release connection resources cleanly

### 9.10 Deep XPC Data Extraction ✅ COMPLETE
- [x] Full reply decode with hex dumps for 15 data-returning services
- [x] securityd expects "query" key — error leaks expected message format for keychain queries
- [x] bluetooth.xpc expects "message type" — CBErrorDomain -6705 reveals CoreBluetooth XPC protocol
- [x] modelmanager leaks Swift class hierarchy (ModelManagerServices.TaskCancellableMessage<ModelXPCRequest>)
- [x] siriactionsd leaks VoiceShortcuts.VCDaemonXPCServer.DaemonError class names
- [x] CodableBody binary format partially decoded: TLV with type tags 0x13=struct, 0x03=string, 0x06=int
- [x] Document findings — findings-air-m5/os/xpc-edge-case-comprehensive.md

### 9.11 securityd XPC Operation Enumeration ✅ COMPLETE
- [x] Discovered securityd.xpc dispatches on "operation" uint64 key — swept ops 0-50
- [x] **13 operations succeed from unprivileged with no auth** (ops 4-8, 19-27, 38) — reach securityd code paths
- [x] 5 operations return status data from unprivileged (ops 7, 18, 22, 29, 31)
- [x] Error messages leak internal function names: keychain_backup, ProcessSyncWithAllPeers, TryUserCredentials, etc.
- [x] Error messages leak 3 private entitlement names: restore-keychain, keychain-sync-updates, keychain-cloud-circle
- [x] Error messages leak PID, connection#, request#, login factor — connection state tracking
- [x] securityd.systemkeychain is stricter (ops 4-10 return -909 vs EMPTY_SUCCESS on securityd.xpc)
- [x] Document findings — findings-air-m5/os/securityd-operation-map.md

## Phase 10: Deep Exploitation of High-Value Findings

### 10.1 securityd Deep Probe — Unauthenticated Operation Exploitation ✅ COMPLETE
- [x] Probe 13 unauth ops with input keys — 21 key variations tested across all 13 ops, most remain EMPTY_SUCCESS regardless of input
- [x] Map operations 51-200 — **136 total ops with handlers**, 80+ new EMPTY_SUCCESS, ops 136-200 are past dispatch table (no-op)
- [x] **8 new private entitlements discovered** (circle.join, syncbubble-keychain, migrate-musr, allow-update-tokens, certificates, backuptableops, keychaincontrol, allow-delete-on-sign-out)
- [x] **35+ internal function names leaked** — full iCloud Keychain circle API: RequestToJoinAfterRestore, ResetToOffering, RemoveThisDeviceFromCircle, CopyPeerPeerInfo, etc.
- [x] **Ops 107-108 reach DER decoder from unprivileged** — com.apple.security.cfder.error domain, expects DER-encoded SOSPeerInfo
- [x] **Op 94 returns capability data** — {system-keychain:false, status:true, network-extension:false}
- [x] **Op 90 returns status:true** (most return false — active security state indicator)
- [x] SecItem CRUD (ops 0-3) needs plist-encoded query — Security.framework works: 62 genp + 1 inet + 2 cert + 6 keys readable (access-group-scoped)
- [x] Built securityd_deep_probe + securityd_targeted tools
- [x] Document findings — findings-air-m5/os/securityd-deep-probe.md

### 10.2 NECP Policy Manipulation & Network Hijacking ✅ COMPLETE
- [x] APPLY (action 5) properly EPERM-gated — no routing manipulation possible from unprivileged
- [x] PID impersonation is **rejected at kernel level** — kernel overwrites client PID with real PID, routing uses actual caller
- [x] **27 action codes mapped** (0-27), 6 accessible unprivileged: ADD/REMOVE/COPY/LIST/18 + necp_open
- [x] necp_open flags: bit 0x01 requires privilege, bits 0x02/0x08/0x10 accessible
- [x] Action 18 is benign no-op — no data returned, no state change, likely keepalive
- [x] **Confirmed risks**: info disclosure (local IP/interfaces) + kernel DoS (unlimited allocs, 56K/sec)
- [x] **Mitigated risks**: APPLY blocked, PID overwritten, privileged actions (20/23/25) properly gated
- [x] Document findings — findings-air-m5/os/necp-deep-exploitation.md

### 10.3 taskgated Crash PoC & Code Signing DoS ✅ COMPLETE
- [x] **100% reproducible crash** — empty XPC dict to com.apple.taskgated, ~300μs
- [x] **No launchd throttle** — 20+ rapid crashes succeed, no rate limiting
- [x] **Infinite crash loop** — launchd restarts → pending connection crashes again
- [x] **Process launch UNAFFECTED** — /usr/bin/true works fine during crash (1.3-6.4ms)
- [x] **Low severity** — CVSS 3.3, DoS of taskgated but kernel handles code signing independently
- [x] Document findings — findings-air-m5/os/taskgated-crash-dos.md

## Phase 11: Parser Fuzzing & Kernel Interface Deep Probing

### 11.1 securityd DER Decoder Fuzzing (ops 107-108) ✅ COMPLETE
- [x] Build DER fuzzer targeting ops 107-108 — 4 rounds, 300+ test vectors
- [x] Craft malformed DER inputs: truncated, oversized, invalid tags, nested overflow, zero-length, random mutations
- [x] **CFDER decoder is crash-resistant** — 0 crashes, 0 hangs, 0 timeouts across all test vectors
- [x] **Discovered correct SOSPeerInfo envelope format** — SEQUENCE{OCTET(desc), OCTET(sig)} reaches SOS layer (error 1040)
- [x] **3 CFDER error codes map to parse depth**: -6 (null), -1 (SEQUENCE decoded), -2 (deeper parse fail)
- [x] **SOS circle ops (44-93) properly entitlement-gated** — -34018 on all
- [x] 100 random byte mutations: 0 crashes — securityd handles all malformed inputs safely
- [x] Document findings — findings-air-m5/os/securityd-der-fuzzing.md

### 11.2 AppleSMC Key Enumeration & Probing ✅ COMPLETE
- [x] Build SMC probes (smc_probe, smc_v2, smc_enum, smc_as_probe) — 4 tools, exhaustive format testing
- [x] Sel 0/1 accept any struct size 4-80, always return SUCCESS with **all zeros** — silent entitlement denial
- [x] Sel 2 rejects all struct sizes 1-256 with BadArg — format changed or disabled on Apple Silicon
- [x] **com.apple.private.applesmc.user-access** entitlement required for actual data access
- [x] RTBuddy-based SMC architecture isolates access through mailbox protocol
- [x] No readable keys without entitlement — dead end for unprivileged access
- [x] Document findings — findings-air-m5/hw/smc-key-enumeration.md

### 11.3 securityd SecItem Cross-Access-Group Probing ✅ COMPLETE
- [x] Enumerate all accessible access groups and their item counts — 62 GenericPassword + 1 InternetPassword + 2 Certificates + 6 Keys
- [x] Test cross-access-group read with known group IDs — ALL groups return same 62 items (access groups NOT enforced on macOS)
- [x] Test SecItemAdd to privileged access groups — writes succeed to com.apple.security, apple, com.apple.keychain (only com.apple.token blocked)
- [x] Reading actual data (kSecReturnData) triggers user prompt — correct defense
- [x] Document findings — findings-air-m5/os/secitem-cross-access-group.md

## Phase 12: Video Codec & DART Deep Probing

### 12.1 Video Codec & DART Enumeration ✅ COMPLETE
- [x] **AppleAVE2Driver: ALL types 0-10 OPEN from unprivileged** — no entitlement gate, 200+ connections, no limit
- [x] 10 selectors dispatched (1-10), all BadArg without VideoToolbox session state
- [x] All struct format variations tested (sizes 4-4096, magic values, mixed scalar+struct) — all BadArg
- [x] No memory mapping, no notification ports accepted
- [x] **AppleAVD: BLOCKED** — IOServiceOpen fails on all types
- [x] **AppleSPUProfileDriver: ALL types 0-10 OPEN** — 12 selectors, sels 3/8/9 return different error for struct
- [x] **29 DART units enumerated, 0 open from userspace** — all properly gated
- [x] dart-avd/dart-ave have NO bypass SIDs — proper isolation
- [x] dart-apciec0/1 (Thunderbolt) have bypass SIDs 253/255 AND relaxed-rw-protections
- [x] dart-ane has bypass SIDs 10/13, dart-isp has bypass SID 15
- [x] Document findings — findings-air-m5/hw/video-codec-attack-surface.md

## Phase 13: Framework-Mediated Attack Surface Exploitation

### 13.1 VideoToolbox-Mediated AVE2 Probing ✅ COMPLETE
- [x] Use VideoToolbox framework to create VTCompressionSession, then probe IOKit selectors with state established — per-connection state isolation, second connection gets Unsupported
- [x] Test if framework-established session enables selector data extraction — NO, state is per-connection
- [x] Probe AVE2 memory mapping and shared buffers after session creation — no mappable memory on any type (0-31)
- [x] **32 HW encoder sessions** from unprivileged exhaust global pool (shared H264/HEVC), DoS to system encoding
- [x] **1,020 concurrent IOKit connections** before limit hit
- [x] **HW decoder (AppleAVD) accessible via VTDecompressionSession** despite IOServiceOpen being blocked
- [x] IOSurface cross-process lookupable but race during encoding causes 0 crashes (encoder resilient)
- [x] 8.6GB IOSurface virtual allocation (lazy-backed, 3MB physical)
- [x] Extreme resolutions (1x1, 16K) handled without crashes
- [x] Document findings — findings-air-m5/os/videotoolbox-ave2-framework-probe.md

### 13.2 AppleSPUProfileDriver Struct-Aware Probing ✅ COMPLETE (DEAD END)
- [x] Probed all 12 selectors (0-11) with struct sizes 4-1024, scalar, mixed method — ALL return kIOReturnUnsupported
- [x] No differential behavior between sels 3/8/9 and others (Phase 12.1 observation was transient)
- [x] Dead end — no exploitable behavior from unprivileged

### 13.3 AVD Hardware Decoder Bitstream Fuzzing via VTDecompressionSession ✅ COMPLETE
- [x] Craft malformed H264 NAL units and feed through VTDecompressionSession — 700+ test vectors
- [x] 7 fuzz campaigns: SPS mutations, PPS mutations, IDR slice mutations, extreme dimensions, NAL types, rapid churn, concurrent sessions
- [x] **0 crashes** across all campaigns — VideoToolbox validates before HW decoder
- [x] **64 concurrent decoder sessions** (no limit hit, vs 32 for encoder)
- [x] Framework acts as effective parser firewall — rejects most malformed data before hardware
- [x] Document findings — updated videotoolbox-ave2-framework-probe.md

## Phase 14: GPU Memory Probing, Kernel Info Leaks & IOSurface Cross-Process

### 14.1 Metal GPU Shared Memory Probing ✅ COMPLETE (DEAD END)
- [x] Test if GPU compute shaders can read uninitialized memory — **ALL ZEROS** across shared/private/threadgroup modes (4KB-16MB)
- [x] Test GPU buffer contents after deallocation/reallocation — **no stale data** (0xDEADBEEF never survives, 0/100 rapid cycles)
- [x] Probe GPU-accessible IOSurface for cross-process data leakage — **IOSurfaceLookup is process-scoped**, 0/2000 system surfaces accessible, orphaned surfaces cleaned up
- [x] Document findings — findings-air-m5/os/gpu-memory-probing.md

### 14.2 Kernel Info Leak Enumeration ✅ COMPLETE
- [x] Systematic sysctl enumeration — kern.uuid/hostname/version/model all readable, KASLR slide NOT leaked (boolean only)
- [x] proc_info syscall probing — **strong isolation**: only own-UID (570/960) visible, 0 root processes accessible, cross-process fd/region blocked
- [x] host_info / host_statistics Mach traps — **HOST_VM_INFO64 + per-CPU load info fully accessible** from unprivileged (side-channel primitives)
- [x] task_for_pid denied for all targets, /dev/kmem /dev/mem denied, host special ports denied
- [x] Document findings — findings-air-m5/os/kernel-info-leaks.md

### 14.3 IOSurface Cross-Process Attack Primitives ✅ COMPLETE (DEAD END)
- [x] Create IOSurface, share via Mach port — works within process, XPC creates Mach send right
- [x] Test IOSurface global lookup (IOSurfaceLookup by ID) — **process-scoped**, 0/2000 system surfaces accessible, IDs non-sequential
- [x] Test stale IOSurface data after creator process exits — **properly cleaned up**
- [x] IOSurfaceRoot IOKit UserClient: opens type=0, but ALL selectors Unsupported (fully framework-mediated)
- [x] Resource exhaustion: 10,000 surfaces + 2GB single surface from unprivileged (no limit)
- [x] Document findings — findings-air-m5/os/iosurface-cross-process.md

## Phase 15: Fork-Sensitive Hang Pattern & Mach Port Probing

### 15.1 Fork-Hang Pattern Scan Across Open UserClients ✅ COMPLETE
- [x] Test AES-like fork-sensitive hang on 15 services × 32 selectors (scalar + struct) — **0 hangs, 0 timeouts**
- [x] AES hang is UNIQUE to AppleS8000AESAccelerator sel 2 — no other UserClient exhibits this pattern
- [x] All tested: AppleKeyStore, AppleFDEKeyStore, IOTimeSync (4 services), Biometric, Multitouch, SMC, IOSurfaceRoot, APFS, RTBuddy, IOReportHub, IOPMrootDomain, AppleHPM
- [x] Document findings (inline — no separate file needed, result is negative)

### 15.2 Mach Bootstrap Service Enumeration & Port Attacks ✅ COMPLETE
- [x] Enumerate accessible Mach bootstrap services — **25/34 accessible, all accept mach_msg sends**
- [x] Test OOL messages: up to 64MB succeed, port right transfer works (send), VM remap with write-through verified
- [x] Host special ports (1-20) ALL DENIED, host_processor_sets DENIED, task_for_pid DENIED
- [x] 3 known Siri crashers accessible via bootstrap (confirms XPC finding)
- [x] Document findings — findings-air-m5/os/mach-port-attack-surface.md

## Phase 16: Exclave Attack Surface Deep Probe

### 16.1 Conclave-Host Daemon XPC Probing ✅ COMPLETE
- [x] Probe all 9 conclave-host daemons for XPC accessibility from unprivileged — **9/10 Mach ports ACCESSIBLE** (only WindowServer denied)
- [x] Test XPC message formats — **4 daemons CRASH on any XPC (voicetrigger, historicalaudiod, corespeechd, mobileassetd)**, 4 BLOCK (alwaysonexclavesd, micactivityd, cameracaptured, aonsensed), 1 REPLIES with data (audiomxd orchestrator)
- [x] Map entitlement requirements — corespeechd has TCC:Mic+Camera+BT+ReadAll, historicalaudiod has suppress-mic-indicator, mobileassetd has exclave-fs-register+keystore, audiomxd has kernel-domain
- [x] Crash verification: 10/10 reproducible, no launchd throttle, sub-millisecond crash time
- [x] audiomxd orchestrator leaks PID and entitlement error in 148-byte CodableBody
- [x] Document findings — findings-air-m5/os/exclave-daemon-xpc-probe.md

### 16.2 DebugExfiltration.framework Investigation ✅ COMPLETE (prior analysis + Phase 16.1 linkage)
- [x] DebugExfiltration.framework already deeply analyzed in exclave-debug-exfiltration.md and exclave-attack-path-deep.md
- [x] No direct activation from userspace — requires conclave-host daemon compromise first
- [x] Phase 16.1 strengthens this: 4 conclave-host daemons crash on XPC (weak validation = exploitation prerequisite)
- [x] alwaysonexclavesd (unsandboxed root, conclave-host) blocks on XPC but accepts connection — reachable from unprivileged
- [x] audiomxd has kernel-domain entitlement + voicetrigger endpoint crashes — weakest link in exclave trust chain
- [x] No speculative exclave debug Mach services registered (all DENIED)
- [x] All sysctl/ioctl gates confirmed: kern.exclaves_relaxed_requirements=0 (strict), _exclaves_ctl_trap blocked

### 16.4 Conclave-Host Crash Exploitation — Structured XPC Fuzzing ✅ COMPLETE
- [x] Fuzzed corespeechd with 18 structured XPC message formats — **ALL crash** (0.2-0.4ms)
- [x] Tested: empty dict, NSXPC skeleton, CodableBody, conclave query, tightbeam init, Hey Siri config, etc.
- [x] Crash is pre-content — occurs at connection receipt layer, before message parsing
- [x] CodableBody format tested on all 4 crashers — ALL crash (same connection-receipt bug)
- [x] Pattern matches Phase 9.1 Siri crashers (siriinferenced, siri.context.service, siriknowledged)
- [x] No message format prevents crash — bug is in XPC connection handling, not message dispatch
- [x] Document findings — updated findings-air-m5/os/exclave-daemon-xpc-probe.md

### 16.3 Exclave Kernel Interface Probing ✅ COMPLETE (combined with 16.1)
- [x] Test _exclaves_ctl_trap opcodes 0-20 from unprivileged — scope=0 returns ECONNABORTED (53), scope=1 returns EINTR (4), all blocked
- [x] All 13 wrapper functions present in libsystem_kernel (matches Neo)
- [x] Speculative exclave Mach services (exclaved, exclave.debug, DebugExfiltration etc.) — ALL DENIED
- [x] Compare with Neo Phase 5.5 — scope=0 matches (ECONNABORTED), scope=1 is NEW finding (EINTR = different kernel code path)
- [x] Documented in findings-air-m5/os/exclave-daemon-xpc-probe.md

## Phase 17: Unexplored Kernel Interfaces & Vulnerability Synthesis

### 17.1 Kernel Sysctl Write Surface Probing ✅ COMPLETE
- [x] Enumerate security-relevant writable sysctls from unprivileged — 1,805 scanned, **15 writable** from UID 501
- [x] Test writing security-critical values — 63 security sysctls ALL properly EPERM-gated (securelevel, maxproc, mac enforcement, etc.)
- [x] Test debug/development sysctls — **vm.panic_ws_crash writable** (potential unprivileged kernel panic), **security.mac.sandbox.audio_active** writable (sandbox flag confusion, ANY int accepted), **debug.toggle_address_reuse** writable (heap layout determinism)
- [x] Deep impact analysis: address_reuse changes mmap behavior (0x8000 stride), monotoniclock_offset doesn't affect CLOCK_MONOTONIC, vfs.nspace.prevent_materialization is global iCloud DoS
- [x] Document findings — findings-air-m5/os/sysctl-write-surface.md

### 17.2 APFS Container Struct-Aware Deep Probing ✅ COMPLETE (DEAD END)
- [x] Probe AppleAPFSContainer selectors 0-63 × 3 connection types × struct/scalar/mixed — ONLY sel 10 responds (struct ≥16 bytes)
- [x] Sweep sel 10 command byte (0x00-0xFF) — 4 commands (0x00-0x03) return 0xc001 (custom APFS error), 252 return ExclusiveAccess
- [x] Test AppleAPFSVolume UserClient — ALL types return InternalError (cannot open)
- [x] No data leakage, no crashes, no output modification across all test vectors
- [x] APFS is well-hardened: exclusive access gate blocks all meaningful operations from unprivileged

### 17.3 Combined Resource Exhaustion Attack Chain ✅ COMPLETE
- [x] Build combined DoS: NECP + IOSurface + encoder sessions + AES hang — combined_exhaustion.c with 7 modes (measure, individual vectors, combined, escalate)
- [x] Measure system stability under multi-vector exhaustion — 1M NECP clients + 5K IOSurfaces + 32 HW encoders = +1,785MB wired, 58MB free, system responsive but degraded (fork 4-6ms vs 1.4ms baseline during fill)
- [x] Test if combined exhaustion triggers kernel panic or watchdog — NO panic/watchdog without sysctl amplifier. vm.panic_ws_crash writable from unprivileged (confirmed write-0, read-back). Theoretical 10s kernel panic chain. **Kernel memory leak**: 1.7-4GB wired NOT reclaimed after NECP cleanup.
- [x] Document findings — findings-air-m5/os/combined-resource-exhaustion.md

### 17.4 Comprehensive Vulnerability Synthesis Report ✅ COMPLETE
- [x] Consolidated **23 confirmed vulnerabilities** with CVSS scores (3 CRITICAL, 3 HIGH, 4 MEDIUM, 5 LOW, 8 INFO)
- [x] Mapped **5 multi-step attack chains** (kernel panic, AES DoS, Intelligence exploitation, sandbox+Intel, resource cascade)
- [x] Ranked by impact and exploitability
- [x] Documented well-hardened components (16+ properly secured surfaces)
- [x] Cross-platform comparison (Air vs Neo)
- [x] Document — findings-air-m5/analysis/vulnerability-synthesis.md

## Phase 18: Unexplored Kernel Syscall Interfaces & Process Manipulation

### 18.1 Exotic Syscall Probing ✅ COMPLETE
- [x] Probe memorystatus_control (440) — ALL 20 commands EPERM from unprivileged. Jetsam properly gated. memorystatus_get_level returns pressure level (77) — side-channel.
- [x] Probe kas_info (439) — ALL selectors EPERM. KASLR slide NOT leaked from unprivileged.
- [x] Probe persona syscalls (494) — GET/FIND EPERM, INFO/PIDINFO ESRCH (no personas in use), ALLOC ENOSYS. No identity switching possible.
- [x] Probe work_interval_ctl (499) — Raw syscall ENOTSUP, C API EPERM. BUT **THREAD_TIME_CONSTRAINT_POLICY achieves RT scheduling from unprivileged** (48kHz audio-rate and 1ms RT both succeed).
- [x] Probe coalition syscalls (458-459) — ALL EPERM. coalition_ledger, coalition_policy_get/set all blocked.
- [x] Probe grab_pgo_data (493) — ALL EPERM. No PGO data extraction.
- [x] Probe shared_region_map_and_slide_2_np (536) — SUCCESS with 0 args (no-op). **shared_region_check_np (294) leaks dyld shared cache base address: 0x19de9c000** (5.5GB cache, per-boot ASLR).
- [x] **THREAD_PRECEDENCE_POLICY** accepts ALL values (-127 to 65535) from unprivileged — arbitrary priority escalation
- [x] **Mach info sweep**: 33 task_info flavors, 4 thread_info, 12 host_info/statistics all accessible on own task
- [x] **SIGSYS kills**: proc_rlimit_control (370), pid_hibernate (435) cause immediate process death
- [x] Document findings — findings-air-m5/os/exotic-syscall-probing.md

### 18.2 kperf/ktrace Unprivileged Probing ✅ COMPLETE
- [x] Test kperf/kpc from unprivileged — ALL EPERM except kpc.config_count/counter_count (return 0). HW perf counters properly gated.
- [x] Test kdebug from unprivileged — **kdebug_signpost() SUCCESS** (can inject trace events from unprivileged). kern.kdebug_typefilter/control ENOENT.
- [x] Test stackshot from unprivileged — ALL flag combinations EPERM. Properly gated.
- [x] Mach processor info — PROCESSOR_BASIC_INFO + CPU_LOAD_INFO accessible (10 CPUs). PM_REGS and TEMPERATURE denied.
- [x] ARM feature flags — Full M5 feature set documented: FPAC+BTI+MTE4+SME2, no SPECRES/SSBS
- [x] Clock services — All 3 Mach clocks accessible from unprivileged

### 18.3 Process Manipulation Primitives ✅ COMPLETE
- [x] Exception port manipulation — **task_set_exception_ports SUCCESS** on own task (BAD_ACCESS, BAD_INSTRUCTION). Thread-level also works. Cross-process requires task_for_pid (denied).
- [x] Thread state manipulation — **thread_create + thread_set_state SUCCESS** (create thread, set PC to arbitrary address). ARM_DEBUG_STATE64 readable (130 words). ARM_NEON_STATE64 readable (132 words).
- [x] VM operations — vm_remap self-to-self with write-through. **W^X enforced** (direct RWX denied). **MAP_JIT w/ pthread_jit_write_protect SUCCESS** — JIT code gen + execution from unprivileged. max_prot=rwx on multiple regions.
- [x] posix_spawn flags — RESETIDS, SETPGROUP, SETSIGDEF, SETSIGMASK all work from unprivileged.
- [x] Task special ports — TASK_KERNEL_PORT DENIED (kr=53), HOST/BOOTSTRAP/AUDIT/RESOURCE_NOTIFY accessible. ACCESS/DEBUG_CONTROL set denied.
- [x] Document findings — updated findings-air-m5/os/exotic-syscall-probing.md
