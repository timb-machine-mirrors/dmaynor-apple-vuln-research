# Exotic Kernel Syscall Interface Probing — Phase 18.1

**Date:** 2026-03-13
**Target:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Scope:** Undocumented/exotic syscalls, Mach info flavors, thread scheduling manipulation

---

## Summary

Probed 7 exotic syscall families + Mach info APIs from unprivileged (UID 501). Found:
- **2 new security-relevant findings** (RT scheduling, thread priority escalation)
- **1 ASLR info leak** (shared cache base — by design, but cross-process)
- **1 side-channel** (memory pressure level)
- **4 properly hardened surfaces** (memorystatus, kas_info, coalition, persona)
- **2 kill-on-call syscalls** (SIGSYS on deprecated interfaces)
- **Rich Mach info surface** (33 task_info flavors, 4 thread_info, 12 host_info/statistics)

---

## Finding 1: Real-Time Thread Scheduling from Unprivileged

**Severity: MEDIUM** | **CVSS 5.3** (AV:L/AC:L/PR:N/UI:N/S:U/C:N/I:N/A:H)

### What
Unprivileged processes can set **THREAD_TIME_CONSTRAINT_POLICY** to achieve hard real-time scheduling on macOS 26, bypassing normal scheduler fairness.

### How
```c
thread_time_constraint_policy_data_t policy;
policy.period = 48000;       // 48kHz audio rate
policy.computation = 24000;   // 50% of period
policy.constraint = 48000;    // hard deadline
policy.preemptible = 0;       // non-preemptible!
thread_policy_set(mach_thread_self(), THREAD_TIME_CONSTRAINT_POLICY,
                  (thread_policy_t)&policy, THREAD_TIME_CONSTRAINT_POLICY_COUNT);
// Returns KERN_SUCCESS
```

### Constraints Tested
| Configuration | Period | Result |
|---|---|---|
| Audio 48kHz non-preempt | 48000 | **SUCCESS** |
| 1ms RT hard deadline | 1000000 | **SUCCESS** |
| Standard 10ms RT | 10000000 | INVALID ARG |
| 100ms RT relaxed | 100000000 | INVALID ARG |
| All zeros | 0 | INVALID ARG |
| Minimum period=1 | 1 | INVALID ARG |

The kernel validates that `period ≤ ~1M` and `computation ≤ constraint ≤ period`. Sub-millisecond and audio-rate RT scheduling succeeds.

### Security Implications
- **CPU starvation DoS**: Non-preemptible RT thread blocks all lower-priority work including system services
- **Timing attacks**: RT thread gets deterministic scheduling, improving timing side-channel precision
- Combined with `THREAD_PRECEDENCE_POLICY(65535)` → maximum scheduling priority from unprivileged

### Also: THREAD_PRECEDENCE_POLICY Accepts All Values
```
importance=-127 → SUCCESS
importance=0    → SUCCESS
importance=63   → SUCCESS
importance=255  → SUCCESS
importance=1000 → SUCCESS
importance=65535 → SUCCESS
```
No bounds checking. Any unprivileged process can set arbitrary thread importance.

---

## Finding 2: Shared Cache Base Address Readable (ASLR Partial Bypass)

**Severity: LOW** | **CVSS 3.3** (by design, but enables exploit chains)

### What
`shared_region_check_np` (syscall 294) returns the dyld shared cache base address from unprivileged.

### Details
```
shared_region_check_np → base=0x19de9c000
_dyld_get_shared_cache_range → 0x19de9c000, len=0x15af24000 (5551.1 MB)
```

Symbol resolution from leaked base:
- `printf` @ offset 0x394638
- `malloc` @ offset 0x2d1ce8
- `objc_msgSend` @ offset 0x8d800

### Security Implications
- **Per-boot randomization**: Same base across all processes (verified via fork)
- **Cross-process ASLR bypass**: Knowing base + offsets = resolve any shared cache symbol
- This is **by design** (dyld uses it), but combined with other vulnerabilities, it eliminates shared library ASLR as a defense
- On macOS, process-level ASLR (main binary + heap) still varies, so this alone is not sufficient for exploitation
- On iOS, this is also accessible and represents the same ASLR reduction

---

## Finding 3: Memory Pressure Level Readable (Side-Channel)

**Severity: INFO**

### What
`memorystatus_get_level` (syscall 453) returns current system memory pressure as integer (0-100) from unprivileged.

### Details
```
memorystatus_get_level → SUCCESS, level=77
```
Polled 10 times over 1 second: consistently 77 (stable under normal load).

### Security Implications
- Enables monitoring of system memory state from sandboxed process
- Could detect when specific applications are running (memory signature)
- Low value on its own, but useful as a primitive in timing attacks

---

## Finding 4: Rich Mach Info Surface (33+ Task Info Flavors)

**Severity: INFO**

### Accessible Information from Own Task
| Source | Flavors | Data |
|---|---|---|
| task_info | 21 flavors (1-7, 10, 13, 15-23, 25-26, 28, 32-33) | VM stats, timing, memory regions, policy |
| thread_info | 4 flavors (3-5, 11) | Scheduling, timing, identifier, QoS |
| host_info | 7 flavors (1, 3, 5, 7-9, 11-12) | CPU topology, page size, memory size |
| host_statistics | 6 regular + 6 64-bit | VM stats, CPU load, per-core ticks |

### Notable Accessible Data
- **Per-CPU utilization** (10 cores individually): user/sys/idle tick counts
- **VM statistics**: free/active/inactive/wired/compressed page counts, pageins/outs, compressions
- **Task VM info**: virtual_size, region_count, phys_footprint, min/max address
- **Thread identifier**: thread_id, thread_handle (pthread TSD pointer), dispatch_qaddr
- **host_info flavor 9**: 68 words of system configuration data

### thread_handle Analysis
- Main thread: `handle=0x20a63b1e0` (pthread TSD area in userspace)
- pthreads: `handle=0x16d13f0e0` (stack/TSD area)
- These are **userspace pointers**, NOT kernel pointers — no kernel address leak

---

## Properly Hardened Surfaces

### memorystatus_control (syscall 440) — ALL BLOCKED
All 20 tested commands return EPERM from unprivileged:
- GET_PRIORITY_LIST, GET_JETSAM_SNAPSHOT, GET_PRESSURE_STATUS
- SET_JETSAM_HIGH_WATER_MARK, SET_JETSAM_TASK_LIMIT
- SET_PROCESS_IS_MANAGED, PRIVILEGED_LISTENER_ENABLE
- Cross-process operations (launchd) also EPERM
- `memorystatus_available_memory` (534) returns SUCCESS but 0 bytes (no data)

**Assessment:** Jetsam manipulation is properly privilege-gated. No unprivileged access to process priorities or memory limits.

### kas_info (syscall 439) — ALL BLOCKED
All 4 selectors return EPERM. **KASLR kernel text slide NOT leaked from unprivileged.**

### persona (syscall 494) — GATED
- GET (current persona) → EPERM
- INFO/PIDINFO → ESRCH (no persona for any process — feature not in use on macOS)
- ALLOC → ENOSYS (function not implemented)
- PALLOC/DEALLOC → EPERM
- FIND → EPERM
- No persona switching possible from unprivileged

### coalition (syscalls 458-459) — ALL BLOCKED
- coalition_info: ESRCH for all flavors (wrong first arg — needs coalition ID)
- coalition create/terminate/reap: all EPERM
- coalition_ledger: EPERM
- coalition_policy_get/set: EPERM

### work_interval_ctl (syscall 499) — BLOCKED
All flag combinations return ENOTSUP via raw syscall.
C API (`work_interval_create`) returns EPERM.
**Note:** The thread_policy_set RT scheduling bypass (Finding 1) achieves similar effect.

### grab_pgo_data (syscall 493) — BLOCKED
All 4 flag combinations return EPERM. No PGO data extraction from unprivileged.

### shared_region_map_and_slide_2_np (syscall 536)
Returns SUCCESS with zero args but is a no-op (no mappings provided = nothing mapped). Not exploitable.

---

## Kill-on-Call Syscalls (SIGSYS)

The following syscall numbers cause immediate process termination via **SIGSYS (signal 12)**:

| Syscall | Number | Purpose |
|---|---|---|
| proc_rlimit_control | 370 | Process resource limits |
| pid_hibernate | 435 | Process hibernation |

These are either deprecated or actively blocked by macOS Mandatory Access Control. The kernel sends SIGSYS rather than returning an error — process dies instantly. Not exploitable for DoS (only kills caller).

---

## Comparison with Neo (A18 Pro)

| Interface | Air M5 | Neo (A18 Pro) |
|---|---|---|
| memorystatus_control | All EPERM | Expected same |
| kas_info (KASLR slide) | EPERM | EPERM (confirmed Phase 14.2) |
| shared_region_check_np | SUCCESS (cache base) | Expected same (dyld shared) |
| memorystatus_get_level | SUCCESS (level=77) | Expected same |
| THREAD_TIME_CONSTRAINT_POLICY | **RT scheduling SUCCESS** | Not tested — likely same |
| THREAD_PRECEDENCE_POLICY | All values accepted | Not tested — likely same |
| persona | ESRCH/EPERM | Not tested |
| Per-CPU load info | 10 CPUs accessible | Expected accessible (6 CPUs) |

---

## Attack Chain Relevance

### Finding 1 (RT Scheduling) combined with Finding 2 (Shared Cache Base):
1. Leak shared cache base via `shared_region_check_np`
2. Compute gadget addresses from known offsets
3. Set RT thread priority via `THREAD_TIME_CONSTRAINT_POLICY`
4. Execute timing attack with deterministic scheduling
5. Use RT + max precedence for CPU starvation DoS

### Finding 3 (Memory Pressure) as side-channel amplifier:
- Monitor `memorystatus_get_level` to detect when target app is active
- Combined with per-CPU load info → detect process activity patterns

---

## Tools Used
- `exotic_syscall_probe.c` — Initial syscall sweep (7 families)
- `deep_probe.c` — Deep investigation of interesting findings
- `info_leak_deep.c` — ASLR leak, thread handle, priority escalation, Mach info sweep

---

---

## Phase 18.2: kperf/kdebug/stackshot Probing

### kperf/kpc — Properly Gated
| Sysctl | Read | Write | Notes |
|---|---|---|---|
| kperf.sampling | EPERM | - | Sampling control blocked |
| kpc.counting | EPERM | EPERM | Counter enable blocked |
| kpc.config_count | **SUCCESS: 0** | - | Returns count but 0 (no counters configured) |
| kpc.counter_count | **SUCCESS: 0** | - | Same — readable but no data |
| kpc.counters | EPERM | - | Counter values blocked |
| kpc.config | EPERM | - | Counter config blocked |
| kpc.force_all_ctrs | - | EPERM | Force counters blocked |

**Assessment:** Hardware performance counters are properly privilege-gated. The config/counter count sysctls succeed but return 0 (no counters enabled). No performance counter side-channel from unprivileged.

### kdebug — Partial Access
- `kdebug_signpost()` → **SUCCESS (ret=0)** — Can write kernel debug trace events from unprivileged
- `kern.kdebug_typefilter` → ENOENT (not configured)
- `kern.kdebug_control` → ENOENT (not configured)

**Security note:** `kdebug_signpost` allows unprivileged injection of trace events into the kernel debug buffer. If an attacker can influence when a privileged tool reads the trace buffer, this could be used for log injection/confusion. Low severity on its own.

### stackshot — Properly Gated
All flag combinations return EPERM. No kernel stack snapshots from unprivileged.

### Mach Processor Info
| Flavor | Result | Data |
|---|---|---|
| PROCESSOR_BASIC_INFO | **SUCCESS** | 10 CPUs, per-CPU type/subtype/running state |
| PROCESSOR_CPU_LOAD_INFO | **SUCCESS** | Per-CPU user/sys/idle tick counts |
| PROCESSOR_PM_REGS_INFO | DENIED | Power management registers blocked |
| PROCESSOR_TEMPERATURE | DENIED | Thermal info blocked |

**Security note:** PROCESSOR_BASIC_INFO reveals CPU microarchitecture details (cpu_type=0x100000c, subtype=0x2) useful for fingerprinting. PROCESSOR_CPU_LOAD_INFO is a well-known side-channel primitive.

### ARM Feature Flags (M5 T8142)
Full feature set readable via `hw.optional.arm.FEAT_*`:
- **Security features**: FEAT_FPAC (strongest PAC), FEAT_BTI, FEAT_MTE+MTE2+MTE4, FEAT_CSV2+CSV3
- **Crypto**: AES, SHA1/256/512/3, PMULL, CRC32
- **Matrix**: FEAT_SME+SME2 (Scalable Matrix Extension)
- **Missing**: FEAT_SPECRES (no speculative load resolution), FEAT_SSBS (no speculative store bypass)
- **cpufamily**: 0x1d5a87e8, cpusubfamily: 0x2

### Clock Services
All three Mach clock services accessible from unprivileged:
- SYSTEM_CLOCK (port 0x1f03)
- CALENDAR_CLOCK (port 0x0b03)
- REALTIME_CLOCK (port 0x1f03, same as SYSTEM)

**Assessment:** Expected — clock access is standard. Useful for high-resolution timing in side-channel attacks.

---

## Phase 18.3: Process Manipulation Primitives

### Exception Port Manipulation
- **task_set_exception_ports → SUCCESS** — Can set own task exception ports for BAD_ACCESS, BAD_INSTRUCTION
- **thread_set_exception_ports → SUCCESS** — Can set per-thread exception ports
- Cross-process exception ports require task_for_pid (denied)
- Existing ports: mask 0x13fe (most exceptions) with NULL port (default), mask 0x800 (EXC_RESOURCE) with port 0x120f

**Security note:** Exception port control on own task enables anti-debugging (intercept debugger exceptions), crash interception (prevent crash reports), and controlled exception handling (useful for exploit reliability). This is expected behavior on macOS (used by JIT engines, debuggers).

### Thread State Manipulation
| Operation | Result | Notes |
|---|---|---|
| thread_get_state (ARM_THREAD_STATE64) | SUCCESS | PC, LR, SP, FP, x0-x17, CPSR readable |
| thread_create + thread_set_state | **SUCCESS** | Can create thread and set PC to arbitrary address |
| ARM_DEBUG_STATE64 | SUCCESS | 130 words readable (all zero = no breakpoints set) |
| ARM_NEON_STATE64 | SUCCESS | 132 words of SIMD register state |

**Security note:** `thread_create` + `thread_set_state` allows creating threads with arbitrary register state within own process. Combined with MAP_JIT, this is a complete JIT execution primitive. Combined with the shared cache base leak, gadget addresses are computable. On its own, this is expected behavior for JIT engines.

### VM Operations
| Operation | Result | Notes |
|---|---|---|
| vm_remap (self→self) | **SUCCESS** | Write-through verified, cur_prot=RW, max_prot=RWX |
| vm_protect(RWX) | **DENIED** | Protection failure — W^X enforced |
| vm_protect(R-X) | SUCCESS | Read-execute allowed |
| mmap(MAP_JIT) | **SUCCESS** | W^X bypass via JIT region |
| pthread_jit_write_protect toggle | **SUCCESS** | Write/execute switching works |
| JIT code execution | **SUCCESS** | RET instruction runs from JIT page |

**W^X on M5:**
- Direct RWX mapping blocked by kernel
- MAP_JIT provides sanctioned W^X bypass with `pthread_jit_write_protect_np` toggle
- This is by design for JIT engines (JavaScriptCore, etc.)
- Max protection on allocated pages includes X (rwx), so new allocations can be made executable

### Memory Layout (First 10 Regions)
```
0x0001005f0000  16 KB  r-x/r-x  (text)
0x0001005f4000  16 KB  r--/rw-  (const data)
0x0001005f8000  16 KB  r--/r--  (read-only)
0x0001005fc000  32 KB  rw-/rwx  (data, max=rwx!)
0x000100604000  32 KB  r--/r--
0x00010060c000  16 KB  r--/r--
0x000100610000 256 KB  rw-/rwx  (heap area, max=rwx)
0x000100650000  16 KB  rw-/rwx
0x000100654000  16 KB  rw-/rwx
0x000100844000 384 KB  ---/---  (guard page)
```

**Note:** Multiple regions have `max_protection = rwx` — they CAN be made executable via `vm_protect`. The W^X policy only blocks simultaneous W+X, not sequential W then X.

### posix_spawn Flags
| Flag | Result |
|---|---|
| POSIX_SPAWN_RESETIDS (0x01) | SUCCESS |
| POSIX_SPAWN_SETPGROUP (0x02) | SUCCESS |
| POSIX_SPAWN_SETSIGDEF (0x08) | SUCCESS |
| POSIX_SPAWN_SETSIGMASK (0x10) | SUCCESS |
| POSIX_SPAWN_SETEXEC (0x40) | Not tested (replaces process) |
| _POSIX_SPAWN_DISABLE_ASLR (0x200) | Not tested (may be blocked) |

### Task Special Ports
| Port | Access | Value |
|---|---|---|
| TASK_KERNEL_PORT | **DENIED (kr=53)** | — |
| TASK_HOST_PORT | SUCCESS | 0x0b03 |
| TASK_BOOTSTRAP_PORT | SUCCESS | 0x1013 |
| TASK_AUDIT_PORT | SUCCESS | 0x080f |
| TASK_ACCESS_PORT | DENIED (kr=4) | — |
| TASK_DEBUG_CONTROL_PORT | DENIED (kr=4) | — |
| TASK_RESOURCE_NOTIFY_PORT | SUCCESS | 0x1203 |
| task_set ACCESS/DEBUG ports | DENIED | — |

**Security note:** TASK_KERNEL_PORT returns kr=53 (KERN_DENIED) — this is the post-macOS 11 hardening where task ports are immovable. HOST, BOOTSTRAP, AUDIT, and RESOURCE_NOTIFY ports are accessible as expected.

---

## Artifacts
- `artifacts/air-m5/exotic-syscall-probe-output.txt`
- `artifacts/air-m5/deep-syscall-probe-output.txt`
- `artifacts/air-m5/info-leak-deep-output.txt`
- `artifacts/air-m5/kperf-probe-output.txt`
- `artifacts/air-m5/process-probe-output.txt`
