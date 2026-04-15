# V-047: AppleJPEGDriver NULL Pointer Dereference Kernel Panic

**Severity:** CRITICAL
**Category:** Kernel Panic / NULL Pointer Dereference
**Attack Vector:** Local, unprivileged
**CVSS 3.1:** 7.5 (High) — AV:L/AC:L/PR:N/UI:N/S:U/C:N/I:N/A:H (instant kernel panic, reboot required)
**Status:** CONFIRMED — triggered on A18 Pro (t8140), macOS 26.4.1 (25E253)
**Discovered:** 2026-04-15 by iokit_discovery_fuzz

## Summary

The `AppleJPEGDriver` kernel extension (v7.7.9) panics the kernel when an unprivileged process opens an IOServiceConnection and sends fuzzed IOConnectCallStructMethod inputs. The crash is a NULL pointer dereference (`far: 0x0000000000000000`) in the driver's selector dispatch, causing an immediate kernel data abort on CPU 3.

**No entitlements are required to open AppleJPEGDriver.** Any process can trigger this.

## Crash Details

```
panic(cpu 3 caller 0xfffffe004185f434): Kernel data abort.
  pc:  0xfffffe003ed68f14   (AppleJPEGDriver + 0xb3a4)
  lr:  0x73f7fe003ed68ee4   (AppleJPEGDriver + 0xb334, PAC-signed)
  far: 0x0000000000000000   ← NULL dereference
  esr: 0x0000000096000046   ← Data abort, translation fault level 2

  x0:  0x0000000000000000   ← NULL pointer being dereferenced
  x1:  0x00000000a6bb231c   ← likely a selector or method ID
  x8:  0x0000000000000000   ← another NULL
  x16: 0x00000000a6bb231c   ← matches x1 (dispatch target?)
  x21: 0x0000000000000000   ← NULL
```

## Faulting Kext

```
com.apple.driver.AppleJPEGDriver (7.7.9)
  UUID: 44530213-6160-3DB4-9987-BC76BCBE423D
  Load addr: 0xfffffe003ed5d9b0 → 0xfffffe003ed8519b
  Dependencies: AppleARMPlatform, CoreAnalyticsFamily, IOSurface
```

## IOKit Properties

```
IOClass = AppleJPEGDriver
IOProviderClass = AppleARMIODevice
IONameMatch = ("jpeg,s5l8920x")
AppleJPEGNumCores = 2
AppleJPEGSupportsMissingEOI = 1
AppleJPEGSupportsCompressedInterchangeFormats = 1
AppleJPEGSupportsAppleInterchangeFormats = 1
AppleJPEGSupportsDCTScaling = 1
AppleJPEGIsLegacyDevice = 0
```

## Accessibility

- **IOServiceOpen with type 0:** SUCCESS (no entitlements needed)
- **Reachable from:** Any unprivileged user-space process
- **Entitlement gates:** NONE
- **Sandbox restrictions:** NONE observed

## Triggering Conditions

Triggered by `iokit_discovery_fuzz` (pid 58575) — sends random struct inputs to IOConnectCallStructMethod across selectors 0-20 with struct sizes {0, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 4096}. The exact selector and input size that triggered the panic is not captured (machine rebooted), but the backtrace shows the crash occurred during struct method dispatch within the driver.

## Analysis

1. **NULL dereference in kernel** — x0=0 at the crash PC means the driver attempted to access a field through a NULL pointer. This is likely a missing NULL check after an allocation, lookup, or IOSurface creation failed.

2. **IOSurface dependency** — AppleJPEGDriver depends on IOSurface framework. The crash may involve creating or mapping an IOSurface for JPEG encode/decode, where a malformed request causes the surface creation to return NULL, and the driver proceeds without checking.

3. **Hardware JPEG accelerator** — This driver interfaces with the A18 Pro's hardware JPEG engine ("jpeg,s5l8920x" compatible). The crash suggests the driver passes unchecked parameters to the hardware or to an IOSurface mapping, hitting NULL when the hardware context isn't properly set up.

4. **Cross-platform impact** — The A18 Pro (t8140) shares silicon with iPhone 16 Pro. AppleJPEGDriver is present on all Apple Silicon platforms. This vulnerability likely affects **all Apple devices** running the same or similar driver version.

## Backtrace

Panicked thread tid 541326, full kernel backtrace:
```
0xfffffe0040f2f244  (kernel: exception handling)
0xfffffe00410d6f58  (kernel: trap dispatch)
0xfffffe00410d4eec  (kernel: data abort handler)
0xfffffe0040edde2c  (kernel: exception return)
0xfffffe0040f2f58c  (kernel: exception handling)
0xfffffe0040f2eb84  (kernel: exception handling)
0xfffffe0041850150  (kernel: IOKit external method dispatch)
0xfffffe004185f434  (kernel: IOKit UserClient method)  ← caller
0xfffffe00410d6d90  (kernel: trap handler)
0xfffffe00410d5200  (kernel: trap handler)
0xfffffe0040edde2c  (kernel: exception return)
0xfffffe003ed68f14  (AppleJPEGDriver + 0xb364)  ← crash PC
0xfffffe003ed68ab8  (AppleJPEGDriver + 0xb108)
0xfffffe0041794084  (kernel: IOUserClient::externalMethod)
0xfffffe004179436c  (kernel: IOUserClient dispatch)
0xfffffe0041092e18  (kernel: is_io_connect_method)
0xfffffe0040f5f128  (kernel: MIG dispatch)
0xfffffe0040f0a0ac  (kernel: mach_msg_receive)
0xfffffe0040f1fd2c  (kernel: mach_msg_trap)
0xfffffe0040f202b4  (kernel: mach_msg_overwrite_trap)
0xfffffe00410cf394  (kernel: mach_call_munger)
0xfffffe00410d54a8  (kernel: exception handler)
0xfffffe0040edde2c  (kernel: exception return)
0x0000000180c3fc34  (userspace: IOConnectCallMethod)
```

## Reproduction

**WARNING: This will crash the kernel and force a reboot.**

```bash
# Build the fuzzer
cd tools/custom/iokit-discovery-fuzzer/
clang -framework Foundation -framework IOKit -O2 -fobjc-arc \
      -o iokit_discovery_fuzz iokit_discovery_fuzz.m

# Target AppleJPEGDriver specifically
./iokit_discovery_fuzz --target AppleJPEGDriver --timeout 60
```

## Remediation

AppleJPEGDriver should validate all input parameters before passing to hardware or IOSurface, and check for NULL returns from any allocation or surface creation.

## Next Steps

- [ ] Add AppleJPEGDriver to IOKit fuzzer blocklist (prevent accidental re-trigger)
- [ ] Minimize: binary search which selector(s) trigger the crash
- [ ] Minimize: determine minimum struct input that triggers crash
- [ ] Check if same crash exists on M3/M5 (cross-platform validation)
- [ ] Write formal Apple Security Research report
- [ ] Check if AppleJPEGDriver on iOS has same vulnerability (same silicon)
