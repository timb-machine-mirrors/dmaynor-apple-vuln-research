# Finding: AppleSunriseBluetooth DEXT Crash → Kernel Panic (DoS)

**Date:** 2026-03-12
**Severity:** HIGH (unprivileged denial of service → kernel panic)
**Target:** MacBook Neo (A18 Pro / t8140), macOS 26 Tahoe (25D2140)
**Component:** com.apple.AppleSunriseBluetooth DriverKit extension (MediaTek MT7932)

---

## Summary

The autonomous research loop's Phase 6.1 (BT UserClient Active Probing) caused the
AppleSunriseBluetooth DriverKit extension to crash repeatedly via SIGABRT (abort() called).
After exceeding the crash threshold, the kernel panicked with:

```
panic(cpu 1): Driver IOUserServer(com.apple.AppleSunriseBluetooth-0x100003c40) has crashed too many times
@IOUserServer.cpp:4295
```

This represents an **unprivileged denial-of-service** — the BT DEXT has
`allow-any-userclient-access=true`, meaning any process can open UserClients and
trigger this crash chain without entitlements.

## Timeline

1. **18:21:24** — First BT DEXT crash (com.apple.AppleSunriseBluetooth-2026-03-12-182124.ips)
2. **18:23:57** — Second BT DEXT crash (com.apple.AppleSunriseBluetooth-2026-03-12-182357.ips)
3. **19:36:31** — Kernel panic after too many DEXT restarts (panic-full-2026-03-12-193631.0002.panic)

## Technical Details

### DEXT Crash
- **Exception:** EXC_CRASH / SIGABRT
- **Cause:** `abort() called` (libsystem_c.dylib)
- **Process:** pid 64351/64696, running as uid 270 (_driverkit)
- **Binary:** /System/Library/DriverExtensions/com.apple.AppleSunriseBluetooth.dext/com.apple.AppleSunriseBluetooth
- **Slice UUID:** 0211d443-f6e0-3fc7-a4b3-d0c8cd8306a9

### Kernel Panic
- **Trigger:** IOUserServer crash count exceeded threshold (IOUserServer.cpp:4295)
- **Panicked task:** pid 64696: com.apple.AppleSunriseBluetooth
- **Panicked thread:** tid 1771224
- **CPU:** Core 1 (E-core, EACC0 cluster)

### Access Requirements
- **Entitlements needed:** NONE (`allow-any-userclient-access=true` in IOKit personality)
- **Sandbox:** Not blocked (any sandboxed app can reach IOKit)
- **Root required:** No

## Security Implications

1. **Unprivileged kernel panic** — Any app (including sandboxed App Store apps) can crash
   the BT DEXT enough times to trigger a kernel panic and force reboot.

2. **Persistent DoS** — If an app crashes BT on launch, it could cause a boot loop
   (BT DEXT loads at boot, app relaunches after reboot).

3. **First MediaTek driver in Mac** — This is new, less-reviewed code with zero prior
   CVE history on macOS. The `test-driver` entitlement in production and lack of
   `hardened-process` further indicate immaturity.

4. **Cross-platform note** — iPhone 16 Pro uses Broadcom, NOT MediaTek for BT.
   This specific bug is Mac-only. However, the IOUserServer crash-count-to-panic
   mechanism is shared — any DEXT with permissive access could have the same pattern.

## Artifacts

- `artifacts/bt-crash-panic/panic-full-2026-03-12-193631.0002.panic` — Full kernel panic log
- `artifacts/bt-crash-panic/com.apple.AppleSunriseBluetooth-2026-03-12-182124.ips` — First DEXT crash
- `artifacts/bt-crash-panic/com.apple.AppleSunriseBluetooth-2026-03-12-182357.ips` — Second DEXT crash

## Reproduction

The crash was triggered by Phase 6.1 of the research loop probing BT UserClient selectors.
Exact selector and input that caused the abort() needs to be isolated — the loop was testing
all 11 selectors with various inputs.

## Update: 2026-03-13

A second kernel panic was triggered during Phase 7.1 BT IPC probing (ACL/SCO/ISO channels).
All crash vectors, root causes, reproduction steps, cross-platform analysis, and Ghidra RE
confirmation are documented in:

**→ [bt-dext-kernel-panic-comprehensive.md](bt-dext-kernel-panic-comprehensive.md)**

Active BT probing has been blocked in the research loop to prevent further kernel panics.
All remaining BT research uses static analysis (Ghidra RE) only.

## Classification

- **Bug type:** Denial of Service — unprivileged kernel panic from userspace
- **Root causes:** (1) NULL deref in hci_ipc_send_frame, (2) Assertion failure in SendImage, (3) Permissive access model
- **Exploitability:** Trivially reproducible — 10 lines of C, no privileges
- **Impact:** Full system crash, forced reboot, boot loop potential
- **CVSS estimate:** 7.5 (High) — AV:L/AC:L/PR:N/UI:N/S:U/C:N/I:N/A:H
- **Affected:** MacBook Neo (Mac17,5) with MediaTek MT7932 BT, macOS 26
- **Not affected:** M5 Air (Apple Centauri), iPhones (Broadcom), older Macs (Broadcom)
- **Kernel panics:** 2 confirmed (2026-03-12 19:36, 2026-03-13 12:30)
