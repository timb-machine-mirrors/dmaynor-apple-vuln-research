# System Log Analysis — MacBook Neo (A18 Pro, macOS 26.4.1)
**Date:** 2026-04-15  
**System:** Mac17,5 / A18 Pro (t8140) / macOS 26.4.1 (25E253)  
**Kernel:** Darwin 25.4.0, xnu-12377.101.15~1/RELEASE_ARM64_T8140  
**Analysis covers:** dmesg, /var/log/*, unified log, DiagnosticReports

---

## CRITICAL FINDINGS (Act Immediately)

### FINDING-SL-01: Kernel Panic Triggered by iokit_discovery_fuzz in AppleJPEGDriver

**Source:** `/Library/Logs/DiagnosticReports/panic-full-2026-04-15-173311.0002.panic`  
**Classification:** HIGH — kernel panic triggered by research fuzzer, confirms exploitable path  
**Timestamp:** 2026-04-15 17:33:11.00 -0400 (today, at last boot)

**Panic String:**
```
panic(cpu 3 caller 0xfffffe004185f434): Kernel data abort. at pc 0xfffffe003ed68f14,
lr 0x73f7fe003ed68ee4 (saved state: 0xfffffe5c02dc7470)
  x0:  0x0000000000000000  x1:  0x00000000a6bb231c  x2:  0x0000000000000000  x3:  0x0000000004000180
  x4:  0x00000001c003009c  x5:  0x0000000000000000  x6:  0x0000000000000000  x7:  0x0000000000000000
  x8:  0x0000000000000000  x9:  0x00000000a6bb231c  x10: 0x0000000000000000  x11: 0xfffffe003d91e000
  x12: 0x0000000000000018  x13: 0x0000000000000003  x14: 0xfffffe2be2256e18  x15: 0xfffffe003ed5d9b0
  x16: 0x00000000a6bb231c  x17: 0xfffffe003d7c4000  x18: 0x0000000000000000  x19: 0xfffffe2be24fb658
  x20: 0x00000000a6bb231c  x21: 0x0000000000000000  x22: 0x00000000a6bb231c  x23: 0x0000000006c70842
  x24: 0x0000000000000000  x25: 0xfffffe2add3d4200  x26: 0x000000002bc70448  x27: 0xfffffe2be24fb5c4
  x28: 0xfffffe31b10bc834  fp:  0xfffffe5c02dc77f0  lr: 0x73f7fe003ed68ee4  sp:  0xfffffe5c02dc77c0
  pc:  0xfffffe003ed68f14  cpsr: 0x40400208  esr: 0x0000000096000046  far: 0x0000000000000000
```

**Panicking process:** `iokit_discovery_fuzz` (pid 58575) — THIS IS OUR FUZZER

**ESR 0x96000046 decoded:**
- EC=0x25 (Data abort from lower EL)
- DFSC=0x06 = Translation fault, level 2
- FAR=0x0 — null pointer dereference in AppleJPEGDriver

**Kernel Backtrace (CORE 3):**
```
lr: 0xfffffe0040f2f244  fp: 0xfffffe5c02dc6aa0   [kernel panic entry]
lr: 0xfffffe00410d6f58  fp: 0xfffffe5c02dc6b10
lr: 0xfffffe00410d4eec  fp: 0xfffffe5c02dc6bd0
lr: 0xfffffe0040edde2c  fp: 0xfffffe5c02dc6be0
lr: 0xfffffe0040f2f58c  fp: 0xfffffe5c02dc6f80
lr: 0xfffffe0040f2eb84  fp: 0xfffffe5c02dc7150
lr: 0xfffffe0041850150  fp: 0xfffffe5c02dc7170
lr: 0xfffffe004185f434  fp: 0xfffffe5c02dc72f0   [caller of panic]
lr: 0xfffffe00410d6d90  fp: 0xfffffe5c02dc7390
lr: 0xfffffe00410d5200  fp: 0xfffffe5c02dc7450
lr: 0xfffffe0040edde2c  fp: 0xfffffe5c02dc7460
lr: 0xfffffe003ed68f14  fp: 0xfffffe5c02dc77f0   [PC at fault — AppleJPEGDriver]
lr: 0xfffffe003ed68ab8  fp: 0xfffffe5c02dc7870   [in AppleJPEGDriver]
lr: 0xfffffe0041794084  fp: 0xfffffe5c02dc78a0
lr: 0xfffffe004179436c  fp: 0xfffffe5c02dc7a30
lr: 0xfffffe0041092e18  fp: 0xfffffe5c02dc7b50
lr: 0xfffffe0040f5f128  fp: 0xfffffe5c02dc7bf0
lr: 0xfffffe0040f0a0ac  fp: 0xfffffe5c02dc7c50
lr: 0xfffffe0040f1fd2c  fp: 0xfffffe5c02dc7ca0
lr: 0xfffffe0040f202b4  fp: 0xfffffe5c02dc7da0
lr: 0xfffffe00410cf394  fp: 0xfffffe5c02dc7e50
lr: 0xfffffe00410d54a8  fp: 0xfffffe5c02dc7f10
lr: 0xfffffe0040edde2c  fp: 0xfffffe5c02dc7f20
lr: 0x0000000180c3fc34  fp: 0x0000000000000000  [user return]
```

**Kext in backtrace:**
```
com.apple.driver.AppleJPEGDriver(7.7.9)[44530213-6160-3DB4-9987-BC76BCBE423D]
  @ 0xfffffe003ed5d9b0 -> 0xfffffe003ed8519b
  dependency: com.apple.driver.AppleARMPlatform(1.0.2)
    @ 0xfffffe003e4b19b0 -> 0xfffffe003e504d73
  dependency: com.apple.iokit.CoreAnalyticsFamily(1)
    @ 0xfffffe003f67c250 -> 0xfffffe003f684c27
  dependency: com.apple.iokit.IOSurface(393.5.7)
    @ 0xfffffe0040345070 -> 0xfffffe0040374e53
```

**Analysis:**
- The fuzzer `iokit_discovery_fuzz` (from `tools/custom/iokit-discovery-fuzzer/`) triggered a NULL dereference in AppleJPEGDriver version 7.7.9
- pc=0xfffffe003ed68f14 is inside AppleJPEGDriver (kext base 0xfffffe003ed5d9b0, offset ~+0x2F64)
- x0=0 at fault = driver dereferenced x0 as a pointer without NULL check
- x1/x9/x16/x20/x22 all = 0xa6bb231c (user-controlled IOKit argument likely)
- The panic caused the boot on 2026-04-15 17:33:11 (the ResetCounter shows `wdog,reset_in_1`)
- **THIS IS A CONFIRMED KERNEL PANIC FROM OUR FUZZER — needs follow-up investigation**

**Addresses from panic (KASLR values for this boot session — now stale):**
- Kernel slide: 0x0000000035b60000
- Kernel text exec slide: 0x0000000039ed4000
- Kernel text exec base: 0xfffffe0040ed8000
- TXM load address: 0xfffffe002cb5c000
- SPTM load address: 0xfffffe001cb5c000
- KernelCache base: 0xfffffe003cb5c000
- Zone map: 0xfffffe1216000000 - 0xfffffe3816000000

---

### FINDING-SL-02: Zone Map Layout Leaked via Panic Log

**Source:** Same panic file  
**Classification:** HIGH — complete zone allocator layout exposed

```
Zone info:
  Zone map: 0xfffffe1216000000 - 0xfffffe3816000000
  . VM    : 0xfffffe1216000000 - 0xfffffe17e2000000
  . RO    : 0xfffffe17e2000000 - 0xfffffe1a7c000000
  . GEN0  : 0xfffffe1a7c000000 - 0xfffffe2048000000
  . GEN1  : 0xfffffe2048000000 - 0xfffffe2614000000
  . GEN2  : 0xfffffe2614000000 - 0xfffffe2be0000000
  . GEN3  : 0xfffffe2be0000000 - 0xfffffe31ac000000
  . DATA  : 0xfffffe31ac000000 - 0xfffffe3816000000
  Metadata: 0xfffffe969a010000 - 0xfffffe96a3810000
  Bitmaps : 0xfffffe96a3810000 - 0xfffffe96a4e14000
```

**Analysis:** The RO zone (0xfffffe17e2000000-0xfffffe1a7c000000) is the critical zone for zone GC hardening. GEN0-GEN3 range aligns with known panicked frame pointers (x27=0xfffffe2be24fb5c4 is in GEN2, x19=0xfffffe2be24fb658 also GEN2, x25=0xfffffe2add3d4200 is GEN1). These likely point to live kernel objects from the JPEG driver.

---

### FINDING-SL-03: SPTM and TXM Load Addresses in Panic Log

**Source:** Same panic file  
**Classification:** MEDIUM — boot-specific addresses, stale after reboot but confirms firmware structure

```
TXM load address: 0xfffffe002cb5c000
TXM UUID: 67D71E4E-0D5D-3D18-BBAE-538038B6ABFA
SPTM load address: 0xfffffe001cb5c000
SPTM UUID: 54B1A05F-CA1D-35EC-B7A3-2C2042C5480F
Debug Header address: 0xfffffe001cc01000
```

**Analysis:** SPTM/TXM UUIDs can be cross-referenced with firmware dumps. Note TXM is at 0xfffffe002cb5c000 (higher than SPTM at 0xfffffe001cb5c000). Both are in the fffffe00... range, below the kernel at fffffe003cb5c000. The Debug Header (0xfffffe001cc01000) is 3 entries.

---

## SECTION 1: Kernel Extension Load Events

### Active Kexts in Backtrace (from panic)

| Kext | Version | UUID | Load Range |
|------|---------|------|-----------|
| com.apple.driver.AppleJPEGDriver | 7.7.9 | 44530213-6160-3DB4-9987-BC76BCBE423D | 0xfffffe003ed5d9b0 - 0xfffffe003ed8519b |
| com.apple.driver.AppleARMPlatform | 1.0.2 | 5DA29013-052B-37DE-83A7-BE38F6B2243F | 0xfffffe003e4b19b0 - 0xfffffe003e504d73 |
| com.apple.iokit.CoreAnalyticsFamily | 1 | 2DB7AFBD-4AD8-32A9-9C49-BE889D959F2B | 0xfffffe003f67c250 - 0xfffffe003f684c27 |
| com.apple.iokit.IOSurface | 393.5.7 | FF2F8375-AC77-319C-B2EB-D557AFA9951F | 0xfffffe0040345070 - 0xfffffe0040374e53 |

**Last started kext:** `com.apple.filesystems.autofs 3.0` at `0xfffffe003d762600` (size 5927 bytes), timestamp 3573334840

**Note:** AppleAVD was tested separately — see avd_port_hunt crash below.

---

## SECTION 2: IOKit Errors and Warnings

### FINDING-SL-04: Repeated SID Null Task / fClientTask Error

**Source:** dmesg (current session)  
**Pattern (repeating every ~17-100ms):**
```
[49798.403260]: SID: 0x0 task: <ptr> buffer: 0  buffer->fClientTask = 0 not found
[49798.520028]: SID: 0x0 task: <ptr> buffer: 0  buffer->fClientTask = 0 not found
[49798.618965]: SID: 0x0 task: <ptr> buffer: 0  buffer->fClientTask = 0 not found
```

**Classification:** MEDIUM — IOKit driver error indicating a client connection teardown race condition  
**Analysis:** `SID: 0x0` indicates session ID zero — a null/invalid session. `buffer->fClientTask = 0` means the fClientTask field of a client buffer is null (task has died/disconnected). This may be a use-after-free indicator where an IOKit UserClient session references a dead task. Pattern correlates in time with our research tools (Codex spawning many subprocesses via `iokit_discovery_fuzz`). The `<ptr>` suggests the kernel is redacting addresses that appeared in older builds — the task pointer is there but sanitized.

### FINDING-SL-05: IOPortFeatureLDCMUserClient Initialization

**Source:** dmesg  
```
[49828.574000]: IOPortFeatureLDCMUserClient::start(): Starting IOPortFeatureLDCMUserClient... (provider: LDCM@)
[49828.574012]: IOPortFeatureUserClient::start(): m_userClientDescription: Port-USB-C@1/LDCM
[49828.574055]: IOPortFeatureLDCMUserClient::_setWaveformExtractionEnabled(): Setting waveform extraction enabled... (target: Port-USB-C@1/LDCM, waveformExtractionEnabled: YES)
[49828.574076]: IOPortFeatureLDCMUserClient::_copyCachedData(): Copying cached LDCM data... (target: Port-USB-C@1/LDCM)
[49828.574128]: IOPortFeatureLDCMUserClient::_clearCachedData(): Clearing cached LDCM data... (target: Port-USB-C@1/LDCM)
[49828.574336]: [repeat for Port-USB-C@2/LDCM]
```

**Classification:** LOW-MEDIUM (interesting surface)  
**Analysis:** LDCM = Link Data Channel Manager (USB-C DisplayPort or Thunderbolt link quality monitoring). Both USB-C ports have their own LDCM UserClient. The waveform extraction capability is interesting — could be a side-channel (electrical noise on the USB-C bus). The explicit copy/clear of cached data on client init is also worth auditing. UserClient name: `IOPortFeatureLDCMUserClient`.

### FINDING-SL-06: CoreAnalyticsUserClient Sending Data

**Source:** dmesg  
```
[49828.656960]: IOReturn CoreAnalyticsUserClient::sendDataToUser(uint8_t *, size_t)::309: sending 351 bytes
[49828.716477]: IOReturn CoreAnalyticsUserClient::sendDataToUser(uint8_t *, size_t)::309: sending 351 bytes
```

**Classification:** LOW (informational)  
**Analysis:** CoreAnalytics UserClient sends 351 bytes of data to user space. Line 309 of the implementation is the send path. The consistent size (351 bytes) suggests a fixed-size analytics struct being returned to client. Worth fuzzing the input side.

---

## SECTION 3: Security-Relevant Messages

### FINDING-SL-07: ASP "Unable to Apply Provenance Sandbox" — Thousands of Failures

**Source:** dmesg (dominating the buffer — thousands of entries per second during research)  
**Pattern:**
```
[49798.334276]: ASP: Unable to apply provenance sandbox: 268451845, 6765, /Applications/Codex.app/Contents/MacOS/Codex
```

**Classification:** MEDIUM (security architecture observation)  
**Analysis:**
- ASP = Apple Security Policy / Application Sandbox Platform
- Error code 268451845 = 0x10007005 (to be decoded — may be a specific entitlement error or sandbox profile code)
- The second number (6765, 6766...) is incrementing rapidly — likely the worker thread count or a sequence number
- Codex.app is spawning thousands of subprocesses for our research loop, none of which can have provenance sandbox applied
- **This means Codex and its children are running WITHOUT the provenance sandbox** — which is expected for a non-sandboxed app
- However, the sheer volume (>85,000 in a single session) is notable — each subprocess of our research tool is generating this message
- `process_is_plugin_host: running binary "sudo" in keys-off mode due to entitlement: com.apple.private.security.clear-library-validation` — sudo has `clear-library-validation`, which is significant

### FINDING-SL-08: process_is_plugin_host — "keys-off" Mode for Common Shells

**Source:** dmesg  
```
[49828.973303]: process_is_plugin_host: running binary "sh" in keys-off mode due to identity: com.apple.sh
[49828.975312]: process_is_plugin_host: running binary "bash" in keys-off mode due to identity: com.apple.bash
[49828.991515]: process_is_plugin_host: running binary "zsh" in keys-off mode due to identity: com.apple.zsh
[49828.997697]: process_is_plugin_host: running binary "sudo" in keys-off mode due to entitlement: com.apple.private.security.clear-library-validation
```

**Also noted:**
```
bash[43274] triggered unnest of range 0x1e6000000->0x1ea000000 of DYLD shared region in VM map 0x338e54aa3fab45eb.
zsh[43283] triggered unnest of range 0x1e6000000->0x1ea000000 of DYLD shared region in VM map 0x338e54aa3fab45eb.
sudo[43285] triggered unnest of range 0x1e6000000->0x1ea000000 of DYLD shared region in VM map 0x1c9a25101cd7ed41.
```

**Classification:** MEDIUM (security observation + VM map address leak)

**Analysis:**
- "keys-off mode" = the code signing keys enforcement is relaxed for these processes — this is the expected behavior for system shell binaries with Apple-signed identities or specific entitlements
- `sudo` gets keys-off due to `com.apple.private.security.clear-library-validation` entitlement — this is how sudo can load any library without validation
- The DYLD shared region unnest messages **leak VM map identifiers** (e.g., `0x338e54aa3fab45eb`, `0x1c9a25101cd7ed41`) — these are the `struct vm_map *` pointer values (PAC-signed handles) that identify the address space. While not directly useful for exploitation (they're signed), they confirm that process spawning activity is visible at the kernel debug level.
- The unnest messages indicate `0x1e6000000->0x1ea000000` (64MB range) of the DYLD shared cache is being unmapped from the shared region and mapped privately — this increases per-process memory footprint.

---

## SECTION 4: Hardware Initialization

### FINDING-SL-09: AppleH17PPlatformErrorHandler — DCS PMGR Temperature Monitoring

**Source:** dmesg (repeating every ~100ms)  
```
[49798.346837]: AppleH17PPlatformErrorHandler::_dcsWritePTD: pmgr 3 offset 0xf00 @ <ptr>[0x3003d0f00] <- 0x9
[49798.346850]: AppleH17PPlatformErrorHandler::_dcsHandleDCSOdtsEvent: Reset _dcsOdtsBelowThresholdCount to 0
[49798.346855]: AppleH17PPlatformErrorHandler::_dcsHandleDCSOdtsEvent: start next polling
```

**Classification:** LOW (hardware info leak / research value)  
**Analysis:**
- `AppleH17P` = the A18 Pro SoC (H17P internal designation)
- `DCS` = Die Condition Sensing
- `ODTS` = On-Die Temperature Sensor
- `pmgr 3 offset 0xf00 @ <ptr>[0x3003d0f00]` — the `<ptr>` tag indicates address sanitization in release builds, but `0x3003d0f00` appears to be a physical address (0x3003d0f00) in the PMGR IO space — **this is a physical address of the power manager temperature register**
- The pattern fires every ~100ms during heavy fuzzing load, writing 0x9 to offset 0xf00 of pmgr block 3
- `OdtsBelowThresholdCount` being reset suggests the SoC temperature is oscillating near a thermal threshold — our fuzzing is causing thermal stress
- Physical address 0x3003d0f00 is in the PMGR MMIO space (consistent with T8140 memory map)

### FINDING-SL-10: ApplePPMPolicyCPMS Thermal Budget Telemetry

**Source:** dmesg (repeating every ~15 seconds)  
```
[49828.752598]: ApplePPMPolicyCPMS::setDetailedThermalPowerBudget:setDetailedThermalPowerBudget: clientId 2, details 0, Thermal Budget 6321
[49847.752590]: ApplePPMPolicyCPMS::setDetailedThermalPowerBudget: Thermal Budget 6407
[49857.752604]: ApplePPMPolicyCPMS::setDetailedThermalPowerBudget: Thermal Budget 6459
```

**Classification:** LOW (informational)  
**Analysis:** PPM = Power/Performance Management, CPMS = likely CPU Management System. `clientId 2` corresponds to one of the PPM clients (likely per-cluster thermal budget client). Budget values (6321-6519 mW) are fluctuating — this is the system thermal power budget being adjusted in real time. Our intensive fuzzing is causing thermal management activity.

### FINDING-SL-11: MT7932 MediaTek WiFi Firmware Coexistence Internals

**Source:** dmesg (WiFi fw/drv logs)  
Selected entries of security/research interest:
```
[49798.594703]: 049798..fw.I[1657001] ... <FW>(12598442099: 1:TXM-S)BN0 dur set to 44 0 by 1
[49817.884295]: drv.E[828973] rlm_io80211_get_locale_data:(RLM ERROR) cc[0x00005355] locale[1 1]
[49887.092743]: drv.E[833026] rlm_io80211_get_locale_data:(RLM ERROR) cc[0x00005355] locale[1 1]
[49798.663285]: drv.I nicRxProcessDataPacket:(RX INFO) Multicast A1=01:00:5e:00:00:fb with invalid staRec
[49798.663293]: drv.I qmHandleRxReplay:(QM INFO) [KID=1] BC packet 0x73:0x37:0x4:0x0:0x0:0x0--0x6d:0x37:0x4:0x0:0x0:0x0
```

**Classification:** LOW-MEDIUM  
**Analysis:**
- `TXM-S` in the firmware log refers to the MediaTek firmware's Transmission Manager (not Apple's TXM security subsystem)
- `cc[0x00005355]` is the country code — 0x5355 = "US" in ASCII. The locale error fires periodically
- The replay protection log (`qmHandleRxReplay`) shows Key ID 1 is being used for the broadcast packet
- Coexistence arbitration register exposed: `Reg(SW/AC/PF)[20321388/80010060/3f10f840]` — Coex ARB register at 0x3f10f840 (physical MMIO address of MT7932 coexistence engine)
- COEX internal state: `Bhv[00000016]` (behavior mask), `ISO[25]` (isolation level 25dB), confirms WiFi/BT coexistence is active

---

## SECTION 5: Driver Error Patterns

### FINDING-SL-12: avd_port_hunt — AppleAVD IOConnectCallScalarMethod EXC_GUARD

**Source:** `~/Library/Logs/DiagnosticReports/avd_port_hunt-2026-04-15-210414.ips`  
**Timestamp:** 2026-04-15 21:04:14 (within the last hour)  
**Exception:** `EXC_GUARD — INVALID_OPTIONS on mach port 0 (guarded with 0x8001030200000003)`

```json
"exception": {
  "port": 0,
  "codes": "0x0000000009c00000, 0x8001030200000003",
  "guardId": -9223087254753247229,
  "message": "INVALID_OPTIONS on mach port 0 (guarded with 0x8001030200000003)",
  "subtype": "GUARD_TYPE_MACH_PORT",
  "violations": ["INVALID_OPTIONS"],
  "type": "EXC_GUARD"
}
```

**Call stack:**
```
mach_msg2_trap
mach_msg2_internal
io_connect_method (+520)
IOConnectCallScalarMethod (+80)
main (+680)
```

**Thread x9 register:** 6538149888 symbolized as `IOAVGetVideoTimingTable::sCEATimingData` (offset 16360)

**Classification:** MEDIUM — AVD port hunting is triggering mach port guard  
**Analysis:**
- Our `avd_port_hunt` tool is probing AVD port numbers and hitting a guarded port
- `guardId = 0x8001030200000003` — the guard cookie is encoded, bit 63 set indicates userspace-set guard. The 0x01030200000003 payload may encode the port type/ownership
- The tool is calling `IOConnectCallScalarMethod` on port 0 (null port) — which is guarded
- The register `sCEATimingData` being in x9 during the crash means the tool successfully called into IOAV (AppleAVD IOKit) and got a response before crashing
- `appleIntelligenceStatus: available` in the report confirms AI subsystem is active
- `developerMode: 1` confirmed — Developer Mode enabled
- `sip: enabled` — SIP is on
- `bootProgressRegister: 0x2f000008` — boot progress bits

### FINDING-SL-13: userauthd_probe3 — LocalAuthenticationCore EXC_BREAKPOINT in LACUserControllerClient

**Source:** `~/Library/Logs/DiagnosticReports/userauthd_probe3-2026-04-15-024308.ips`  
**Timestamp:** 2026-04-15 02:43:08 (overnight, from research loop)  
**Exception:** `EXC_BREAKPOINT (SIGTRAP)` at pc=`@objc LACUserControllerClient.init()` (+44)

```
"frames": [
  {"symbol": "@objc LACUserControllerClient.init()", "symbolLocation": 44, "imageIndex": 1},
  {"symbol": "main", "symbolLocation": 196, "imageIndex": 0},
  ...
]
```

**LocalAuthenticationCore:** base 9994551296, size 1591552, UUID `88dec637-4f1a-32d0-8558-f245add3ad0c`

**Classification:** MEDIUM — LACore is hitting an assertion/breakpoint during initialization  
**Analysis:**
- `LACUserControllerClient` is the LocalAuthentication framework's user controller client class
- The breakpoint at offset +44 in `@objc LACUserControllerClient.init()` suggests an early initialization check is asserting
- Our probe is likely calling the LA framework with invalid/unexpected parameters that trip an internal assert
- This is probe #3 — probes #1, #2 presumably either succeeded or failed differently
- ESR=`4060086273 (0xF2000001)` = Breakpoint instruction (BRK #1)

### FINDING-SL-14: userauthd_probe7 — LAClient optionsForInternalOperation SIGABRT

**Source:** `~/Library/Logs/DiagnosticReports/userauthd_probe7-2026-04-15-024553.ips`  
**Timestamp:** 2026-04-15 02:45:53  
**Exception:** `EXC_CRASH (SIGABRT)`, `asi: {"libsystem_c.dylib": ["abort() called"]}`

**Call stack:**
```
+[LAErrorHelper raiseExceptionOnError:]  (+140)
-[LAClient optionsForInternalOperation:reply:]  (+104)
```

**Classification:** MEDIUM — LA framework raises NSException on internal operation options  
**Analysis:**
- `LAClient` is the XPC client for `userauthd` (biometric authentication daemon)
- `optionsForInternalOperation:` is a private method — our probe is calling it directly
- The `+[LAErrorHelper raiseExceptionOnError:]` is raising an NSException (converted to SIGABRT via demangling_terminate_handler)
- The exception propagation chain: LAClient returns error → LAErrorHelper raises → NSException → ObjC terminate → abort()
- This is a controlled failure — the function raises on bad parameters, which confirms this LA method is reachable but validates input

### FINDING-SL-15: test_src_zero — Null Pointer Dereference (IOKit Surface Research)

**Source:** `~/Library/Logs/DiagnosticReports/test_src_zero-2026-04-14-235620.ips`  
**Timestamp:** 2026-04-14 23:56:20  
**Exception:** `EXC_BAD_ACCESS SIGSEGV — KERN_INVALID_ADDRESS at 0x0`

**Call stack:**
```
main (+212)   [in test_src_zero]
start (+6992) [dyld]
```

**ESR:** `0x92000046 — Data Abort byte read Translation fault`  
**Classification:** LOW — our own test tool crashing on NULL, indicates incomplete argument handling

### FINDING-SL-16: vuln_surface_scan — Null Pointer in CFStringCreateWithCString

**Source:** `~/Library/Logs/DiagnosticReports/vuln_surface_scan-2026-04-14-200226.ips`  
**Timestamp:** 2026-04-14 20:02:26  
**Exception:** `EXC_BAD_ACCESS SIGSEGV at 0x0`

**Call stack:**
```
_platform_strlen  (+4)
CFStringCreateWithCString  (+40)
MakeOneStringProp  (+92)
main  (+2452)   [vuln_surface_scan]
```

**Classification:** LOW — our scanner passing NULL string to MakeOneStringProp, indicates IOKit property key is NULL  
**Analysis:** The scanner is iterating IOKit properties and hit a property with a NULL value/key. `MakeOneStringProp` is likely our wrapper around CFStringCreateWithCString that didn't NULL-check its input.

---

## SECTION 6: Security Architecture Observations

### FINDING-SL-17: Keybag Analytics — Security State Exposure

**Source:** `/var/log/keybagd.log.0`  
**Classification:** LOW (system analytics, expected behavior, but contains sensitive state)

Key findings from keybagd analytics:
```
aks_stash_verify failed e00002f0 (handle:-501)  [repeated 4x over 14+ hours]
MKBDeviceSupportsEnhancedAPFS: dt = -8, bootarg = 0
```

**FileVault status:**
- `fv_enabled: 1` — FileVault ON
- `personal_recovery_key: 1` — Personal recovery key set
- `vek_device_protected: 1, vek_ephemeral: 1, vek_boot_policy: 1`
- `kek_sidp_count: 2, kek_ps_count: 2` — 2 SEP-protected KEKs, 2 passcode-protected KEKs

**Critical keybag state flags:**
- `keybag_state_allow_test_keys: 0` — **Test keys NOT allowed** (SIP/secure boot is enforced)
- `keybag_state_mesa_token: 1` (at 05:26:29) — Touch ID/Face ID SEP token registered
- `keybag_state_stash_unlocked: 0/1` — varies by boot session
- `keybag_more_state_cx_expired: 1` — Context expired (24h since last unlock likely)
- `user_uuid_mismatch: 1, group_uuid_mismatch: 1` — UUID mismatch flags SET (minor anomaly — could indicate account migration artifacts)

**Stash verification failures:**
```
keybagd_stashverify_block_invoke: aks_stash_verify failed e00002f0 (handle:-501)
```
- `e00002f0` = `kAKSReturnError` (AppleKeyStore return code) 
- `handle:-501` = likely `kSEPNotReady` or similar SEP communication error
- This fires every ~1-8 hours — indicates the stash verification is failing periodically, possibly after sleep/wake cycles
- **Not exploitable but indicates the SEP-based stash verification has a reliability issue**

**NVRAM finding:**
```
MKBDeviceSupportsEnhancedAPFS: dt = -8, bootarg = 0
```
- `dt = -8` means the device tree claims this device does NOT support Enhanced APFS (which uses media key encryption for fast erase). A18 Pro should support this — the -8 value may indicate an API error or unconfigured state.
- `bootarg = 0` — no enhanced APFS boot argument override

### FINDING-SL-18: NVRAM State

**Source:** `nvram -p`  

Key security-relevant NVRAM variables:
```
supervised: false
boot-args: [NOT PRESENT — no custom boot args]
panicmedic-auxkc-present: false
auto-boot: true
IDInstallerDataV2: contains OS upgrade history (25D2125 → 25E253)
panicmedic-telemetry: [binary data — panic telemetry from prior panic]
panicmedic-timestamps: 0:5a2882c6d08
LocationServicesEnabled: %01 (true)
boot-image-last: 713568000:88000000
```

**Analysis:**
- No custom `boot-args` — SIP-enabled, no AMFI bypass, no dtrace/kdebug boot args
- `panicmedic-auxkc-present: false` — no auxiliary kernel collection is loaded (kext injection via SIP bypass would set this)
- `panicmedic-telemetry` contains binary telemetry from the prior panic
- `IDInstallerDataV2` shows the system upgraded from 25D2125 (macOS 26.3.2) to 25E253 (26.4.1) — OS update happened

### FINDING-SL-19: ResetCounter Post-Panic

**Source:** `/Library/Logs/DiagnosticReports/ResetCounter-2026-04-15-173337.diag`
```
Reset count: 1
Boot failure count: 0
Boot faults: wdog,reset_in_1
Boot stage: 0x0
Boot app: 0
socId: 8140
socRevision: 11
```

**Analysis:**
- `socId: 8140` = T8140 (A18 Pro) confirmed in diagnostic
- `socRevision: 11` = Silicon revision 11 (matches panicString `"socRevision" : "11"`)
- `wdog,reset_in_1` = watchdog triggered, reset within 1 minute (fast panic recovery)
- `Boot failure count: 0` — the system successfully recovered from the panic and booted normally
- `Boot stage: 0x0` = normal boot path (not recovery/diagnostics)

---

## SECTION 7: Debug/Test Mode Indicators

### FINDING-SL-20: Developer Mode Active

**Multiple crash reports confirm:**
```
"developerMode": 1
```
This enables code signing validation relaxation for development builds.

### FINDING-SL-21: Apple Intelligence Available

**All crash reports include:**
```
"appleIntelligenceStatus": {"state": "available"}
```
AI subsystem is fully operational. The ANECompilerService CPU resource log shows ANE is actively compiling models.

### FINDING-SL-22: Gatekeeper State — Assessments Enabled

**Source:** `/var/log/DiagnosticMessages/2026.04.15.asl`
```
Apr 15 03:52:05 Davids-MacBook.local syslog[53663] <Debug>: Gatekeeper state assessments enabled/devid enabled
```
Gatekeeper is in standard mode (DevID enabled, assessments on). No bypass indicators.

### FINDING-SL-23: Swift-Frontend SIGTRAP in Compiler

**Source:** `~/Library/Logs/DiagnosticReports/swift-frontend-2026-04-15-031157.ips`  
**Timestamp:** 2026-04-15 03:11:57 (research loop was running overnight)  
**Exception:** `EXC_BREAKPOINT at 0x0000000180995fbc`

**Analysis:** swift-frontend hit a breakpoint during compilation. This is likely our research loop building fuzzing tools during the night. Not a security finding, but confirms overnight build activity.

---

## SECTION 8: Crash/Panic Recovery

### FINDING-SL-23: corecaptured Disk Write Overrun — Research Artifact

**Source:** `/Library/Logs/DiagnosticReports/corecaptured_2026-04-15-034331_Davids-MacBook.diag`

```
Writes: 2147.50 MB of file backed memory dirtied over 37727 seconds
  (56.92 KB per second average), exceeding limit of 24.86 KB per second
Apple Intelligence models executing:
  "com.apple.tokeninputdenylist.template" — 10000s each, use case: memoryCreation.QueryUnderstanding
```

**Analysis:** corecaptured exceeded its disk write budget by capturing WiFi/BT firmware logs continuously. The 10,000-second model executions are Apple Intelligence background tasks. The corecaptured write overrun is a side effect of our research activity generating high WiFi traffic/events.

### FINDING-SL-24: ANECompilerService CPU Throttle — Shared Cache Diversity

**Source:** `/Library/Logs/DiagnosticReports/ANECompilerService_2026-04-14-171857_Davids-MacBook.cpu_resource.diag`

Two distinct shared cache entries:
```
Shared Cache: 2A250CDD-2005-37B8-A92E-DE99AA44808F slid base 0x1859e0000, slide 0x59e0000
Shared Cache: 2D40543A-792E-37B8-978D-3D7030E1AA81 slid base 0x180794000, slide 0x794000
```

**Analysis:** Two shared cache UUIDs present — one for arm64e (`2D40543A`) and one for non-arm64e (`2A250CDD`). The ANE service is running in arm64e mode (standard for system services). The slide values are:
- `0x59e0000` for cache `2A250CDD`
- `0x794000` for cache `2D40543A`

These slides are per-process/per-boot — **not reusable for ASLR bypass** across boots but confirm the dyld shared cache ASLR is operating.

---

## SECTION 9: Interesting Kernel Address Observations

All addresses are from the boot session that ended with the panic (2026-04-15 17:33:11). They are **STALE** for the current boot session.

| Object | Address | Note |
|--------|---------|------|
| SPTM base | 0xfffffe001cb5c000 | SPTM firmware |
| TXM base | 0xfffffe002cb5c000 | TXM firmware |
| KernelCache base | 0xfffffe003cb5c000 | Full KC |
| Kernel text base | 0xfffffe003cb64000 | .text segment |
| Kernel text exec base | 0xfffffe0040ed8000 | Executable segment |
| Debug Header | 0xfffffe001cc01000 | 3-entry debug header |
| AppleJPEGDriver | 0xfffffe003ed5d9b0 | kext load base |
| AppleARMPlatform | 0xfffffe003e4b19b0 | kext load base |
| IOSurface | 0xfffffe0040345070 | kext load base |
| CoreAnalyticsFamily | 0xfffffe003f67c250 | kext load base |
| autofs kext | 0xfffffe003d762600 | last started kext |
| Zone map start | 0xfffffe1216000000 | Zone allocator |
| Zone map end | 0xfffffe3816000000 | Zone allocator |
| Panicked task | 0xfffffe1a7fb41cb0 | iokit_discovery_fuzz task struct (GEN0) |
| Panicked thread | 0xfffffe1f46c8ee80 | Thread struct |
| Kernel slide | 0x35b60000 | KASLR offset |
| Text exec slide | 0x39ed4000 | KASLR text exec offset |
| PMGR MMIO | 0x3003d0f00 | Physical: pmgr3+0xf00 temperature reg |
| Coex ARB | 0x3f10f840 | Physical: MT7932 coexistence register |

**Current boot session kernel slide:** Unknown (different boot after panic recovery). The PMU register (0x3003d0f00) and MT7932 coex register (0x3f10f840) are physical addresses — **constant across boots**.

---

## SECTION 10: MediaTek MT7932 WiFi Driver Deep Internals

**Source:** dmesg WiFi firmware logs (AppleSunriseWLAN / KalWLAN driver)

The WiFi driver is extremely verbose in kernel debug builds. Notable patterns:

**Firmware protocol internals:**
```
CMD_ID:0x99 SECBUF:1 SEQ:215 LEN:40 FID:52848 ECID:0x00 option:1
CMD_ID:0x88 SECBUF:1 SEQ:216 LEN:100 FID:52868 ECID:0x00 option:1
CMD_ID:0x81 SECBUF:1 SEQ:217 LEN:32 FID:52828 ECID:0x00 option:1
CMD_ID:0xc4 SECBUF:1 SEQ:218 LEN:296 FID:52848 ECID:0x00 option:1
CMD_ID:0xCD SECBUF:1 SEQ:223 SET[0] LEN:224   [wlanQueryWlanInfo]
```

**Interesting firmware command IDs:** 0x81, 0x88, 0x99, 0xC4, 0xCD — these are the MT7932 firmware command identifiers. `SECBUF:1` indicates secure buffer mode. `FID` is the flow ID. `ECID` is always 0x00.

**wlanoidQueryWlanInfo (CMD 0xCD):**
```
wlanQueryWlanInfo index = 17   [MT6632 WLAN info query]
nicEventWlanInfo:(RSN INFO) EVENT_ID_WTBL_INFO
nicCmdEventQueryWlanInfo:(RSN INFO) MT6632 : nicCmdEventQueryWlanInfo
```
Note: The driver refers to the chip as `MT6632` (older MediaTek WiFi chip identifier used in the firmware code) but the actual chip is MT7932. This is common in MediaTek firmware — they reuse code from older chips.

**Power management state machine:**
```
BSS[0]: [PM_STATE_ACTIVE_MODE] -> [PM_STATE_WAIT_PS_READY]
pmStaChangeStateConfirm BSS[0], TXS = 0, PM State = 1
BSS[0]: [PM_STATE_WAIT_PS_READY] -> [PM_STATE_POWER_SAVE]
Wi-Fi may enter deep sleep
=== WAKE UP FROM DSLP (cnt 102533) ===
```

`cnt 102533` — deep sleep count 102,533 — confirms the chip has been cycling deep sleep extensively.

**FW/Driver ownership:**
```
halSetFWOwn:(INIT INFO) FW OWN:1
halSetDriverOwn:(INIT INFO) DRIVER OWN Done[6375 us]
halSetDriverOwn:(INIT INFO) DRIVER OWN Done[1137 us]
```
FW ownership handshake takes 1.1-6.4ms — this is the window where the CPU and firmware negotiate bus ownership.

---

## SECTION 11: Software Update / Install Activity

**Source:** `/var/log/install.log`

Notable: `softwareupdated` is repeatedly failing with:
```
Package Authoring: error running installation-check script: 
TypeError: null is not an object (evaluating 'cpuFeatures.split')
```

This is a bug in some package's installation-check script where it tries to split `cpuFeatures` but gets null — likely a package not yet updated for A18 Pro/Mac Neo's CPU feature strings. This fires repeatedly for the same update package.

---

## SECTION 12: Jetsam (Memory Pressure) Event

**Source:** `/Library/Logs/DiagnosticReports/JetsamEvent-2026-04-14-170754.ips`  
**Classification:** LOW — memory system state during research load  
**OS Version at time:** macOS 26.3.2 (25D2140) — previous OS before update

Memory state at jetsam:
```
compressorSize: 102304 pages
compressions: 26237485
decompressions: 18485961
zoneMapCap: 2955739136 (2.75 GB)
largestZone: "APFS_4K_OBJS" (61800448 bytes = ~59 MB)
zoneMapSize: 590675968 (~563 MB used)
uncompressed: 271134 pages
free: 7466 pages  (~118 MB free RAM — low!)
active: 137738 pages
wired: 108921 pages
```

**Largest jetsammed process:** Claude Helper (Renderer)

**Analysis:** System was under memory pressure during research. Zone map at 20% capacity (563MB / 2.75GB). `APFS_4K_OBJS` is the largest zone — research activity creating many APFS objects. With only 7466 free pages (~118MB), the system is under significant memory pressure from running Claude + research tools simultaneously.

---

## Summary of Key Research Leads

### Immediate Follow-Up Items

1. **AppleJPEGDriver panic (CRITICAL):** The `iokit_discovery_fuzz` tool triggered a kernel data abort (NULL dereference) in AppleJPEGDriver v7.7.9. Reproduce: re-run the fuzzer with the specific selector/arg combination that caused the panic. Examine the `pc: 0xfffffe003ed68f14` relative to kext base (0xfffffe003ed5d9b0) = offset +0xB564 (46436 bytes) in the kext binary. Second kext frame at offset +0xB108. Cross-reference against the kext binary to identify the vulnerable function.

2. **SID/fClientTask race condition:** The `SID: 0x0 task: <ptr> buffer: 0 buffer->fClientTask = 0 not found` error is repeating constantly. Identify which kernel driver is logging this and audit for use-after-free.

3. **AVD port hunting EXC_GUARD:** The `avd_port_hunt` tool triggered an `EXC_GUARD INVALID_OPTIONS` on a guarded Mach port. The AVD UserClient IS reachable. Resume systematic port enumeration to find the valid AVD port range.

4. **LA framework probe results:** Probes 3 and 7 of `userauthd_probe` triggered different failure modes (EXC_BREAKPOINT at LACUserControllerClient.init, and SIGABRT in LAClient optionsForInternalOperation). Map the full probe matrix.

5. **IOPortFeatureLDCMUserClient:** LDCM UserClient is opening and enabling waveform extraction on both USB-C ports at each login. Fuzz `IOPortFeatureLDCMUserClient` selectors — the waveform extraction path is particularly interesting as a potential side-channel oracle.

6. **Physical MMIO addresses confirmed:**
   - PMGR block 3 temperature register: physical 0x3003d0f00
   - MT7932 coexistence ARB register: physical 0x3f10f840
   These are consistent across boots and can be used as reference points for hardware-level research.

### Addresses for Binary Analysis (prior boot, now stale for exploitation)
- AppleJPEGDriver fault offset: +0x2F64 from kext base
- Panic caller: 0xfffffe004185f434 (kernel, not kext)
- Backtrace frames 0xfffffe00410d6f58 and 0xfffffe00410d4eec suggest IOKit dispatch path (IOService or IOUserClient dispatch tables)
