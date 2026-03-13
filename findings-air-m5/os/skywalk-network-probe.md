# Air M5: Skywalk Network Stack Probing

**Date:** 2026-03-13
**Target:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Phase:** 8.10.3
**Tools:** `tools/custom/air-m5-dcp-probe/skywalk_probe.c`, `skywalk_deep_probe.c`

## Summary

Skywalk is macOS's modern packet I/O subsystem (replacement for traditional BPF/socket paths). It provides zero-copy packet channels with kernel bypass for high-performance networking. On M5, Skywalk is **properly locked down from unprivileged userspace** — all kernel-level operations require root or specific entitlements.

## Architecture Overview

```
Userspace:  os_channel_create() → os_nexus_controller_create() → os_channel_attr_create()
                    ↓                        ↓
Kernel:     __channel_open           __nexus_open
                    ↓                        ↓
            IOSkywalkChannel         IOSkywalkController
                    ↓                        ↓
            IOSkywalkFlowSwitch ← IOSkywalkEthernetInterface
                    ↓
            Network drivers (WiFi, Ethernet)
```

## IOKit Service Enumeration

| Service Class | Instances | IOServiceOpen | Notes |
|---------------|-----------|---------------|-------|
| IOSkywalkEthernetInterface | 4 | Error (0xe00002bc) | WiFi: STA, Hotspot, AWDL, LowLatency |
| IOSkywalkNetworkInterface | 4 | Error (0xe00002bc) | Same 4 WiFi interfaces |
| IOSkywalkNetworkBSDClient | 4 | BadArgument (all types 0-20) | Type validation blocks all |
| IOSkywalkController | 0 | — | Not instantiated |
| IOSkywalkFlowSwitch | 0 | — | Not instantiated |
| IOSkywalkChannel | 0 | — | Not instantiated |
| IOSkywalkPacketQueue | 0 | — | Not instantiated |
| IOSkywalkPacketPoller | 0 | — | Not instantiated |

**Key observation:** IOSkywalkNetworkBSDClient returns BadArgument (not NotPermitted/NotPrivileged) on all types 0-20. This suggests a different validation mechanism — likely requiring a specific kernel-internal context to create the UserClient.

## Syscall Interface

### Library Symbols (All 15 Present)

| Symbol | Status | Purpose |
|--------|--------|---------|
| `__channel_open` | FOUND | Open a Skywalk channel to a nexus |
| `__channel_get_info` | FOUND | Get channel information |
| `__channel_sync` | FOUND | Synchronize channel rings |
| `__channel_get_opt` | FOUND | Get channel options |
| `__channel_set_opt` | FOUND | Set channel options |
| `__nexus_open` | FOUND | Open nexus controller FD |
| `__nexus_register` | FOUND | Register a nexus provider |
| `__nexus_deregister` | FOUND | Deregister a nexus provider |
| `__nexus_create` | FOUND | Create nexus instance |
| `__nexus_destroy` | FOUND | Destroy nexus instance |
| `__nexus_get_opt` | FOUND | Get nexus options |
| `__nexus_set_opt` | FOUND | Set nexus options |
| `os_channel_create` | FOUND | High-level channel creation |
| `os_nexus_controller_create` | FOUND | High-level nexus controller |
| `os_channel_attr_create` | FOUND | High-level channel attributes |

### Actual Kernel Access Test Results

| Operation | Result | Error | Meaning |
|-----------|--------|-------|---------|
| `__nexus_open()` | fd=-1 | EOPNOTSUPP (45) | **ROOT REQUIRED** — kernel rejects unprivileged |
| `__channel_open(zero_uuid)` | fd=-1 | EINVAL (22) | Needs valid nexus UUID |
| `__channel_open(random_uuid)` | fd=-1 | EINVAL (22) | UUID must match registered nexus |
| `os_nexus_controller_create()` | ptr=0x1001ea990 | 0 | Creates userspace wrapper only |
| `os_channel_attr_create()` | ptr=0x9d5001c20 | 0 | Creates userspace struct only |

**Critical distinction:** The `os_*` high-level APIs return valid pointers because they only allocate userspace structures. The actual kernel operations (`__nexus_open`, `__channel_open`) properly reject unprivileged callers.

### Sysctl Interface

| Sysctl | Result |
|--------|--------|
| kern.skywalk.stats | NOT FOUND |
| kern.skywalk.netns | NOT FOUND |
| kern.skywalk.flowswitch | NOT FOUND |
| kern.skywalk.nexus | NOT FOUND |
| kern.skywalk.channel | NOT FOUND |
| net.link.generic.system.ifcount | 18 interfaces |

No Skywalk debug/info sysctls are exposed. The kernel's Skywalk subsystem has no userspace-visible state interface.

## Network Interface Inventory

7 IONetworkInterface instances:
- `anpi0`, `anpi1` — AP Nexus Port Interfaces (internal)
- `en0` — Primary WiFi (Centauri)
- `en1` — Thunderbolt 4 bridge
- `en2`, `en3`, `en4` — Additional interfaces (AWDL, bridge, etc.)

18 total interfaces via sysctl ifcount (includes loopback, bridge, AWDL, etc.)

## Security Assessment

### Skywalk is Properly Locked Down

1. **Nexus controller** requires root: `__nexus_open()` returns EOPNOTSUPP from unprivileged
2. **Channel creation** requires valid nexus UUID: no way to discover or create one without nexus access
3. **IOKit services** are gated: all 4 Skywalk ethernet interfaces return Error on IOServiceOpen
4. **BSDClient** type-validates: BadArgument on all types 0-20, likely requires kernel-internal context
5. **No debug sysctls**: kern.skywalk.* namespace not exposed
6. **No FlowSwitch/Controller/Channel instances** visible in ioreg

### Attack Vectors That Would Require Prior Privilege

| Vector | Requirement | Impact |
|--------|-------------|--------|
| Nexus provider registration | Root access | Packet interception, injection |
| Channel to existing nexus | Nexus UUID + provider access | Packet sniffing/injection |
| FlowSwitch manipulation | Root + IOKit access | Traffic redirection |
| IOSkywalkBSDClient abuse | Kernel-internal context | Raw packet I/O |

### Potential Weaknesses (Not Exploitable from Unprivileged)

1. **os_nexus_controller_create()** succeeds — the userspace wrapper is allocated. If there's a use-after-free or state confusion in how the kernel handles subsequent operations on this object, it could be exploitable.

2. **IOSkywalkNetworkBSDClient BadArgument** — the type validation may have edge cases. Fuzzing types 0-255 with different matching dictionaries could reveal a bypass.

3. **WiFi driver integration** — the 4 WiFi interfaces (STA, Hotspot, AWDL, LowLatency) go through Skywalk. A bug in the WiFi frame parsing path (CentauriAlpha) could affect Skywalk data flow.

## Comparison with Neo (A18 Pro)

| Property | Neo | Air M5 |
|----------|-----|--------|
| Skywalk interfaces | Similar (WiFi only) | 4 WiFi + TB4 bridge |
| __nexus_open | Not tested | EOPNOTSUPP |
| IOSkywalkController | Not tested | 0 instances |
| WiFi chipset in Skywalk | MediaTek MT7932 | Apple Centauri |
| TB4 Skywalk bridge | N/A (no TB4) | Present (en1) |

## Conclusion

Skywalk on macOS 26 (M5) implements proper privilege separation. The kernel rejects all unprivileged attempts to create nexus controllers or channels. IOKit Skywalk services are not accessible. The attack surface from unprivileged is effectively zero.

**Remaining attack paths** (all require prior privilege):
1. Through a compromised daemon with network entitlements
2. Through WiFi driver bugs (CentauriAlpha frame parsing → Skywalk data path)
3. Through TB4 DMA into Skywalk memory regions (requires physical access)
