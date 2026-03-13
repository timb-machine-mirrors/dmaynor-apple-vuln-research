# Air M5: AppleSMC Key Enumeration & Access Analysis

**Date:** 2026-03-13
**Severity:** LOW — SMC properly entitlement-gated on Apple Silicon
**Target:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Tools:** smc_probe, smc_v2, smc_enum, smc_as_probe
**Builds on:** Phase 9.6 (edge case probes — sel 0/1 accept struct input)

## Summary

Comprehensive probing of AppleSMC on Apple Silicon M5 reveals that SMC key reads are **entitlement-gated**. The `com.apple.private.applesmc.user-access` private entitlement is required for actual data access. Without it, selectors 0-1 return SUCCESS with zeroed output (silent denial), and selector 2 returns BadArg.

## Architecture on Apple Silicon

| Component | Details |
|-----------|---------|
| Service | AppleSMCKeysEndpoint |
| Provider | RTBuddyEndpointService (SMCEndpoint1) |
| UserClient | AppleSMCClient |
| Kext | com.apple.driver.AppleSMC |
| Communication | RTBuddy mailbox (not direct register I/O) |

Unlike Intel Macs where the SMC was a direct I/O device with register-mapped access, Apple Silicon's SMC runs on a dedicated processor and communicates via the RTBuddy mailbox protocol through the AppleSMCKeysEndpoint.

## External Method Analysis

| Selector | Input | Result (unprivileged) | Notes |
|----------|-------|-----------------------|-------|
| 0 | Struct (any size 4-80) | SUCCESS, all zeros | Silent entitlement denial |
| 1 | Struct (any size 4-80) | SUCCESS, all zeros | Silent entitlement denial |
| 2 | Struct | 0xe00002c2 (BadArg) | Struct format rejected or disabled |
| 3-30 | Scalar | 0xe00002c7 (MIG_BAD_ID) | Not dispatched |

### Exhaustive Format Testing
- **Struct sizes 1-256** on sel 2: all BadArg
- **Command bytes 0-19** at offsets 4-40: all return zeros on sel 0/1
- **Key formats**: big-endian, little-endian, ASCII: no effect
- **Mixed scalar+struct** on sel 0-2: no additional data returned
- **Known keys** (#KEY, TC0P, TA0P, F0Ac, BCLM, etc.): all return zeros

## Entitlement Gate

**Key finding:** `com.apple.private.applesmc.user-access` is a private entitlement required for SMC data access.

Known holders:
- `/usr/sbin/systemstats` — system statistics daemon (has the entitlement)
- `/usr/libexec/PerfPowerServices` — does NOT have the SMC entitlement directly (uses IOKit properties or different path)

### Behavior Without Entitlement
- sel 0/1: method dispatches successfully (kr=0) but kernel returns empty struct
- sel 2: method rejects with BadArg (may require entitlement to even accept struct)
- No crash, no error message, no indication of denied access — **silent failure**

## Security Assessment

### Positive Findings (defensive)
1. **SMC data properly gated** — unprivileged access returns no useful data
2. **Silent denial** — no error leak about what data is behind the gate
3. **RTBuddy isolation** — SMC commands go through mailbox, not direct memory

### Comparison with Intel/Older Macs
On older Intel Macs, the SMC was accessible via `io_service_t` external methods without entitlements. Tools like `smcFanControl` and `smc` by Alex Papadimoulis worked from userspace. Apple Silicon closes this attack surface with an entitlement gate.

### Comparison with Neo
Both A18 Pro and M5 use the same RTBuddy-based SMC architecture. The entitlement gate applies equally to both platforms and likely to iPhone 16 Pro as well.

## Impact
No security vulnerability. The SMC is properly protected on Apple Silicon. This is a negative finding that confirms Apple's defense-in-depth approach.

## Next Steps
- Check which binaries hold `com.apple.private.applesmc.user-access` (running)
- SMC access from unprivileged is a dead end — move to higher-ROI targets
