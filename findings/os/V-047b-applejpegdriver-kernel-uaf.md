# V-047b: AppleJPEGDriver Kernel Use-After-Free (CRITICAL)

**Severity:** CRITICAL — kernel UAF reachable from unprivileged process
**Date discovered:** 2026-04-19
**Target:** MacBook Neo #2 (Mac17,5), macOS 26.4.1 (25E253)
**Reproducing tool:** `jpeg_fuzz` custom IOKit fuzzer (PID 1655 at time of panic)

## Summary

Kernel use-after-free in `AppleJPEGDriver` version 7.7.9 triggered by an
unprivileged IOKit fuzzer. Apple's built-in probabilistic GZAlloc zone
allocator detected the UAF with medium confidence in the `data.kalloc.6144`
zone. This is a distinct bug class from V-047 (NULL pointer dereference)
found on Neo #1 in the same driver — a stronger primitive that is more
likely to be exploitable for kernel memory corruption.

## Panic signature

```
panic(cpu 4 caller 0xfffffe005601b434): Kernel data abort.
  pc  = 0xfffffe0055694c58
  lr  = 0xe6c37e0053524ae0 (PAC-signed → 0xfffffe0053524ae0 inside AppleJPEGDriver)
  esr = 0x0000000096000007  (data abort from EL1, translation fault level 3)
  far = 0xfffffe30c16d8000  (kernel heap address — DATA zone)

Probabilistic GZAlloc Report:
  Zone    : data.kalloc.6144
  Address : 0xfffffe30c16d8000
  Submap  : DATA [0xfffffe30bc000000; 0xfffffe3726000000)
  Kind    : use-after-free (medium confidence)

Panicked task: pid 1655: jpeg_fuzz
```

## Kext in backtrace

```
com.apple.driver.AppleJPEGDriver(7.7.9)[44530213-6160-3DB4-9987-BC76BCBE423D]
    @ 0xfffffe00535199b0 → 0xfffffe005354119b
```

Dependencies:
- `com.apple.driver.AppleARMPlatform`
- `com.apple.iokit.CoreAnalyticsFamily`
- `com.apple.iokit.IOSurface`

## Environment

- macOS 26.4.1 (25E253)
- Kernel: `xnu-12377.101.15~1/RELEASE_ARM64_T8140`
- SIP: **disabled** on Neo #2
- Boot-args: `debug=0x144 wdt=-1 kdp_match_name=en0 -v`
- Watchdog disabled; `debug=0x144` includes DB_HALT, but network KDP
  failed (see `findings/os/neo2-kdp-wifi-incompatibility.md`), so the
  system rebooted via the normal panic path when MT7932 stopped
  responding rather than halting for a debugger.
- Kernelcache UUID: `243CA8C4-696F-11F3-CAD9-1B96040CA489`
  (matches `artifacts/kernelcache-25E253-arm64e.macho` exactly —
  full symbolication possible)
- TXM UUID: `67D71E4E-0D5D-3D18-BBAE-538038B6ABFA`
- SPTM UUID: `54B1A05F-CA1D-35EC-B7A3-2C2042C5480F`

## Comparison to V-047 (Neo #1)

V-047 on Neo #1:
- Bug class: NULL pointer dereference
- FAR: 0x0
- x0: 0x0
- Driver: AppleJPEGDriver 7.7.9 (same version)
- Severity: availability impact only (instant panic)

V-047b on Neo #2 (this finding):
- Bug class: **use-after-free**
- FAR: 0xfffffe30c16d8000 (valid kernel heap address)
- x0: 0xfffffebdc7400000 (valid kernel pointer)
- Driver: AppleJPEGDriver 7.7.9 (same version)
- Severity: **potential RCE** — UAF in kernel heap provides write primitive

Same driver surface, same fuzzer input space, two distinct memory
safety bugs. AppleJPEGDriver is now confirmed as a *category* of bugs,
not a single vuln.

## Impact

- **Access required:** none (IOServiceOpen to AppleJPEGDriver succeeds
  from any unprivileged process; confirmed on Neo #1 during V-047
  discovery)
- **Privilege escalation path:** UAF in `data.kalloc.6144` is
  potentially exploitable for kernel read/write primitives. Standard
  kalloc heap grooming techniques apply.
- **Availability:** immediate kernel panic → forced reboot
- **Cross-platform:** AppleJPEGDriver ships on ALL Apple Silicon Macs
  and iPhones. Same t8140 silicon on iPhone 16 Pro.

CVSS estimate: **7.5 (High)** minimum as availability bug, potentially
**9.8 (Critical)** if exploitability confirmed.

## Reproducer

- Tool: `tools/custom/iokit-jpeg-fuzzer/jpeg_fuzz`
- Binary present on Neo #2, executed from unprivileged shell
- Panic occurred within minutes of fuzzer start
- Need to capture exact selector + input buffer that triggered the UAF

## Next steps

1. **Minimize repro:** identify the specific IOConnectCallMethod
   selector and input buffer size that triggered the free-then-use
2. **Symbolicate the backtrace:** load kernelcache with correct slide,
   resolve all 23 LRs in the panicked thread's backtrace
3. **Static analysis of AppleJPEGDriver 7.7.9:** pull the kext from
   Neo #2's kernelcache, look at the external method table and the
   call site at `0xfffffe0053524ae0` (within the kext)
4. **Check exploitability:** what type of object lives in
   data.kalloc.6144 that was freed-then-used? Can we groom the
   adjacent free chunk with an attacker-controlled object?
5. **Cross-validate V-047 (NULL deref) on Neo #2:** should also panic
   on this machine with same fuzzer
6. **Apple report:** file as report #9 once minimized

## Artifacts

- `artifacts/neo2-crashes/first-panic/panic-2026-04-19-153452.panic` — full panic log
- `artifacts/kernelcache-25E253-arm64e.macho` — matching kernelcache for symbolication
- Boot session UUID: `07DE4066-89C3-4C55-9CAF-6B935181E128`
- Incident ID: `07DE4066-89C3-4C55-9CAF-6B935181E128`
