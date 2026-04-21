# Neo #2 (Sacrificial) — Research Task List

**Machine:** MacBook Neo #2, Serial G6LRQQHGX7, macOS 26.4.1 (25E253)
**Role:** Destructive testing, hardware probing, cross-validation
**Created:** 2026-04-19
**Updated:** 2026-04-21

## Phase N2-1: Cross-Validate Existing Findings

- [x] N2-1.1: V-047 AppleJPEGDriver kernel panic — **CONFIRMED** (12+ panics, 3 bug classes, deterministic PoC)
- [x] N2-1.2: V-003 IOAESAccelerator unkillable zombie — **CONFIRMED** (PID 5302, SIGKILL failed)
- [ ] N2-1.3: V-053 MT7932 double-free — monitoring, not yet observed on Neo #2
- [ ] N2-1.4: BT DEXT kernel panic — safe scan done, panic trigger pending
- [x] N2-1.5: V-036 networksetup DNS/proxy hijack — **CONFIRMED** (7/7 vectors)
- [x] N2-1.6: Siri XPC crash DoS — **CONFIRMED** (3/3 services)
- [x] N2-1.7: Apple Intelligence pref injection — **CONFIRMED** (4 critical prefs)

## Phase N2-V047: V-047 Deep Research (COMPLETED 2026-04-19)

Extensive V-047 analysis performed on Neo #2. Key results:

- [x] Deterministic crash PoC: `memset(0xFF, 4096)` + sel 5 → instant panic
- [x] Deterministic OOB PoC: validation bypass + `+0x30=1` → OOB in kalloc.6144
- [x] "CORRUPT!" attacker data confirmed in kernel registers x12-x15
- [x] 12+ kernel panics across 6 kalloc zones (64, 6144, 32768, mbuf.2k + UAF + NULL)
- [x] Clean-config crash: SIP enabled, no boot-args, stock macOS 26.4.1
- [x] Ghidra RE: extracted kext binary, decompiled 120+ functions
- [x] Identified 6 validation bypass fields for startEncoderExt/startDecoderExt
- [x] Two OOB paths: vector zone mismatch (+0x7C) and IOSurface state (+0x30)
- [x] Hardware DMA overflow mechanism: JPEG accelerator writes via DART
- [x] Correct IOSurface ID placement: +0x00=dest, +0x08=src, +0x30=flag
- [x] Successful JPEG decode from unprivileged (sel 4, kr=0)
- [x] Asymmetric dimension validation: dest checked, source NOT checked
- [x] V-047c: setPowerState timeout panic (third bug class)
- [x] DMA UAF PoC built: free IOSurface during 10s setPowerState window
- [ ] DMA UAF execution: pending run
- [ ] Kernel heap information leak via encode→decode chain
- [ ] Full exploitation chain: heap corruption → kernel r/w → root

## Phase N2-2: SIP-Disabled Research (DESTRUCTIVE)

Things blocked on Neo #1 because SIP must stay enabled.

- [ ] N2-2.1: Disable SIP (`csrutil disable` from recovery)
- [ ] N2-2.2: Kernel debugging via lldb (set boot-args `debug=0x144`)
- [ ] N2-2.3: dtrace kernel probes — syscall, fbt, io providers on IOKit paths
- [ ] N2-2.4: Dump full kernel memory layout with SIP off (kernel slide, zone info)
- [ ] N2-2.5: Load custom kexts for IOKit fuzzing harness (BUILD PIPELINE READY — see `tools/custom/xdci-usb-device-mode/Makefile`)
- [ ] N2-2.6: Access TCC.db directly (bypassed with SIP off)
- [ ] N2-2.7: Instrument AMFI policy decisions with dtrace
- [ ] N2-2.8: Kernel core dump on panic (boot-arg `keepsyms=1 debug=0x144`)

## Phase N2-3: AMFI/TXM Deep Probe (BRICK RISK)

V-001 bricked the M5 Air. Now we can probe aggressively.

- [ ] N2-3.1: AMFI selector enumeration beyond sel 16 (the one that panicked)
- [ ] N2-3.2: TXM fault injection — systematically trigger TXM panic paths
- [ ] N2-3.3: Map all SPTM/TXM trap opcodes with crash capture
- [ ] N2-3.4: Boot-arg experiments (`amfi_get_out_of_my_way=1`, etc.)
- [ ] N2-3.5: Extract TXM/SPTM firmware from Preboot for static analysis

## Phase N2-4: MT7932 Firmware & Hardware Probing (DESTRUCTIVE)

MediaTek-specific work that risks the WiFi/BT subsystem.

- [ ] N2-4.1: Attempt firmware upload via SendImage path (V-004 — no signature check)
- [ ] N2-4.2: Probe jtag_detect_enable function (JTAG backdoor in prod firmware)
- [ ] N2-4.3: JTAG attach via Tigard to MT7932 (if JTAG is actually enabled)
- [ ] N2-4.4: Saleae logic capture of PCIe bus during BT DEXT crash
- [ ] N2-4.5: Fuzz MT7932 IOCTLs with SIP off (bypass IOUserNetworkWLAN gate)
- [ ] N2-4.6: Upload modified firmware with instrumentation hooks
- [ ] N2-4.7: Bus Pirate SPI probe of MT7932 flash (if accessible)

## Phase N2-5: IOKit Destructive Fuzzing

Full-speed fuzzing without worrying about stability.

- [ ] N2-5.1: Remove AppleJPEGDriver from fuzzer blocklist — minimize crash repro
- [ ] N2-5.2: Fuzz all 240 unprotected UserClients systematically
- [ ] N2-5.3: IOAESAccelerator — find the exact selector that causes unkillable state
- [ ] N2-5.4: DART bypass probing — test 9 bypass SIDs (especially PCIe 2GB granularity)
- [ ] N2-5.5: ANE DirectPathClient fuzzing (open to any app on Neo)
- [ ] N2-5.6: Aggressive IOSurface property injection to GPU/WindowServer
- [ ] N2-5.7: IOConnectCallMethod brute-force across all selectors for crash discovery

## Phase N2-6: Hardware-Level Inspection

Physical access research.

- [ ] N2-6.1: Disassemble MacBook Neo — board photographs and component mapping
- [ ] N2-6.2: Identify MT7932 package and test points
- [ ] N2-6.3: Locate JTAG/SWD headers on logic board
- [ ] N2-6.4: Rigol oscilloscope — power rail analysis during panic
- [ ] N2-6.5: Saleae capture of SEP↔AP mailbox traffic
- [ ] N2-6.6: Dreamscope board-level photography for trace mapping
- [ ] N2-6.7: NVMe controller (Sandisk S5E) — probe for debug interface

## Priority Order

1. **N2-1** (cross-validation) — strengthens existing reports, low risk
2. **N2-2** (SIP disable) — unlocks kernel visibility for everything else
3. **N2-5** (IOKit fuzzing) — highest vuln yield, needs SIP off for best results
4. **N2-3** (AMFI/TXM) — high brick risk but high reward, do after SIP work
5. **N2-4** (MT7932 hardware) — needs lab equipment setup
6. **N2-6** (physical) — last resort, irreversible disassembly
