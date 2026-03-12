# IOKit UserClient Fuzzing Targets — Method-Level Enumeration

**Date:** 2026-03-12
**Target:** MacBook Neo (A18 Pro / t8140), macOS 26 Tahoe (25D2140)
**Tool:** `tools/custom/uc-scanner/uc_scanner.c`

## Summary

Systematic method-level enumeration of all 21 unprivileged IOKit UserClient services.
Built and ran a custom scanner that opens each service and probes selectors 0-511 with
6 different calling conventions (no args, scalar in, scalar out, struct in, struct out, in+out).

**Key metrics:**
- 21 targets attempted, **17 opened** successfully, 4 failed (RTBuddyService, DCPAVDevice, AppleDockChannelSerial, DCPDPDevice)
- **12 services** have at least one succeeding selector (no authentication, no args)
- **15 total selectors** succeed with no arguments across all services
- **AppleKeyStore** has **424 reachable methods** (BadArg = accepts selector, needs proper input) — largest unprivileged kernel attack surface
- **IOSurfaceRoot** has **512 reachable methods** — all selectors dispatched (catch-all)
- **AppleAPFSContainer** has **73 reachable methods** — APFS filesystem operations

## Scan Results Summary

| Service | P | Opened | Active | Succeed | BadArg (reachable) | NotPriv | Scalar/Struct Insights |
|---------|---|--------|--------|---------|-------------------|---------|----------------------|
| **AppleKeyStore** | 0 | Yes | 512 | **3** | **424** | 80 | 17 want scalar, 3 provide scalar+struct out |
| **AppleFDEKeyStore** | 0 | Yes | 512 | **2** | 0 | 502 | 1 want scalar, 1 want struct, nearly all gated |
| **AppleMobileFileIntegrity** | 0 | Yes | 15 | **2** | **9** | 4 | 9 want scalar, 7 want struct |
| **IOAESAccelerator** | 1 | Yes | 512 | **1** | **2** | 0 | sel 2 provides scalar+struct out |
| AppleBiometricServices | 1 | Yes | 1 | 0 | 0 | 0 | 1 "Other" response |
| **AppleAPFSContainer** | 1 | Yes | 83 | **1** | **73** | 5 | 10 want scalar, 13 want struct |
| **AppleAuthCP** | 1 | Yes | 512 | 0 | **15** | 9 | 20 want scalar, 4 want struct |
| RTBuddyService | 1 | **No** | — | — | — | — | 0xe00002c7 (Unsupported match) |
| AppleMobileApNonce | 1 | Yes | 512 | 0 | 0 | 512 | All NotPrivileged — fully gated |
| AppleHIDTransportDevice | 1 | Yes | 512 | 0 | 0 | 512 | All NotPrivileged — fully gated |
| **IOSurfaceRoot** | 1 | Yes | 512 | 0 | **512** | 0 | 1 want scalar, 1 want struct (uses framework API) |
| DCPAVDevice | 2 | **No** | — | — | — | — | 0x5 (IOServiceOpen failure) |
| **AppleSMC** | 2 | Yes | 3 | **2** | 0 | 0 | 2 provide struct out |
| **IOReportHub** | 2 | Yes | 5 | **2** | 0 | 0 | 4 want scalar, 3 want struct |
| AppleCLPC | 2 | Yes | 10 | 0 | 0 | 0 | All Other errors — stateful |
| **AppleMultitouchDevice** | 2 | Yes | 12 | **1** | 6 | 0 | 5 want scalar, 1 provides struct out |
| **EXBrightKext** | 2 | Yes | 7 | **1** | 5 | 0 | 1 provides scalar+struct out |
| AppleStockholmControl | 2 | Yes | 510 | 0 | 0 | 0 | 10 want scalar — NFC, mostly blocked |
| AppleDockChannelSerial | 2 | **No** | — | — | — | — | 0x5 (no matching service) |
| AppleNVMeController | 3 | Yes | 512 | 0 | 0 | 0 | All catch-all Error — all blocked |
| DCPDPDevice | 3 | **No** | — | — | — | — | 0x5 (no display connected) |

## Priority Fuzzing Targets

### Tier 1: Highest Value (424+ reachable methods, kernel memory access)

#### AppleKeyStore (P0) — 424 reachable, 3 succeed, 80 gated
- **sel 0, 1, 16:** SUCCEED with no args, return both scalar and struct output
  - These are info/status queries — read data from SEP-mediated keychain
  - Output buffers may leak key metadata, bag state, or timing information
- **sel 3, 4, 13, 23, 27, 31, 42, 43, 55, 57, 58, 68:** BadArg but change to NotPrivileged with 1 scalar input
  - These check the first scalar argument against a privilege before proceeding
  - Finding the right scalar value bypasses the initial privilege check
- **424 selectors accept the call** but return BadArgument — every one is reachable kernel code
  - Covers key creation, deletion, wrapping, unwrapping, SEP communication, credential management
  - Historical jailbreak target (multiple CVEs in AppleKeyStore)
- **Fuzzing strategy:** Struct input with varying sizes (the SDK defines AppleKeyStoreKeyBagData and similar structs), combine with scalar selector values

#### IOSurfaceRoot (P1) — 512 reachable, 0 succeed
- All 512 selectors dispatch (catch-all) but return BadArg — every selector is live code
- **sel 19** shows struct sensitivity (different response to struct input)
- IOSurface is the primary cross-process shared memory primitive — used by every GPU app
- Historical exploitation target (multiple CVEs, used in jailbreaks)
- **Fuzzing strategy:** Use IOSurface framework API (IOSurfaceCreate, etc.) rather than raw selectors — the framework wraps structured method calls

#### AppleAPFSContainer (P1) — 73 reachable, 1 succeeds
- **sel 33:** SUCCEEDS with no args — likely volume info query
- 73 selectors accept calls — APFS volume management, snapshot, encryption, space management
- **sel 22** shows struct sensitivity — filesystem operation needing structured input
- 10 selectors want scalar input, 13 want struct input
- APFS is a complex filesystem with encryption, snapshots, space sharing — rich attack surface
- **Fuzzing strategy:** Reverse APFS private API structs from `apfs.util`, `diskutil`, and `fsck_apfs`

### Tier 2: Medium Value (15-73 reachable methods, crypto/auth/code-signing)

#### AppleMobileFileIntegrity (P0) — 9 reachable, 2 succeed
- **sel 4, 17:** SUCCEED — code signing policy queries from any process
- **sel 2:** Wants struct input — may accept entitlement query blob
- **sel 9, 11, 16:** Want scalar input — likely process/pid-based queries
- Only 15 total active selectors — small, focused interface
- **Fuzzing strategy:** Try PIDs as scalar args, entitlement plist data as struct args

#### AppleAuthCP (P1) — 15 reachable, 0 succeed
- MFi accessory authentication chip — crypto operations
- 20 selectors want scalar input, 4 want struct input
- **sel 2, 4, 5, 8, 9, 10, 12, 14, 15, 22, 23:** Want scalar — likely operation selectors or challenge IDs
- 488 selectors return "Other" — catch-all with error
- **Fuzzing strategy:** MFi challenge-response protocol, certificate data as struct input

#### IOAESAccelerator (P1) — 2 reachable, 1 succeeds
- **sel 2:** SUCCEEDS, returns both scalar and struct output — likely hardware AES status/capability
- **sel 0, 1:** BadArg — AES operations needing key/data/IV buffers
- Only 3 interesting selectors but direct hardware crypto engine access
- **Fuzzing strategy:** Standard AES operation structs (key, data, IV, mode)

### Tier 3: Info Disclosure / Side Channels

#### AppleSMC (P2) — 3 active, 2 succeed
- **sel 0, 1:** SUCCEED with struct output — likely SMC key reads (temperature, fan, power)
- SMC is the System Management Controller — hardware monitoring
- Info disclosure: power consumption patterns, thermal state, hardware events
- **Fuzzing strategy:** 4-byte SMC key codes as struct input (e.g., "TC0P", "TPCD")

#### IOReportHub (P2) — 5 active, 2 succeed
- **sel 0, 1:** SUCCEED — performance/power reporting data
- **sel 2, 3, 4:** Want scalar/struct input — filtered channel subscriptions
- Info disclosure: CPU frequency, GPU utilization, power domain states, interrupt counts
- **Fuzzing strategy:** IOReporting channel IDs as scalar args

#### EXBrightKext (P2) — 7 active, 1 succeeds
- **sel 8:** SUCCEEDS with scalar+struct output — Exclave brightness data
- Exclave-connected brightness control — novel interface
- **Fuzzing strategy:** Brightness parameters, Exclave service interaction

#### AppleMultitouchDevice (P2) — 12 active, 1 succeeds
- **sel 9:** SUCCEEDS with struct output — trackpad configuration/status
- 5 selectors want scalar input — likely property read/write
- **Fuzzing strategy:** Touch/gesture configuration values

## Services That Failed to Open

| Service | Error | Reason |
|---------|-------|--------|
| RTBuddyService | 0xe00002c7 | No matching service (RTBuddy opens via specific coprocessor nubs, not generic match) |
| DCPAVDevice | 0x5 | Service not found (no external AV device connected) |
| AppleDockChannelSerial | 0x5 | Service not found (debug serial not active) |
| DCPDPDevice | 0x5 | Service not found (no DisplayPort display connected) |

**Note:** RTBuddy requires matching specific coprocessor endpoints (AOP, DCP, ANS, etc.) rather than the generic "RTBuddyService" class. A targeted scan would open each RTBuddy endpoint individually.

## Services Fully Gated (Not Worth Fuzzing Without Entitlements)

| Service | Reason |
|---------|--------|
| AppleFDEKeyStore | 502/512 selectors return NotPrivileged — nearly fully gated per-method |
| AppleMobileApNonce | All 512 return NotPrivileged — completely gated |
| AppleHIDTransportDevice | All 512 return NotPrivileged — completely gated |
| AppleNVMeController | All 512 return generic Error — catch-all rejects everything |
| AppleStockholmControl | 510 active but all return non-standard errors — NFC heavily restricted |
| AppleCLPC | 10 active but all "Other" — requires state setup |

## Method Calling Convention Analysis

From the 6-probe scan across all services:

1. **Pure scalar interfaces** (sel returns different result with 1 scalar vs 0): AppleKeyStore (17), AppleAuthCP (20), AppleAPFSContainer (10), AMFI (9)
2. **Struct-sensitive interfaces** (sel returns different result with struct input): AMFI (7), AppleAPFSContainer (13), AppleAuthCP (4)
3. **Data-returning methods** (sel provides scalar or struct output on success):
   - AppleKeyStore sel 0,1,16 — return both scalar and struct data
   - IOAESAccelerator sel 2 — returns both scalar and struct data
   - AppleSMC sel 0,1 — return struct data
   - AppleMultitouchDevice sel 9 — returns struct data
   - EXBrightKext sel 8 — returns both scalar and struct data

## Fuzzing Harness Requirements

For each tier, a fuzzing harness needs:
1. **Service opener** — `IOServiceOpen` with correct matching dictionary
2. **Method caller** — `IOConnectCallMethod` / `IOConnectCallStructMethod` / `IOConnectCallScalarMethod`
3. **Input generator** — Mutating scalar args (0-64 bit range) and struct buffers (0-4096 bytes)
4. **Crash detection** — Monitor for kernel panics (syslog + kext panic handler)
5. **Coverage guidance** — Ideally KCOV or similar kernel coverage (requires SIP disable)

Without SIP disable, fuzzing is limited to:
- Black-box mutation of inputs
- Timing side channels from return codes
- Monitoring system log for warning/error messages
- Using IOKit trace points where available

## Tool Registry Entry

**Tool:** uc_scanner
**Path:** `tools/custom/uc-scanner/`
**Purpose:** Enumerate IOKit UserClient external methods across all unprivileged services
**Usage:** `./uc_scanner --all --json` for full JSON scan, `./uc_scanner ServiceName` for specific service
**Output:** JSON with per-selector calling convention analysis (6 probes per selector per service)

## Related Findings
- `findings/os/iokit-userclient-attack-surface.md` — Phase 3.3 initial access scan
- `artifacts/iokit-userclient/uc-method-scan.json` — Full JSON scan data (all 21 services, 512 selectors each)
