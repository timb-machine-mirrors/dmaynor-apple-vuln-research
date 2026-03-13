# IOKit UserClient Fuzzing Results — MacBook Air M5 (T8142)

**Date:** 2026-03-12
**Device:** MacBook Air M5 (Mac17,3), macOS 26.3.1 (25D2128)
**Tools:** tools/custom/air-m5-fuzzing/uc_scanner.c, uc_fuzz.c

---

## Summary

Comprehensive UserClient scanning and fuzzing across unprivileged IOKit services on the M5.
**No crashes, panics, or timing anomalies found.** The M5's IOKit UserClient surface is
well-hardened — matching the Neo's Phase 5.4-5.8 findings.

---

## Scanner Results (uc_scanner --all --max-sel 50)

### AppleKeyStore — P0, HIGH INTEREST

| Sel | Behavior | Notes |
|-----|----------|-------|
| 0 | SUCCESS (all variations, ~120us) | Status/query method, accepts any input |
| 1 | SUCCESS (all variations, ~270us, max 5307us) | Does real work, timing varies significantly |
| 16 | SUCCESS (all variations, ~1us) | Fast getter, trivially succeeds |
| 8, 32 | NotPermitted (no-args, scalar-1, struct) / BadArg (scalar-4, combined) | Entitlement-gated operations that parse args before permission check |
| 9, 12, 18, 24 | BadArg most / NotPermitted on scalar-4 | Selector validates scalar count before entitlement |
| 13 | BadArg most / NotPermitted on scalar-1 | Validates different scalar count |
| 19 | NotPermitted (ALL variations) | Hard entitlement gate — same as Neo |
| 17, 35 | "Other" codes (0x3F, 0x3D) on scalar methods | Custom error codes from KeyStore protocol |
| 31 | "Other" (0x3D) on scalar-1 | Similar custom protocol error |
| 141 | NotPermitted on scalar-1 only | New finding at high selector — method present but gated |

**Deep scan (200 selectors):** All 200 selectors active. Sel 141 is the only new
non-standard result above sel 50 — returns NotPermitted specifically with 1 scalar arg.

### AppleFDEKeyStore — P0

| Sel | Behavior | Notes |
|-----|----------|-------|
| 0 | SUCCESS (all) | Status query |
| 1 | SUCCESS (no-args) / NotOpen (with args) | Requires initialization sequence |
| 3, 4, 5, 15, 21, 25, 26, 28 | NotOpen | Need prior initialization (sel 0 or 1) |
| All others | NotPrivileged | Hard privilege gate |

**Assessment:** Well-gated. The NotOpen pattern suggests a state machine that requires
authentication before most operations.

### AppleMobileFileIntegrity — P0

| Property | Value |
|----------|-------|
| Active selectors | 15 / 50 |
| Non-standard | 1 |

**Assessment:** Narrow attack surface, most selectors not implemented.

### IOSurfaceRoot — P1

All selectors return **BadArg** with random/fuzz input. Requires properly formatted
IOSurface creation properties (CFDictionary with specific keys). Raw fuzzing is ineffective
— needs struct-aware approach with IOSurface framework calls.

### AppleAPFSContainer — P1

All selectors return **BadArg**. 0 interesting findings in 3000 iterations.
Well-hardened, matches Neo Phase 5.6 results.

### AppleSMC — P2

All selectors return **0xe00002bf (kIOReturnNotReady)**. The UserClient opens but the
underlying SMC service is not in the right state for unprivileged operation.
Uniform response regardless of input.

---

## Fuzzer Results (uc_fuzz)

### AppleKeyStore: 5000 iterations, sel 0-50

| Metric | Value |
|--------|-------|
| Total iterations | 5000 |
| Interesting findings | 394 |
| Timing anomalies | 0 |
| Crashes | 0 |
| Seed | 42 |

All "interesting" results were consistent SUCCESS on sel 0, 1, 16 and NotPermitted on sel 19.
No variation in behavior based on mutation strategy. The three SUCCESS selectors accept
any input without parsing — they likely read status or return fixed data.

**Sel 1 timing:** avg 267us, max 5307us. The first call takes ~5ms (initialization overhead),
subsequent calls average ~270us. This matches the Neo's Phase 5.6 finding.

### IOSurfaceRoot: 5000 iterations, sel 0-20

| Metric | Value |
|--------|-------|
| Total | 5000 |
| Interesting | 0 |
| Anomalies | 0 |

All BadArg. Needs struct-aware approach.

### AppleAPFSContainer: 3000 iterations, sel 0-50

| Metric | Value |
|--------|-------|
| Total | 3000 |
| Interesting | 0 |
| Anomalies | 0 |

Completely hardened.

### AppleSMC: 3000 iterations, sel 0-30

| Metric | Value |
|--------|-------|
| Total | 3000 |
| Interesting | 3000 (all "Other") |
| Anomalies | 0 |

Uniform kIOReturnNotReady. Not a vulnerability — service state issue.

### AppleKeyStore sel 17, 35: 500 iterations each

Both returned only BadArg with struct-inclusive calling conventions. The "Other" error
codes (0x3F, 0x3D) only appear with scalar-only calls, suggesting these selectors use
a custom dispatch that interprets scalar arguments as protocol-specific command codes.

---

## Comparison with Neo (Phase 5.4-5.8)

| Service | Neo | M5 Air | Delta |
|---------|-----|--------|-------|
| AppleKeyStore | 424 reachable selectors | 200+ all active | Same surface |
| AppleKeyStore sel 19 | Unique NotPermitted | Same NotPermitted | Identical |
| AppleKeyStore sel 1 timing | 5ms init overhead | 5.3ms init overhead | Same pattern |
| IOSurfaceRoot | 512 catch-all | BadArg catch-all | Same |
| AppleAPFSContainer | 73 reachable, well-hardened | 50+ all BadArg | Same |
| AppleSMC | OPEN | OPEN but NotReady | Slightly different |
| Crashes found | 0 | 0 | Both hardened |

---

## Security Assessment

1. **No new bugs found.** The M5's IOKit UserClient surface is functionally identical to
   the Neo's and equally well-hardened.

2. **AppleKeyStore remains the most complex target** with 200+ active selectors, 3 that
   return SUCCESS with any input, and custom protocol error codes on several.

3. **The NotPermitted selectors (8, 9, 12, 13, 18, 19, 24, 32, 141) represent
   entitlement-gated operations** that could be reached from entitled processes
   (securityd, keybagd, etc.) — these are the actual attack surface via daemon compromise.

4. **IOSurfaceRoot requires struct-aware fuzzing** — the Neo's Phase 5.8 used
   IOSurface framework calls to create surfaces, then tested property injection.
   Same approach would be needed here.

5. **No timing side channels detected** across any service.

---

## IOSurface Memory & Property Testing (Phase 5.8 equivalent)

Tool: `tools/custom/air-m5-fuzzing/iosurface_probe.c`

### Results

| Test | Result | Matches Neo |
|------|--------|-------------|
| Surface creation (4B to 256MB) | All succeed | Yes |
| Custom property set/get | Works | Yes |
| Protected property overwrite | Typed APIs protected, dict stores value | Yes (dual-storage) |
| IOSurfaceLookup by ID | Works (global namespace) | Yes |
| Property survives Mach port transfer | **YES — info leak confirmed** | Yes |
| 2GB IOSurface allocation | **Succeeds** | Yes |
| Seed tracking | Increments on content write only | Yes |
| Use count manipulation | Works (inc/dec) | Yes |
| CreatorPID leak | Not present in properties | Same |

### Key Findings

1. **INFO LEAK: Custom properties survive Mach port transfer.** An attacker who receives
   an IOSurface via Mach port inherits all custom properties set by the creator. If a
   process stores sensitive metadata in IOSurface properties, any recipient gets it.

2. **2GB allocations succeed without limit.** An unprivileged process can allocate 2GB
   IOSurfaces. Jetsam may not properly account for IOSurface-backed memory, enabling
   memory pressure attacks.

3. **Dual-storage model confirmed.** Setting "IOSurfaceWidth" via `IOSurfaceSetValue`
   stores the value in the property dictionary but does NOT change the actual surface
   dimensions returned by `IOSurfaceGetWidth()`. The typed API reads from protected
   internal descriptors, not user-settable properties.

4. **Global ID namespace.** `IOSurfaceLookup(id)` returns a valid reference to any
   surface by numeric ID. This is the same cross-process access mechanism as Neo.
