# Air M5: DCP Display Coprocessor Deep Probe

**Date:** 2026-03-13
**Target:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Tools:** `tools/custom/air-m5-dcp-probe/dcp_probe.c`, `dcp_struct_probe.c`
**Raw output:** `artifacts/air-m5/dcp-probe/dcp_probe_output.txt`

## Summary

The M5 Air has **3 complete display pipelines** (disp0 internal + dispext0/dispext1 external), each with its own DCP firmware coprocessor, DART isolation, and RTBuddy communication channel. All DCP proxy UserClients open from unprivileged userspace with **no entitlement gating**.

## Architecture

### Display Pipeline Layout

```
disp0 (internal, 2560x1664)     dispext0 (external TB4)     dispext1 (external TB4, Air-only)
    │                                │                            │
    ├── RTBuddy(DCP)                 ├── RTBuddy(DCPEXT0)        ├── RTBuddy(DCPEXT1)
    ├── 14 AFK Endpoints (1-14)      ├── 14 AFK Endpoints        ├── 14 AFK Endpoints
    ├── 14 DCP Endpoints (1-14,24)   ├── 14 DCP Endpoints        ├── 14 DCP Endpoints
    ├── dart-dcp                     ├── dart-dcpext0             ├── dart-dcpext1
    ├── dart-disp0                   ├── dart-dispext0            ├── dart-dispext1
    ├── dart-disp0-isoc              ├── dart-dispext0-isoc       ├── dart-dispext1-isoc
    ├── mapper-dcp@17                ├── mapper-dcpext0@17        ├── mapper-dcpext1@17
    ├── mapper-disp0@0               ├── mapper-dispext0@0        ├── mapper-dispext1@0
    ├── mapper-disp0-piodma@10       ├── mapper-dispext0-piodma@10├── mapper-dispext1-piodma@10
    └── mapper-disp0-dpa@1E          └── mapper-dispext0-dpa@1E   └── mapper-dispext1-dpa@1E
```

### EPIC Interface Services (per pipeline)
- `dcpav-controller-epic` — AV controller commands
- `dcpav-device-epic` — device management
- `dcpav-power-epic` — power state control
- `dcpav-sac-epic` — SAC (Source Authentication Controller) for HDCP
- `dcpav-service-epic` — service-level operations
- `dcpav-video-interface-epic` — video/timing configuration
- `dcpdp-controller-epic` — DisplayPort controller
- `dcpdp-device-epic` — DP device
- `dcpdp-service-epic` — DP service
- `dcpdptx-hdcp-interface` — HDCP key management
- `dcpdptx-port-epic` — DP TX port control

### vs Neo (A18 Pro)
Neo has only 1 display pipeline (no Thunderbolt), so 1 DCP instance, 1 set of DART mappers. M5 has **3x the display attack surface**.

## Unprivileged Access Results

### All DCP Proxy UserClients OPEN from Unprivileged

| Service | Instances | Types 0-3 | Active Selectors | Pattern |
|---------|-----------|-----------|-------------------|---------|
| **DCPAVControllerProxy** | 5 | ALL OPEN | sel 5, 13-255 BadArgument | 256 catch-all handlers |
| **DCPAVDeviceProxy** | 1 | ALL OPEN | sel 13-255 BadArgument | 256 catch-all handlers |
| **DCPAVServiceProxy** | 1 | ALL OPEN | sel 13-255 BadArgument | 256 catch-all handlers |
| **DCPAVVideoInterfaceProxy** | 1 | ALL OPEN | sel 13-255 BadArgument | 256 catch-all handlers |
| **DCPDPControllerProxy** | 5 | ALL OPEN | sel 12-255 BadArgument | 256 catch-all handlers |
| **DCPDPDeviceProxy** | 1 | ALL OPEN | sel 13-255 BadArgument | 256 catch-all handlers |
| **DCPDPServiceProxy** | 1 | ALL OPEN | sel 13-255 BadArgument | 256 catch-all handlers |
| **IODPPortService** | 6 | ALL OPEN | all NotReady | State-gated |
| **AppleDPTXController** | 2 | ALL OPEN | all NotReady | State-gated |
| **IOMobileFramebufferShim** | 3 | types 0-5 ALL OPEN | sel 1-2 BadArgument, 93-255 = 0xe0000001 | **6 client types, 163+ active selectors** |

### Key Findings

#### 1. IOMobileFramebufferShim — Most Interesting Target

- **3 instances** (disp0, dispext0, dispext1) — one per pipeline
- **6 client types** (0-5) all open from unprivileged
- **Notification ports types 0-7 ALL SET SUCCESSFULLY** — can receive all kernel display events
- Selectors 1-2: BadArgument (active handlers, need struct format)
- Selectors 93-255: 0xe0000001 (IOMobileFramebuffer-specific error, "not owner") — 163 handlers that check ownership
- Selectors 0, 3-92: NotReady/Unsupported

**Security implications:**
- WindowServer uses these notification ports for display hotplug, vsync, and state changes
- An unprivileged process can register for all 8 notification types simultaneously
- Could enable display event monitoring/timing side-channel (vsync leaks rendering timing)
- If notification port registration is exclusive, could starve WindowServer of display events (DoS)

#### 2. DCP Proxy Catch-All Pattern (256 Selectors)

All DCP proxy classes have 256 active selectors (0-255) that return BadArgument. This is a **catch-all dispatch pattern** — every selector has a handler that validates input format before executing.

The BadArgument return is consistent regardless of:
- Input scalar count (0-6)
- Input struct size (4-4096 bytes)
- Mixed scalar+struct input
- Input content (zeros vs patterns)

This means the validation is checking **exact struct size** for each selector, rejecting anything that doesn't match the expected EPIC message format. The right input format would need to be derived from reverse engineering the IOMobileFramebuffer / IOMFB kext dispatch table.

#### 3. No Memory Mapping Accessible

No shared memory regions mapped for any DCP proxy (types 0-15 all fail). The DCP coprocessor uses DART-isolated DMA rather than shared memory with userspace — proper isolation.

#### 4. DART Configuration

9 DART instances serve the display subsystem:
- 3 main DARTs: dart-dcp, dart-dcpext0, dart-dcpext1
- 3 display DARTs: dart-disp0, dart-dispext0, dart-dispext1
- 3 isochronous DARTs: dart-disp0-isoc, dart-dispext0-isoc, dart-dispext1-isoc

Each has 3 mappers: main (@0), PIO DMA (@10), and DPA (@1E).

## IOTimeSync Analysis

### Working Selectors Return All Zeros

| Service | Selector | Result | Meaning |
|---------|----------|--------|---------|
| IOTimeSyncClockManager | 5, 6 | SUCCESS (all zeros) | Clock queries — no active PTP session |
| IOTimeSyncgPTPManager | 9 | SUCCESS (all zeros) | gPTP state — no active session |
| IOTimeSyncTranslationMach | — | sel 7 Error only | No selectors succeed without TB4 device |
| IOTimeSyncDomain | — | sel 7 Error only | No selectors succeed without TB4 device |

Additional active (BadArgument) selectors on ClockManager: 9-12, 17-31 (15 handlers needing proper input).
Privileged selectors on ClockManager: 13, 14, 16.

**Assessment:** IOTimeSync data is empty without connected TB4 devices. The gPTP manager becomes security-relevant only when an external device is connected and participating in time synchronization. The 15 BadArgument selectors could allow time manipulation with proper input format but require TB4 connection.

## Security Assessment

### High Priority
1. **IOMobileFramebufferShim notification ports** — 8 notification types set from unprivileged on 3 framebuffer instances. Potential for display event monitoring, vsync timing side-channel, or WindowServer notification starvation (DoS).

2. **163+ active IOMFB selectors** (93-255) returning 0xe0000001 ("not owner") — these are ownership-gated, not entitlement-gated. If ownership check can be bypassed (e.g., by opening as a specific client type), all 163 handlers become accessible. This is the interface WindowServer uses for display configuration.

### Medium Priority
3. **256 catch-all DCP proxy selectors** — proper EPIC message format would unlock display coprocessor commands. Reverse engineering the struct format from IOMFB kext required.

4. **IOTimeSync with TB4 devices** — could enable time manipulation attacks when external devices are connected.

### Low Priority
5. **IODPPortService/AppleDPTXController** — all selectors NotReady, require connected external display.

## Comparison with Neo

| Property | Neo (A18 Pro) | Air (M5) |
|----------|--------------|----------|
| Display pipelines | 1 (disp0) | **3** (disp0 + dispext0 + dispext1) |
| DCP RTBuddy instances | 1 | **3** |
| Display DARTs | 3 | **9** |
| DART mappers | 3 | **9** |
| AFK endpoints | 14 | **42** (14 × 3) |
| IOMobileFramebufferShim instances | 1 | **3** |
| DCP proxy UserClients | ~7 | **~21** (7 × 3 external pipelines) |
| IODPPortService instances | 0 | **6** (TB4 ports) |
| IOTimeSync services | Present | Present + gPTP manager |

The M5 has **3x the display attack surface** due to Thunderbolt 4 external display support.
