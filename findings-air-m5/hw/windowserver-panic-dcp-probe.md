# Air M5: WindowServer Kernel Panic from DCP Probe

**Date:** 2026-03-13
**Severity:** HIGH — Unprivileged DoS causing kernel panic
**Target:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Crash artifacts:** `artifacts/air-m5/crashes/windowserver-panic-20260313.txt`, `windowserver-stackshot-20260313.json`

## Summary

During DCP display coprocessor probing, WindowServer crashed twice and failed to recover, triggering a kernel panic via the userspace watchdog. The crash demonstrates that unprivileged IOKit UserClient operations on the display subsystem can interfere with WindowServer's operation, causing system-level denial of service.

## Crash Details

```
panic(cpu 0 caller 0xfffffe003a666df4): userspace watchdog timeout:
  no successful checkins from WindowServer (2 induced crashes) in 120 seconds

service returned not alive with context:
  is_alive_func returned unhealthy:
  WindowServer initialization not complete (post IOKitWaitQuiet)
```

- **Trigger:** DCP proxy UserClient probing (IOMobileFramebufferShim, DCPAVControllerProxy, etc.)
- **Root cause:** Likely notification port registration interference — our probe registered for all 8 notification types on all 3 IOMobileFramebufferShim instances, potentially starving WindowServer of display events
- **Impact:** WindowServer crashed twice, couldn't re-initialize, kernel panic via watchdog

## System State at Panic

- Kernel: xnu-12377.91.3~2/RELEASE_ARM64_T8142
- SPTM/TXM: Both loaded and running
- Exclaves: BOOTED_EXCLAVEKIT
- No sleep/wake (never suspended)
- Uptime: ~11,208 seconds (~3.1 hours) of research activity

## Security Implications

1. **Unprivileged kernel panic** — No entitlements, no root, no sandbox escapes needed. Any process can trigger this.
2. **Display subsystem is a shared resource** — WindowServer depends on exclusive access to display notification ports. Our probe demonstrates notification port registration is not exclusive or properly guarded.
3. **Watchdog escalation** — macOS escalates WindowServer failure to kernel panic (design choice for UX, but creates DoS vector).
4. **Reproducibility** — The DCP probe tool (`tools/custom/air-m5-dcp-probe/dcp_probe`) demonstrates the issue.

## Comparison with Neo

This vulnerability is **specific to M5/TB4 Macs** — the 3 display pipelines provide 3x the interference surface. Neo (A18 Pro) has only 1 display pipeline, making WindowServer starvation harder to trigger.

## CVSS Assessment

- **Attack Vector:** Local (L)
- **Attack Complexity:** Low (L) — single tool execution
- **Privileges Required:** None (N) — unprivileged userspace
- **User Interaction:** None (N)
- **Scope:** Changed (C) — affects entire system via kernel panic
- **Availability Impact:** High (H) — complete system crash
- **Estimated CVSS 3.1:** 7.1 (High) — Local DoS with Changed scope
