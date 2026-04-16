# Vulnerability Class: Mobile-Origin IOKit Drivers in Mac Trust Model

**Date:** 2026-04-15
**Platform:** MacBook Neo (A18 Pro / t8140) — first A-series chip in a Mac
**OS:** macOS 26.4.1 (25E253)

## Theory

The MacBook Neo ships iPhone-origin IOKit drivers that were designed for iOS's restrictive security model. On iOS, these drivers are protected by app sandbox, entitlement requirements, and code signing. On macOS, these same drivers are accessible from any unprivileged process because the Mac trust model does not enforce the same access controls.

This is not a single bug. It is a **vulnerability class** affecting any A-series IOKit driver that relies on iOS platform restrictions rather than driver-level access checks.

## Why This Happens

iOS and macOS have fundamentally different trust models for IOKit:

| Property | iOS | macOS |
|----------|-----|-------|
| App sandbox | Mandatory | Optional (only App Store) |
| IOServiceOpen | Requires entitlement for most drivers | Succeeds for any process |
| Code signing | Required for all code | Developer mode allows ad-hoc |
| Root access | Not available (non-jailbroken) | Available via sudo |
| IOKit UserClient | Gated by sandbox + entitlements | Open by default |

When Apple moves a driver from iOS to macOS, the driver code is unchanged, but the security boundary it depends on disappears. The driver assumes it will only be called by trusted, entitled, sandboxed processes. On macOS, that assumption is false.

## Evidence from This Research

Five findings from a single session demonstrate this pattern:

### V-047: AppleJPEGDriver (Kernel Panic)
- **iOS assumption:** Only ImageIO/Photos framework calls the hardware JPEG decoder
- **Mac reality:** Any process can open AppleJPEGDriver and send malformed structs
- **Result:** `startDecoderExt` passes user input directly to `vector::resize` without bounds checking → NULL deref → kernel panic
- **Root cause:** No entitlement gate on IOServiceOpen, no input validation on struct fields

### V-049/V-051: AppleMultitouchDevice (Shared Memory + Command Injection)
- **iOS assumption:** Only the trusted HID stack accesses the trackpad driver
- **Mac reality:** Any process can open the driver, map 2MB of shared kernel memory, and send firmware commands via `issueDriverRequest`
- **Result:** 19 commands dispatched to trackpad firmware from unprivileged, writable shared memory, potential event injection
- **Root cause:** No entitlement gate, driver designed as internal API for iOS input stack

### Report #2: AppleSunriseBluetooth DEXT
- **iOS assumption:** BT stack is the only client
- **Mac reality:** DEXT has `allow-any-userclient-access=true` with no entitlement check
- **Result:** Any process crashes the DEXT 3x → kernel panic via watchdog
- **Root cause:** Explicit wide-open access flag in a driver not designed for untrusted callers

### Report #3: Apple Intelligence Preferences
- **iOS assumption:** Preferences set by the system, apps can't write to system domains
- **Mac reality:** `defaults write` works for any preference domain from any process
- **Result:** Safety controls injectable without authentication
- **Root cause:** No integrity check on preference values, relies on iOS sandbox to prevent writes

### AppleAVD (Defense-in-Depth Example)
- **iOS assumption** partially carried over: setCallback requires async port (not accessible from direct IOKit)
- **Mac reality:** The gate holds because the dispatch table blocks async calls from userspace
- **Result:** AppleAVD is properly defended — the async-only gate works on both platforms
- **Lesson:** Drivers that enforce access at the IOKit dispatch level (not just at the platform level) are secure on both iOS and macOS

## The Pattern

```
iPhone driver development:
  Security = sandbox + entitlements + code signing
  Driver code = trusts its inputs (already validated by platform)
  
Port to Mac:
  Security = ??? (sandbox optional, entitlements not enforced, any code runs)
  Driver code = still trusts its inputs (nothing validates them anymore)
  
Result:
  Every input validation the driver skipped because "iOS will handle it"
  is now an attack surface accessible from any Mac process.
```

## Systematic Detection

To find more instances of this class:

1. Identify IOKit drivers shared between iOS and macOS (42 kexts identified in our earlier analysis = 17% of loaded kexts)
2. For each: test `IOServiceOpen` from unprivileged
3. If successful: probe all selectors for handlers that accept input
4. Any handler that processes input without validation = mobile trust model gap
5. Priority targets: drivers that communicate with hardware (SPI, USB, DMA) since they form trust boundaries

## Recommendation

Apple should audit all A-series-origin IOKit drivers on macOS for:
1. Missing entitlement checks on `newUserClient`
2. Input validation that relies on platform guarantees rather than driver-level checks
3. Hardware communication channels (SPI, I2C, DMA) exposed to unprivileged userspace
4. Shared memory regions mappable without entitlements

The fix is straightforward: add `IOUserClientEntitlementRequired` or equivalent access controls to drivers that were designed for iOS's restricted environment. AppleAVD's async-only gate demonstrates that driver-level enforcement works — it should be the standard, not the exception.

## Bonus: MT7932 WiFi Firmware Debug Logging in Production dmesg

The MediaTek MT7932 WiFi chip leaks its **entire firmware debug trace** to
`dmesg` on a production release kernel. No SIP disable, no boot-args, no
entitlements required. Any unprivileged process reading `dmesg` gets:

- **Firmware command IDs and sequence numbers** (`CMD_ID:0x7e SEQ:209 LEN:344`)
- **Secure buffer operations** (`SECBUF:1` — crypto/key management path)
- **Rate adaptation internals** (MCS, BW, NSS, STBC, per-antenna RSSI, PER%)
- **Smart CCA state machine** (noise floor, energy detection threshold, scoreboard)
- **Power management transitions** (ACTIVE → WAIT_PS_READY → POWER_SAVE → DSLP)
- **DMA operations** (`_whPwrCtrlDoDmashdlRsetflow reset done`)
- **Deep sleep wake counts** (`WAKE UP FROM DSLP cnt 129532`)

This is the equivalent of having a JTAG debug console to the WiFi firmware
without any physical access or privilege escalation. MediaTek shipped their
development-level logging on Apple's production hardware.

Combined with the existing MT7932 findings from Report #2 (JTAG backdoor,
test-driver entitlement, no firmware signature validation), the WiFi chip
is a comprehensively documented attack surface reachable from unprivileged.
