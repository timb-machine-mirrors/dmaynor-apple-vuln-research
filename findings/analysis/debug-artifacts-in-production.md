# Debug and Development Artifacts Shipping in Production macOS 26

**Date:** 2026-03-14
**Scope:** macOS 26.3.1 (25D2128) / 26.3.2 (25D2140) on Apple Silicon (A18 Pro + M5)
**Authors:** David Maynor

---

## Executive Summary

Systematic security research of macOS 26 on two Apple Silicon platforms identified **13 distinct debug/development artifacts** shipping in production builds across 7 components. These include test entitlements on kernel-adjacent drivers, development preference keys that disable security controls, debug frameworks in the secure enclave's production shared cache, and JTAG detection code in production binaries.

Three of the four vulnerabilities reported to Apple in this campaign were directly enabled by debug artifacts that should have been stripped before shipping.

## Why This Matters

Debug artifacts in production are a well-understood anti-pattern in secure development. They represent a failure in the build/release pipeline — specifically the step where debug flags, test entitlements, development preference keys, and diagnostic frameworks should be removed or disabled before signing a production build.

The risk is compounding: each debug artifact alone may seem low-severity, but together they create an attack surface that doesn't need to exist. When a researcher (or attacker) finds `allow-any-userclient-access=true` on a Bluetooth driver that also has `test-driver=true` and `jtag_detect_enable` in the binary, the message is clear — this component wasn't reviewed with production security in mind.

---

## Catalog of Debug Artifacts

### 1. AppleSunriseBluetooth DriverKit Extension (MediaTek MT7932)

**Impact: CRITICAL — directly caused 3 kernel panics**

| Artifact | Type | Risk |
|----------|------|------|
| `allow-any-userclient-access=true` | Entitlement | Skips all IOKit client entitlement checks. Any process can open UserClients. |
| `test-driver=true` | Entitlement | DriverKit runtime may relax validation. Present in production DEXT. |
| `jtag_detect_enable` | Exported function | JTAG hardware debug detection code compiled into production binary. |
| `PE_i_can_has_debugger` | Function call | Checks if system is in debug boot mode. Present in production code path. |
| DEV + MFG firmware blobs | Firmware files | Development and manufacturing test firmware shipped alongside release firmware. |
| TLSF custom allocator | Code | Two-Level Segregated Fit heap allocator for firmware DMA — debug/performance tool, potential heap corruption target. |

**Context:** The WiFi DEXT on the same MT7932 chip (`AppleSunriseWLAN`) also has `allow-any-userclient-access=true` but mitigates it with the `IOUserNetworkWLAN` kernel-gated matching class. The Bluetooth team did not apply the same mitigation, suggesting independent development paths with inconsistent security review.

### 2. Apple Intelligence (intelligenceflowd)

**Impact: HIGH — enables bypass of all tool safety controls**

| Artifact | Type | Risk |
|----------|------|------|
| `disableToolBoxAllowList` | Preference key | Disables tool allowlist, exposing all 930 tools (vs ~390 default). Writable by any unprivileged process. |
| `shouldDisableSearchPlusActConfirmation` | Preference key | Disables user confirmation dialogs for tool execution. |
| `bypassTranscriptWriteRedaction` | Preference key | Disables PII redaction in Apple Intelligence transcripts. |
| `inputValidation` | Preference key | Disables input validation. Defaults to true, writable to false. |

**Context:** These are clearly development convenience keys — names like "disable" and "bypass" indicate they exist to skip safety checks during development. The intelligenceflowd sandbox profile allows `user-preference-read`, so the daemon will read values written by any process in the same user session. No integrity checking is performed on preference values.

### 3. ExclaveOS (Secure Enclave Operating System)

**Impact: HIGH — debug framework in the most privileged execution environment**

| Artifact | Type | Risk |
|----------|------|------|
| `DebugExfiltration.framework` | Framework | Full framework for exfiltrating data from ExclaveOS, embedded in the 96MB production shared cache. Provides Tightbeam IPC service. |

**Context:** ExclaveOS runs at GL1 privilege level — above the kernel but below SPTM/TXM. It processes sensor data, ML inference, and audio in hardware-isolated domains. A debug data exfiltration framework has no place in this environment in production. If a conclave-host daemon (9 exist, one runs unsandboxed as root) is compromised, this framework provides a ready-made data extraction mechanism.

### 4. Apple Centauri (WiFi/BT Silicon)

**Impact: LOW — diagnostic framework, no direct exploit path**

| Artifact | Type | Risk |
|----------|------|------|
| `CentauriDiagnostic.framework` | Framework | Diagnostic framework for Centauri N1 wireless chip ships in production. Contains diagnostic interfaces not needed for normal operation. |

**Context:** Unlike the MediaTek Sunrise driver, Centauri's main DEXT binaries are properly secured (no `allow-any-userclient-access`, has `app-sandbox`). The diagnostic framework is present but not directly reachable from unprivileged. Low immediate risk but unnecessary attack surface.

### 5. ANECompilerService

**Impact: LOW — indicator of reduced code review**

| Artifact | Type | Risk |
|----------|------|------|
| Typo entitlement: `decypt` (should be `decrypt`) | Entitlement | Misspelled entitlement key suggests the ANE compiler service received less thorough review. Not directly exploitable. |

**Context:** The typo is in a boot-arg entitlement bypass check (`gated on isInternalBuild=No`). The bypass doesn't work on production builds, but the typo's presence suggests the entitlement was copy-pasted without review.

### 6. AMFI UserClient

**Impact: CRITICAL — directly caused TXM kernel panics**

| Artifact | Type | Risk |
|----------|------|------|
| Selectors 4 (flushAllValidations) and 16 (completeSecurityBootMode) accessible without entitlements | Design | Boot state management and cache flush operations reachable from any unprivileged process. |

**Context:** While not a "debug artifact" in the traditional sense, these selectors are administrative operations that should require elevated privileges. Selector 16 directly interfaces with TXM and causes a kernel panic. The lack of entitlement gating on security-critical AMFI selectors follows the same pattern as the other debug artifacts — insufficient access control on interfaces intended for system use.

### 7. Security Daemons

**Impact: LOW — informational**

| Artifact | Type | Risk |
|----------|------|------|
| `securityd` leaks 35+ internal function names in error messages | Debug logging | Error responses to unauthorized operations include function names like `_SecItemCopyMatching_block_invoke` — useful for reverse engineering but not directly exploitable. |

---

## Pattern Analysis

### Common Root Causes

1. **No automated entitlement stripping in build pipeline.** `test-driver` and `allow-any-userclient-access` should be flagged and removed by automated build checks before code signing.

2. **NSUserDefaults used for security-critical configuration.** Preference keys are trivially writable by any process. Security controls should use signed configuration files, entitlement-gated APIs, or kernel-side validation.

3. **Debug frameworks not conditionally compiled.** `DebugExfiltration.framework` and `CentauriDiagnostic.framework` are present in production shared caches. They should be `#ifdef DEBUG` or excluded from release builds entirely.

4. **Inconsistent security review across teams.** The WiFi and Bluetooth DEXTs on the same chip have dramatically different security postures, suggesting independent teams with different security review standards.

### Comparison: What Good Looks Like

The **Apple Centauri Bluetooth DEXT** (AppleCentauriBeta) on the M5 Air demonstrates the correct approach:

| Property | MediaTek Sunrise BT (BAD) | Apple Centauri BT (GOOD) |
|----------|--------------------------|--------------------------|
| allow-any-userclient-access | YES | NO |
| test-driver | YES | NO |
| app-sandbox | NO | YES |
| JTAG detection code | Present | Not present |
| Debug firmware blobs | Shipped | Not shipped |
| Kernel panics found | 3 | 0 |

---

## Auditing Methodology

For anyone auditing Apple (or similar) platforms for debug artifacts, here's what worked:

### Entitlement Audit
```bash
# Extract entitlements from all DEXT/kext binaries
codesign -d --entitlements :- /path/to/dext 2>/dev/null | plutil -p -

# Look for danger flags
grep -r "allow-any-userclient-access\|test-driver\|get-task-allow" /System/Library/DriverExtensions/
```

### Preference Key Discovery
```bash
# Find @Preference property wrappers in Swift binaries
nm -m /path/to/daemon | swift demangle | grep -i "preference\|default\|disable\|bypass\|debug"

# Check sandbox profiles for user-preference-read
grep "user-preference-read" /System/Library/Sandbox/Profiles/*.sb
```

### Debug Framework Detection
```bash
# List frameworks in shared caches
dyld_shared_cache_util -list /System/Volumes/Preboot/.../dyld_shared_cache_arm64e | grep -i "debug\|diagnostic\|test\|exfiltrat"
```

### Symbol Audit
```bash
# Find debug-related exports
nm -gU /path/to/binary | grep -i "jtag\|debug\|test\|PE_i_can_has"
```

### IOKit Access Audit
```bash
# Test which services open without entitlements
for class in $(ioreg -l | grep -o '"IOClass" = "[^"]*"' | sort -u | sed 's/.*= "//;s/"//'); do
    # Build minimal IOServiceOpen test per class
done
```

---

## Recommendations

1. **Add automated entitlement scanning to CI/CD.** Flag `test-driver`, `allow-any-userclient-access`, and `get-task-allow` in release builds. Require explicit sign-off for any debug entitlement in production.

2. **Replace NSUserDefaults for security controls.** Use `ManagedConfiguration`, signed plists, or entitlement-gated XPC for any setting that affects security posture.

3. **Conditional compilation for debug frameworks.** `DebugExfiltration.framework` should not exist in production ExclaveOS shared cache.

4. **Cross-team security review for shared hardware.** When WiFi and BT share a chip, the security posture should be consistent. One team's mitigation (IOUserNetworkWLAN) should be replicated across all interfaces.

5. **Periodic audit of IOKit UserClient access.** Automated scanning of which services are reachable without entitlements should be part of the release process.

---

## Appendix: Full Artifact List

| # | Component | Artifact | Type | Severity |
|---|-----------|----------|------|----------|
| 1 | AppleSunriseBluetooth | allow-any-userclient-access | Entitlement | CRITICAL |
| 2 | AppleSunriseBluetooth | test-driver | Entitlement | HIGH |
| 3 | AppleSunriseBluetooth | jtag_detect_enable | Function | MEDIUM |
| 4 | AppleSunriseBluetooth | PE_i_can_has_debugger | Function call | MEDIUM |
| 5 | AppleSunriseBluetooth | DEV/MFG firmware | Files | LOW |
| 6 | AppleSunriseBluetooth | TLSF allocator | Code | LOW |
| 7 | intelligenceflowd | disableToolBoxAllowList | Pref key | HIGH |
| 8 | intelligenceflowd | shouldDisableSearchPlusActConfirmation | Pref key | HIGH |
| 9 | intelligenceflowd | bypassTranscriptWriteRedaction | Pref key | MEDIUM |
| 10 | intelligenceflowd | inputValidation | Pref key | MEDIUM |
| 11 | ExclaveOS | DebugExfiltration.framework | Framework | HIGH |
| 12 | Centauri | CentauriDiagnostic.framework | Framework | LOW |
| 13 | ANECompilerService | Typo entitlement (decypt) | Entitlement | LOW |
