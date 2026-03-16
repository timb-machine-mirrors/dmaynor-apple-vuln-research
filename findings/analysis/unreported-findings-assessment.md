# Unreported Finding Assessment — Apple Report Candidates

## Date: 2026-03-15 (updated V&S.15; compliance review 2026-03-16)
## Context: 4 reports already filed (V-001 BT panic, V-002 AMFI/TXM panic, V-006 AI prefs, Siri XPC DoS)

> **⚠️ SRD Compliance Note (2026-03-16):** Apple's Security Research Device program requires prompt reporting of all confirmed vulnerabilities. V-036 and V-003 below are fully validated with complete reports (`reports/05-*` and `reports/06-*`) and **must be submitted to Apple immediately**. Delay constitutes non-compliance with SRD reporting requirements. See `docs/srd-compliance.md`.

---

## Tier 1: Strong Report Candidates (HIGH confidence, clear impact, E2E validated)

### V-003: IOAESAccelerator Uninterruptible Kernel Hang
- **CVSS estimate**: 6.5 (DoS, local, unprivileged)
- **Why report**: Trivial single IOKit call → unkillable zombie process, SIGKILL ineffective, requires reboot. Cross-platform (ALL Apple Silicon). No entitlement gate. PoC exists.
- **Strength**: Confirmed on 2 devices (A18 Pro + M5), clear reproduction, no ambiguity. RE-VERIFIED V&S.15: service still opens unprivileged, selector behavior unchanged.
- **Weakness**: Per-process DoS (not system-wide), requires multiple zombies for significant impact
- **Verdict**: REPORT — clear unambiguous kernel DoS from unprivileged. PoC ready at tools/custom/aes-probe/aes_hang_poc.c

### V-036: networksetup DNS/Proxy Hijack (Confused Deputy)
- **CVSS estimate**: 7.1 (Network hijack, local privilege escalation via confused deputy)
- **Why report**: ANY process can silently hijack DNS, HTTP/HTTPS/SOCKS proxy, auto-proxy, search domains. 7/7 vectors E2E validated. Persists across restarts. No auth dialog.
- **Strength**: E2E validated with scutil --dns/--proxy confirmation, trivial exploitation, HIGH impact
- **Weakness**: Requires local code execution (not remote), macOS-only
- **Verdict**: REPORT — strongest unreported finding, clear security boundary violation

### V-042: security.mac.sandbox.audio_active Writable Sysctl
- **CVSS estimate**: 4.3 (revised down — sandbox policy manipulation, not indicator suppression)
- **Why report**: Global MACF sandbox flag writable BOTH directions (0→1 and 1→0) from UID 501. Controls sandbox audio policy decisions.
- **Strength**: Cross-platform (A18 + M5 confirmed), bi-directional write confirmed (V&S.14)
- **Weakness**: Hardware mic/camera LED is Exclave-controlled (ExclaveIndicatorController) — immune to this attack. Software orange dot behavior unknown. Impact is sandbox policy manipulation, NOT indicator suppression.
- **Verdict**: REPORT — but frame as sandbox policy bypass, not indicator suppression. Lower priority than V-036/V-003/V-041.

---

## Tier 2: Reportable With Additional Context

### V-041: vm.panic_ws_crash — Kernel Panic Enabler
- **CVSS estimate**: 7.7 (combined with NECP/IOSurface memory pressure = kernel panic)
- **Why report**: WRITABLE from UID 501 confirmed on BOTH devices (V&S.14). 2-step kernel panic: (1) sysctl -w vm.panic_ws_crash=1, (2) trigger memory pressure via NECP/IOSurface.
- **Risk**: Writing 1 then triggering memory pressure WILL kernel panic. Cannot safely E2E test.
- **Strength**: Write confirmed (0→0 safe test). Cross-platform. Chain 3 elevated to CRITICAL in attack-chain-synthesis.md.
- **Verdict**: REPORT — strong candidate. Note write-to-1 not tested for obvious safety reasons, but write capability confirmed.

### V-038: Comprehensive Device Fingerprint
- **CVSS estimate**: 5.3 (Privacy, tracking)
- **Why report**: ~1168 bits entropy, survives all privacy resets, PoC tool exists
- **Weakness**: This is an aggregation of many small info leaks, not a single vulnerability. Apple may not consider it actionable.
- **Verdict**: CONSIDER — better as a whitepaper/blog post than a single bug report. If reporting, frame as "privacy boundary gap analysis"

### V-012: Bonjour MAC Address Leak
- **CVSS estimate**: 4.3 (Privacy bypass)
- **Why report**: Complete WiFi MAC randomization bypass via RAOP service name. Affects all Apple devices advertising AirPlay.
- **Weakness**: This is a design choice (RAOP has always worked this way), Apple may WontFix
- **Verdict**: CONSIDER — worth reporting but may be classified as design limitation

---

## Tier 3: Supporting Evidence (Not Standalone Reports)

### V-033: Clipboard Monitoring
- macOS has never protected clipboard. iOS did in iOS 14. This is a known design gap, not a bug.

### V-043: debug.toggle_address_reuse
- ASLR weakening — important but severity depends on exploitation context. Better as supporting primitive in a chain.

### V-044: vfs.nspace.prevent_materialization
- iCloud DoS — interesting but limited blast radius.

### V-015: IOSurface Jetsam Bypass
- Strong primitive for Chain 2, but best reported as part of a chain rather than standalone.

---

## Recommended Report Priority Order

1. **V-036** (networksetup) — strongest standalone, clear boundary violation
2. **V-003** (IOAESAccelerator) — clear kernel DoS, cross-platform
3. **V-041** (vm.panic_ws_crash) — kernel panic from unprivileged (if writable)
4. **V-042** (sandbox.audio_active) — privacy bypass, indicator suppression
5. **V-038** (fingerprint) — consider as privacy boundary analysis

## Note on WLAN DEXT Crash (New Finding)
The spontaneous AppleSunriseWLAN DEXT crash (2026-03-14) strengthens the MT7932 driver stack fragility narrative from V-001. Consider mentioning in a follow-up to Report #2 if Apple responds. This is evidence of broader IORPC assertion failures across the MT7932 driver stack (both BT and WiFi).
