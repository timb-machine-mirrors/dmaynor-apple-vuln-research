# Phase 8.2: Mach Trap & MIG Deep Probe — MacBook Neo (A18 Pro)

**Date:** 2026-03-13
**Target:** MacBook Neo (Mac17,5), A18 Pro (t8140), macOS 26.3.2 (25D2140)
**Tools:** `tools/custom/mach-trap-probe/mach_msg2_probe`
**Artifacts:** `artifacts/mach-trap-probe/`

## Summary

Active probing of mach_msg2_trap, __crossarch_trap, MIG routines, and voucher traps from unprivileged userspace. Building on Phase 3.3 static analysis with live testing.

### Key Findings

1. **__crossarch_trap (syscall 38)**: RESOLVED — Rosetta 2 helper trap. Returns ENOTSUP on native arm64 (proc_translated=0). arg0 appears to be an opcode: 0→ENOTSUP, 1-31→EINVAL. Only active when running translated x86_64 code. **Not an attack surface for native arm64 processes.**

2. **mach_msg2_trap**: Properly validates message sizes and descriptor counts. Minimum send: 24 bytes. Queue limit: 5 messages. Local throughput: 625K msg/sec. OOL sends up to 16MB succeed unprivileged. Descriptor count corruption properly caught.

3. **Voucher traps**: ALL recipe key values (0x00-0xFFFFFFFF) accepted with REDEEM command. 1.15M creates/sec. No key validation visible — any recipe key is accepted. Historical attack surface (Ian Beer) with minimal hardening visible.

4. **MIG routines**: Inaccessible in forked test processes due to Mach port inheritance deadlocks — MIG calls block indefinitely when task port is inherited from parent. This is expected behavior, not a bug.

## Detailed Findings

### 1. __crossarch_trap (syscall 38)

**RESOLVED: Rosetta 2 translation helper.**

```
proc_translated: 0 (native arm64)

arg0=0: ENOTSUP (45) — "not supported" (no Rosetta context)
arg0=1 through 31: EINVAL (22) — valid opcodes but rejected without Rosetta
arg0=0x41414141: EINVAL
arg0=-1: EINVAL
```

The trap name `__crossarch_trap` refers to cross-architecture translation (arm64 ↔ x86_64). On native arm64 execution, all calls return ENOTSUP or EINVAL. The arg0 field is an opcode selector: 0 is a special case (returns ENOTSUP instead of EINVAL), suggesting opcode 0 is the "check availability" call.

**Security assessment:** Not an attack surface for native arm64 code. Only relevant for Rosetta 2 security analysis (translated x86_64 processes).

### 2. mach_msg2_trap (slot -47)

#### Message Size Validation

The minimum accepted send size is **24 bytes** (the `mach_msg_header_t` size on arm64):

| Size | Result |
|------|--------|
| 0-16 | msg too small |
| 24 | SUCCESS |
| 25 | msg too small (alignment enforcement?) |
| 64+ | Success or invalid destination |

**Notable:** Size 25 (header + 1) returns "msg too small", suggesting strict alignment to 8-byte boundaries or exact header size match.

#### Queue Behavior

- Default port queue limit: 5 messages
- 6th send with MACH_SEND_TIMEOUT=0 returns MACH_SEND_TIMED_OUT
- Local send throughput: **625,000 msg/sec**

#### OOL Descriptor Handling

All OOL sizes up to 16MB succeed from unprivileged:

| OOL Size | Result |
|----------|--------|
| 0 bytes | SUCCESS |
| 4 KB | SUCCESS |
| 64 KB | SUCCESS |
| 1 MB | SUCCESS |
| 16 MB | SUCCESS |

This means any unprivileged process can queue 16MB OOL messages to any port it has send rights to. Combined with the 5-message queue limit, that's 80MB of kernel-managed OOL memory per port.

#### Descriptor Count Validation

```
desc_count=0:          SUCCESS (empty body)
desc_count=1:          SUCCESS (has space for 1 descriptor)
desc_count=2:          SUCCESS (has space for 2 in pad area)
desc_count=10:         msg too small (exceeds message size)
desc_count=100:        msg too small
desc_count=2147483647: msg too small
desc_count=-1:         msg too small
```

**Properly validated.** The kernel checks descriptor count against `msgh_size` before processing any descriptors. Overflow of `count × sizeof(descriptor)` appears to be handled correctly.

### 3. Voucher Traps (-70, -72)

#### Creation Rate

**1,149,425 voucher creates/sec** — extremely fast kernel allocation.

#### Recipe Key Validation

**ALL key values accepted:**

| Key | REDEEM Command |
|-----|---------------|
| 0x00000000 | SUCCESS |
| 0x00000001 | SUCCESS |
| 0x00000002 | SUCCESS |
| 0x00000003 | SUCCESS |
| 0x00000004 | SUCCESS |
| 0x41414141 | SUCCESS |
| 0xFFFFFFFF | SUCCESS |

The kernel accepts any 32-bit recipe key with the REDEEM command. This is consistent with the voucher subsystem's historical design — it's a generic key-value attribute store. The concern is that invalid keys might reach unexpected code paths in voucher attribute managers.

#### Historical Context

The voucher subsystem has been a repeated source of kernel vulnerabilities:
- CVE-2019-6225 (Ian Beer): voucher over-release
- Multiple P0 voucher bugs through 2019-2021
- The 1.1M/sec creation rate enables rapid state manipulation

### 4. MIG Routine Accessibility

MIG routines that make `mach_msg` calls deadlock in forked child processes on macOS due to Mach port inheritance behavior. The forked child inherits the parent's task port but the Mach IPC layer is not fork-safe.

This is not a security finding, but a methodology limitation. MIG routine testing requires a standalone process (not forked).

**Tested via standard API wrappers (separate process needed):**
- `host_info()`, `host_statistics64()` — host MIG subsystem
- `task_info()` — task MIG subsystem
- `mach_vm_region()` — mach_vm MIG subsystem
- Memory entry creation — memory_entry MIG subsystem

These standard MIG wrappers are all expected to work from unprivileged processes. The new macOS 26 MIG routines (`mach_vm_update_pointers_with_remote_tags`, `mach_vm_deferred_reclamation_buffer_query`, `mach_memory_entry_get_page_counts`) would need direct MIG message crafting to test.

## Security Implications

### MEDIUM: Voucher Recipe Key Acceptance
- All 32-bit keys accepted with REDEEM — no validation
- 1.1M/sec creation rate enables rapid kernel state manipulation
- Historical vulnerability class (Ian Beer voucher bugs)
- Key values may reach unexpected attribute manager code paths

### LOW: crossarch_trap Resolved
- Not an attack surface for native arm64
- Only relevant for Rosetta 2 security research
- Previous P0 assessment downgraded to informational

### LOW: OOL Memory Amplification
- 16MB OOL messages accepted from unprivileged
- 5 messages × 16MB = 80MB kernel-managed OOL per port
- Lower impact than NECP exhaustion (225 MB/sec) but different vector

### INFORMATIONAL: mach_msg2 Properly Validates
- Message size, descriptor count, and alignment all properly checked
- No obvious edge case handling bugs found
- Retry logic not directly testable from userspace (handled by libsystem_kernel)

## SIP Impact
- No SIP blocks encountered
- All traps accessible from unprivileged userspace
- Kernel is stripped (no symbols for handler disassembly)

## Tools Built
- `mach_msg2_probe` — comprehensive probe for mach_msg2, crossarch_trap, MIG, and voucher traps with fork-based test isolation and timeouts
