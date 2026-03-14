# kperf/kpc Hardware Performance Counter Access — A18 Pro (macOS 26)

**Date:** 2026-03-14
**Target:** MacBook Neo (A18 Pro / t8140), macOS 26 Tahoe (25D2140)
**Test:** Unprivileged (uid=501) access to hardware performance counters

## Summary

The kpc (kernel performance counter) API is **properly gated** — unprivileged processes cannot directly read CPU-wide performance counters, configure PMCs, or enable counting. However, the `thread_selfcounts` Mach trap exposes **6 different counter kinds** (1-6) with up to 8 values each, all accessible without any privilege. This provides per-thread instruction counts, cycle counts, and additional micro-architectural counters that can be used for **timing side channels**.

## Key Findings

### 1. kpc API — Properly Blocked (Good)

All kpc functions return -1 from unprivileged:
- `kpc_get_cpu_counters()` — BLOCKED (cannot read CPU-wide counters)
- `kpc_set_counting()` — BLOCKED (cannot enable PMC counting)
- `kpc_set_config()` — BLOCKED (cannot configure which events to count)
- `kpc_force_all_ctrs_set()` — BLOCKED (cannot force counter access)
- `kpc_get_config()` — BLOCKED (cannot read PMC config)
- `kpc_set_thread_counting()` — BLOCKED

**Counter inventory visible** (read-only, not a security issue):
- FIXED counters: 2
- CONFIGURABLE counters: 8
- POWER counters: 0
- Total: 10 counters per CPU

**PMU version:** Returns 0 from unprivileged (information hidden).

### 2. kern.kpc / kern.kperf sysctls — Removed

The entire `kern.kpc.*` and `kern.kperf.*` sysctl namespace returns "No such file or directory" on macOS 26. Apple has removed these sysctl interfaces entirely, which is a hardening improvement over older macOS versions.

### 3. kern.monotonic — Partially Readable

| Sysctl | Value | Notes |
|--------|-------|-------|
| kern.monotonic.task_thread_counting | 1 | Thread counting is enabled system-wide |
| kern.monotonic.supported | 1 | Monotonic counters are supported |
| kern.monotonic.retrograde_updates | 0 | No retrograde counter updates |
| kern.monotonic.pmis | 6059 | Number of PMIs (performance monitor interrupts) |
| kern.monotonic.debug | 0 | Debug mode off |

The `pmis` counter leaks how many performance monitor interrupts have occurred system-wide — a minor info leak.

### 4. thread_selfcounts — 6 Kinds Accessible (Notable Finding)

The `thread_selfcounts` Mach trap (syscall) is accessible from fully unprivileged userspace. It supports **6 different "kinds"** (1-6), each exposing different counter sets:

| Kind | Fields (64-bit each) | Interpretation |
|------|---------------------|----------------|
| 1 | [0]=instructions, [1]=cycles | Basic self-thread instruction/cycle count |
| 2 | [0]=insn, [1]=cycles, [2]=val, [3]=val | 4 values, includes P/E core metrics |
| 3 | [0]=insn, [1]=cycles, [2]=low, [3]=low | 4 values, includes branch/cache metrics |
| 4 | [0]=insn, [1]=cycles, [2-3]=micro, [4-7]=more | 8 values, most detailed |
| 5 | [0]=insn, [1]=cycles, [2-4]=more | 5 values |
| 6 | [0]=insn, [1]=cycles, [2-8]=more | 9 values (with 64-byte buffer) |

- Kind 0, 7-16: BLOCKED (errno=45, ENOTSUP)
- All accessible kinds are **monotonically increasing** — they measure cumulative thread activity
- **IPC (Instructions Per Cycle):** ~7.5 IPC for tight loops on A18 Pro (matches wide decode expectation)

### 5. Cross-Process Information Leakage via Timing Side Channel

While `thread_selfcounts` only measures the calling thread's own activity, cross-process contention is **indirectly visible** through changes in the IPC ratio and cycle counts:

| Phase | Avg Instructions | Avg Cycles | Avg IPC*1000 |
|-------|-----------------|------------|--------------|
| Baseline (idle) | ~14K | ~50K | ~310 |
| 1 CPU worker | ~15K | ~25K | ~850 |
| Cache thrash worker | ~15K | ~29K | ~490 |
| 4 CPU workers | ~18K | ~70K | ~290 |

The IPC and cycle variations between phases are statistically significant:
- **CPU contention** causes the monitoring thread's cycles-per-sleep to change dramatically (50K baseline vs 25K with worker — scheduler effect)
- **Cache thrashing** shifts IPC measurably (310 baseline vs 490 with cache worker)
- **Core saturation** (4 workers) increases cycle counts and variance

This is a **timing side channel** — an attacker can infer system load, whether specific workloads are running, and potentially extract finer-grained information about co-resident processes.

### 6. kdebug_signpost / kdebug_trace — Accessible

Both `kdebug_signpost()` and `kdebug_trace()` succeed from unprivileged. These write trace points into the kernel debug buffer but don't directly leak information. However, they could be used to:
- Flood the kdebug buffer (DoS against dtrace/Instruments users)
- Inject misleading trace events

## Security Assessment

| Finding | Severity | Notes |
|---------|----------|-------|
| kpc API blocked from unprivileged | Good | Correct security posture |
| kern.kpc/kperf sysctls removed | Good | Hardening improvement |
| thread_selfcounts 6 kinds accessible | Low-Medium | Timing side channel |
| kern.monotonic.pmis readable | Low | Minor info leak |
| kdebug_signpost/trace accessible | Low | Trace injection possible |

## Cross-Platform Relevance

The A18 Pro (t8140) is shared silicon with iPhone 16 Pro. The `thread_selfcounts` Mach trap is likely available on iOS as well (it's a kernel syscall, not gated by entitlements). This means:
- **iOS apps** may also be able to use thread_selfcounts for timing side channels
- The 6 counter kinds provide more micro-architectural information than previously documented
- On iOS, this could be combined with other side channels for cache-based attacks

## Files

- **Tools:** `/Users/dmaynor/code/apple-vuln-research/tools/custom/kperf-probe/`
  - `kpc_probe.c` — Main kpc API probe
  - `kpc_probe2.c` — Sysctl, thread_selfcounts, kdebug tests
  - `selfcounts_probe.c` — Exhaustive thread_selfcounts kind enumeration
  - `pmc_reader.c` — Cross-process leakage measurement
- **Results:** `/Users/dmaynor/code/apple-vuln-research/artifacts/kperf-probe/`
