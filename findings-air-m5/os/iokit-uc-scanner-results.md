# Air M5: IOKit UserClient Scanner & Active Probing Results

**Date:** 2026-03-13
**Target:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Tools:** `tools/custom/air-m5-fuzzing/uc_scanner`, `dart_probe`, `hpm_deep`

## Summary

Systematic IOKit UserClient probing across high-value kernel services. Scanner tests selectors 0-49 with 6 input variations (no-args, scalar-1, scalar-4, struct-64z, struct-256r, combined), recording return codes and microsecond timing.

## Scanner Results

### P0 Services (Critical Security)

#### AppleKeyStore — RICHEST ATTACK SURFACE
- **50/50 selectors active**, all respond to input
- **Selectors 0, 1, 16: SUCCESS** from unprivileged — active operations execute
- **Selector 1: 4948μs** — massive timing anomaly (~25x normal), indicates substantial crypto/SEP work
- **11 non-standard responses** (mixed NotPermitted/Other per input type)
- **Input-type-dependent access control:**
  - sel 3-4: BadArg normally, NotPrivileged with scalar-1 (input format reveals different code paths)
  - sel 8: NotPermitted with no-args/scalar-1/struct, but BadArg with scalar-4/combined
  - sel 9, 12, 18, 24: NotPermitted only with scalar-4
  - sel 13: NotPermitted only with scalar-1
  - sel 19: NotPermitted across ALL input types (fully gated)
  - sel 32: NotPermitted with no-args/scalar-1/struct (but BadArg with scalar-4/combined)
- **Selectors 17, 31, 35: "Other" (~60μs)** with no-args/scalar-1/struct — unknown error code, not standard IOKit return
- **20+ NotPrivileged selectors** (5, 20-22, 27, 33-39, 41-43) — privilege-gated but handlers exist

**Assessment:** The inconsistent access control pattern (NotPermitted only with specific input types) suggests the selector dispatch reaches different code paths depending on input format before the permission check. This is a classic confused-deputy pattern worth fuzzing.

#### AppleFDEKeyStore — State-Gated
- **50/50 selectors active** but all return NotOpen except sel 0 (SUCCESS)
- Requires FDE unlock state to proceed — uniform gating, lower priority

#### AppleMobileFileIntegrity — Selective Access
- **15/50 selectors active** (sparser dispatch table)
- **Selectors 4, 17: SUCCESS** from unprivileged (no args and no args respectively)
- **Selector 16: SUCCESS** with scalar-1 only
- **Selector 2: "Other"** with struct-64z (21μs) — unknown error, struct-specific code path
- Multiple NotPrivileged selectors (9-14)

### P1 Services

#### IOAESAccelerator — HARDWARE CRYPTO ENGINE
- **50/50 selectors active**
- **Selector 2: SUCCESS across ALL input types — 34,283,765μs (34 SECONDS)**
  - This is exercising the hardware AES accelerator from unprivileged userspace
  - Consistent ~34s across all 6 input variations
  - Could enable: timing oracle on AES operations, resource exhaustion (DoS), power analysis side-channel amplification
- **Selectors 3-49: "Other"** — 47 non-standard responses, unknown error code
- **Selectors 0-1: BadArg** — need correct input format

**Assessment:** The 34-second AES operation from unprivileged is a significant finding. It means any process can monopolize the hardware crypto engine. Combined with the M5's MTE4 hardware, this could be used for denial-of-service against FileVault, Keychain, or SEP crypto operations that depend on this accelerator.

#### IOSurfaceRoot — Format-Sensitive Dispatch
- **50/50 selectors active**, all BadArg (exact format required)
- **Selector 19: SUCCESS** with struct-64z (zero-filled 64-byte struct only)
- **Selector 30: NotPrivileged** with scalar-1 (privilege-gated)
- No non-standard responses — clean dispatch table

#### AppleAPFSContainer — Filesystem Controller
- **30/30 selectors active**
- **Selector 3: "Other" at 4211μs** — timing anomaly (~4x normal), no-args only
- **Selectors 5, 22: NotPrivileged** (with specific input types)
- Clean dispatch table otherwise

#### AppleSMC — System Management Controller
- **3/30 selectors active** (very sparse)
- **Selectors 0-1: SUCCESS** with no-args and struct inputs
- Minimal surface but direct SMC access from unprivileged

### Hardware Infrastructure Probing

#### DART (Device Address Resolution Table) — PROPERLY GATED
- **109 IODARTMapper instances** — ALL return 0xe00002c2 (Unsupported) for open
- **29 IODART instances** — ALL return 0xe00002c2
- No userspace access to DART configuration — correct security posture

#### RTBuddy (Coprocessor Interface) — PROPERLY GATED
- **14 instances** — ALL return 0xe00002c2
- No userspace access to coprocessor messaging — correct

#### AppleHPM (Hardware Power Management) — FULLY OPEN
- **3 instances, 8 client types each, ALL OPEN** (24 total connections)
- Selectors 0-13: BadArg/Unsupported
- Selectors 14-63: 0xe00002c7 (NotReady) — state-gated
- No memory mapping, no notification ports
- SPMI power management interface accessible but handlers dormant

#### Other Infrastructure — Properly Gated
- AppleARMSPMI (Device/Controller): all gated
- AppleTypeCRetimer: all gated (0xe00002c1 = NotPrivileged)
- AppleTunneledPCIE: all gated
- IOThunderboltSwitch: all gated

## Key Findings Summary

| Priority | Service | Finding | Severity |
|----------|---------|---------|----------|
| **HIGH** | IOAESAccelerator | 34s unprivileged crypto op on sel 2 | DoS / timing oracle |
| **HIGH** | AppleKeyStore | Input-type-dependent permission checks (confused deputy) | Privilege confusion |
| **HIGH** | AppleKeyStore | Sel 1 SUCCESS at 4948μs (crypto/SEP operation) | Timing oracle |
| **MEDIUM** | IOMobileFramebufferShim | 163 ownership-gated selectors, 8 notification types (from DCP probe) | Display control / DoS |
| **MEDIUM** | AppleHPM | 24 open connections to SPMI power management | Power manipulation |
| **MEDIUM** | AppleMobileFileIntegrity | 3 selectors succeed unprivileged (4, 16, 17) | Info disclosure |
| **LOW** | IOSurfaceRoot | Sel 19 SUCCESS with struct-64z | Needs investigation |
| **LOW** | AppleAPFSContainer | Sel 3 timing anomaly (4211μs) | Needs investigation |

## Comparison with Neo (A18 Pro)

The M5 scanner reveals the same general pattern as Neo but with these differences:
- M5 has **3x DCP attack surface** due to Thunderbolt 4 (3 display pipelines vs 1)
- M5 IOAESAccelerator behavior identical — same 34s unprivileged crypto concern
- M5 AppleHPM has 3 instances (matching 3 SPMI controllers) vs Neo's 2
- DART/RTBuddy gating consistent across both platforms

## Next Steps
1. **Fuzz AppleKeyStore** selectors with confused-deputy inputs (vary input type to bypass permission checks)
2. **Investigate IOAESAccelerator sel 2** — determine what crypto operation executes and if it can be parameterized
3. **IOSurfaceRoot sel 19** — determine what the struct-64z SUCCESS operation does
4. **IOMobileFramebufferShim** notification port race conditions with WindowServer
