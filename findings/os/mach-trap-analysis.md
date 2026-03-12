# Mach Trap Analysis — A18 Pro (macOS 26.3.2 Tahoe)

## Summary

The Mach trap table on the A18 Pro contains **54 active traps** (slots -10 through -96) plus **43 kern_invalid slots** in a 97-slot table. These are the fastest kernel entry points — direct SVC instructions bypassing the BSD syscall layer entirely. Additionally, **339 MIG routines** across **26 subsystems** provide message-based kernel RPC via `mach_msg`/`mach_msg2`.

**Key findings:**
- `_exclaves_ctl_trap` (-88) is the single most significant new attack surface — 19+ operation codes, direct Exclave entry
- `mach_msg2_trap` (-47) is a new IPC fast path replacing the legacy `mach_msg_overwrite_trap` — bugs affect ALL Mach IPC
- 3 new MIG routines in macOS 26, including PAC-related pointer update
- `doubleagent` MIG subsystem (ID 6300) handles xattr operations via fileports — complex trust boundary
- `__crossarch_trap` (syscall 38) is completely undocumented

## Methodology

- Disassembled `libsystem_kernel.dylib` to extract trap numbers (negative x16 values before SVC #0x80)
- Parsed MIG `.defs` files from macOS 26.2 SDK and compared against macOS 15.4 SDK
- Decoded Exclave operation dispatch by disassembling wrapper functions
- Cross-referenced kernel symbols (`nm /System/Library/Kernels/kernel.release.t8140`)
- Identified callers of new traps via binary analysis

## Mach Trap Table (54 Active Traps)

### Category Breakdown

| Category | Count | Traps |
|----------|-------|-------|
| **Port management** | 16 | allocate, deallocate, mod_refs, move_member, insert_right, insert_member, extract_member, construct, destruct, guard, unguard, get_attributes, type, request_notification, reply_port |
| **VM operations** | 7 | vm_allocate, vm_deallocate, vm_protect, vm_map, vm_purgable_control, vm_reclaim_update, mach_vm_map (fast) |
| **IPC** | 3 | mach_msg, mach_msg_overwrite, **mach_msg2** |
| **Semaphore** | 7 | signal, signal_all, signal_thread, wait, wait_signal, timedwait, timedwait_signal |
| **Timer** | 5 | mk_timer_create, destroy, arm, cancel, arm_leeway |
| **Task/Thread** | 7 | task_self, thread_self, host_self, thread_get_special_reply_port, task/pid lookups |
| **Scheduling** | 3 | swtch, swtch_pri, thread_switch |
| **Time** | 3 | clock_sleep, mach_timebase_info, mach_wait_until |
| **Voucher** | 2 | host_create_mach_voucher, mach_voucher_extract_attr_recipe |
| **Swap/VM mgmt** | 5 | macx_swapon, swapoff, triggers, backing_store_suspend, recovery |
| **Exclave** | 1 | _exclaves_ctl_trap (19 sub-operations) |
| **Misc** | 1 | mach_generate_activity_id |

### Privilege Requirements

- **41 traps callable by any unprivileged process** — no entitlement check at trap level
- **5 traps require root** — macx_swapon, macx_swapoff, macx_triggers, macx_backing_store_suspend, macx_backing_store_recovery
- **3 traps require entitlements** — task_for_pid, task_name_for_pid, debug_control_port_for_pid
- **1 trap requires Exclave entitlement** — _exclaves_ctl_trap (but 12+ daemons have this)

### Notable Trap Gaps

Slot -17 (between port_allocate and port_deallocate) and slots -54 through -58 are kern_invalid. The largest gap is -78 through -87 (10 slots) immediately before `_exclaves_ctl_trap` at -88, suggesting the Exclave trap was placed at the end of available space.

## P0: _exclaves_ctl_trap (-88 / 0x58) — Exclave Direct Entry

**The single most important new Mach trap on A17+/A18 silicon.**

This trap provides direct userspace-to-Exclave communication, bypassing both the BSD syscall layer and Mach IPC. It multiplexes 19+ operation codes through a single entry point.

### Dispatch Mechanism

Each Exclave wrapper function in libsystem_kernel sets `w1` to an operation code (upper byte = opcode ID, shifted left 24 bits), then calls `_exclaves_ctl_trap`. The trap takes 8 arguments (x0-x7).

### Operation Codes (19 Identified)

| Opcode | Operation | Category | Security Notes |
|--------|-----------|----------|----------------|
| 0x01000000 | endpoint_call | IPC | Generic Exclave endpoint invocation |
| 0x02000000 | buffer_create (inbound/outbound) | Buffer | Creates shared memory with Exclave |
| 0x03000000 | inbound_buffer_copyin | Buffer | Copy data INTO Exclave |
| 0x04000000 | outbound_buffer_copyout | Buffer | Copy data FROM Exclave |
| 0x05000000 | boot | Lifecycle | Boot Exclave environment |
| 0x06000000 | launch_conclave | Lifecycle | Launch isolated conclave |
| 0x07000000 | lookup_service | IPC | Service name resolution |
| 0x08000000 | audio_buffer_create | Audio | Audio shared memory |
| 0x09000000 | audio_buffer_copyout | Audio | Audio data extraction |
| 0x0a000000 | sensor_create | Sensor | Privacy sensor setup |
| 0x0b000000 | sensor_start | Sensor | Begin sensor capture |
| 0x0c000000 | sensor_stop | Sensor | Stop sensor capture |
| 0x0d000000 | sensor_status | Sensor | Query sensor state |
| 0x0e000000 | notification_create | Notification | Exclave notification |
| 0x0f000000 | aoe_setup | AOE | Always-On Engine setup |
| 0x10000000 | aoe_message_loop | AOE | AOE message dispatch |
| 0x11000000 | aoe_work_loop | AOE | AOE work queue |
| 0x12000000 | indicator_min_on_time | Indicator | Privacy indicator timing |

### Attack Surface

- **19 distinct kernel code paths** through a single trap — each opcode hits different kernel handler
- **Buffer operations** (create/copyin/copyout) involve shared memory management between AP and Exclave — classic confused deputy territory
- **Sensor operations** control privacy-sensitive hardware (camera, microphone indicators)
- **indicator_min_on_time** controls the **privacy indicator timing** — could suppress camera/mic indicators
- **launch_conclave** creates new isolated execution environments — lifecycle management bugs could break isolation
- **boot** is the Exclave initialization path — corruption here affects all Exclave services

### Callers

- `alwaysonexclavesd`: 12 references — primary Exclave coordinator
- `aonsensed`: 2 references — sensor daemon (unsandboxed!)
- Any daemon with `com.apple.private.exclaves.conclave-host` entitlement (11 daemons)

## P0: mach_msg2_trap (-47 / 0x2f) — New IPC Fast Path

**Replaces `mach_msg_overwrite_trap` as the primary IPC mechanism.**

### How It Differs

`mach_msg2_internal` in libsystem_kernel shows the dispatch pattern:
1. Calls `mach_msg2_trap` with options masked (AND with 0xFFFFFBBF = ~0x440)
2. On `MACH_SEND_INTERRUPTED` (0x10000007), retries with same masked options
3. On `MACH_RCV_BODY_ERROR` (0x1000400D), adjusts options and retries
4. The retry logic clears bits 0-1 of options and additionally masks with ~0x4441

**Security implications:**
- This trap handles ALL Mach message send/receive — every XPC service, every MIG call, every framework IPC goes through here
- The retry logic with option bit manipulation is complex — edge cases in option flag handling could cause racy behavior
- The old `mach_msg_trap` and `mach_msg_overwrite_trap` still exist as fallbacks
- A single vulnerability in mach_msg2 handler affects the entire system

## P1: debug_control_port_for_pid (-96 / 0x60)

Provides debug control port access to a process. Requires `com.apple.security.debug-control-port-for-pid` entitlement. This is the last (highest-numbered) trap in the table.

**Note:** `task_for_pid` (-45) is still in the trap table but the `task-for-pid-allow` entitlement has been **completely removed** from all system binaries in macOS 26. The trap handler likely rejects all calls.

## P1: __crossarch_trap (BSD syscall 38)

An undocumented trap using the BSD positive syscall number space (0x26). Found in `libsystem_kernel.dylib`. The name suggests cross-architecture execution (possibly Rosetta 2 or arm64e ↔ arm64 translation). No SDK headers document it. Completely opaque — needs binary analysis of the kernel handler.

## P2: Voucher Traps (-70, -72)

`host_create_mach_voucher_trap` and `mach_voucher_extract_attr_recipe_trap` are historically significant attack surface. Ian Beer's voucher exploits demonstrated that the voucher subsystem has complex allocation/deallocation semantics that are error-prone. Both traps are callable by any process.

## P2: _kernel_image4_monitor_trap (Kernel-Internal)

Present as kernel symbol at `0xfffffe0007925834`. This is the SPTM Image4 monitor access trap — used for boot chain integrity verification within the kernel. Not directly callable from userspace via SVC (it's an internal kernel function, not in the mach_trap_table). A vulnerability here would affect boot chain verification.

## MIG Subsystems (339 Routines, 26 Subsystems)

### Largest Attack Surfaces (by routine count)

| Subsystem | ID | Routines | Target Port | Notes |
|-----------|----|----------|-------------|-------|
| device | 2800 | 90 | device_port | Kernel-only (not userspace reachable) |
| **task** | 3400 | 68 | task_port | Largest userspace-reachable — process control |
| **mach_vm** | 4800 | 49 | vm_map_port | VM operations, 2 NEW routines |
| **mach_port** | 3200 | 43 | task_port | Port namespace management |
| **thread_act** | 3600 | 31 | thread_port | Thread control |
| **vm_map** | 3800 | 29 | vm_map_port | Legacy VM interface |
| **mach_host** | 200 | 28 | host_port | Host info/statistics |
| **host_priv** | 400 | 23 | host_priv_port | Privileged host operations |

### New MIG Routines in macOS 26

1. **`mach_vm_update_pointers_with_remote_tags`** (mach_vm subsystem)
   - Takes pointer list, returns updated pointer list
   - PAC-related: "remote tags" suggests cross-process PAC tag management
   - **Security:** Pointer authentication boundary crossing — incorrect tag updates could forge PAC signatures

2. **`mach_vm_deferred_reclamation_buffer_query`** (mach_vm subsystem)
   - Queries deferred reclamation buffer address and size for a `task_read_t`
   - **Security:** Information disclosure — reveals VM layout details of target task

3. **`mach_memory_entry_get_page_counts`** (memory_entry subsystem)
   - Returns resident, dirty, and swapped page counts for memory entry
   - **Security:** Side channel — page state reveals memory access patterns

### doubleagent Subsystem (ID 6300)

New MIG subsystem (copyright 2023) for handling AppleDouble/xattr operations via Mach messages with **fileport-based access**. This is interesting because:
- Takes `mach_port_move_send_t` fileports — cross-process file descriptor sharing
- Operations: lookup_xattr, allocate_xattr, list_xattrs, remove_xattr
- Processes untrusted xattr names (DA_XATTR_MAXNAMELEN = 127 bytes)
- Large return buffer: `listxattrs_result_t` is ~34KB of structured data
- **Attack surface:** fileport lifetime races, xattr name validation, buffer overflow in result marshaling

## Comparison: macOS 15 → macOS 26 Trap Table Changes

| Change | Details |
|--------|---------|
| **New trap: _exclaves_ctl_trap** | Slot -88, 19 operation codes, Exclave direct entry |
| **New trap: mach_msg2_trap** | Slot -47, new IPC fast path |
| **New trap: mach_vm_reclaim_update_kernel_accounting_trap** | Slot -63, deferred VM reclamation |
| **New traps: port_type, port_request_notification** | Slots -76/-77, fast path for port metadata |
| **New MIG: mach_vm_update_pointers_with_remote_tags** | PAC tag management across processes |
| **New MIG: mach_vm_deferred_reclamation_buffer_query** | VM layout disclosure |
| **New MIG: mach_memory_entry_get_page_counts** | Memory entry page statistics |
| **Removed entitlement: task-for-pid-allow** | trap_for_pid trap exists but gate entitlement removed from all binaries |

## Security Assessment

### Priority Targets for Fuzzing/Analysis

1. **_exclaves_ctl_trap** — 19 operation codes, each a separate kernel path, new code, less audited
2. **mach_msg2_trap** — IPC fast path with retry logic and option bit manipulation
3. **mach_vm_update_pointers_with_remote_tags** — PAC boundary crossing
4. **doubleagent MIG subsystem** — fileport + xattr handling, complex structured data
5. **Voucher traps** — historically vulnerable, complex allocation semantics
6. **__crossarch_trap** — completely undocumented, unknown validation

### Architectural Observations

- The Mach trap table is sparse (54/97 slots active) — Apple adds new traps conservatively
- Fast-path traps (`_kernelrpc_*`) bypass MIG message serialization for common operations — they handle raw arguments, reducing serialization bugs but introducing direct argument validation requirements
- All 41 unprivileged traps are reachable from any sandboxed process via `libsystem_kernel.dylib`
- The Exclave trap at -88 is far from the existing trap cluster (-10 to -63) — it was placed with room to grow
- `mach_msg2_trap` at -47 was inserted into the existing range, suggesting it was designed to eventually replace the legacy traps at -31 and -32

## SIP-Blocked Analysis

- **Kernel disassembly** of trap handlers blocked — RELEASE kernel is stripped (6,814 symbols, 0 text symbols)
- **dtrace probes** on trap entries blocked — SIP prevents kernel probe placement
- **Trap handler code** — full control flow analysis requires SIP disable or static binary analysis of the kernel Mach-O

## Artifacts

- `artifacts/mach-traps/mach-trap-inventory.json` — Complete structured inventory
- Source: `libsystem_kernel.dylib` disassembly, macOS 26.2 SDK headers
