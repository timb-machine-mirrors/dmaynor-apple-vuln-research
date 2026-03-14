# Kernel Sysctl Info Leak Expansion

## Summary
1,738 sysctls readable from unprivileged (UID 501). 0 writable from unprivileged. Several notable info leak categories: AMFI enforcement state, code signing configuration, user stack addresses, DEXT core dump paths, CSPRNG health stats, memory compressor internals, and monotonic clock offsets.

## Statistics
- Total readable: 1,738
- By namespace: net(599), kern(417), vm(309), hw(136), vfs(95), security(68), debug(57), user(20), machdep(19), kperf(6), ktrace(5), iogpu(5), kpc(1), agx(1)
- All security-relevant sysctls are read-only from unprivileged
- No writable security sysctls from UID 501

## Notable Findings

### 1. kern.usrstack64 — User Stack Base (ASLR partial leak)
- Value: `6162251776` (0x16F7FC000)
- Leaks the default user stack base address
- Useful for exploitation (partial ASLR defeat for stack region)
- Per-process value but readable by any process

### 2. AMFI Enforcement State (19 keys)
Full AMFI state readable without entitlements:
- `developer_mode_status: 1` — developer mode enabled
- `hsp_enable: 1` — hardened process enabled
- `launch_constraints_enforced: 1` with `cc_types_enforced: 15` (0xF = all types)
- `force_policy: 0` — no forced policy override
- `qa_root_certs_allowed: 0` — no QA certs
- `unsigned_code_policy: 1` — unsigned code allowed (developer mode)
- `trust_cache_interface: 4` — TXM trust cache v4
- `forced_cs_kill: 1` — CS_KILL enforced

### 3. Code Signing Configuration
- `security.codesigning.monitor: 2` — TXM active (not legacy AMFI)
- `security.codesigning.config: 1946157056` (0x73FFF000) — full config bitfield
- `security.codesigning.security_boot_mode_complete: 0` — boot mode NOT finalized (correlates with AMFI sel 16 finding)
- Trust caches: 2 static + 0 engineering + 2 loadable

### 4. Exclave Boot State
- `kern.exclaves_boot_stage: 100` — fully booted
- `kern.exclaves_status: 1` — active
- `kern.exclaves_relaxed_requirements: 0` — no relaxed mode

### 5. kern.drivercorefile
- Value: `/private/var/dextcores/%N.core`
- Reveals DEXT core dump path
- Directory exists (owned by _driverkit) but currently empty (cores cleaned)
- Useful to know where BT DEXT crash artifacts would be written

### 6. CSPRNG Health Statistics
- `kern.entropy.health.repetition_count_test.reset_count: 51.9M`
- `kern.entropy.health.repetition_count_test.failure_count: 0`
- `kern.entropy.filter.rejected_sample_count: 322,615` (0.6% rejected)
- Real-time entropy health monitoring from unprivileged

### 7. Monotonic Clock Offset
- `kern.monotoniclock_offset_usecs: 1770055969385620`
- Offset from monotonic clock to wall clock
- Combined with IOReport timestamps, enables cross-process time correlation
- Persists across process restarts within same boot session

### 8. Hardware Feature Flags
- `hw.features.allows_security_research: 0` — SRD mode not enabled
- 36/40 ARM features present (FEAT_MTE, FEAT_SSBS, FEAT_SPECRES, FEAT_ECBHB absent)
- SME/SME2 confirmed (matrix extensions)
- FPAC confirmed (strongest PAC variant)

### 9. Memory Compressor State
- `vm.compressor.compactor.swapouts_queued: 2,778,904`
- `vm.compressor.compactor.swapout_bytes_wasted: 12.5GB`
- Swap encrypted: yes
- Memory state: 48% available (kern.memorystatus_level)

### 10. Debug Namespace
- `debug.iokit: 8388608` — IOKit debug flags (0x800000)
- `debug.bpf_maxdevices: 256` — BPF device limit
- `kern.iokittest: 0` — IOKit test mode disabled
- `kern.development: 0` — not development kernel
- All debug sysctls are read-only from unprivileged

## Security Assessment
- **kern.usrstack64**: LOW — per-process ASLR is more important than stack base
- **AMFI state**: LOW — informational, helps attacker understand enforcement but doesn't bypass it
- **Code signing config**: LOW — configuration is enforced by hardware (TXM), reading it doesn't help bypass
- **DEXT corefile path**: INFO — useful for BT crash artifact recovery
- **Entropy stats**: LOW — health monitoring, no weakness indicated (0 failures)
- **Monotonic offset**: LOW — time correlation aid, not a direct vulnerability

## Tools
- `tools/custom/sysctl-probe/sysctl_deep_probe.m` — comprehensive sysctl probe
- `artifacts/sysctl-probe/sysctl_full_dump_a18pro.txt` — full 1,738-line dump
