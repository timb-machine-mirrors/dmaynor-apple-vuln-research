# Neo #2 Cross-Validation Results

**Date:** 2026-04-19
**Machine:** MacBook Neo #2 (G6LRQQHGX7), macOS 26.3.2 (25D2140)
**Purpose:** Independent reproduction on clean hardware

## Results Summary

| Task | Vuln | Status | Notes |
|------|------|--------|-------|
| N2-1.5 | V-036 networksetup confused deputy | **CONFIRMED** | All 7/7 vectors reproduced, UID 501, no auth dialog |
| N2-1.7 | Apple Intelligence pref injection | **CONFIRMED** | All 4 critical prefs injected and read back, cleaned up |
| N2-1.6 | Siri XPC crash DoS | **CONFIRMED** | 3/3 services crashed on empty XPC dict |
| N2-1.2 | V-003 IOAESAccelerator (safe check) | **SERVICE ACCESSIBLE** | Selector map matches, sel 2 skipped (hang trigger) |
| N2-1.1 | V-047 AppleJPEGDriver (safe check) | **SERVICE ACCESSIBLE** | --info confirms vuln path, sel 4 not called |
| N2-1.4 | BT DEXT (safe scan) | **SERVICE ACCESSIBLE** | DEXT alive, 6 selectors probed safely |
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

### N2-1.2: V-003 IOAESAccelerator (Safe Check)

- `AppleS8000AESAccelerator` service opened without entitlements
- Selector map: sel 0,1 → Error (init); sel 2 → SKIPPED (hang); sel 3,4 → NotPrivileged
- Matches Neo #1 behavior exactly

### N2-1.1: V-047 AppleJPEGDriver (Safe Check)

- `AppleJPEGDriver` service accessible from unprivileged
- --info mode confirms: selector 4, input struct 0x1000 bytes, offset 0x7C trigger field
- Matches Neo #1 crash analysis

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
