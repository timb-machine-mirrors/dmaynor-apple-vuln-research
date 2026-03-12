# IOKit UserClient Attack Surface — A18 Pro (macOS 26.3.2 Tahoe)

## Summary

Systematic enumeration and probing of all 98 unique IOUserClient classes on the A18 Pro. **21 services open from an unprivileged user process** (no entitlements, no root). Of these, **6 are P0/P1 priority targets** with active kernel methods that succeed without authentication.

**Key findings:**
- AppleKeyStore opens with ~70 active selectors, sel 0-1 succeed — broadest unprivileged kernel interface into SEP
- AppleFDEKeyStore opens with ~30 active selectors, sel 0-1 succeed — FileVault encryption key access
- AppleMobileFileIntegrity opens with sel 4 and 17 succeeding — code signing policy queries
- IOAESAccelerator opens with sel 2 succeeding — hardware AES engine
- AppleHIDTransportDevice and AppleMobileApNonce open with all 512 selectors handled (catch-all dispatch)
- RTBuddy opens to 11+ coprocessor instances — direct mailbox communication path

## Methodology

1. Extracted all 98 unique `IOUserClientClass` values from `ioreg -l`
2. Built custom scanner to call `IOServiceOpen(service, mach_task_self(), 0, &conn)` on each
3. For openable services, probed selectors 0-511 via `IOConnectCallScalarMethod(conn, sel, NULL, 0, ...)`
4. Classified responses: SUCCESS (0x0), BadArgument (0xe00002c1 = method exists), NotPermitted (0xe00002c2 = blocked), NotPrivileged (0xe00002c7), other errors
5. Tools saved to `tools/custom/uc-probe/`

## Access Classification

### Opens Without Any Privilege (21 services)

| Service | Active Selectors | Succeeding Selectors | Priority | Attack Surface |
|---------|-----------------|---------------------|----------|----------------|
| **AppleKeyStore** | ~70 (0-163) | 0, 1, 16 | **P0** | SEP key management, 106+ process instances |
| **AppleFDEKeyStore** | ~30 (0-29) | 0, 1 | **P0** | FileVault disk encryption keys |
| **AppleMobileFileIntegrity** | 7 | 4, 17 | **P0** | Code signing policy, entitlement queries |
| **IOAESAccelerator** | ~510 | 2 | **P1** | Hardware AES crypto engine |
| **AppleBiometricServices** | 1 | 0 (returns 0x102) | **P1** | Touch ID biometric services |
| **AppleAPFSContainer** | 10 | 33 | **P1** | APFS volume/snapshot/encryption |
| **AppleAuthCP** | ~10 | none (all BadArg) | **P1** | MFi/accessory authentication chip |
| **RTBuddy** | 2 | none (NoFrames) | **P1** | Coprocessor mailbox (11 instances) |
| **AppleMobileApNonce** | 512 (catch-all) | none (all BadArg) | **P1** | Boot nonce for Image4 personalization |
| **AppleHIDTransportDevice** | 512 (catch-all) | none (all BadArg) | **P1** | HID keyboard/trackpad transport |
| **IOSurfaceRoot** | 0 | none | **P1** | Cross-process GPU shared memory |
| **DCPAVControllerProxy** | 3 | 7, 9, 10 | **P2** | Display coprocessor AV/HDCP |
| **AppleSMC** | 2 | 0, 1 | **P2** | System Management Controller |
| **IOReportHub** | 3 | 0, 1 | **P2** | Performance/power reporting |
| **AppleCLPC** | 9 | none (all BadArg) | **P2** | CPU core power control |
| **AppleMultitouchDevice** | 1 | 9 | **P2** | Trackpad multi-touch |
| **EXBrightKext** | 2 | 8 | **P2** | Exclave brightness control |
| **AppleStockholmControl** | 0 | none | **P2** | NFC controller |
| **AppleDockChannel** | 0 | none | **P2** | Serial debug channel |
| **AppleNVMeController** | 0 | none | **P3** | NVMe (all methods blocked) |
| **DCPDPControllerProxy** | 0 | none | **P3** | DisplayPort (all methods blocked) |

### Blocked by Entitlement (24 services)

These require specific entitlements for `IOServiceOpen` to succeed:
- **Security-critical:** AppleImage4, AppleCredentialManager, AppleSEPManager, AppleSSE, BootPolicy, AppleSystemPolicy
- **Hardware control:** IODARTMapper (IOMMU), ApplePTD, AppleARMSPMIController, AppleEmbeddedPCIE, AppleHPM (PD controller)
- **Peripheral:** AppleStockholmControl (NFC), IOPAudioVoiceTriggerDevice, AppleSmartBatteryManager

### Blocked by Privilege (4 services)

Require elevated privileges (root or specific group):
- **AGXAcceleratorG17P** — GPU (needs WindowServer privilege or entitlement)
- **AppleProcessorTrace** — CPU trace (profiling privilege)
- **ApplePPM** — Performance Power Management
- **AppleSPU** — Sensor Processing Unit (AOP)

### Exclusive Access (2 services)

Already held by system processes:
- **IOHIDSystem** — Held by WindowServer
- **AppleMesa** — Held by biometrickitd (Touch ID)

## P0: AppleKeyStore — Largest Unprivileged Kernel Interface

**106+ processes hold AppleKeyStoreUserClient instances** — this is by far the most widely opened kernel interface on macOS.

### Selector Map (from unprivileged probe)

- **sel 0-1:** SUCCEED with no args — likely key bag status/info queries
- **sel 16:** SUCCEEDS — another info query
- **sel 8, 19, 32:** NotReadable (0xe00002e2) — data-bearing operations needing args
- **sel 17, 35:** NoMemory (0xe00002f0) — operations that allocate and need proper buffers
- **sel 5, 20-22, 33-34, 36-39, 41, 51, 53-54, 59-62, 65-67, 74-81, 83-87, 93, 99, 104-105, 108, 110-111, 114-115, 118-133, 135, 137-139, 142-147, 149-154, 158-160, 162-163:** BadArgument — all accept the selector but need proper input

**~70 selectors are live kernel code paths** reachable from any unprivileged process. This includes:
- Key creation/deletion/wrapping operations
- SEP communication (via kernel mediation)
- Credential/keybag management
- Likely the backing for Security.framework KeychainItem APIs

**Attack approach:** Fuzz structured input buffers across the 70 active selectors. Historical AppleKeyStore bugs have been used in jailbreaks.

## P0: AppleFDEKeyStore — FileVault Key Management

Separate from AppleKeyStore, specifically for FileVault full-disk encryption keys.

- **sel 0-1:** SUCCEED — info/status
- **sel 2:** BadArgument — accepts args
- **sel 3-5, 15, 21, 25-26, 28:** NotOpen (0xe00002cd) — state machine requires prior setup
- **sel 6-14, 16-20, 22-24, 27, 29-511:** BadArgument — wide selector surface

The NotOpen errors suggest a connection state machine — certain operations require calling sel 0-2 first to "open" a session.

## P0: AppleMobileFileIntegrity — Code Signing Queries

AMFI UserClient with **7 active selectors**, 2 of which succeed:

- **sel 0-1:** NotPrivileged — privileged operations
- **sel 4:** SUCCEEDS — likely CS status query
- **sel 10, 12-14:** BadArgument — entitlement/signing queries
- **sel 17:** SUCCEEDS — another query

sel 4 and 17 succeeding means an unprivileged process can query code signing policy. While read-only, this provides valuable info for an attacker to understand the enforcement landscape.

## P1: IOAESAccelerator — Hardware AES

- **sel 2:** SUCCEEDS with no args
- **sel 3-511:** All return generic Error (0xe0000001) — catch-all dispatch

The AES accelerator opening from unprivileged context is notable. sel 2 may provide hardware info or key slot enumeration.

## P1: RTBuddy — Direct Coprocessor Communication

Opens to **11+ RTBuddy instances** (one per coprocessor). Selectors 1-2 return NoFrames (0xe00002ea), meaning they accept the call but have no data ready.

RTBuddyUserClient provides the lowest-level coprocessor mailbox access in the system. With proper message framing, this could communicate directly with:
- DCP (display)
- AOP (always-on sensors)
- ANS (NVMe/storage)
- SMC (system management)
- GFX (GPU firmware)
- PMP (power management)
- SIO (serial I/O)
- MTP (trackpad)

## P1: Catch-All Dispatchers

**AppleHIDTransportDevice** and **AppleMobileApNonce** both accept ALL 512 selectors (returning BadArgument). This means their `externalMethod` dispatch handles every selector through a single code path — a large, undifferentiated attack surface where the selector value itself becomes an input to fuzz.

## Comparison: Entitlement-Gated vs Open

| Category | Gated | Open | Ratio |
|----------|-------|------|-------|
| Security/crypto | 3 (Image4, SEP, Credential) | 3 (KeyStore, FDEKeyStore, AES) | 1:1 |
| Code signing | 1 (SystemPolicy) | 1 (AMFI) | 1:1 |
| Hardware control | 5 (DART, SPMI, GPIO, PCIe, HPM) | 3 (CLPC, SMC, DockChannel) | 5:3 |
| Display | 0 | 3 (DCP×2, EXBright) | 0:3 |
| Coprocessor | 1 (SPU) | 1 (RTBuddy) | 1:1 |
| Biometric | 0 | 2 (Biometric, Mesa=exclusive) | 0:2 |
| Storage | 0 | 2 (APFS, NVMe) | 0:2 |

**Key observation:** Security-critical services are roughly evenly split between gated and open. The open ones (KeyStore, FDEKeyStore, AES, AMFI) represent significant attack surface that relies entirely on per-method argument validation rather than connection-level entitlement checks.

## AGXAcceleratorG17P (GPU) — Blocked but Notable

Returns NotPrivileged (0xe00002c7), meaning it checks process credentials, not entitlements. WindowServer and GPU-using apps get access. Historical AGX bugs (P0 2019-2022) demonstrate this is a high-value target. The G17P variant is specific to A18 Pro.

## IOSurfaceRoot — Opens but Methods Blocked

`IOSurfaceRoot` opens successfully but all 512 selectors return NotPermitted. This is because IOSurface operations go through the `IOSurfaceCreate()` API in IOSurface.framework, which uses a different UserClient open path (possibly different type parameter or structured properties). The **52 IOSurface clients with no entitlement gate** (from Phase 3.2 findings) confirms the surface is reachable through the framework API.

## SIP-Blocked Analysis

- Kernel disassembly of `externalMethod` dispatch tables blocked — kernel is stripped
- Cannot trace IOConnectCallMethod through kernel with dtrace
- Cannot inspect KEXT code at runtime
- Static analysis of kext binaries from `/System/Library/Extensions/` would provide method counts but is a large effort

## Artifacts

- `artifacts/iokit-userclient/userclient-access-scan.json` — Complete scan results
- Custom tools: `/tmp/uc_open`, `/tmp/uc_detail` (ephemeral, logic documented above)
- Source: IORegistry (`ioreg`), IOKit framework, custom C probes
