# IOReport Info Disclosure — 6211 Channels Accessible from Unprivileged

## Summary

IOReport (libIOReport) provides access to **6211 performance/telemetry channels** from
unprivileged processes (UID 501, no entitlements, no TCC). This includes hardware fuse
values, CPU/GPU frequencies, power consumption, Touch ID sensor events, WiFi activity,
camera usage, interrupt timing, and more.

## Impact

- **Activity monitoring**: CPU/GPU state times, interrupt counts, and WiFi TX/RX
  enable inferring user activity patterns without any permissions
- **Side-channel attacks**: CPU voltage state timing and GPU context switch latencies
  leak workload characteristics (cryptographic timing, keystroke timing)
- **Hardware fingerprinting**: AON fuse values, PMGR device counters, and energy model
  coefficients uniquely identify the specific hardware
- **Camera usage detection**: ISP events show power ups, interrupts, and allocated
  memory — reveals when camera is active without TCC
- **Touch ID usage tracking**: Mesa events show reset count, interrupt count, and
  **captured image count** — reveals biometric authentication frequency
- **Network activity monitoring**: WLAN radio TX/RX duration, scan counts, link quality
  reveal network usage patterns without network TCC
- **Coprocessor fingerprinting**: DCP/MTP/AOP heap sizes and stack usage reveal
  firmware versions and configuration

## Key Data Points

### Hardware Fuses (AON Fuse)
```
FUSE 069 = 1353125904    FUSE 070 = 606622005
FUSE 071 = 253075865     FUSE 072 = 462037595
FUSE 073 = 181491792     FUSE 074 = 2145424
FUSE 075 = 36867         FUSE 133 = 495435807
FUSE 134 = 89325721      FUSE 135 = 5410
```
These are hardware configuration fuses from the Always-On subsystem.

### Touch ID (Mesa) Events
```
Total Resets = 11
Total Interrupts = 201
Captured Images = 8
```
**Captured Images count reveals number of biometric authentications** performed since
boot — no TCC or entitlement needed.

### Camera (ISP) Events
```
Total Interrupts = 429
Number Power Ups = 3
Number Power Downs = 4
Memory Alloc Requests = 170
Allocated Shared Memory = 478120
ISP_CPU_PS On Time (ms) = 6764
```
Camera power-up count and ISP on-time reveal camera usage patterns.

### WiFi Activity (WLAN Power)
```
Radio Tx Dur = 167057847   Radio Rx Dur = 3439661
User Scan Count = 221      User Scan Dur = 117813
Assoc Scan Count = 1       Roam Scan Count = 22
```
WiFi radio usage, scan history, and roaming behavior visible.

### CPU Frequency States
```
ECPM v1-v6: time distribution across 6 efficiency voltage states
PCPM v1-v17: time distribution across 17 performance voltage states
```
Reveals CPU workload intensity over time.

### SMC Internal State
```
Duty cycle = 21
Sleep count = 25551881     Wake count = 14777164
Free heap = 338000         Total heap = 430720
```
SMC firmware heap state and sleep/wake counts leaked.

### Battery
```
BatteryCycleCount = 2
```
Battery health indicator.

## Channel Distribution

| Group | Channels | Security Relevance |
|-------|----------|-------------------|
| Interrupt Statistics | 675 | Kernel timing side-channel |
| SoC Stats | 538 | Fuse values, PMGR counters, device states |
| PMP | 449 | Power management policy state |
| Rate | 352 | WiFi/network rate statistics |
| MTP | 273 | Trackpad firmware state |
| Interface en0 (all) | 505+ | Network traffic statistics |
| Controller | 180 | NVMe controller statistics |
| DCP+DCPEXT | 342 | Display coprocessor state |
| GPU Stats | 167 | GPU workload timing |
| AOP (all) | 306 | Always-On processor events |
| Energy Model | 93 | Per-core power consumption |
| SMC | 77 | System management controller |
| WLAN Power | 71 | WiFi radio activity |
| ISP | 56 | Camera pipeline events |
| CPU Stats | 62 | CPU frequency/voltage states |
| Mesa | 8 | Touch ID sensor events |
| Battery | 1 | Battery cycle count |

## API Access

```c
#include <dlfcn.h>
// Link with -lIOReport

// Get all channels
CFDictionaryRef channels = IOReportCopyAllChannels(0, 0);

// Subscribe and sample
IOReportSubscriptionRef sub = IOReportCreateSubscription(NULL, channels, &sample, 0, NULL);
CFDictionaryRef samples = IOReportCreateSamples(sub, channels, NULL);

// Iterate
IOReportIterate(samples, ^int(CFDictionaryRef ch) {
    NSString *name = IOReportChannelGetChannelName(ch);
    int64_t value = IOReportSimpleGetIntegerValue(ch, 0);
    // ...
});
```

No entitlement, no TCC, no sandbox restriction needed.

## Address Leak Check

Channel IDs are encoded constants (e.g., `0x496e7472` = "Intr"), NOT kernel addresses.
No KASLR information leakage through IOReport channel metadata.

## Comparison

- **powermetrics** requires root — IOReport API does NOT
- **IOKit IOReportLegend** only exposes metadata — IOReport API returns LIVE VALUES
- **sysctl** CPU frequency: single value — IOReport: full time distribution across all P-states

## Files

- Enumeration tool: `tools/custom/ioreport-probe/ioreport_deep_probe.m`
- Targeted sampler: `tools/custom/ioreport-probe/ioreport_targeted.m`
- Full sampler: `tools/custom/ioreport-probe/ioreport_sample.m`
- Artifacts: `artifacts/ioreport-probe/`
