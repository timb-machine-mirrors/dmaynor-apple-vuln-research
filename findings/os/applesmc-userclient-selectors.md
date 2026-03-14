# AppleSMC UserClient Selector Enumeration — MacBook Neo (A18 Pro)

**Date:** 2026-03-14
**System:** macOS 26 Tahoe (25D2140), Apple A18 Pro (t8140)
**Phase:** 15.5 — AppleSMC UserClient Selector Enumeration
**Method:** IOServiceOpen + IOConnectCallScalarMethod/IOConnectCallStructMethod/IOConnectTrap

## Summary

AppleSMC UserClient opens from unprivileged (UID 501) for ALL 16 connection types. However, the actual SMC key read/write selector (sel 2) requires prior initialization that is entitlement-gated. Only selectors 0 and 1 succeed, returning empty data. Attack surface is limited.

## Connection Type Scan

ALL 16 connection types (0-15) open successfully from unprivileged. No type differentiation observed — all behave identically for selector access.

## Selector Scan Results

| Selector | No Args | Scalar In | Struct In (SMC format) | Status |
|----------|---------|-----------|----------------------|--------|
| 0 | SUCCESS (28us) | NotReady | SUCCESS (51B out, zeros) | Open — no-op/version |
| 1 | SUCCESS (34us) | NotReady | SUCCESS (51B out, zeros) | Open — no-op/version |
| 2 | NotReady | NotReady | NotReady (all sizes, all keys) | **Init-gated** |
| 3-127 | Unsupported | Unsupported | Unsupported | Not registered |

### Sel 2 Analysis (SMC Command Dispatch)

Sel 2 is the main SMC command dispatch selector. Tested with:
- 12 different struct sizes (4-256 bytes): all NotReady
- 16 known SMC keys (#KEY, TC0P, TB0T, F0Ac, BCLM, etc.): all NotReady
- READ_BYTES, READ_INDEX, READ_KEYINFO commands: all NotReady
- All 4 connection types: all NotReady

**Root cause:** The SMC client requires initialization via an entitlement-gated path. powerd has `com.apple.private.applesmc.user-access` which allows initialization. Without this, all sel 2 calls return NotReady regardless of key or command.

### Sel 0/1 Analysis

Return SUCCESS for both no-args and struct calling conventions. Struct output is 51 bytes of zeros. These appear to be version/status query selectors that don't access actual SMC keys.

### Trap Analysis

ALL 8 traps (0-7) succeed with 0-1us timing. These are no-op fast paths (like AGXDeviceUserClient type 7 traps). No useful operations.

## Scalar Value Sensitivity

Tested selectors 2, 5, 6, 10, 11, 17, 18, 255 with 8 different scalar values (0, 1, 2, 0xFF, 0x100, 0xFFFF, 0xFFFFFFFF, 0x4B455923/"KEY#"). No value-dependent behavior — all return uniform Unsupported or NotReady.

## Security Assessment

**Severity: LOW**

1. **No SMC key read/write from unprivileged** — sel 2 is init-gated
2. **No fan control possible** — requires entitlement
3. **No battery charge limit manipulation** — requires entitlement
4. **16 connection types open but functionally identical** — wasteful but not dangerous
5. **Sel 0/1 success is harmless** — returns empty data

**Comparison with historical CVEs:**
- CVE-2019-8781: SMC race condition in key validation — NOT reachable (sel 2 blocked)
- CVE-2020-9839: SMC type confusion — NOT reachable (sel 2 blocked)
- The init-gating on A18 Pro appears to be a newer security improvement vs older Macs

## Entitlement Requirement

To access SMC keys, a process needs `com.apple.private.applesmc.user-access` entitlement. Only a few system daemons have this:
- powerd (confirmed)
- thermalmonitord (likely)
- System Preferences/Settings (likely)

## Artifacts

- `artifacts/daemon-xpc-expansion/smc-selector-results.txt` — Full selector scan
- `artifacts/daemon-xpc-expansion/smc-key-results.txt` — SMC key format probe
- `tools/custom/xpc-probe/smc_selector_probe.m` — Selector scanner
- `tools/custom/xpc-probe/smc_key_probe.m` — SMC key format probe
