# _exclaves_ctl_trap Attack Surface Analysis

**Date:** 2026-03-12
**Target:** MacBook Neo (A18 Pro / t8140), macOS 26 Tahoe (25D2140)
**Tool:** `tools/custom/exclave-probe/exclave_probe.c`

## Summary

Systematic probing of the `_exclaves_ctl_trap` (Mach trap 88) from unprivileged userspace.
All 18 documented opcodes plus 14 undocumented opcodes (0x13-0x20) were tested. The trap
is reachable from any process but gated by a task-level context check that returns
ECONNABORTED (53) for all operations when the calling task lacks an exclave domain association.

**Key findings:**
- The trap is **reachable from unprivileged userspace** — no syscall-level gate
- Access control is **task-context-based**, not entitlement-based at the trap level
- **ECONNABORTED (53)** is the uniform response for all opcodes from an unregistered task
- **ENOTDIR (20)** returned for non-zero scope values (invalid domain)
- **9 conclave-host daemons** have the `_Conclave` launchd key + `conclave-host` entitlement
- **Tightbeam selector hashes** use 64-bit identifiers with uniform distribution — collision infeasible without hash function recovery
- Compromising any conclave-host daemon grants full exclave subsystem access

## Trap Probe Results (All Opcodes)

| Op | Name | Raw Return | Wrapper Return | Notes |
|----|------|-----------|---------------|-------|
| 0x01 | endpoint_call | 53 (ECONNABORTED) | 53 | tag=0, status=0 |
| 0x02 | buffer_create | 53 | 53 | handle=0 |
| 0x03 | inbound_copyin | 53 | 53 | |
| 0x04 | outbound_copyout | 53 | 53 | |
| 0x05 | boot | 53 | 53 | |
| 0x06 | launch_conclave | 53 | 53 | |
| 0x07 | lookup_service | 53 | 53 | All 20 service names return 53 |
| 0x08 | audio_buffer_create | 53 | 53 | handle=0 |
| 0x09 | audio_buffer_copyout | 53 | 53 | |
| 0x0A | sensor_create | 53 | 53 | handle=0 |
| 0x0B | sensor_start | 53 | 53 | status=0 |
| 0x0C | sensor_stop | 53 | 53 | status=0 |
| 0x0D | sensor_status | 53 | 53 | status=0 |
| 0x0E | notification_create | 53 | 53 | notif_id=0 |
| 0x0F | aoe_setup | 53 | 53 | |
| 0x10 | aoe_message_loop | SKIPPED | SKIPPED | Blocking — would hang |
| 0x11 | aoe_work_loop | SKIPPED | SKIPPED | Blocking — would hang |
| 0x12 | indicator_min_time | 53 | 4 (wrapper EINVAL) | Wrapper validates args before trap |
| 0x13-0x20 | (undocumented) | 53 | N/A | All return ECONNABORTED |

## Access Control Model

### Three-Layer Gate

```
Layer 1: Mach Trap Gate (PASSED)
  └─ Trap 88 is callable from any process
  └─ No ENOSYS — trap handler exists and dispatches

Layer 2: Task Context Check (BLOCKED HERE)
  └─ Kernel checks if task has exclave domain association
  └─ ECONNABORTED (53) = "no exclave context for this task"
  └─ This check happens BEFORE opcode dispatch (all opcodes fail uniformly)

Layer 3: Opcode-Specific Checks (NOT REACHED)
  └─ Individual entitlement checks per operation
  └─ Admission table checks for Tightbeam selectors
  └─ Per-service access control
```

### Scope Parameter Behavior

| Scope Value | Return Code | Interpretation |
|------------|------------|----------------|
| 0x0 | 53 (ECONNABORTED) | Default domain — task has none |
| 0x1-0x4 | 20 (ENOTDIR) | Invalid domain type |
| mach_task_self() | 20 (ENOTDIR) | Mach port not a valid domain |
| mach_host_self() | 20 (ENOTDIR) | Host port not a valid domain |
| 0xFFFFFFFF | 20 (ENOTDIR) | Out-of-range domain |

Scope 0 is the "use task's default conclave" path; non-zero scopes attempt to specify a domain
identifier, which fails with ENOTDIR because none of those values are registered domains.

## Conclave Registration Flow

### How Legitimate Daemons Get Exclave Access

```
1. launchd reads _Conclave key from daemon plist
   └─ e.g., "com.apple.conclave.AlwaysOnExclaves"

2. launchd calls kernel to register task with named conclave
   └─ Uses com.apple.private.exclaves.conclave-host entitlement
   └─ Kernel creates exclave context for the task (kern.task_conclave sysctl)

3. Daemon uses Tightbeam cl4/cl4Wide transport
   └─ Connects to exclave endpoints via tb_endpoint_t
   └─ All IPC flows through _exclaves_ctl_trap opcodes

4. Exclave lifecycle: launch → work → suspend → stop
   └─ conclave_launcher_conclavecontrol_{launch,stop,suspend,status}
```

### Conclave Host Daemons (9 total)

| Daemon | Conclave Name | User | Sandbox | Risk Level |
|--------|--------------|------|---------|------------|
| **alwaysonexclavesd** | AlwaysOnExclaves | root | **NONE** | **CRITICAL** |
| **audiomxd** | audiomxd.conclave | _audiomxd | kernel-domain | HIGH |
| **WindowServer** | backboardd.conclave | _windowserver | yes | HIGH |
| cameracaptured | cameracaptured.conclave | _cmiodalassistants | yes | MEDIUM |
| aonsensed | aonsensed.conclave | root | **NONE** | HIGH |
| historicalaudiod | historicalaudiod.conclave | root | yes | MEDIUM |
| micactivityd | micactivityd.conclave | root | yes | MEDIUM |
| corespeechd | corespeechd.conclave | root | yes | MEDIUM |
| mobileassetd | mobileassetd.conclave | _mobileasset | yes | MEDIUM |

### Entitlements

| Entitlement | Purpose | Holders |
|------------|---------|---------|
| `com.apple.private.exclaves.conclave-host` | Attach task to a conclave | 8 daemons |
| `com.apple.private.exclaves.conclave-spawn` | Spawn new conclaves | Unknown |
| `com.apple.private.exclaves.boot` | Boot exclave subsystem | init_exclavekit only |
| `com.apple.private.exclaves.kernel-domain` | Kernel-level exclave access | coreaudiod, audiomxd |

### Kernel Sysctls

| Sysctl | Value | Description |
|--------|-------|-------------|
| `kern.exclaves_status` | 1 | Exclaves subsystem active |
| `kern.exclaves_boot_stage` | 100 | Fully booted |
| `kern.exclaves_relaxed_requirements` | 0 | Strict mode (read-only) |
| `kern.task_conclave` | (empty) | Current task's conclave (none for us) |

## Attack Vectors

### V1: Compromise a Conclave Host Daemon (HIGH PRIORITY)

The most direct path to exclave access. `alwaysonexclavesd` is the top target:
- Runs as **root** with **no sandbox**
- Only 1 entitlement (conclave-host)
- 197KB Swift binary — small attack surface
- Accepts XPC connections (com.apple.alwaysonexclaves)
- If compromised, attacker inherits full conclave access

`aonsensed` is another high-value target — also root, no sandbox, conclave-host.

### V2: launchd _Conclave Registration (THEORETICAL)

If an attacker can influence launchd plist loading or XPC bootstrap registration,
they could register a task with a conclave. Requires:
- Ability to create/modify a LaunchDaemon plist (requires root or SIP bypass)
- The binary must have `conclave-host` entitlement (binary must be signed)
- Both conditions together make this impractical without a code-signing bypass

### V3: Tightbeam Selector Hash Collision (INFEASIBLE)

Selector hashes are 64-bit values with uniform bit distribution:
- 33 known enum discriminator tags analyzed
- Average 16.1 bits set per position (expected 16.5) — no bias
- Distribution spans full 64-bit range
- Hash function is in Protogen compiler (not exposed at runtime)
- Brute-force preimage: ~2^64 attempts (infeasible)
- Birthday collision among ~33 values: negligible probability
- **Assessment:** Infeasible without recovering the hash function from Protogen source

### V4: kern.exclaves_relaxed_requirements (DEAD END)

Sysctl exists but is read-only. Value is 0 (strict). Even if writable:
- Setting it likely requires kernel privilege
- The string `disable_conclave_taint` in kernel suggests debug functionality exists
  but is not accessible from userspace

### V5: Named Buffer Stubs (DEAD END)

`exclaves_named_buffer_create/copyin/copyout` are stubbed — return ENOTSUP (0x2e).
These APIs were either removed or not yet enabled. Not an attack surface.

### V6: Blocking AOE Loops (RESOURCE EXHAUSTION)

`exclaves_aoe_message_loop` (0x10) and `exclaves_aoe_work_loop` (0x11) are blocking.
If they could be entered (past the ECONNABORTED check), they could be used for:
- Thread exhaustion (tying up kernel threads in AOE loops)
- Denial of service against the exclave scheduler
- Currently blocked by the task context check

## Kernel Error Strings (Security-Relevant)

| String | Significance |
|--------|-------------|
| `bad exclaves privilege (%u)` | Privilege check failure with type code |
| `attempt to re-enter exclaves` | Re-entry guard (prevents nested calls) |
| `Conclave tainted task %p terminated` | Tasks can be "tainted" by exclave interaction |
| `task_exceeded_conclave: failed to kill` | Memory pressure kills conclave tasks |
| `no conclave manager present` | Assertion — exclave boot dependency |
| `exclaves: requirement failed` | Generic assertion failure pattern |
| `TB_FATAL: invalid error returned` | Tightbeam panics on unexpected errors |

## Protocol Details (from Disassembly)

### endpoint_call Protocol
- Fixed 512-byte buffer (validated by wrapper: `cmp x3, #0x200`)
- Tag stored at buffer[0], copied in before call, read back after
- Status stored at buffer[0x1F8] (offset 504), read back after call
- PAC-protected (pacibsp/autibsp)

### lookup_service Protocol
- 128-byte (0x80) name buffer, zero-initialized on stack
- Name copied via `strlcpy(buf, name, 0x80)` (indirect call via GOT)
- Total buffer to kernel: 152 bytes (0x98)

### Scope 0 vs Non-zero
- Scope 0: "use task's default domain" → ECONNABORTED (no domain)
- Scope ≠ 0: "use this domain ID" → ENOTDIR (invalid domain type)
- This means scope is NOT a Mach port — it's a kernel-internal domain identifier

## Tool Registry Entry

**Tool:** exclave_probe
**Path:** `tools/custom/exclave-probe/`
**Purpose:** Probe _exclaves_ctl_trap opcodes from unprivileged userspace
**Usage:** `./exclave_probe` (all opcodes), `./exclave_probe --json` (JSON output), `./exclave_probe --opcode N` (specific opcode)
**Output:** Per-opcode return codes, errno values, timing, extended service lookup and scope probing

## Conclusions

1. **The exclave trap is properly gated** — unprivileged processes cannot reach any exclave functionality
2. **The gate is at the task context level**, not per-entitlement per-opcode — it's all-or-nothing
3. **Compromising any of 9 conclave-host daemons** is the primary attack path to exclaves
4. **alwaysonexclavesd** (unsandboxed root) and **aonsensed** (unsandboxed root) are the weakest links
5. **Selector hash collisions are infeasible** with current knowledge
6. **The uniform ECONNABORTED return** means the kernel doesn't even parse opcodes for unregistered tasks — good security design, but also means the kernel pre-dispatch path is minimal attack surface
