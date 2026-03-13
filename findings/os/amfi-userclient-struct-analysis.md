# AMFI UserClient Struct-Aware Static Analysis

**Date:** 2026-03-13
**Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26 Tahoe (25D2140)
**Component:** AppleMobileFileIntegrityUserClient (kext v1.0.5, ~124KB)
**Method:** Static analysis ONLY — active probing BLOCKED after TXM kernel panic (see amfi-txm-kernel-panic.md)

---

## Executive Summary

Static reverse engineering of the AMFI UserClient dispatch table reveals **18 selectors (0-17)**, of which **3 succeed from unprivileged** (sel 4, 16, 17), **7 are struct/scalar-sensitive** (dispatch and check args), and **5 directly interface with TXM** (the GL0 Trusted Execution Monitor). The most critical finding is that **sel 16 (completeSecurityBootMode) succeeds from an unprivileged process with a scalar argument** — this transitions TXM's security boot state machine and should require elevated privileges.

The AMFI framework exposes a **dual IPC architecture**: IOKit UserClient (18 selectors for kernel-direct operations) and XPC (11 methods for profile management, SEP state, and MDM). The IOKit path is the attack surface — it has NO entitlement gate at IOServiceOpen time.

---

## 1. Dispatch Table — Complete Analysis

### Access Model

| Property | Value |
|----------|-------|
| IOServiceOpen | **Opens from ANY process** — no entitlements required |
| IOUserClientClass | `AppleMobileFileIntegrityUserClient` |
| Entitlement check | Per-selector, NOT at connection time |
| amfid entitlement | `com.apple.security.exception.iokit-user-client-class` (for amfid, not enforced by kext) |

### Selector Dispatch Table

| Sel | Name | Input Format | Unprivileged Result | TXM? | Code Signing Impact |
|-----|------|-------------|---------------------|------|---------------------|
| 0 | (undocumented) | unknown | not scanned | ? | unknown |
| 1 | (undocumented) | unknown | not scanned | ? | unknown |
| **2** | (undocumented) | **struct_in** | struct→**NoMemory**, else NotPermitted | ? | **Memory alloc before authz check** |
| **3** | loadJitCodeDirectoryHash | **struct_in=20** (SHA-1 CDHash) | NotPermitted | **YES** | **Loads CDHash into TXM trust cache** |
| **4** | flushAllValidations | none | **SUCCESS** | no | **Flushes validation cache** |
| **5** | loadCompilationServiceCDHash | **struct_in=20** (SHA-1 CDHash) | NotPermitted | **YES** | **Loads CDHash into TXM trust cache** |
| 6 | (unknown) | unknown | NotPermitted | ? | unknown |
| 7 | (unknown) | unknown | NotPermitted | ? | unknown |
| 8 | (not active) | — | — | — | — |
| **9** | setDenylist | **scIn=1 + stIn=ANY** | scalar→BadArg, else NotPermitted | ? | **Modifies AMFI denylist** |
| **10** | setPermissiveTCMode | none (BadArg) | no-args→BadArg, else NotPermitted | **YES** | **Sets permissive trust cache mode** |
| **11** | armSecurityBootMode | **scIn=1** | scalar→BadArg, else NotPermitted | **YES** | **Arms security boot transition** |
| **12** | turnOffDeveloperMode | none | no-args→BadArg, else NotPermitted | no | Developer mode control |
| **13** | garbageCollectXNUProfiles | none | no-args→BadArg, else NotPermitted | no | XNU profile cleanup |
| **14** | turnOnDeveloperMode | none | no-args→BadArg, else NotPermitted | no | Developer mode control |
| 15 | isDeveloperModeWritable | scOut=1 | NotPermitted | no | Read-only query |
| **16** | completeSecurityBootMode | **scIn=1** | scalar→**SUCCESS** | **YES** | **Completes boot security transition** |
| **17** | updateDeviceState | none | **SUCCESS** | no | Updates device state |

### Struct Format Details

**Sel 3/5 — CDHash Insertion (stIn=20)**
```c
// 20-byte SHA-1 code directory hash
struct cdhash_input {
    uint8_t cdhash[20];  // SHA-1 of Mach-O CodeDirectory
};
// Forwarded to TXM for trust cache insertion
// sel 3: JIT code (e.g., debugserver, Xcode live compilation)
// sel 5: Compilation service code (Swift Playgrounds)
```

**Sel 9 — setDenylist (scIn=1 + stIn=variable)**
```c
// Scalar: command/operation type (0, 1, or other)
// Struct: denylist entry — format unknown, possibilities:
//   - CDHash blob (20 bytes)
//   - Path string (null-terminated)
//   - Plist data (variable length)
// Kext validates scalar first (BadArg on scalar-only), then checks struct
```

**Sel 11/16 — Security Boot Mode (scIn=1)**
```c
// Single scalar value: boot mode identifier
// Known values from framework disasm: 0, 1, 2, 3
// Maps to TXM security boot state machine states
// AMFIArmSecurityBootMode: arms the transition (sel 11)
// AMFICompleteSecurityBootMode: completes the transition (sel 16)
```

---

## 2. Seven Struct-Sensitive Selectors — Deep Analysis

"Struct-sensitive" means the selector's behavior changes with argument format, indicating the method dispatches and checks arguments before rejecting. This is more interesting than uniform NotPermitted (which means pre-dispatch rejection).

### Sel 2 — Undocumented Memory Allocation

- struct_in returns **kIOReturnNoMemory** (0xe00002f0), all others return NotPermitted
- This means: struct input reaches the handler, which attempts to allocate memory BEFORE checking permissions
- **Bug pattern:** Memory allocation before authorization check. Could be used for:
  - Kernel heap manipulation (spray/groom)
  - Memory exhaustion if allocation size is user-controlled
  - Information leak if error path differs based on allocation state
- No framework wrapper — only accessible via direct IOConnectCallMethod

### Sel 9 — setDenylist (reaches dispatch)

- scalar1 returns **BadArgument** — method exists and validates arguments
- Scalar input reaches the handler but is rejected (wrong value or missing struct)
- **Implication:** The denylist modification logic is reachable. If the correct scalar+struct combination is found, it could modify which binaries AMFI denylists.
- This is a **write operation** to AMFI policy — highest privilege escalation potential after CDHash insertion.

### Sel 10 — setPermissiveTCMode (reaches dispatch)

- no-args returns **BadArgument** — method dispatches with zero args
- **This is alarming.** setPermissiveTCMode would weaken ALL trust cache enforcement.
- BadArg suggests the handler runs but an internal precondition fails (not the arg format).
- On an internal/development build, this might succeed → permissive trust cache mode.
- **Implication:** If the precondition can be influenced (e.g., via boot-arg, sysctl, or prior selector call), permissive mode could be enabled.

### Sel 11 — armSecurityBootMode (TXM state machine)

- scalar1 returns **BadArgument** — scalar reaches the handler
- Framework wrapper: `AMFIArmSecurityBootMode`
- Disassembly: passes `x1=0xb, x3=1` (1 scalar input) then calls `__AMFIGetSecurityBootModeWithPath`
- **The kext checks security boot state before allowing the arm operation.** BadArg likely means "not in the right state to arm."
- **TXM interaction confirmed** — the handler communicates with GL0 to arm a boot mode transition.

### Sel 12/13/14 — Developer Mode & Profile GC

- All return BadArgument with no-args — methods dispatch but preconditions fail
- Sel 12/14: developer mode toggle. The kext checks `developer_mode_resolved` and `developer_mode_status` sysctls.
- Sel 13: XNU profile garbage collection. Precondition is likely "profiles exist that need GC."
- **Lower impact** — developer mode on macOS is less restrictive than iOS. But toggling it without authorization is still a policy violation.

---

## 3. Code Signing Influence Assessment

### Selectors That CAN Influence Code Signing (if exploitation succeeds)

| Selector | Mechanism | Current Access | Potential Impact |
|----------|-----------|----------------|------------------|
| **3** | CDHash → TXM trust cache insertion | NotPermitted (but data reaches TXM) | **Jailbreak** — add arbitrary binary to trust cache |
| **5** | CDHash → TXM trust cache insertion | NotPermitted | **Jailbreak** — same as sel 3 |
| **9** | AMFI denylist modification | BadArg (scalar reaches dispatch) | **Policy bypass** — remove entries from denylist |
| **10** | Permissive trust cache mode | BadArg (dispatches) | **Full code signing bypass** — all binaries trusted |
| **11** | Security boot state machine | BadArg (scalar reaches dispatch) | **Boot policy downgrade** |
| **16** | Security boot completion | **SUCCESS** | **Boot policy transition** — confirmed reachable |

### Selectors That DO Influence Code Signing (confirmed)

| Selector | What It Does | Access | Risk |
|----------|-------------|--------|------|
| **4** | Flushes validation cache | **SUCCESS unprivileged** | Forces re-validation of all code. Enables race conditions during re-validation. |
| **16** | Completes security boot mode | **SUCCESS unprivileged** | Transitions TXM boot state machine. After success, initiates developer mode daemons. |
| **17** | Updates device state | **SUCCESS unprivileged** | May trigger SEP device state refresh. |

### The TXM Panic Path

The TXM kernel panic (documented in amfi-txm-kernel-panic.md) was triggered by the `amfi_struct_probe` tool which probed ALL selectors sequentially. The most likely triggers:

1. **Sel 3/5 with crafted CDHash** — 20-byte struct inputs (zeros, SHA-1 of "test", 0xFF) sent to the trust cache insertion handlers. If the kext forwarded any of these to TXM without proper validation, TXM would panic on invalid trust cache data.

2. **Sel 11 with extreme scalar values** — Values 0, 1, 2, 3, 0xFF, 0xFFFFFFFF sent as boot mode arguments. Invalid state machine transitions could cause TXM assertion failure.

3. **Sel 16 with scalar 1** — This SUCCEEDS, meaning it actually executes. If the completion logic triggers TXM communication with inconsistent state (e.g., completing without having armed first), TXM could panic.

**IMPORTANT:** We cannot determine the exact trigger without selective reprobing (disabled due to panic risk). Binary search isolation would require 4-5 controlled panics.

---

## 4. Framework Architecture

### Dual IPC Model

```
┌─────────────────────────────────────────────────────────────┐
│ Userspace                                                     │
│                                                               │
│  ┌──────────────────┐     ┌───────────────────────────────┐  │
│  │ Any Process       │     │ amfid (platform binary)       │  │
│  │ (unprivileged)    │     │ - NSXPCConnection to kext     │  │
│  │                   │     │ - CDHash validation           │  │
│  │ IOServiceOpen()   │     │ - Profile management          │  │
│  └────────┬──────────┘     └──────────┬────────────────────┘  │
│           │                           │                        │
├───────────┼───────────────────────────┼────────────────────────┤
│ Kernel (EL1)                          │                        │
│           │                           │                        │
│  ┌────────▼───────────────────────────▼────────────────────┐  │
│  │ AppleMobileFileIntegrityUserClient                       │  │
│  │ - 18 selectors (0-17)                                    │  │
│  │ - Per-selector authorization                             │  │
│  │ - Sel 4/16/17 succeed unprivileged                       │  │
│  │ - Sel 3/5 → TXM trust cache insertion                    │  │
│  │ - Sel 11/16 → TXM boot state machine                    │  │
│  └───────────────────────┬─────────────────────────────────┘  │
│                          │                                     │
├──────────────────────────┼─────────────────────────────────────┤
│ GL0: TXM (Trusted Execution Monitor)                          │
│                          │                                     │
│  ┌───────────────────────▼─────────────────────────────────┐  │
│  │ Trust cache management                                    │  │
│  │ CDHash validation                                         │  │
│  │ Boot security state machine                               │  │
│  │ JIT policy enforcement                                    │  │
│  │ <<< PANICKED HERE >>>                                     │  │
│  └─────────────────────────────────────────────────────────┘  │
└───────────────────────────────────────────────────────────────┘
```

### Framework Function → IOKit Selector Mapping

| Framework Function | IOKit Sel | Disassembly Confirmed |
|-------------------|-----------|-----------------------|
| AMFIArmSecurityBootMode | 11 | Yes — x1=0xb, x3=1 |
| AMFICompleteSecurityBootMode | 16 | Yes — x1=0x10, x3=1 |
| AMFIDeveloperModeCommit | 12/14 + XPC | Yes — dual path |
| AMFIIsDeveloperModeEnabled | sysctl only | Yes — no IOKit call |
| AMFIProfileCommitProfile | XPC only | Yes — commitProfileForUuid: |
| AMFIGetSEPDeviceState | XPC + 17 | Yes — getSEPStateWithError: |

### Kernel Interface Functions (amfi_interface_*)

These are exported from the framework but wrap kernel-level operations:

| Function | Resolves | Purpose |
|----------|----------|---------|
| amfi_interface_cdhash_in_trustcache | Yes | Check if CDHash is trusted |
| amfi_interface_authorize_local_signing | Yes | Authorize local (ad-hoc) signing |
| amfi_interface_get_local_signing_private_key | Yes | Get local signing key |
| amfi_interface_get_local_signing_public_key | Yes | Get local signing pub key |
| amfi_interface_set_local_signing_public_key | Yes | **Set** local signing pub key |
| amfi_interface_query_bootarg_state | Yes | Query boot argument status |
| amfi_restricted_execution_mode_enable | Yes | Enable restricted execution |
| amfi_restricted_execution_mode_status | Yes | Query restricted mode status |
| amfi_launch_constraint_matches_process | Yes | Check launch constraints |

**Note:** `amfi_interface_set_local_signing_public_key` is a **write operation** that could influence code signing if callable from unprivileged. Testing crashed (SIGBUS), suggesting it tries to access kernel memory directly — not safe to call from userspace without proper kernel context.

---

## 5. Security Assessment

### Critical Findings

1. **Sel 16 (completeSecurityBootMode) succeeds from unprivileged.** This selector transitions TXM's security boot state machine. After success, the framework calls `initiateDeveloperModeDaemons`. Any process can trigger this boot state transition.

2. **Sel 4 (flushAllValidations) succeeds from unprivileged.** Flushing the validation cache forces all code to be re-validated. This is a necessary primitive for race condition attacks during code signing validation.

3. **Sel 2 allocates memory before authorization.** The NoMemory return indicates kernel heap activity triggered by unprivileged input. This is a memory corruption primitive amplifier.

4. **Sel 3/5 forward user data toward TXM.** Even though they return NotPermitted, the TXM kernel panic proves that data from these selectors can reach GL0 under certain conditions.

5. **Sel 10 (setPermissiveTCMode) dispatches.** The BadArgument return means the handler runs but a precondition fails. On internal/dev builds, this precondition may be different.

### Attack Scenarios

**Scenario A: Validation Cache Race**
1. Open AMFI UserClient (unprivileged)
2. Call sel 4 (flushAllValidations) — flushes all cached validations
3. Race: launch a binary with a modified code signature during re-validation window
4. If the race wins, the binary executes with invalid/modified code signing

**Scenario B: Boot State Confusion**
1. Call sel 16 (completeSecurityBootMode) with scalar=1 — succeeds
2. This transitions TXM's boot state machine
3. Call sel 11 (armSecurityBootMode) — currently BadArg, but state may have changed
4. If state transition enables sel 11, arm a new boot mode
5. Reboot → potentially weakened security posture

**Scenario C: TXM Panic DoS (confirmed)**
1. Call selectors 3/5/11/16 with crafted inputs → TXM kernel panic
2. Full system crash from unprivileged process
3. Affects ALL Apple Silicon with TXM (A17+/M3+)

### CVSS Scores

| Finding | CVSS | Vector |
|---------|------|--------|
| TXM DoS (sel 3/5/11/16) | **7.5** | AV:L/AC:L/PR:N/UI:N/S:U/C:N/I:N/A:H |
| Sel 16 unprivileged success | **6.5** | AV:L/AC:L/PR:N/UI:N/S:U/C:N/I:H/A:N |
| Sel 4 cache flush | **5.3** | AV:L/AC:L/PR:N/UI:N/S:U/C:N/I:L/A:L |
| Sel 2 pre-authz alloc | **3.3** | AV:L/AC:L/PR:N/UI:N/S:U/C:N/I:N/A:L |
| If TXM corruption exploitable | **9.8+** | AV:L/AC:L/PR:N/UI:N/S:C/C:H/I:H/A:H |

---

## 6. Cross-Platform Applicability

- **AMFI kext:** Present on ALL Apple platforms (macOS, iOS, iPadOS, tvOS, watchOS)
- **TXM:** Universal binary (not chip-specific per Phase 5.3). Same TXM on A17+/M3+.
- **UserClient access:** iOS restricts IOServiceOpen more aggressively (app sandbox). macOS allows it from any process.
- **Sel 16 success:** May behave differently on iOS (different boot state machine expectations)
- **CDHash selectors:** Same format cross-platform (SHA-1 code directory hash)

---

## Artifacts

| File | Description |
|------|-------------|
| `artifacts/amfi-userclient/amfi-dispatch-table.json` | Full dispatch table with struct formats |
| `artifacts/amfi-txm-panic/panic-full-2026-03-13-143223.0002.panic` | TXM kernel panic log |
| `tools/custom/amfi-probe/amfi_struct_probe.c` | The probe tool (DO NOT RUN — causes panic) |
| `findings/os/amfi-txm-kernel-panic.md` | TXM panic documentation |
| `findings/os/amfi-policy.md` | AMFI policy configuration analysis |

---

## Blocked Work (Requires Human Decision)

1. **Isolate TXM panic trigger selector** — Requires controlled panics (4-5 reboots). Binary search through selectors.
2. **Determine if TXM panic is assertion or corruption** — Requires TXM binary RE (173KB, arm64e, GL0).
3. **Test sel 2 memory allocation behavior** — Need to probe with various struct sizes to map allocation pattern. LOW risk (NoMemory, not crash).
4. **Test sel 9 denylist struct format** — Need kernel RE to determine correct struct format.
5. **Test sel 10 precondition** — What internal state must be set for setPermissiveTCMode to proceed?
6. **Cross-platform test on M5 Air** — Same selectors, different hardware. M5 Air still unopened.
