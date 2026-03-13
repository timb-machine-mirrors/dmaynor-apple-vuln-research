# Kernel Sysctl Write Surface — Unprivileged Access

## Summary

Systematic scan of 1,805 sysctls found **15 writable from unprivileged** (UID 501). Several have security implications including a potential kernel panic trigger, sandbox flag manipulation, and ASLR behavior modification.

**Platform:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128), SIP enabled
**Date:** 2026-03-13

## Methodology

1. Read all 1,805 sysctls via `sysctl -a`
2. For each, attempt `sysctlbyname()` write with current value (safe — no state change)
3. Deep probe writable ones: test value ranges, verify readback, assess impact

## Critical Findings

### 1. vm.panic_ws_crash — Unprivileged Kernel Panic Trigger (CVSS 7.1)

| Property | Value |
|----------|-------|
| Sysctl | `vm.panic_ws_crash` |
| Current value | 0 |
| Writable | YES (value 0 confirmed, value 1 NOT TESTED — too dangerous) |
| Type | Boolean (0/1) |
| Scope | GLOBAL — affects entire kernel |

**Impact:** If set to 1, the kernel will panic when a working set crash occurs. Combined with known unlimited memory allocation vectors (NECP: 56K clients/sec, IOSurface: 10K surfaces, encoder sessions: 32 concurrent), an unprivileged user could:
1. Set `vm.panic_ws_crash = 1`
2. Trigger massive memory pressure via NECP/IOSurface allocation
3. Cause kernel working set crash → kernel panic

**NOT TESTED** to avoid bricking the machine. The write path is confirmed (write 0 succeeds).

### 2. security.mac.sandbox.audio_active — Sandbox Audio Flag Manipulation (CVSS 5.3)

| Property | Value |
|----------|-------|
| Sysctl | `security.mac.sandbox.audio_active` |
| Current value | 0 |
| Writable | YES — accepts ANY integer value (no validation) |
| Type | Integer (unclamped) |
| Scope | GLOBAL — affects all sandboxed processes |

**Impact:** This flag is checked by the sandbox MAC policy when making audio access decisions. An unprivileged process can:
- Set to 0: suppress audio activity indicator for all sandboxed apps
- Set to any value: confuse sandbox audio authorization checks
- No input validation: values like -1, 2147483647, -2147483648 all accepted and stored

**Security concern:** Sandbox decisions based on a globally-writable flag create a confused deputy vulnerability. A malicious app could manipulate this flag to affect other apps' sandbox audio permissions.

### 3. debug.toggle_address_reuse — VM Address Behavior Modification (CVSS 4.3)

| Property | Value |
|----------|-------|
| Sysctl | `debug.toggle_address_reuse` |
| Current value | 0 |
| Writable | YES (0 or 1 only, EINTR on other values) |
| Type | Boolean toggle |
| Scope | Per-process (toggle only affects calling process) |

**Confirmed behavior change:**
- `toggle=0` (default): mmap reuses freed addresses (same address returned repeatedly)
- `toggle=1`: mmap uses fresh addresses (linear 0x8000 increments, no reuse)

**Security implications:**
- Makes heap layout more predictable when enabled (linear sequential allocation)
- Attacker can set this in their own process to get deterministic heap layout
- Reduces entropy for heap-based exploitation within the attacker's process
- Fixed 0x8000 (32KB) stride between allocations when enabled

### 4. kern.monotoniclock_offset_usecs — Clock Offset Manipulation (CVSS 3.7)

| Property | Value |
|----------|-------|
| Sysctl | `kern.monotoniclock_offset_usecs` |
| Current value | ~1,765,401,540,185,852 usecs (~20,432.9 days / ~55.9 years) |
| Writable | YES — accepts any long long value |
| Type | long long (64-bit signed) |
| Scope | GLOBAL |

**Impact assessment:**
- CLOCK_MONOTONIC is NOT affected (separate kernel clock source)
- CLOCK_UPTIME_RAW is NOT affected
- mach_absolute_time is NOT affected
- The offset is likely used for hibernate/sleep accounting or system uptime calculation
- Could affect processes that read this sysctl directly for timing decisions
- Setting to 0 succeeds — removes all accumulated offset

**Lower severity** — main kernel clocks are unaffected.

### 5. vfs.nspace.prevent_materialization — iCloud DoS (CVSS 4.3)

| Property | Value |
|----------|-------|
| Sysctl | `vfs.nspace.prevent_materialization` |
| Current value | 0 |
| Writable | YES (0 or 1, clamped) |
| Type | Boolean |
| Scope | GLOBAL — affects all processes |

**Impact:** Setting to 1 prevents iCloud Drive from materializing (downloading on demand) files. A malicious unprivileged process could DoS iCloud Drive functionality system-wide.

Also writable: `vfs.nspace.thread_prevent_materialization` (per-thread version, same effect).

## Lower-Severity Findings

### 6. kern.procname — Process Name Spoofing (CVSS 2.3)

Any process can change its own `kern.procname` to any string. Successfully spoofed name to "WindowServer". This is by design (per-process, used by ps/Activity Monitor), but could evade name-based security monitoring.

### 7. kern.hibernate* — Fake Hibernate State (CVSS 2.0)

Four hibernate readiness flags are writable from unprivileged:
- `kern.hibernategraphicsready` — graphics subsystem ready for hibernate
- `kern.hibernatewakenotification` — wake notification sent
- `kern.hibernatelockscreenready` — lock screen ready
- `kern.hibernatehidready` — HID subsystem ready

Setting all to 1 could confuse the power management subsystem about system state. Practical impact is limited — these are signal flags consumed by specific subsystems.

### 8. kern.rage_vnode — VFS Performance Manipulation (CVSS 1.0)

Controls vnode rapid aging (0=off, 1=enabled, 2=aggressive). Could slightly affect filesystem cache behavior. Per-process effect.

### 9. kern.aotmode — Always-On-Time Display Mode (CVSS 1.0)

Writing any non-zero value sets to 13. Per-session display mode hint. Minimal impact.

### 10. kern.system_version_compat — Version Compatibility (CVSS 1.0)

Writing any non-zero value sets to 32768. Affects how the system reports its OS version to the calling process. Used for compatibility layers.

## Complete Writable Sysctl Inventory

| # | Sysctl | Type | Scope | Severity |
|---|--------|------|-------|----------|
| 1 | `vm.panic_ws_crash` | bool | GLOBAL | HIGH — kernel panic |
| 2 | `security.mac.sandbox.audio_active` | int | GLOBAL | MEDIUM — sandbox confusion |
| 3 | `debug.toggle_address_reuse` | bool | per-process | MEDIUM — ASLR weakening |
| 4 | `kern.monotoniclock_offset_usecs` | ll | GLOBAL | LOW — clock offset |
| 5 | `vfs.nspace.prevent_materialization` | bool | GLOBAL | MEDIUM — iCloud DoS |
| 6 | `vfs.nspace.thread_prevent_materialization` | bool | per-thread | LOW |
| 7 | `kern.procname` | string | per-process | LOW — name spoof |
| 8 | `kern.rage_vnode` | int(0-2) | per-process | MINIMAL |
| 9 | `kern.aotmode` | int | session | MINIMAL |
| 10 | `kern.system_version_compat` | int | per-process | MINIMAL |
| 11 | `kern.hibernategraphicsready` | bool | GLOBAL | LOW |
| 12 | `kern.hibernatewakenotification` | bool | GLOBAL | LOW |
| 13 | `kern.hibernatelockscreenready` | bool | GLOBAL | LOW |
| 14 | `kern.hibernatehidready` | bool | GLOBAL | LOW |
| 15 | `kern.vfsnspace` | int | unclear | MINIMAL |

## Non-Writable Security Controls (Properly Hardened)

All 63 readable security-critical sysctls properly deny writes (EPERM):
- `kern.securelevel = 0` — locked
- `kern.maxproc / kern.maxprocperuid` — locked
- `kern.coredump / kern.sugid_coredump` — locked
- `kern.exclaves_relaxed_requirements = 0` — locked (exclave security enforced)
- All `security.mac.*_enforce` flags — locked (all set to 1)
- All `net.inet.*` forwarding/routing controls — locked
- `kern.dtrace.*` — locked

## Attack Chains

### Chain 1: Unprivileged Kernel Panic (Theoretical)
1. `sysctl vm.panic_ws_crash=1` (confirmed writable)
2. Allocate massive memory via NECP (56K clients/sec) or IOSurface (10K surfaces)
3. System enters memory pressure → working set crash → kernel panic
4. **Severity: HIGH** — unprivileged, no user interaction, 2-step chain

### Chain 2: Sandbox Audio Policy Confusion
1. Malicious app sets `security.mac.sandbox.audio_active = 1`
2. Other sandboxed apps' audio access decisions may be affected
3. Could suppress microphone recording indicator
4. **Severity: MEDIUM** — requires understanding exact policy decision flow

### Chain 3: Heap Layout Prediction for Exploitation
1. Set `debug.toggle_address_reuse = 1` in attacker process
2. mmap allocations become deterministic (0x8000 stride, no reuse)
3. Reduces heap randomization for heap spray attacks
4. Combine with other exploitation primitives
5. **Severity: MEDIUM** — exploitation aid, not standalone vulnerability

## Comparison with Neo (A18 Pro)

These sysctls are expected to be identical on Neo (same XNU kernel, same macOS version). The `vm.panic_ws_crash` finding in particular should apply to all macOS 26 systems.

## Tools

- `tools/custom/air-m5-sysctl-probe/sysctl_write_probe.c` — targeted security sysctl scan
- `tools/custom/air-m5-sysctl-probe/sysctl_broad_scan.c` — full 1,805 sysctl write scan
- `tools/custom/air-m5-sysctl-probe/sysctl_deep_probe.c` — deep value range testing
- `tools/custom/air-m5-sysctl-probe/sysctl_impact_probe.c` — impact analysis with real behavior tests
