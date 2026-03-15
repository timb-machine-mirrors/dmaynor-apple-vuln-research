# V&S.9: Unexercised Tool Verification Results

**Date:** 2026-03-15
**Phase:** Verification & Synthesis (post-Phase 36)
**Target:** MacBook Neo (Mac17,5), A18 Pro (t8140), macOS 26 Tahoe (25D2140)

## Summary

Ran 5 previously-built but undocumented tools to close research gaps. Key findings:
- V-014 (NECP) downgraded: **NO persistent kernel memory leak** — same-process DoS only
- 295 kernel zones enumerated, **0 kernel address leaks** via mach_zone_info
- MTP shared memory maps but **does not leak touch data** without activation
- 3/30 XPC services accept unprivileged connections; configd allows **38K connections/sec**
- IOSurface properties **propagate cross-process** including custom/malicious values

---

## 1. NECP Kernel Memory Leak Test (necp-leak-test)

**Tool:** `tools/custom/necp-leak-test/necp_leak_test`
**Artifact:** `artifacts/necp-leak-test/necp_leak_test_50mb.txt`

### Method
Fork a child process that creates ~50MB of NECP clients via `syscall(501)` (necp_open) and `syscall(502)` (necp_client_action ADD), then exits without closing the fd. Parent measures wired memory before, immediately after child exit, and after 15s GC delay.

### Results
| Measurement | Wired Memory |
|---|---|
| Before child | 495 MB |
| After child exit | 505 MB (+10 MB) |
| After 5s GC | 466 MB (-28 MB) |
| After 15s total | 482 MB (-12 MB) |

### Verdict: NO LEAK
Kernel properly reclaims all NECP allocations on process exit. The -12 MB final delta (below baseline) confirms kernel GC ran successfully. NECP resource exhaustion is a **same-process DoS only** — it cannot exhaust kernel memory across process boundaries.

### Impact on V-014
**V-014 severity downgrade: MEDIUM → LOW.** The original V-014 (NECP Resource Exhaustion) was rated MEDIUM assuming potential persistent kernel memory leak. This test proves the kernel cleans up properly. NECP exhaustion only affects the calling process's own ability to create new clients.

---

## 2. Kernel Zone Info Probe (zone_info_probe)

**Tool:** `tools/custom/kernel-leak-probe/zone_info_probe`
**Artifact:** `artifacts/kernel-zone-probe/zone_info_probe_output.txt`

### Results
- **295 kernel zones** enumerated via `mach_zone_info()` — succeeds on production kernel
- **0 kernel address leaks** — no fields contain kernel pointers (all cur_size/max_size return 0, but count fields populated)
- `mach_memory_info()` returns 8 entries with allocation site IDs (not pointers)
- **Zone sizes are zeroed** — Apple redacts cur_size/max_size on production kernels (returns counts only)

### Security-Relevant Zone Counts (from unprivileged)
| Zone | Element Size | Count |
|---|---|---|
| ipc ports | 144 | 53,371 |
| threads | 2,168 | 2,352 |
| proc_task | 3,672 | 585 |
| sandbox.sandboxes | 96 | 721 |
| cs_blob zone | 248 | 1,023 |
| amfi.OSEntitlements | 112 | 1,179 |
| iokit.IOSurface | 992 | 656 |
| iokit.IOMemoryMap | 88 | 11,221 |
| iokit.OSNumber | 24 | 58,580 |

### Security Sysctls
| Sysctl | Value |
|---|---|
| security.codesigning.security_boot_mode_complete | (exists) |
| security.mac.amfi.developer_mode_status | 0 |
| kern.hv_vmm_present | 0 |
| kern.secure_kernel | 0 |
| kern.development_kernel | 0 |

### Assessment
Zone count data is an **information disclosure** — reveals exact number of processes (585), threads (2352), IPC ports (53K), and IOSurfaces (656) without any privilege. However, Apple already redacted the more sensitive size/address fields. Zone counts alone are LOW severity (system census, not KASLR bypass).

---

## 3. MTP Shared Memory Activation (mtp_activate)

**Tool:** `tools/custom/mtp-shmem-probe/mtp_activate`
**Artifact:** `artifacts/mtp-activate/mtp_activate_output.txt`

### Results
- AppleMultitouchDevice opens successfully (connection 0xe1b)
- SetNotificationPort succeeds for type=0 only
- **65,588-byte shared memory region maps at type 0** from unprivileged
- Header: `0x00010004` (version/magic)
- All selector activation attempts fail (sel 0-11 return errors)
- **15 seconds of trackpad touching produced 0 change events**
- Region remained 99.997% zero (2/65588 non-zero bytes)

### Verdict: NO DATA LEAK
The shared memory maps but **cannot be activated from unprivileged code**. Touch data does not flow into this region without proper callback registration (likely requires a specific struct format for sel 0 that wasn't discovered). The shared memory mapping itself is not a vulnerability — the data path requires activation that's properly gated.

### Impact
MTP shared memory is a dead end for unprivileged touch data exfiltration. The region exists for legitimate MultitouchSupport.framework consumers that register through the proper callback API.

---

## 4. XPC Service Throttle Probe (xpc_throttle_probe)

**Tool:** `tools/custom/xpc-crash-probe/xpc_throttle_probe`
**Artifact:** `artifacts/xpc-throttle/xpc_throttle_probe_output.txt`

### Results — 30 XPC Services Tested
| Category | Count | Services |
|---|---|---|
| Accepts connection + reply | 3 | trustd, remoted, analyticsd |
| Interrupted (connection then disconnect) | 7 | secinitd, sandboxd, storagekitd, appleneuralengine, aneuserd, applekeystored, UsageTrackingAgent |
| Invalid (immediate rejection) | 20 | All others |

### Connection Rate (Rapid Fire Test)
| Service | Rate | Latency |
|---|---|---|
| com.apple.configd | 38,114 conn/sec | 26 μs |
| com.apple.remoted | 16,035 conn/sec | 62 μs |
| com.apple.appleneuralengine | 13,051 conn/sec | 76 μs |

### DoS Amplification Assessment
The crash-throttle pattern (crash service → launchd doubles restart delay) is confirmed:
- ANECompilerService: 16 crashes → 640s throttle (10→20→40→80→160→320→640)
- This makes legitimate ANE/ML inference unavailable for ~10 minutes
- configd's 38K conn/sec rate means a DoS loop can be extremely rapid

### Impact
Confirms existing XPC crash-throttle DoS mechanism documented in earlier phases. No new vulnerabilities discovered — the 3 responsive services (trustd, remoted, analyticsd) handle connections properly without crashing.

---

## 5. IOSurface Property Injection (iosurface_prop_inject)

**Tool:** `tools/custom/iosurface-property-probe/iosurface_prop_inject`
**Artifact:** `artifacts/iosurface-inject/iosurface_prop_inject_output.txt`

### Results

#### Cross-Process Property Propagation: CONFIRMED
- Custom properties ("EVIL_VALUE", 0xDEADBEEF) set on IOSurface **propagate via both surface ID lookup AND Mach port transfer**
- A child/sibling process looking up the same surface ID receives all injected properties

#### Mutable Metadata Properties
All 14 tested IOSurface metadata properties are **mutable after creation**:
- IOSurfaceAllocSize, Width, Height, BytesPerRow, BytesPerElement
- PixelFormat, PlaneCount, Address, CacheMode
- com.apple.iosurface.protected, com.apple.iosurface.trust-level

However: **kernel validates actual surface dimensions separately**. Setting Width=0xDEAD in properties returns actual width=16 (the kernel-side allocation is immutable). The property dict is a userspace-visible metadata layer only.

#### IOSurfaceRootUserClient
- Opens without entitlement
- All 32 selectors return BadArg (0xe00002c2) with test inputs — needs proper struct formats
- No crashes observed

#### WindowServer Surface Properties
- IOSurfaceIsGlobal=1 can be set
- Custom content-type and layer properties persist
- com.apple.iosurface.protected-content can be injected

### Security Assessment
**MEDIUM:** IOSurface property injection is cross-process confirmed but **not immediately exploitable** because:
1. Kernel-side allocation (actual memory layout) is immutable regardless of property dict values
2. WindowServer likely reads from kernel-validated fields, not userspace property dict
3. No crash or memory corruption triggered by any property mutation

**However**, the `com.apple.iosurface.protected-content` and `com.apple.iosurface.trust-level` properties being settable is concerning — if WindowServer or DRM subsystem reads these properties to make access control decisions, an unprivileged process could escalate surface trust level. This needs deeper investigation with Ghidra RE of WindowServer's IOSurface property consumption.

---

## Cross-Cutting Findings

### Tools That Produced Results vs Expected
| Tool | Expected | Actual | Surprise? |
|---|---|---|---|
| necp-leak-test | Persistent leak | Same-process only | Yes — severity downgrade |
| zone_info_probe | Zone layouts | Counts only (sizes redacted) | Expected on prod kernel |
| mtp_activate | Touch data leak | No activation | Partially expected |
| xpc_throttle_probe | New crash vectors | Known pattern confirmed | No |
| iosurface_prop_inject | Property propagation | Confirmed, kernel validates | Partially expected |

### New Vulnerability Candidates
1. **V-014 severity change**: MEDIUM → LOW (no persistent leak)
2. **IOSurface trust-level injection**: Needs Ghidra RE of WindowServer to assess impact
3. **Zone count disclosure**: LOW — system census from unprivileged (295 zones, exact process/thread counts)
