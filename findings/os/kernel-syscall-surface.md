# Kernel System Call Attack Surface — A18 Pro (MacBook Neo)

**Date:** 2026-03-12
**Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26 Tahoe (25D2140)
**Kernel:** Darwin xnu-12377.91.3~2/RELEASE_ARM64_T8140
**Phase:** 3.3 Kernel Attack Surface

## Summary

The A18 Pro kernel exposes **3 syscall entry planes**: 459 BSD syscalls (numbers up to 558), ~60 Mach traps (negative numbers), and 3 new A17+/A18-specific traps (`_exclaves_ctl_trap`, `_kernel_image4_monitor_trap`, `crossarch_trap`). The kernel is heavily stripped (6,814 symbols, no text symbols exported), SIP blocks dtrace kernel probing (0 probes returned), and 286 MACF policy callbacks enforce sandbox/MAC restrictions. The most significant new attack surfaces are the Exclave control trap (direct userspace-to-Exclave path), `mach_msg2_trap` (new fast-path IPC), and the `debug_syscall_reject` debug interface.

## 1. BSD System Call Table

### Overview
- **459 defined syscalls** (`SYS_*` defines in syscall.h)
- **SYS_MAXSYSCALL = 558** (numbers go up to 557)
- **~99 unused/reserved slots** (nosys stubs)
- **1 new syscall in macOS 26:** `SYS_funmount` (164) — new unmount variant

### High-Interest BSD Syscalls (Attack Surface)

#### Process/Identity Management
| Syscall | Number | Notes |
|---------|--------|-------|
| SYS_persona | 494 | Identity switching — process can adopt different persona |
| SYS_process_policy | 323 | Process resource control |
| SYS_terminate_with_payload | 520 | Crash with attacker-controlled data payload |
| SYS_abort_with_payload | 521 | Abort with attacker-controlled data payload |
| SYS_coalition_info | 458 | Coalition (process group) information |
| SYS_coalition_ledger | 459 | Coalition resource ledger |
| SYS_coalition_policy_set | 556 | **NEW** — Coalition policy control |
| SYS_coalition_policy_get | 557 | **NEW** — Coalition policy query |

#### Memory Management
| Syscall | Number | Notes |
|---------|--------|-------|
| SYS_memorystatus_control | 440 | Jetsam/memory pressure controls |
| SYS_memorystatus_get_level | 453 | Memory pressure level query |
| SYS_memorystatus_properties | 534 | Memory status properties |
| SYS_shared_region_map_and_slide_2_np | 536 | dyld shared cache mapping with ASLR slide |
| SYS_map_with_linking_np | 550 | **NEW** — Mapping with linking (loader primitive) |

#### Network (Skywalk Fast Path)
| Syscall | Number | Notes |
|---------|--------|-------|
| SYS_necp_match_policy | 460 | Network extension policy matching |
| SYS_necp_open | 501 | NECP session open |
| SYS_necp_client_action | 502 | NECP client action |
| SYS_nexus_open | 503 | Skywalk nexus open |
| SYS_nexus_register | 504 | Nexus provider registration |
| SYS_nexus_deregister | 505 | Nexus provider removal |
| SYS_nexus_create | 506 | Nexus instance creation |
| SYS_nexus_destroy | 507 | Nexus instance destruction |
| SYS_nexus_get_opt | 508 | Nexus option query |
| SYS_nexus_set_opt | 509 | Nexus option set |
| SYS_channel_open | 510 | Skywalk channel open |
| SYS_channel_get_info | 511 | Channel info query |
| SYS_channel_sync | 512 | Channel sync |
| SYS_channel_get_opt | 513 | Channel option query |
| SYS_channel_set_opt | 514 | Channel option set |
| SYS_necp_session_open | 522 | NECP session v2 |
| SYS_necp_session_action | 523 | NECP session action v2 |

#### File/IO (Guarded FDs)
| Syscall | Number | Notes |
|---------|--------|-------|
| SYS_guarded_open_np | 441 | Open with guard token |
| SYS_guarded_close_np | 442 | Close with guard token verification |
| SYS_guarded_kqueue_np | 443 | Guarded kqueue |
| SYS_guarded_open_dprotected_np | 484 | Data-protected guarded open |
| SYS_guarded_write_np | 485 | Guarded write |
| SYS_guarded_pwrite_np | 486 | Guarded positioned write |
| SYS_guarded_writev_np | 487 | Guarded vector write |

#### Debug/Diagnostic
| Syscall | Number | Notes |
|---------|--------|-------|
| SYS_debug_syscall_reject | 547 | **Syscall rejection debug interface** |
| SYS_debug_syscall_reject_config | 548 | **Syscall rejection config** |
| SYS_os_fault_with_payload | 529 | Fault injection with payload |
| SYS_grab_pgo_data | 493 | PGO data extraction |
| SYS_record_system_event | 552 | **NEW** — System event recording |
| SYS_objc_bp_assist_cfg_np | 535 | **NEW** — ObjC breakpoint assist |

#### DMG/Filesystem (New)
| Syscall | Number | Notes |
|---------|--------|-------|
| SYS_funmount | 164 | **NEW in macOS 26** — unmount variant |
| SYS_graftdmg | 549 | **NEW** — DMG grafting |
| SYS_ungraftdmg | 555 | **NEW** — DMG ungrafting |
| SYS_clonefileat | 462 | File cloning |
| SYS_freadlink | 551 | **NEW** — Read link by FD |

#### Scheduler
| Syscall | Number | Notes |
|---------|--------|-------|
| SYS_work_interval_ctl | 499 | Scheduler work interval control |
| SYS_tracker_action | 546 | **NEW** — Tracking action |

### Syscall Filtering Infrastructure
The kernel exports syscall filtering primitives:
- `proc_get_syscall_filter_mask` — read per-process syscall filter
- `proc_set_syscall_filter_callbacks` — register filter callbacks
- `proc_set_syscall_filter_index` — set filter index for process
- `proc_set_syscall_filter_mask` — write per-process syscall filter

These are used by Sandbox/MACF to restrict which syscalls a process can invoke.

## 2. Mach Trap Table

### Overview
~60 Mach traps accessible via negative syscall numbers. These bypass BSD entirely and go directly into the Mach kernel.

### VM/Memory Traps (Fast-Path Kernel RPCs)
| Trap | Notes |
|------|-------|
| `_kernelrpc_mach_vm_allocate_trap` | Kernel RPC: allocate VM |
| `_kernelrpc_mach_vm_deallocate_trap` | Kernel RPC: free VM |
| `_kernelrpc_mach_vm_map_trap` | Kernel RPC: map VM |
| `_kernelrpc_mach_vm_protect_trap` | Kernel RPC: change VM protection |
| `_kernelrpc_mach_vm_purgable_control_trap` | Kernel RPC: purgeable control |
| `mach_vm_reclaim_update_kernel_accounting_trap` | **Newer** — VM reclaim accounting |

### Port Traps (14 Fast-Path Port RPCs)
| Trap | Notes |
|------|-------|
| `_kernelrpc_mach_port_allocate_trap` | Allocate port |
| `_kernelrpc_mach_port_construct_trap` | Construct port with options |
| `_kernelrpc_mach_port_deallocate_trap` | Deallocate port |
| `_kernelrpc_mach_port_destruct_trap` | Destruct port |
| `_kernelrpc_mach_port_extract_member_trap` | Extract from port set |
| `_kernelrpc_mach_port_get_attributes_trap` | Get port attributes |
| `_kernelrpc_mach_port_guard_trap` | Guard port (guarded Mach ports) |
| `_kernelrpc_mach_port_insert_member_trap` | Insert into port set |
| `_kernelrpc_mach_port_insert_right_trap` | Insert port right |
| `_kernelrpc_mach_port_mod_refs_trap` | Modify reference count |
| `_kernelrpc_mach_port_move_member_trap` | Move port set member |
| `_kernelrpc_mach_port_request_notification_trap` | Request notification |
| `_kernelrpc_mach_port_type_trap` | Query port type |
| `_kernelrpc_mach_port_unguard_trap` | Unguard port |

### Messaging Traps
| Trap | Notes |
|------|-------|
| `mach_msg_trap` | Legacy message send/receive |
| `mach_msg_overwrite_trap` | Message with overwrite |
| `mach_msg2_trap` | **NEW fast-path** — primary IPC, critical audit target |
| `mach_reply_port` | Allocate reply port |

### Task/Thread/Host Traps
| Trap | Notes |
|------|-------|
| `task_self_trap` | Get task port |
| `task_for_pid` | Restricted — get task for PID |
| `task_name_for_pid` | Get task name port |
| `pid_for_task` | Get PID from task |
| `task_dyld_process_info_notify_get_trap` | **Newer** — dyld process info |
| `host_self_trap` | Get host port |
| `host_create_mach_voucher_trap` | Create Mach voucher |
| `thread_self_trap` | Get thread port |
| `thread_switch` | Context switch hint |
| `thread_get_special_reply_port` | Get special reply port |
| `debug_control_port_for_pid` | **Restricted** — debug port |

### Timer Traps
| Trap | Notes |
|------|-------|
| `mk_timer_create_trap` | Create kernel timer |
| `mk_timer_arm_trap` | Arm timer |
| `mk_timer_arm_leeway_trap` | Arm with leeway |
| `mk_timer_cancel_trap` | Cancel timer |
| `mk_timer_destroy_trap` | Destroy timer |

### Semaphore Traps (7)
`semaphore_signal_trap`, `semaphore_signal_all_trap`, `semaphore_signal_thread_trap`, `semaphore_wait_trap`, `semaphore_wait_signal_trap`, `semaphore_timedwait_trap`, `semaphore_timedwait_signal_trap`

### Misc Traps
| Trap | Notes |
|------|-------|
| `mach_timebase_info_trap` | Timebase info |
| `mach_wait_until_trap` | Wait until time |
| `mach_generate_activity_id` | Activity ID generation |
| `mach_voucher_extract_attr_recipe_trap` | Voucher attribute extraction |
| `iokit_user_client_trap` | **IOKit external method fast path** |
| `clock_sleep_trap` | Clock-based sleep |
| `pfz_exit` | Preemption-free zone exit |
| `swtch` / `swtch_pri` | Thread yield |
| `macx_swapon/off/triggers/suspend/recovery` | Swap file management |

### A18 Pro / SPTM-Specific Traps (NEW)
| Trap | Notes |
|------|-------|
| **`_exclaves_ctl_trap`** | **Exclave control — direct userspace-to-Exclave entry point. Most significant new attack surface on A17+/A18.** |
| **`_kernel_image4_monitor_trap`** | **SPTM Image4 monitor — secure boot chain verification from userspace** |
| **`crossarch_trap`** | **Cross-architecture trap — purpose TBD, likely Rosetta or heterogeneous compute** |

## 3. SPTM/TXM/Exclave Kernel Symbols

### SPTM (Secure Page Table Monitor)
- `sptm_retype` — page retype operation
- 13 `sptm_cputrace_*` functions — CPU tracing carveout management
- Replaces PPL (Page Protection Layer) from older Apple Silicon

### Legacy PPL References
- `pmap_claim_reserved_ppl_page`, `pmap_free_reserved_ppl_page` — legacy names retained
- `nvme_ppl_get_desc` — NVMe PPL descriptor (data-at-rest encryption)

### Exclave Kernel Exports (7)
| Symbol | Purpose |
|--------|---------|
| `exclaves_register_xrt_hosted_callbacks` | Register XRT (Exclave Runtime) callbacks |
| `exclaves_get_status` | Query Exclave status |
| `exclaves_sensor_start` | Start Exclave sensor |
| `exclaves_sensor_stop` | Stop Exclave sensor |
| `exclaves_sensor_status` | Query sensor status |
| `exclaves_sensor_tick_rate` | Sensor tick rate |
| `exclaves_display_healthcheck_rate` | Display healthcheck rate |

Exclaves use a dedicated Mach trap (`_exclaves_ctl_trap`), NOT BSD syscalls.

## 4. MACF (MAC Framework) Policy Callbacks

**286 total MACF callbacks** across the kernel — these are the hooks that Sandbox, AMFI, and other MAC policies use to enforce security.

### Callback Distribution by Category
| Category | Count | Notable Hooks |
|----------|-------|---------------|
| vnode | 58 | File access, exec, rename, link, mount |
| proc | 36 | Fork, exec, signal, wait, resource limits |
| file | 16 | Open, close, read, write, ioctl, mmap |
| mount | 17 | Mount, unmount, fsctl, check labels |
| socket | 14 | Create, bind, connect, listen, send, receive |
| system | 13 | Reboot, swapon, sysctl, audit, MIG |
| cred | 9 | Credential check, label management |
| sysvsem | 8 | SysV semaphore operations |
| sysvshm | 8 | SysV shared memory operations |
| sysvmsg | 6 | SysV message queue operations |
| devfs | 6 | Device filesystem operations |
| pipe | 6 | Pipe operations |
| posixsem | 6 | POSIX semaphore operations |
| posixshm | 6 | POSIX shared memory operations |
| exc_action | 5 | Mach exception handling |
| iokit | 5 | IOKit check open, property get/set |
| graft | 4 | DMG grafting (new) |
| kext | 3 | Kext load/unload/query |
| thread | 2 | Thread user/cross-policy |
| necp | 2 | Network extension content policy |
| skywalk | 2 | Skywalk networking |
| pty | 2 | Pseudo-terminal |

### Key MACF Hooks for Sandbox Escape Research
- `mac__call__proc_check_syscall_unix` — BSD syscall filter
- `mac__call__proc_check_syscall_mac` — MAC syscall filter
- `mac__call__iokit_check_open` — IOKit device open filter
- `mac__call__proc_check_mach_trap` — Mach trap filter (if present)
- `mac__call__vnode_check_exec` — Execution filter

## 5. Platform/Diagnostic Subsystems

### kdebug (Kernel Debug Tracing)
10 exported symbols: `kdebug_debugid_enabled`, `kdebug_enable`, `kdebug_register_coproc`, `kdebug_trace`, `kdebug_trace_string`, `kdebug_trace64`, `kdebug_typefilter`, `kdebug_vnode`, `kdebug_using_continuous_time`, `kdebug_lookup_gen_events`

### kpc (Performance Counter Access)
9 exported symbols: `kpc_get_config`, `kpc_get_cpu_counters`, `kpc_get_running`, `kpc_get_shadow_counters`, `kpc_set_config`, `kpc_set_running`, `kpc_register_pm_handler`, `kpc_reserve_pm_counters`, `kpc_release_pm_counters`

### Authorization
- `csr_check` — SIP status check
- 20+ `kauth_*` functions for credential and authorization management
- `kauth_authorize_action`, `kauth_authorize_process` — main authorization entry points

## 6. Kernel Binary Analysis Constraints

| Constraint | Impact |
|-----------|--------|
| Stripped kernel | Only 6,814 symbols (no text symbols), no function addresses |
| SIP enabled | dtrace returns 0 probes for syscall/mach_trap providers |
| No /dev/kmem | No physical memory read from userspace |
| SPTM protected | Page tables under SPTM, no runtime kernel modification |
| 0 MIG `_X_` routines visible | MIG subsystems not in symbol table — needs disassembly |

To enumerate MIG subsystems, IOKit external methods, and detailed Mach trap handlers, binary disassembly (Ghidra/IDA) of the kernel would be required.

## 7. Security-Critical Findings

### P0: `_exclaves_ctl_trap` — New Exclave Entry Point
Direct userspace-to-Exclave Mach trap. This is the most significant new kernel attack surface on A17+/A18. Any bug here could bridge the AP/Exclave boundary. Not filtered through BSD syscall table — bypasses standard syscall filtering. 7 Exclave kernel exports suggest active sensor and display healthcheck interfaces.

### P0: `mach_msg2_trap` — New IPC Fast Path
The new Mach message fast path replaces `mach_msg_overwrite_trap` for most IPC. A bug here affects ALL Mach IPC — every daemon, framework, and XPC service. Critical audit target.

### P1: `debug_syscall_reject` (547/548) — Debug Interface in Production
Syscall rejection debug interface shipped in production kernel. Could be used to probe or manipulate the kernel's syscall filtering mechanism. Needs entitlement investigation.

### P1: `_kernel_image4_monitor_trap` — SPTM Image4 Access
Userspace access to SPTM Image4 monitor for secure boot verification. Bugs here could affect boot chain integrity verification.

### P1: 286 MACF Callbacks — Wide Hook Surface
286 policy callbacks create a large interposition surface. Each callback is a potential confused deputy — MAC policies must correctly validate all parameters. The `proc_check_syscall_unix/mac` hooks are the gateway for sandbox syscall restrictions.

### P2: Skywalk Syscalls (503-514) — Kernel Networking Fast Path
12 dedicated syscalls for Skywalk nexus/channel operations. These provide direct kernel networking access, bypassing traditional socket layer protections. Combined with the ~20 DataQueues found in Phase 3.2.

### P2: `crossarch_trap` — Unknown Purpose
Cross-architecture trap with unclear purpose (Rosetta? heterogeneous compute?). Undocumented = under-audited.

### P2: Coalition Policy Syscalls (556/557) — New
`coalition_policy_set/get` are new in macOS 26. Coalition manipulation could affect process group resource allocation and jetsam behavior.

### P2: DMG Graft Syscalls (549/555) — New
`graftdmg/ungraftdmg` are new filesystem primitives for DMG manipulation. 4 MACF graft hooks added, suggesting security sensitivity.

## 8. Attack Surface Summary

| Entry Plane | Count | Filtering | Key Targets |
|-------------|-------|-----------|-------------|
| BSD syscalls | 459 (558 max) | MACF proc_check_syscall_unix, per-process filter mask | persona, memorystatus, Skywalk (12), debug_syscall_reject |
| Mach traps | ~60 | MACF (limited), task port access | `_exclaves_ctl_trap`, `mach_msg2_trap`, `_kernel_image4_monitor_trap` |
| IOKit trap | 1 | IOKit matching, entitlements | `iokit_user_client_trap` (fast path to 240 unprotected UserClients) |
| MACF callbacks | 286 | N/A (they ARE the filters) | iokit_check_open, proc_check_syscall, vnode_check_exec |
| Platform diag | 19+ (kdebug+kpc) | Entitlements | kpc_set_config (PMC access), kdebug_trace |
| Exclave exports | 7 | Unknown | sensor_start/stop, display_healthcheck |

---
*Collected: 2026-03-12 on MacBook Neo (Mac17,5), A18 Pro (t8140), macOS 26 Tahoe 25D2140*
*Kernel: xnu-12377.91.3~2/RELEASE_ARM64_T8140*
