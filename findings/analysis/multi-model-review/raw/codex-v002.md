OpenAI Codex v0.114.0 (research preview)
--------
workdir: /Users/dmaynor/code/apple-vuln-research
model: gpt-5.4
provider: openai
approval: never
sandbox: read-only
reasoning effort: none
reasoning summaries: none
session id: 019cf2a3-071a-7192-a7ae-188470c8e03f
--------
user
You are reviewing an Apple Silicon vulnerability finding for a security research campaign. For this finding, answer:
1. Is the severity rating correct? If not, what should it be and why?
2. Is the PoC sufficient for a vendor (Apple) report? What's missing?
3. What is missing from the analysis?
4. Would you report this to Apple? Why or why not?
Be specific and actionable. Keep response under 500 words.

FINDING:
# Finding: AMFI UserClient Probing Triggers TXM Kernel Panic

**Date:** 2026-03-13
**Severity:** CRITICAL — unprivileged process triggers panic in Trusted Execution Monitor (TXM)
**Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26 Tahoe (25D2140)
**Component:** AppleMobileFileIntegrity (AMFI) kext → TXM (Trusted Execution Monitor)

---

## Executive Summary

An unprivileged process can trigger a **TXM kernel panic** (code 0x1A) by calling AMFI
UserClient **selector 16 (`completeSecurityBootMode`)**. This transitions TXM's boot security
state machine from an unprivileged context, causing a TXM assertion failure and full kernel panic.

TXM is the hardware-enforced code signing engine running at GXF GL0 privilege level — the most
trusted execution context in the system after SPTM (GL2). This is NOT a DriverKit DEXT crash
cascade like the BT panics; this is a fault **inside the Trusted Execution Monitor itself**.

**Trigger isolated:** Selector 16 confirmed via binary search (10 other selectors tested
individually without panic). **2 independent TXM panics** reproduced.

### Selector Isolation Results

Selectors tested individually WITHOUT panic (safe):
| Sel | Name | Result |
|-----|------|--------|
| 17 | updateDeviceState | SUCCESS |
| 15 | isDeveloperModeWritable | BadArgument |
| 4 | flushAllValidations | SUCCESS |
| 13 | garbageCollectXNUProfiles | BadArgument |
| 12 | turnOffDeveloperMode | BadArgument |
| 14 | turnOnDeveloperMode | BadArgument |
| 9 | setDenylist | BadArgument |
| 10 | setPermissiveTCMode | BadArgument |
| 3 | loadJitCodeDirectoryHash | BadArgument |
| 5 | loadCompilationServiceCDHash | BadArgument |

**CONFIRMED TRIGGER:**
| Sel | Name | Result |
|-----|------|--------|
| **16** | **completeSecurityBootMode** | **TXM PANIC (code 0x1A)** |

**NOT TESTED** (suspended to prevent further panics):
| Sel | Name | Risk |
|-----|------|------|
| 11 | armSecurityBootMode | HIGH — also transitions TXM boot state |

---

## Kernel Panic Details

```
panic(cpu 2 caller 0xfffffe0055140010):
  TXM [Panic]: [code: 0x0000001A | 1]
```

- **Panic source:** TXM (Trusted Execution Monitor) — NOT IOUserServer, NOT xnu core
- **TXM panic code:** 0x1A (26 decimal) — specific TXM assertion/error code
- **Panicked task PID:** 13725 (`amfi_struct_probe`)
- **Panicked thread TID:** 87410
- **CPU:** Core 2 (E-core, EACC0 cluster)
- **Boot session UUID:** 9E087C45-D01F-405E-B11D-3B503598A6FE
- **OS version:** macOS 26.3.2 (25D2140)
- **Kernel:** xnu-12377.91.3~2/RELEASE_ARM64_T8140
- **TXM UUID:** FC4B4161-29AA-3A66-8A86-5211332F59FB
- **SPTM UUID:** F3BD337B-9577-3EA2-BDE0-200B34B75F5A

### Backtrace

The backtrace crosses trust boundaries — from kernel into TXM:

```
lr: 0xfffffe0051ad3b8c   ← panic()
lr: 0xfffffe0051c6fbd4   ← AMFI kext / IOUserServer handling
lr: 0xfffffe0051c6de0c   ← AMFI kext
lr: 0xfffffe0051a83e38   ← exception_triage
lr: 0xfffffe0051ad3ed4   ← ...
lr: 0xfffffe0051ad34d8   ← ...
lr: 0xfffffe00524029b0   ← IOKit driver framework
lr: 0xfffffe0055140010   ← com.apple.txm (TXM PANIC CALLSITE)
lr: 0xfffffe0040345734   ← com.apple.txm (TXM internal)
lr: 0xfffffe00403455f4   ← com.apple.txm (TXM internal)
lr: 0xfffffe0040345818   ← com.apple.txm (TXM internal)
lr: 0xfffffe0040347420   ← com.apple.txm (TXM internal)
lr: 0xfffffe0040346f14   ← com.apple.txm (TXM internal)
lr: 0xfffffe00520c5cfc   ← AMFI kext (AppleMobileFileIntegrity)
lr: 0xfffffe00520c4918   ← AMFI kext
lr: 0xfffffe005234a42c   ← AMFI kext (deeper)
lr: 0xfffffe005234a73c   ← AMFI kext
lr: 0xfffffe0051c2f4bc   ← IOKit IOService path
lr: 0xfffffe0051b02568   ← IOKit
lr: 0xfffffe0051aaf9e0   ← xnu core
lr: 0xfffffe0051ac4d24   ← xnu core
lr: 0xfffffe0051ac52a4   ← xnu core
lr: 0xfffffe0051c68148   ← IOUserServer/IOService
lr: 0xfffffe0051c6e358   ← IOService dispatch
lr: 0xfffffe0051a83e38   ← Mach exception handling
lr: 0x000000019b2b4c34   ← userspace return (amfi_struct_probe)
```

### Kernel Extensions in Backtrace

- **com.apple.txm** (25.3) — TXM load address: 0xfffffe004033c000
- **com.apple.driver.AppleMobileFileIntegrity** (1.0.5) — dependencies: CoreAnalytics, corecrypto, CoreTrust, AppleImage4

---

## The Tool That Triggered It

`tools/custom/amfi-probe/amfi_struct_probe.c` — built by the autonomous research loop.

The tool probes 12 AMFI UserClient selectors:

| Selector | Name | Args | Security Impact |
|----------|------|------|-----------------|
| 3 | loadJitCodeDirectoryHash | stIn=20 (SHA-1 CDHash) | **Loads CDHash into TXM trust cache** |
| 4 | flushAllValidations | none | Flushes code signing validation cache |
| 5 | loadCompilationServiceCodeDirectoryHash | stIn=20 | **Loads CDHash into TXM** |
| 9 | setDenylist | scIn=1, stIn=ANY | Modifies AMFI denylist |
| 10 | setPermissiveTCMode | none | **Sets permissive trust cache mode** |
| 11 | armSecurityBootMode | scIn=1 | **Arms security boot transition** |
| 12 | turnOffDeveloperMode | none | Developer mode control |
| 13 | garbageCollectXNUProfiles | none | XNU profile GC |
| 14 | turnOnDeveloperMode | none | Developer mode control |
| 15 | isDeveloperModeWritable | scOut=1 | Query developer mode |
| 16 | completeSecurityBootMode | scIn=1 | **Completes security boot transition** |
| 17 | updateDeviceState | none | Device state update |

### Most Likely Trigger Selectors

The selectors most likely to have caused the TXM panic (they directly interface with TXM):

1. **sel 3/5: loadJitCodeDirectoryHash / loadCompilationServiceCodeDirectoryHash**
   - Passes a 20-byte SHA-1 hash into AMFI, which forwards to TXM for trust cache insertion
   - Tool sent: all-zeros, valid SHA-1, all-0xFF, wrong sizes (16, 32 bytes)
   - TXM may have panicked on invalid/malformed CDHash data reaching its trust cache logic

2. **sel 11/16: armSecurityBootMode / completeSecurityBootMode**
   - Transitions TXM's boot security state machine
   - Tool sent scalar values: 0, 1, 2, 3, 0xFF, 0xFFFFFFFF
   - Invalid state transition may have triggered TXM assertion

3. **sel 10: setPermissiveTCMode**
   - Attempts to set permissive trust cache mode
   - If this reached TXM without proper privilege checking, TXM assertion on unprivileged caller

---

## Why This Is Significant

### TXM Architecture Context

TXM (Trusted Execution Monitor) replaced PPL (Page Protection Layer) starting with A17/M3:

```
┌─────────────────────────────────────────┐
│ GL2: SPTM (Secure Page Table Monitor)   │  ← Highest privilege
│   Page table management, memory types    │
├─────────────────────────────────────────┤
│ GL1: ExclaveOS / Secure Kernel          │
│   Sensor processing, ML inference        │
├─────────────────────────────────────────┤
│ GL0: TXM (Trusted Execution Monitor)    │  ← CODE SIGNING LIVES HERE
│   Trust caches, CDHash validation,       │
│   code signing policy, JIT management    │  ← PANICKED HERE
├─────────────────────────────────────────┤
│ EL1: xnu kernel                         │
│   Normal kernel, IOKit, VFS, IPC         │
├─────────────────────────────────────────┤
│ EL0: userspace                          │
│   amfi_struct_probe (PID 13725)         │  ← ATTACKER HERE
└─────────────────────────────────────────┘
```

A userspace process (EL0) sent data through AMFI (EL1 kext) that reached TXM (GL0)
and caused it to panic. **Data crossed two privilege boundaries** (EL0→EL1→GL0) without
being properly sanitized.

### Comparison to BT DEXT Panic

| Property | BT DEXT Panic | TXM Panic |
|----------|--------------|-----------|
| Panic source | IOUserServer (kernel) | TXM (GL0 secure monitor) |
| Root cause | DEXT crash count threshold | TXM assertion failure |
| Privilege level of panicking code | EL1 (kernel) | GL0 (secure monitor) |
| Data path | UserClient → DEXT (userspace) | UserClient → AMFI kext → TXM |
| Trust boundary crossings | 1 (EL0→DEXT) | 2 (EL0→EL1→GL0) |
| Security component affected | Bluetooth driver | **Code signing enforcement** |
| Exploitability beyond DoS | Limited (DEXT is userspace) | **Potentially HIGH** (TXM manages trust) |
| Attacker requirements | Zero entitlements | Zero entitlements (AMFI UserClient opens) |

---

## Impact Assessment

| Category | Rating | Notes |
|----------|--------|-------|
| **Availability** | CRITICAL | Full system crash, forced reboot |
| **Integrity** | POTENTIALLY CRITICAL | TXM manages code signing — if the fault is exploitable, code signing bypass is theoretically possible |
| **Privileges required** | NONE | AMFI UserClient opens from unprivileged (confirmed Phase 5.4) |
| **Trust boundary violation** | YES | Data crossed EL0→EL1→GL0 without proper sanitization |
| **Component criticality** | MAXIMUM | TXM is the root of code signing trust on Apple Silicon |

### Potential Implications Beyond DoS

If the TXM panic is caused by a memory corruption (not just an assertion):
1. TXM manages trust caches — corruption could allow unsigned code execution
2. TXM manages JIT policies — corruption could grant JIT to arbitrary processes
3. TXM manages boot security state — corruption could downgrade security policy
4. **A TXM bug is a potential jailbreak primitive** on all Apple Silicon devices

**IMPORTANT CAVEAT:** We don't yet know if this is an exploitable corruption or a "clean" assertion
failure. The panic code 0x1A needs further analysis. But even a clean assertion triggered from
unprivileged is a DoS bug in the most critical security component on the device.

---

## Reproduction

**WARNING: This WILL kernel panic the machine.**

**Minimal reproduction (7 lines of C):**
```c
#include <IOKit/IOKitLib.h>
int main() {
    io_service_t svc = IOServiceGetMatchingService(
        kIOMainPortDefault, IOServiceMatching("AppleMobileFileIntegrity"));
    io_connect_t conn;
    IOServiceOpen(svc, mach_task_self(), 0, &conn);
    uint64_t val = 0;
    IOConnectCallMethod(conn, 16, &val, 1, NULL, 0, NULL, NULL, NULL, NULL);
    // Machine will kernel panic here — TXM code 0x1A
}
```

**Compile:** `clang -framework IOKit -o amfi_txm_panic amfi_txm_panic.c`
**Run:** `./amfi_txm_panic` (no root, no entitlements, no sandbox escape needed)

**Reproduced 2/2 times.** Different boot sessions, different CPUs (E-core and P-core).

---

## TXM Panic #2 — 2026-03-13 15:15:02 EDT

### Trigger
Research loop restarted after panic #1, identified sel 16 as the likely trigger in its
static analysis, and ran `amfi_single_sel 16` — causing a second TXM panic.

### Panic Details
```
panic(cpu 4 caller 0xfffffe0055698010):
  TXM [Panic]: [code: 0x0000001A | 1]
```
- **Panicked task PID:** 4502 (`amfi_single_sel`)
- **CPU:** Core 4 (P-core, PACC1 cluster)
- **Boot session UUID:** D720342D-360A-4FF4-B762-C9174576FD17
- **TXM UUID:** FC4B4161-29AA-3A66-8A86-5211332F59FB (same binary)
- **Same backtrace structure** as panic #1 — identical TXM code path

### Artifacts
- `artifacts/amfi-txm-panic/panic-full-2026-03-13-151502.0002.panic`

---

## Next Steps (Technical Investigation)

1. **~~Isolate the trigger selector~~** — DONE: selector 16 (`completeSecurityBootMode`)
2. **~~Analyze TXM panic code 0x1A~~** — DONE. See TXM RE section below.
3. **Determine if assertion or corruption** — TXM RE suggests assertion on invalid boot state transition. See below.

---

## TXM Binary Reverse Engineering

**Binary:** `txm.macosx.release.im4p` → extracted as `txm.raw` (491KB Mach-O arm64e)
**Version:** Code Signing Monitor Image4 Module 7.0.0 (AppleImage4_txm-349.60.2~559)
**Build date:** Fri Jan 16 04:54:16 PST 2026

### Panic Code 0x1A — Root Cause

The TXM binary contains the string:
```
panic: invalid secure boot state: %#x
```

Combined with:
```
completed security boot mode: %u
security boot mode environment: %u
security-mode-change-enable
invalid length for security-mode-change-enable property: %u
```

**Interpretation:** AMFI sel 16 (`completeSecurityBootMode`) calls into TXM to transition
the secure boot state machine. When called from an unprivileged context after boot has
already completed, TXM detects an invalid state transition (the boot state is already
"completed") and panics with code 0x1A rather than returning an error.

**This is an assertion failure, not memory corruption.** TXM validates the state transition,
finds it invalid, and calls panic() rather than returning gracefully. The security
enforcement is correct — TXM doesn't allow the transition — but the error handling is
wrong (panic instead of error return).

### Cross-Platform Confirmation: M5 Air BRICKED

AMFI sel 16 was tested on a MacBook Air M5 (T8142) by the interactive research session.
**The M5 Air did not recover from the TXM panic** — it became stuck in a boot loop requiring
DFU restore. Apple Configurator 2 restore also failed (USB disconnection during firmware
transfer). The machine was returned to Apple for hardware service.

| Behavior | Neo (A18 Pro) | Air (M5) |
|----------|--------------|----------|
| TXM panic triggered | Yes (2/2) | Yes (1/1) |
| Rebooted cleanly | Yes | **NO — BRICKED** |
| DFU restore | Not needed | Failed |
| Recovery | Clean boot | Required Apple service |

**Hypothesis:** The M5's SPTM (chip-specific, unlike universal TXM) may handle the TXM
panic differently, corrupting iBoot state or failing to restore the boot chain after a GL0
fault. The A18 Pro's SPTM may have a more robust recovery path.

### TXM Panic Strings Catalog

Full list of TXM panic conditions found in the binary:

| Category | Panic String | Severity |
|----------|-------------|----------|
| Boot state | `invalid secure boot state: %#x` | **OUR BUG** |
| Boot state | `illegal chip/expert configuration` | State assertion |
| Memory | `attempt to destroy already destroyed buffer` | Double-free detection |
| Memory | `attempt to deallocate loaned buffer` | Ownership assertion |
| Crypto | `bogus digest length: %lu` | Input validation |
| Crypto | `digest length overflow` | Bounds check |
| Image4 | `boot object has no restore info` | Missing data |
| Image4 | `unsupported image4-cert-type` | Unknown cert |
| General | `should never be called` | Dead code assertion |
| General | `unreachable case` | Logic assertion |
| General | `optional not set` | Null check |

### Artifacts

| File | Description |
|------|-------------|
| `artifacts/txm-re/txm.macosx.release.im4p` | Original IM4P container |
| `artifacts/txm-re/txm.raw` | Extracted Mach-O arm64e (491KB) |
4. **Check if panic is on data validation or state transition** — CDHash validation (sel 3/5) vs state machine (sel 11/16)
5. **Test on Air M5** — Does the same probe trigger TXM panic on M5? TXM is universal (not chip-specific per Phase 5.3)
6. **ADD AMFI TO BLOCKLIST** — The research prompt must now block AMFI active probing too

---

## Artifacts

| File | Description |
|------|-------------|
| `artifacts/amfi-txm-panic/panic-full-2026-03-13-143223.0002.panic` | Full TXM kernel panic log |
| `tools/custom/amfi-probe/amfi_struct_probe.c` | The probing tool that triggered the panic |

---

## Classification

- **Bug type:** Denial of Service (confirmed) / Potential code signing bypass (needs investigation)
- **Root cause:** User-supplied data from AMFI UserClient reached TXM without proper sanitization
- **Exploitability:** DoS confirmed. Memory corruption TBD. Selector isolation TBD.
- **Impact:** Kernel panic from unprivileged. If TXM corruption: potential jailbreak.
- **CVSS estimate (DoS only):** 7.5 (AV:L/AC:L/PR:N/UI:N/S:U/C:N/I:N/A:H)
- **CVSS estimate (if exploitable):** 9.8+ (AV:L/AC:L/PR:N/UI:N/S:C/C:H/I:H/A:H)
- **Affected:** Likely ALL Apple Silicon devices with TXM (A17+/M3+) — TXM binary is universal
- **Cross-platform:** HIGH — AMFI exists on iOS, iPadOS, macOS. TXM is shared.
mcp startup: no servers
codex
1. The `CRITICAL` rating is not supported by the evidence. Based on the writeup, this is a confirmed `unprivileged local DoS` with possible persistence/boot-recovery risk on at least one device, not a confirmed integrity or code-execution issue. I would rate it `Medium` by default, or `High` if you can reliably show post-crash persistent recovery impact (boot loop/DFU restore requirement) on supported hardware. The report itself says the likely root cause is an `assertion on invalid secure boot state`, which cuts directly against the “potential code signing bypass” narrative.

2. The PoC is close, but not yet sufficient for a strong vendor report. What’s missing:
- Exact `IOServiceOpen` type/user client type used, and confirmation it works from a normal unsandboxed, unentitled user process.
- A minimal, standalone reproducer with exact argument values and expected result frequency.
- Attached full panic logs and preferably `sysdiagnose`/`spindump` or equivalent collection metadata.
- Clear environment prerequisites: fresh boot vs post-boot only, SIP state, Developer Mode state, Recovery/boot policy state.
- A clean reproduction matrix: device, SoC, OS build, repro count, and whether reboot recovers.
- For the “bricked” M5 claim, much stronger evidence. Right now that reads anecdotal and high-risk to include without logs showing causality.

3. Missing analysis:
- Access-control analysis: why is selector 16 reachable at all from unprivileged code? Is that intended API exposure or a missing entitlement check?
- Interface semantics: what is `completeSecurityBootMode` supposed to do, and under what lifecycle conditions is it valid?
- Call-path analysis from AMFI external method dispatch to the TXM callsite, with the specific validation gap or missing state gate.
- Impact bounding: is this strictly panic-on-invalid-state, or is there any memory safety signal? Right now the report mixes confirmed DoS with speculative jailbreak impact.
- Variant analysis: selector 11 is obviously related and should be analyzed statically even if you avoid live testing.
- Contradictions to resolve: you claim selector 16 is isolated, but later suggest selectors 3/5/10/11/16 are “most likely” triggers.

4. I would report it to Apple, but as a `security-relevant local DoS / reachable TXM panic via AMFI UserClient`, not as a critical trust-bypass issue. It is worth reporting because an unprivileged process should not be able to drive a trusted monitor into panic through a public-ish kernel interface. The report will be stronger, and more credible, if you remove speculation, tighten the root-cause claim, and present it as: `reachable invalid-state transition causes TXM panic instead of graceful error handling`.
tokens used
6,317
1. The `CRITICAL` rating is not supported by the evidence. Based on the writeup, this is a confirmed `unprivileged local DoS` with possible persistence/boot-recovery risk on at least one device, not a confirmed integrity or code-execution issue. I would rate it `Medium` by default, or `High` if you can reliably show post-crash persistent recovery impact (boot loop/DFU restore requirement) on supported hardware. The report itself says the likely root cause is an `assertion on invalid secure boot state`, which cuts directly against the “potential code signing bypass” narrative.

2. The PoC is close, but not yet sufficient for a strong vendor report. What’s missing:
- Exact `IOServiceOpen` type/user client type used, and confirmation it works from a normal unsandboxed, unentitled user process.
- A minimal, standalone reproducer with exact argument values and expected result frequency.
- Attached full panic logs and preferably `sysdiagnose`/`spindump` or equivalent collection metadata.
- Clear environment prerequisites: fresh boot vs post-boot only, SIP state, Developer Mode state, Recovery/boot policy state.
- A clean reproduction matrix: device, SoC, OS build, repro count, and whether reboot recovers.
- For the “bricked” M5 claim, much stronger evidence. Right now that reads anecdotal and high-risk to include without logs showing causality.

3. Missing analysis:
- Access-control analysis: why is selector 16 reachable at all from unprivileged code? Is that intended API exposure or a missing entitlement check?
- Interface semantics: what is `completeSecurityBootMode` supposed to do, and under what lifecycle conditions is it valid?
- Call-path analysis from AMFI external method dispatch to the TXM callsite, with the specific validation gap or missing state gate.
- Impact bounding: is this strictly panic-on-invalid-state, or is there any memory safety signal? Right now the report mixes confirmed DoS with speculative jailbreak impact.
- Variant analysis: selector 11 is obviously related and should be analyzed statically even if you avoid live testing.
- Contradictions to resolve: you claim selector 16 is isolated, but later suggest selectors 3/5/10/11/16 are “most likely” triggers.

4. I would report it to Apple, but as a `security-relevant local DoS / reachable TXM panic via AMFI UserClient`, not as a critical trust-bypass issue. It is worth reporting because an unprivileged process should not be able to drive a trusted monitor into panic through a public-ish kernel interface. The report will be stronger, and more credible, if you remove speculation, tighten the root-cause claim, and present it as: `reachable invalid-state transition causes TXM panic instead of graceful error handling`.
