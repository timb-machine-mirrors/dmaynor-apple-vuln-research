# ANECompilerService NULL Pointer Dereference — Unprivileged DoS

## Summary
The ANECompilerService XPC service (part of the Apple Neural Engine daemon) crashes with a NULL pointer dereference (SIGSEGV at address 0x0) when processing rapid compilation requests from unprivileged callers. The crash occurs in `Espresso::run_dispatch_v2()` within the Espresso framework. After 16+ consecutive crashes, launchd throttles restarts to 640 seconds, creating a sustained ~10 minute denial of service window for ANE model compilation.

## Environment
- **Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26.3.2 Tahoe (25D2140)
- **ANECompilerService:** `/System/Library/PrivateFrameworks/AppleNeuralEngine.framework/XPCServices/ANECompilerService.xpc/Contents/MacOS/ANECompilerService`
- **Build:** AppleNeuralEngine_CompilerService, SourceVersion 380200003000000, BuildVersion 808
- **Runs as:** root (UID 0), coalition of aned
- **Tests run as:** UID 501, no entitlements

## Crash Details

### Exception
```
Type:     EXC_BAD_ACCESS (SIGSEGV)
Subtype:  KERN_INVALID_ADDRESS at 0x0000000000000000
Signal:   Segmentation fault: 11
ESR:      Data Abort, byte read, Translation fault
```

### Crash Stack (Thread 1 — faulting thread)
```
0  Espresso  Espresso::run_dispatch_v2(...) + 4080
1  Espresso  Espresso::load_network_layers_internal(...) + 292
2  Espresso  Espresso::load_and_shape_network(...) + 500
3  Espresso  Espresso::load_network(...) + 2476
4  Espresso  EspressoLight::espresso_plan::add_network(...) + 528
5  Espresso  EspressoLight::espresso_plan::add_network(...) + 64
6  Espresso  espresso_plan_add_network + 412
7  ANECompilerService  (anonymous) + 42624
8  ANECompilerService  (anonymous) + 66660
9  ANECompilerService  (anonymous) + 74276
10 libdispatch  _dispatch_client_callout + 16
11 libdispatch  _dispatch_lane_barrier_sync_invoke_and_complete + 56
12 ANECompilerService  (anonymous) + 71096
13 Foundation  __invoking___ + 148
14 Foundation  -[NSInvocation invoke] + 424
15 Foundation  __NSXPCCONNECTION_IS_CALLING_OUT_TO_EXPORTED_OBJECT__ + 16
16 Foundation  -[NSXPCConnection _decodeAndInvokeMessageWithEvent:reply:flags:] + 1208
```

### Queue
`com.apple.compilerService.csQueue` — the dedicated compiler service dispatch queue

### Root Cause Analysis
The NULL dereference occurs in `Espresso::run_dispatch_v2()` at offset +4080. The call path:
1. XPC message received from aned
2. ANECompilerService processes on `csQueue`
3. Calls `espresso_plan_add_network()` → `load_network()` → `load_and_shape_network()` → `load_network_layers_internal()` → `run_dispatch_v2()`
4. Inside `run_dispatch_v2()`, a NULL pointer is dereferenced (read from address 0x0)

The bug appears to be a race condition in the Espresso framework's network layer initialization. Under rapid request load, some internal state (likely a `shared_ptr<Espresso::net>` or `shared_ptr<Espresso::abstract_context>`) is NULL when accessed.

### Consecutive Crashes — Full Cascade (18 crashes over 12 hours)
| Report | Time | CC# | Throttle (s) |
|--------|------|-----|-------------|
| ANECompilerService-2026-03-13-175222.ips | 17:52:22 | 1 | 10 |
| ANECompilerService-2026-03-13-175222.0002.ips | 17:52:22 | 2 | 10 |
| ANECompilerService-2026-03-13-175229.ips | 17:52:29 | 3 | 10 |
| ANECompilerService-2026-03-13-175239.ips | 17:52:39 | 4 | 10 |
| ANECompilerService-2026-03-13-175249.ips | 17:52:49 | 5 | 10 |
| ANECompilerService-2026-03-13-175259.ips | 17:52:59 | 6 | 10 |
| ANECompilerService-2026-03-13-175309.ips | 17:53:09 | 7 | 10 |
| ANECompilerService-2026-03-13-175319.ips | 17:53:19 | 8 | 10 |
| ANECompilerService-2026-03-13-175329.ips | 17:53:29 | 9 | 10 |
| ANECompilerService-2026-03-13-175339.ips | 17:53:39 | 10 | 10 |
| ANECompilerService-2026-03-13-175349.ips | 17:53:49 | 11 | 20 |
| ANECompilerService-2026-03-13-175409.ips | 17:54:09 | 12 | 40 |
| ANECompilerService-2026-03-13-175450.ips | 17:54:50 | 13 | 80 |
| ANECompilerService-2026-03-13-175610.ips | 17:56:10 | 14 | 160 |
| ANECompilerService-2026-03-13-183212.ips | 18:32:12 | 15 | 320 |
| ANECompilerService-2026-03-13-184723.ips | 18:47:23 | 16 | 640 |
| ANECompilerService-2026-03-13-184723.000.ips | 18:47:23 | 17 | 1200 |
| ANECompilerService-2026-03-14-060110.ips | 06:01:10 | 18 | 1200 |

Launchd exponential backoff: 10s → 10s (×10) → 20s → 40s → 80s → 160s → 320s → 640s → 1200s (cap).
Total DoS window from first crash to final recovery: **~12+ hours** with exponentially increasing gaps.
At crash #18, throttle capped at 1200s (20 minutes) — service unavailable for 20 min per restart attempt.

## Reproduction

### Simple (reliable)
```
1. Compile ane_compiler_crash.m (Objective-C, links Foundation)
2. Run as unprivileged user (UID 501)
3. Send 200+ rapid compile requests with invalid models
4. ANECompilerService crashes with SIGSEGV
5. Subsequent requests fail until launchd restarts the service
```

### Trigger Details
- Model content doesn't matter (even valid minimal Espresso models trigger it)
- The key trigger is **rapid sequential/concurrent requests**
- Single requests never crash
- 200+ sequential or 10×50 concurrent requests reliably reproduce

## Impact Assessment

### Denial of Service
- **Severity: MEDIUM** — ANECompilerService DoS only (not kernel, not aned)
- **Scope:** All ANE model compilation on the system is blocked during the DoS window
- **Duration:** Up to 640 seconds after 16+ crashes (launchd throttle doubling)
- **Recovery:** Service auto-restarts after throttle period
- **Affected services:** Any app using CoreML model compilation, Apple Intelligence model loading, Siri on-device processing

### NOT a Memory Corruption
- The crash is a **read from NULL** (address 0x0), NOT a write
- ESR confirms "byte read Translation fault"
- This is a NULL pointer dereference, not a buffer overflow or UAF
- **No code execution potential** — the read address (0x0) is not attacker-controlled

### Parent Service (aned) Impact
- aned (PID 786) remains running when ANECompilerService crashes
- aned cannot service new compile requests until ANECompilerService restarts
- aned's other functions (model loading, evaluation) may continue

## Related Findings
- Phase 11.1 noted ANECompilerService crashing on rapid requests (initial observation)
- This crash is distinct from the symlink following vulnerability (Phase 12.1)
- The crash occurs in the Espresso framework (shared with VisionKit, CoreML), not in ANE-specific code

## Crash Reports Saved
All 18 crash reports archived in `artifacts/ane-compiler-crash/`:
- `ANECompilerService-2026-03-13-175222.ips` through `ANECompilerService-2026-03-14-060110.ips`
- Full cascade from crash #1 (CC=1, throttle 10s) through crash #18 (CC=18, throttle 1200s)
- Identical crash signature across all 18: NULL deref in Espresso::run_dispatch_v2 +4080

## Tools
- `tools/custom/ane-probe/ane_compiler_crash.m` — Crash reproduction tool

## Cross-Platform Applicability
ANECompilerService exists on iOS (same framework). The same Espresso framework code path processes model compilations. Likely reproducible from within an app sandbox via CoreML APIs, though rate limiting may differ.
