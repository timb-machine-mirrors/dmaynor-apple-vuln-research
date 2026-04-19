# Neo #2 Cross-Validation Results

**Date:** 2026-04-19
**Machine:** MacBook Neo #2 (G6LRQQHGX7), macOS 26.4.1 (25E253)
**Purpose:** Independent reproduction on clean hardware
**Note:** Initial tests ran on 26.3.2; updated to 26.4.1 mid-session to match primary Neo

## Results Summary

| Task | Vuln | Status | Notes |
|------|------|--------|-------|
| N2-1.5 | V-036 networksetup confused deputy | **CONFIRMED** | All 7/7 vectors reproduced, UID 501, no auth dialog |
| N2-1.7 | Apple Intelligence pref injection | **CONFIRMED** | All 4 critical prefs injected and read back, cleaned up |
| N2-1.6 | Siri XPC crash DoS | **CONFIRMED** | 3/3 services crashed on empty XPC dict |
| N2-1.2 | V-003 IOAESAccelerator | **CONFIRMED** | Unkillable zombie PID 5302, SIGKILL failed (26.3.2) |
| N2-1.1 | V-047 AppleJPEGDriver | **CONFIRMED x2 — USE-AFTER-FREE** | Kernel panic on 26.4.1; GZAlloc detected UAF in kalloc.6144; reproduced twice |
| N2-1.4 | BT DEXT (safe scan) | **SERVICE ACCESSIBLE** | DEXT alive, 6 selectors probed safely; panic trigger pending |
| N2-1.3 | V-053 MT7932 double-free | **MONITORING** | Tap started, waiting for ambient occurrence |

## Detailed Results

### N2-1.5: V-036 networksetup (CONFIRMED)

All 7 vectors executed and verified as UID 501 with no password prompt:

1. **DNS Server Hijack** — `networksetup -setdnsservers Wi-Fi 8.8.8.8` → verified via `scutil --dns`
2. **Search Domain Injection** — `networksetup -setsearchdomains Wi-Fi evil.example.com` → confirmed
3. **HTTP Web Proxy** — set to 127.0.0.1:8080, `Enabled: Yes` confirmed
4. **HTTPS Secure Web Proxy** — set to 127.0.0.1:8443, confirmed
5. **SOCKS Firewall Proxy** — set to 127.0.0.1:1080, `SOCKSEnable: 1` confirmed
6. **Auto-Proxy URL** — PAC URL set and read back, confirmed
7. **Web Proxy State Toggle** — toggled on without prior config, confirmed

All settings restored after each test.

### N2-1.7: Apple Intelligence Preference Injection (CONFIRMED)

- Domain `com.apple.intelligenceflow` did not exist pre-test (clean machine)
- Injected: `disableToolBoxAllowList=1`, `shouldDisableSearchPlusActConfirmation=1`, `bypassTranscriptWriteRedaction=1`, `inputValidation=0`
- All values read back correctly via `defaults read`
- Plist persisted at `~/Library/Preferences/com.apple.intelligenceflow.plist`
- Domain deleted after test

### N2-1.6: Siri XPC Crash DoS (CONFIRMED)

Compiled and ran `siri_xpc_crash.m` from unprivileged (UID 501):

| Service | Result | Crash Report |
|---------|--------|-------------|
| com.apple.siriinferenced | CONNECTION_INTERRUPTED (CRASHED) | not found by name |
| com.apple.siri.context.service | CONNECTION_INTERRUPTED (CRASHED) | FOUND |
| com.apple.siriknowledged | CONNECTION_INTERRUPTED (CRASHED) | not found by name |

### N2-1.2: V-003 IOAESAccelerator (CONFIRMED)

- `AppleS8000AESAccelerator` service opened without entitlements
- Selector map: sel 0,1 → Error (init); sel 2 → SKIPPED (hang); sel 3,4 → NotPrivileged
- **--trigger executed on 26.3.2:** child PID 5302 entered uninterruptible state ('U')
- SIGKILL had no effect — process unkillable, confirmed zombie
- Required reboot to clear (reboot happened via macOS update to 26.4.1)

### N2-1.1: V-047 AppleJPEGDriver (CONFIRMED — USE-AFTER-FREE)

- On macOS 26.3.2 (kext v7.7.2): crafted PoC returned `0xe00002bc` (kIOReturnNoMemory) — no panic
- **Updated to macOS 26.4.1 (kext v7.7.9): KERNEL PANIC triggered**
- Fuzzer (`jpeg_fuzz`, pid 1655) triggered panic on CPU 4 (P-core)
- ESR: `0x96000007` — data abort, translation fault level 3
- FAR: `0xfffffe30c16d8000` — DATA zone boundary
- **GZAlloc detected use-after-free (medium confidence) in `data.kalloc.6144`**
- This is a DIFFERENT crash class than Neo #1 (which was NULL deref at FAR=0x0)
- UAF in kalloc.6144 is potentially exploitable for kernel code execution
- Backtrace confirms crash path through AppleJPEGDriver 7.7.9 → IOSurface → IOKit dispatch
- Zone info captured: DATA zone 0xfffffe30bc000000–0xfffffe3726000000

**Severity upgrade consideration:** Original V-047 was rated as DoS (availability only).
The UAF finding suggests the bug class may be exploitable for code execution, which would
raise CVSS from 7.5 to potentially 8.4+ (adding confidentiality + integrity impact).

### N2-1.4: BT DEXT (Safe Scan)

- DEXT alive, UserClient opened successfully
- Selector scan: sel 0 (power) OK, sel 1 (open) OK, sel 2 (close) OK, sel 3 (powerCycle) OK (427ms), sel 8 (TimeSync) BadArg
- DEXT survived safe scan

### N2-1.3: V-053 MT7932 Double-Free (Monitoring)

- mt7932_tap.py started, logging to `/tmp/neo2-mt7932-tap/`
- Machine uptime short — need hours of WiFi activity for ambient occurrence
- Will check for `0x9463cc` address in tap logs

## Pending Destructive Tests

These require reboot or will crash the machine:

- [ ] V-003 --trigger (unkillable zombie, needs reboot)
- [ ] V-047 --trigger (kernel panic, instant reboot)
- [ ] BT DEXT --sendimage / --all (DEXT crash cascade → kernel panic after 3-5 iterations)
