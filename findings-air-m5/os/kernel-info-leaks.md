# Kernel Info Leak Enumeration — Air M5 Phase 14.2

## Summary

Systematic probing of kernel information interfaces accessible from unprivileged userspace (UID 501). Tested sysctl, proc_info, Mach host_info, and device file access.

**Finding:** macOS 26 has strong cross-process isolation. proc_info only shows own-UID processes. task_for_pid denied for all targets. Device files (/dev/kmem, /dev/mem) denied. However, **system-wide VM statistics and per-CPU load data are fully accessible from unprivileged** — usable as side-channel primitives.

## Sysctl Analysis

### Accessible Sensitive Sysctls

| Sysctl | Value | Risk |
|--------|-------|------|
| `kern.version` | Full kernel build string with date, xnu version | Device fingerprinting |
| `kern.uuid` | 89823675-9305-340C-9A72-8275EBEE9FC0 | Persistent kernel UUID |
| `kern.bootsessionuuid` | 7809C29F-D5B9-479B-B737-CF7FB11DBC26 | Per-boot session tracking |
| `kern.hostname` | Davids-MacBook-Air.local | PII / device identification |
| `kern.osversion` | 25D2128 | Exact build number |
| `hw.model` | Mac17,3 | Hardware model |
| `hw.targettype` | J813 | Board target type |
| `machdep.cpu.brand_string` | Apple M5 | CPU identification |
| `security.mac.sandbox.sentinel` | .sb-29869577 | Sandbox instance identifier |

### CPU Topology Exposed

Full CPU architecture readable from unprivileged:
- 10 cores: 4 P-cores (perflevel0) + 6 E-cores (perflevel1)
- P-core L1D: 128KB, L2: 16MB
- E-core L1D: 64KB, L2: 6MB
- MTE, MTE2, MTE4, BTI, FPAC, SME, SME2 all confirmed

### Denied Sysctls (correct behavior)

| Sysctl | Status |
|--------|--------|
| `kern.aslr` | Not found |
| `kern.nx` | Not found |
| `kern.slide` | Returns 1 (boolean "ASLR enabled", NOT actual slide) |
| `hw.cpufrequency_max` | Not found |

## proc_info Analysis

### Process Visibility

| Category | Count | Notes |
|----------|-------|-------|
| Total visible (proc_listallpids) | 960 | |
| Info accessible (PROC_PIDTBSDINFO) | 570 | All own UID (501) |
| Root processes accessible | **0** | Properly isolated |
| Other-UID processes accessible | **0** | Properly isolated |

**Strong isolation:** proc_info completely restricts cross-UID access. Cannot enumerate root daemons, read their task info, fd lists, or memory regions.

### Self-Process Info Flavors

| Flavor | Status | Notes |
|--------|--------|-------|
| PROC_PIDTBSDINFO | OK (136 bytes) | Basic process info |
| PROC_PIDTASKINFO | OK (96 bytes) | Task stats |
| PROC_PIDTASKALLINFO | OK (232 bytes) | Combined |
| PROC_PIDTHREADINFO | DENIED | Thread details blocked |
| PROC_PIDLISTTHREADS | OK (8 bytes) | Thread IDs only |
| PROC_PIDREGIONINFO | OK (96 bytes) | VM region info |
| PROC_PIDREGIONPATHINFO | OK (1272 bytes) | VM regions with paths |
| PROC_PIDVNODEPATHINFO | OK (2352 bytes) | Vnode paths |
| PROC_PIDPATHINFO | DENIED | Process path blocked |
| PROC_PIDLISTFDS | OK (24 bytes) | File descriptors |

### Cross-Process Access: FULLY BLOCKED

- Cannot read fd lists of root processes
- Cannot read memory regions of other processes
- Cannot get task info for other UIDs
- `proc_pid_rusage(launchd)` denied

## Mach Host Info Analysis

### Accessible from Unprivileged

| Interface | Status | Data |
|-----------|--------|------|
| HOST_BASIC_INFO | **OK** | max_cpus=10, memory=24576MB, cpu_type/subtype |
| HOST_VM_INFO64 | **OK** | Full VM statistics (see below) |
| HOST_LOAD_INFO | **OK** | System load averages |
| HOST_CPU_LOAD_INFO | **OK** | Aggregate CPU ticks |
| HOST_SCHED_INFO | **OK** | Scheduler parameters |
| host_processor_info | **OK** | **Per-CPU tick counts** |

### VM Statistics — Side-Channel Primitive

All system-wide memory statistics accessible from unprivileged:

```
free=1947 MB, active=9764 MB, inactive=9644 MB, wired=2038 MB
pageins=871131, pageouts=4176, faults=64937784, cow=9501437
compressions=93351, decompressions=14364, swapins=0, swapouts=0
zero_fill=20817145, reactivations=212229, purges=293949
```

**Security implications:**
- Can observe memory pressure changes from other processes' activity
- Page fault counter (`faults`) changes reflect system-wide memory access patterns
- Compression/decompression counts leak memory pressure events
- Combined with timing, enables memory activity side-channel attacks

### Per-CPU Load Info — Timing Side-Channel Primitive

Per-CPU tick counts accessible for all 10 CPUs:

```
CPU0: user=117576 sys=54803 idle=895152 nice=0
CPU1: user=95378 sys=42486 idle=930717 nice=0
...
```

**Security implications:**
- Can determine which CPUs are active/idle
- Can observe sudden load changes (e.g., crypto operation starting)
- Combined with CPU pinning, enables coarse-grained activity monitoring
- macOS does NOT restrict per-CPU statistics unlike iOS

### Denied (correct behavior)

| Interface | Status |
|-----------|--------|
| host_get_special_port (1-20) | All denied |
| task_for_pid (kernel/launchd/parent) | All denied (kr=0x5) |

## Device File Access

| Device | Status |
|--------|--------|
| /dev/kmem | Denied |
| /dev/mem | Denied |
| /dev/dtrace | Denied |
| /dev/oslog | Denied |

All kernel memory and debug device files properly restricted.

## Security Assessment

### Strong Defenses
1. **proc_info isolation**: Only own-UID processes visible — cannot enumerate or inspect root daemons
2. **task_for_pid**: Fully denied for all non-self targets
3. **KASLR slide**: Not leaked (kern.slide=1 is boolean, not actual value)
4. **Device files**: /dev/kmem, /dev/mem, /dev/dtrace all denied
5. **Cross-process rusage**: Denied for other processes

### Information Available to Unprivileged

1. **System-wide VM statistics** (HOST_VM_INFO64): Full memory state — side-channel primitive
2. **Per-CPU load info** (host_processor_info): Per-core tick counts — timing side-channel primitive
3. **Device fingerprinting**: kern.uuid, kern.version, hw.model, machdep.cpu.brand_string
4. **PII exposure**: kern.hostname leaks device owner name
5. **Boot session UUID**: Per-boot identifier for session tracking

### Side-Channel Attack Potential

The combination of HOST_VM_INFO64 and host_processor_info provides a rich system-wide activity monitoring primitive:

1. **Memory activity monitoring**: Poll VM statistics to detect when specific operations (crypto, database access) cause memory pressure changes
2. **CPU activity monitoring**: Per-CPU tick counts reveal which cores are active and their user/system ratio
3. **Page fault timing**: The `faults` counter increments on every page fault system-wide — combined with `mach_absolute_time()`, provides a coarse-grained system activity oracle

These are by-design exposures (POSIX/Mach compatibility), but on Apple Silicon with unified memory and deterministic core scheduling, they provide more signal than on Intel.

## Comparison with Neo (A18 Pro)

Same kernel, same interfaces — expected identical behavior. The information exposure is kernel-level, not chip-specific.

## Artifacts

- Kernel info probe tool: `tools/custom/air-m5-gpu-memory-probe/kernel_info_probe.m`

## SIP Blocks

- kern.slide returns boolean only (SIP prevents actual KASLR slide disclosure)
- /dev/kmem, /dev/mem blocked by SIP
- /dev/dtrace blocked (requires SIP disable for kernel dtrace)
