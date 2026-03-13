# AMFI Sel 16 Boot State Transition Analysis — MacBook Neo (A18 Pro)

**Date:** 2026-03-13
**Target:** MacBook Neo (Mac17,5), A18 Pro (t8140), macOS 26.3.2 Tahoe (25D2140)
**Method:** Sysctl observation, kernel symbol analysis, static analysis (NO active IOKit probing of AMFI)
**Depends on:** Phase 8.4 (amfi-userclient-struct-analysis.md), Phase 9.1 (amfi-flush-race-analysis.md)

## Summary

`security.codesigning.security_boot_mode_complete` sysctl confirms TXM boot state is directly observable. Currently `0` (incomplete). AMFI sel 16 (`completeSecurityBootMode`) is intended to set this to `1`, but triggers TXM panic (code 0x1A) because the boot state machine has progressed past the valid completion window. Sel 17 (`updateDeviceState`) succeeds and maps to `_update_csm_device_state` in the kernel. The AMFI interface table contains 7 security-critical function pointers for boot/mode state management.

## Key Discovery: Kernel Security Boot State Sysctl

```
security.codesigning.security_boot_mode_complete: 0
security.codesigning.monitor: 2                    (2 = TXM active)
security.codesigning.config: 0x74000000
security.codesigning.trustcaches.num_static: 2
security.codesigning.trustcaches.num_engineering: 0
security.codesigning.trustcaches.num_loadable: 2
```

**`security_boot_mode_complete = 0`** means the TXM boot security finalization was NEVER completed on this system. This is the boolean that sel 16 is intended to set. The fact that it's 0 is normal — this flag is set during the boot process by the system's own boot chain, not by userspace.

## AMFI Interface Table (Kernel Symbol Layout)

Seven contiguous function pointers in the kernel BSS segment form the AMFI security mode interface:

```
fffffe0007924774 S _developer_mode_state          → sel 12/14 context
fffffe0007924790 S _research_mode_state            → undocumented
fffffe00079247d4 S _extended_research_mode_state   → undocumented
fffffe0007924818 S _restricted_execution_mode_enable → undocumented
fffffe0007924858 S _restricted_execution_mode_state  → undocumented
fffffe0007924884 S _update_csm_device_state        → sel 17 target
fffffe00079248cc S _complete_security_boot_mode     → sel 16 target
fffffe0007924930 S _garbage_collect_provisioning_profiles → sel 13 target
```

These are DATA symbols (type `S`), meaning they're function pointers registered by the AMFI kext during initialization, used by the kernel to call back into AMFI for policy decisions.

## Sel 16 → `_complete_security_boot_mode` Analysis

### What It Should Do
1. Set `security.codesigning.security_boot_mode_complete` to 1
2. Finalize TXM boot security state machine
3. After completion, initiate developer mode daemons (from amfid's `initiateDeveloperModeDaemonsWithReply:`)
4. Load daemons from `/System/Library/DeveloperModeLaunchDaemons/` (directory does NOT exist on this system)

### Why It Panics
The TXM boot state machine has a valid completion window during the boot process. By the time a userspace process calls sel 16, the boot sequence has long completed. TXM's state machine has progressed beyond the point where a `completeSecurityBootMode` transition is valid, causing a TXM assertion (code 0x1A).

**The panic is a safety mechanism** — TXM correctly rejects a late/unexpected boot mode completion request. The bug is that AMFI.kext forwards the request to TXM without checking if the transition is valid from the kernel side first.

### Security Implication
If sel 16 succeeded WITHOUT panicking (e.g., called during the actual boot window or on a system where TXM state allows it):
- `security_boot_mode_complete` would become 1
- Developer mode daemons would launch (if the directory existed)
- The boot security state machine would be finalized prematurely or re-finalized
- This could affect subsequent trust cache operations

## Sel 17 → `_update_csm_device_state` Analysis

### What It Does
- Succeeds from unprivileged (confirmed in Phase 8.4)
- Maps to `_update_csm_device_state` kernel function pointer
- "CSM" = Code Signing Monitor (TXM's code signing subsystem)
- Triggers a device state refresh in the code signing monitor

### Observable Effects
No observable sysctl changes after sel 17 execution were documented (would require active probing to test, which is BLOCKED). The function likely updates internal TXM state that isn't exposed via sysctl.

## Current System Security State

```
SIP:                          enabled
Developer mode:               DISABLED (DevToolsSecurity -status)
developer_mode_status:        1 (sysctl — resolved as supported)
developer_mode_resolved:      1 (sysctl)
Boot mode complete:           0 (NOT finalized)
Lockdown mode:                0 (off)
Restricted execution mode:    present in kernel (symbol exists)
Research mode:                present in kernel (symbol exists)
Platform policy:              1 (enforced)
HSP (hardened sandbox):       1 (enforced)
Code signing kill:            1 (enforced)
Trust cache interface:        4
Static trust caches:          2
Loadable trust caches:        2
```

### Undocumented Security Modes (Kernel Symbols)

| Symbol | Offset | Notes |
|--------|--------|-------|
| `_research_mode_state` | 0x7924790 | No corresponding sysctl. May be for security research devices. |
| `_extended_research_mode_state` | 0x79247d4 | Extended research mode — possibly for deeper hardware access. |
| `_restricted_execution_mode_enable` | 0x7924818 | Enable flag for restricted execution. |
| `_restricted_execution_mode_state` | 0x7924858 | State flag. No sysctl exposed. |

These modes are NOT accessible via known AMFI selectors, but their existence in the interface table suggests AMFI has more security policy controls than the 18 UserClient selectors expose.

## Sel 16 + Sel 17 Combined: Could They Change Security Policy?

**Question:** Does calling sel 17 (updateDeviceState) change the TXM state enough that sel 16 (completeSecurityBootMode) would succeed instead of panicking?

**Answer:** Unknown — testing this would require calling sel 16, which panics the machine. This is BLOCKED per safety rules.

**Static analysis assessment:** Unlikely. The TXM boot state machine appears to be a one-way progression (INIT → ARMED → COMPLETE). `updateDeviceState` refreshes policy state, it doesn't rewind the state machine. The completion window is likely tied to the boot stage counter (`kern.exclaves_boot_stage = 100` = fully booted), not to device state.

## Relationship to Other AMFI Selectors

| Selector | Function | Status | Relationship to Boot State |
|----------|----------|--------|---------------------------|
| 4 | flushAllValidations | SUCCESS | Independent — just bumps generation counter |
| 10 | setPermissiveTCMode | BadArg | Would weaken trust cache — precondition may be boot-state-dependent |
| 11 | armSecurityBootMode | BadArg | MUST be called before sel 16 — "arms" the transition |
| 16 | completeSecurityBootMode | TXM PANIC | Completes the armed transition |
| 17 | updateDeviceState | SUCCESS | Refreshes CSM device state, separate from boot state machine |

**Sel 11 → 16 sequence:** The framework architecture suggests sel 11 (armSecurityBootMode) must be called first to arm the transition, then sel 16 completes it. Since sel 11 returns BadArg, the boot state machine was never armed from our perspective. Calling sel 16 without arming first may be what triggers the TXM assertion.

## Verdict

1. **Sel 16 is a legitimate TXM panic vector** — confirmed DoS from unprivileged
2. **Sel 17 has unknown security effects** — succeeds but no observable policy changes
3. **Boot mode completion is a boot-time operation** — not exploitable for privilege escalation from userspace
4. **AMFI has undocumented security modes** — research_mode, restricted_execution_mode exist in kernel but aren't exposed

The primary remaining question — whether sel 11 + 16 in the correct order during early boot could weaken security policy — cannot be answered without either TXM binary RE or controlled early-boot injection (both out of scope without SIP disable).

## Tools Used
- sysctl: Read security.codesigning.* and security.mac.amfi.* values
- nm: Kernel symbol analysis (`/System/Library/Kernels/kernel.release.t8140`)
- strings: amfid binary analysis for boot mode methods
- spctl/DevToolsSecurity/csrutil: Security state queries
- NO active IOKit probing per safety rules
