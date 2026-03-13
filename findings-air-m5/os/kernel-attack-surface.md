# Kernel Attack Surface Map: MacBook Air M5 (T8142)

**Date:** 2026-03-12
**Device:** MacBook Air M5 (Apple T8142)
**OS:** macOS 26.3.1 (Build 25D2128)
**Kernel:** Darwin 25.3.0, xnu-12377.91.3~2/RELEASE_ARM64_T8142

---

## 1. System Call Table

- **SYS_MAXSYSCALL:** 558
- **Defined SYS_ entries:** 462 (from SDK header)
- **Highest numbered syscall:** SYS_coalition_policy_get (557)
- **kern.maxproc:** 6000

### Delta vs. Neo Baseline (459 syscalls)

3 additional syscalls detected beyond the Neo reference set:

| Syscall | Number | Notes |
|---------|--------|-------|
| `SYS_coalition_policy_set` | 556 | New - coalition resource policy |
| `SYS_coalition_policy_get` | 557 | New - coalition resource policy |
| `SYS_ungraftdmg` | 555 | New - DMG ungrafting |

Additional syscalls in the 545-554 range (`proc_info_extended_id`, `tracker_action`, `debug_syscall_reject`, `debug_syscall_reject_config`, `graftdmg`, `map_with_linking_np`, `freadlink`, `record_system_event`, `mkfifoat`, `mknodat`) may also be newer than the Neo baseline depending on its SDK version.

**Raw data:** `~/code/apple-vuln-research/artifacts/air-m5/kernel-syscalls/syscall_table.txt`

---

## 2. Mach Traps

- **Declared traps in SDK header:** 34 function prototypes in `mach_traps.h`
- **No `exclaves_ctl_trap`** found in SDK headers (not exposed to userspace via public headers)
- **No `mach_trap` sysctl keys** found

Key Mach traps available:
- `_kernelrpc_mach_vm_allocate_trap`, `_kernelrpc_mach_vm_deallocate_trap`, `_kernelrpc_mach_vm_protect_trap`, `_kernelrpc_mach_vm_map_trap`
- `_kernelrpc_mach_vm_purgable_control_trap`
- `_kernelrpc_mach_port_*` family (allocate, deallocate, mod_refs, move_member, insert_right, get_attributes, insert_member, extract_member, construct, destruct, guard, unguard, type, request_notification)
- `task_for_pid`, `task_name_for_pid`, `pid_for_task`, `debug_control_port_for_pid`
- `task_self_trap`, `task_dyld_process_info_notify_get`
- `mach_generate_activity_id`, `mach_vm_reclaim_update_kernel_accounting_trap`
- `host_create_mach_voucher_trap`, `mach_voucher_extract_attr_recipe_trap`
- `thread_switch`, `swtch`, `swtch_pri`, `clock_sleep_trap`
- `macx_swapon`, `macx_swapoff`, `macx_triggers`, `macx_backing_store_suspend`, `macx_backing_store_recovery`

**Raw data:** `~/code/apple-vuln-research/artifacts/air-m5/kernel-syscalls/mach_traps.h`

---

## 3. Exclaves Status

| Sysctl | Value | Meaning |
|--------|-------|---------|
| `kern.exclaves_status` | 1 | **Exclaves ACTIVE** |
| `kern.exclaves_boot_stage` | 100 | Fully booted |
| `kern.exclaves_relaxed_requirements` | 0 | **Strict mode** (production enforcement) |

Exclaves are fully operational with production-level enforcement. The `exclaves_ctl` trap is not exposed via public SDK headers but is present in the running kernel (confirmed by sysctl presence). This is consistent with T8142 silicon having a Secure Exclave Processor (SEP successor architecture).

---

## 4. Skywalk Subsystem

- **Skywalk sysctls:** 31 entries
- **Flowswitch-managed interfaces:** 5 (en0, en2, en3, ap1, awdl0)
- **IP fragment reassembly** enabled on all flowswitch interfaces
- **GSO MTU:** 16384
- **TCP RX aggregation:** 16384

Skywalk flowswitch parameters per interface:

| Interface | frag_limit | queue_limit | Role |
|-----------|-----------|-------------|------|
| en0 | 1600 | 800 | Primary Wi-Fi |
| ap1 | 1600 | 800 | Access Point |
| awdl0 | 1600 | 800 | Apple Wireless Direct Link |
| en2 | 448 | 224 | Thunderbolt Bridge |
| en3 | 448 | 224 | Thunderbolt Bridge |

**Attack surface note:** Skywalk IP fragment reassembly is active on all flowswitch interfaces. Fragment handling bugs (e.g., overlapping fragments, TTL exhaustion) are reachable from the network without authentication. The `ipfm_frag_ttl` of 60 seconds provides a window for fragment cache attacks.

**Raw data:** `~/code/apple-vuln-research/artifacts/air-m5/kernel-syscalls/skywalk_sysctls.txt`

---

## 5. IOKit UserClient Attack Surface

### Open Test Results

| Service | Result | Code | Significance |
|---------|--------|------|-------------|
| **AppleKeyStore** | OPEN | 0x0 | Keychain/SEP interface - reachable from unprivileged app |
| **IOSurfaceRoot** | OPEN | 0x0 | GPU surface management - historically prolific bug source |
| **AppleAPFSContainer** | OPEN | 0x0 | Filesystem container access - reachable |
| **AppleAMFIUserClient** | NOT FOUND | - | Not registered as IOKit service (AMFI enforced differently) |
| **AppleSMC** | OPEN | 0x0 | System Management Controller - reachable |
| **AppleSunriseBluetooth** | NOT FOUND | - | **Service not present on T8142** |

### Bluetooth Service Analysis

`AppleSunriseBluetooth` was **NOT FOUND** in the IORegistry. The Bluetooth stack on T8142 uses `AppleBluetoothModule` / `AppleBluetoothModuleUserClient` instead. This means:

- **BT Sunrise-specific bugs are NOT directly reachable** on this hardware via the Sunrise service name
- The Bluetooth controller is exposed via `AppleBluetoothModule` which may have its own UserClient
- Related IORegistry keys found: `aop_bluetooth`, `bluetooth-le`, `bluetooth-lea2`

### Comparison vs. Neo (21 unprivileged of 73 tested)

4 of 6 tested services opened successfully (unprivileged). The high open rate (67%) on critical services confirms the Air M5 has a wide IOKit attack surface. Notable:
- `IOSurfaceRoot` open = GPU/compositor bugs remain reachable
- `AppleKeyStore` open = SEP-boundary bugs reachable from userspace
- `AppleSMC` open = thermal/power management interface exposed

**Raw data:** `~/code/apple-vuln-research/artifacts/air-m5/kernel-syscalls/uc_open_results.txt`
**Test source:** `~/code/apple-vuln-research/tools/custom/air-m5-uc-test/uc_open_test.c`

---

## 6. Network Stack

- **Network interfaces:** 22 total
- **IPv4/IPv6 sysctls:** 341 entries
- **Listening services detected:** TCP ports 5000, 7000, 49153, 52566

### Interface Breakdown

| Category | Interfaces | Count |
|----------|-----------|-------|
| Loopback | lo0 | 1 |
| Tunnel (GIF/SIT) | gif0, stf0 | 2 |
| Thunderbolt/ANPI | anpi0, anpi1, en2, en3 | 4 |
| Wi-Fi | en0, en1 | 2 |
| Ethernet | en4 | 1 |
| Bridge | bridge0 | 1 |
| Access Point | ap1 | 1 |
| AWDL | awdl0 | 1 |
| Low Latency WLAN | llw0 | 1 |
| VPN/Tunnel | utun0-utun7 | 8 |
| **Total** | | **22** |

### Comparison vs. Neo (15 interfaces)

7 additional interfaces vs. Neo. The extra utun interfaces (VPN tunnels) expand the network-facing attack surface. Each utun represents a potential data path from a userspace VPN process into the kernel's Skywalk/network stack.

**Raw data:** `~/code/apple-vuln-research/artifacts/air-m5/kernel-syscalls/netstat.txt`, `ifconfig.txt`, `net_sysctls.txt`

---

## Summary: Attack Surface Comparison (Air M5 vs. Neo)

| Metric | Air M5 (T8142) | Neo (Reference) | Delta |
|--------|---------------|-----------------|-------|
| BSD Syscalls (SYS_MAXSYSCALL) | 558 | 459 | +99 |
| Defined SYS_ entries | 462 | 459 | +3 |
| Mach Traps (header) | 34 | 54 active | -20 (SDK vs runtime count) |
| Exclaves | Active (stage 100) | Active | Equivalent |
| Exclaves Relaxed | 0 (strict) | - | Production |
| Skywalk Interfaces | 5 | - | - |
| Network Interfaces | 22 | 15 | +7 |
| IOKit UserClients (tested) | 4/6 open | 21/73 open | Different test scope |
| BT Sunrise Service | NOT FOUND | - | **Not reachable** |

## Key Findings

1. **Exclaves fully active** with strict enforcement - the Secure Exclave Processor is operational, presenting a new trust boundary to audit.

2. **IOSurfaceRoot, AppleKeyStore, AppleSMC all open unprivileged** - these are historically high-value targets for sandbox escapes and privilege escalation.

3. **AppleSunriseBluetooth is NOT PRESENT** on T8142 - any BT Sunrise-specific vulnerabilities are not exploitable on this device via that service name. The BT stack uses `AppleBluetoothModule` instead.

4. **Expanded syscall table** (558 max, 462 defined) includes new syscalls like `coalition_policy_set/get`, `graftdmg/ungraftdmg`, `debug_syscall_reject` that need fuzzing.

5. **Skywalk fragment reassembly** active on 5 interfaces including Wi-Fi and AWDL - network-adjacent attack surface without authentication.

6. **22 network interfaces** with 8 utun tunnels represent a larger kernel network stack attack surface than the Neo reference.
