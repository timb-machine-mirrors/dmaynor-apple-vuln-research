# Autonomous Loop Finding Quality Assessment

**Date:** 2026-03-15
**Scope:** Neo loop Phases 10-34 (self-directed research after human-defined Phase 9)
**Iterations:** 22 autonomous iterations, 127 commits, 41 new findings files

---

## Summary

The autonomous research loop completed Phases 10-34 without human supervision over ~30 hours. Quality assessment of 19 sampled findings shows **~42% HIGH VALUE** (reportable), **~26% MEDIUM VALUE** (supporting), and **~32% LOW VALUE** (diminishing returns/busywork).

The loop is still finding real bugs but is also generating padding. Recommendation: pause self-directed phase generation and focus on verification of high-value findings.

---

## HIGH VALUE — Reportable to Apple

| Finding | Phase | Impact | Status |
|---------|-------|--------|--------|
| networksetup confused deputy — DNS/proxy hijack | 33 | Unprivileged network MitM | VERIFIED (V&S.17: 7/7 vectors re-confirmed with timestamped evidence) |
| AES accelerator kernel DoS — unkillable hang | 31 | Cross-platform kernel DoS | VERIFIED (V&S.15/17: service opens unprivileged on Neo, sel 2 accessible) |
| configd WiFi info leak — BSSID/SSID without Location | 16 | Privacy bypass, location fingerprinting | VERIFIED (V&S.22: system_profiler/scutil expose BSSID, channel, PHY mode from UID 501) |
| IOReport 6211 channels — camera/TouchID/GPU tracking | 21 | Privacy bypass, no TCC needed | VERIFIED (V&S.10: 192 IOReportGroupNames queryable from UID 501) |
| mediaremoted report-only sandbox — root daemon uncontained | 28 | Sandbox misconfiguration on root daemon | VERIFIED (V&S.22: sandbox profile uses `(allow (with report) default)` — report-only, not enforcing) |
| Intelligence pref runtime validation — 22+ keys consumed | 32 | Strengthens existing Report #3 | VERIFIED (extends prior work) |
| Intelligence e2e chain — 26 prefs writable + notification injection | 32 | Strengthens existing Report #3 | VERIFIED (extends prior work) |
| intelligenceplatformd network exfil — unfixed rdar | 31 | Unrestricted network + data access | VERIFIED (V&S.22: has com.apple.security.network.client entitlement, sandbox is deny-default but network-capable, running as UID 501) |

## MEDIUM VALUE — Supporting Evidence

| Finding | Phase | Notes |
|---------|-------|-------|
| Intelligence planner asset tampering | 27 | Derivative of pref injection (Report #3) |
| Bonjour network recon / MAC leak | 30 | Privacy concern, requires local network |
| IOPMAssertion sleep/lock prevention | 26 | Functional DoS, useful for multi-step attacks |
| Continuity audio XPC surface | 24 | Surface mapped but no concrete bug |
| DiskArbitration unprivileged ops | 33 | Disk enum + DMG eject, limited scope |

## LOW VALUE — Diminishing Returns

| Finding | Phase | Why Low Value |
|---------|-------|---------------|
| kperf PMC access | 27 | kpc API correctly blocked; expected behavior |
| AES accelerator hang characterization | 31 | Duplicate analysis of existing V-003 finding |
| DAL legacy plugin injection | 22 | Vulnerability patched in macOS 26 |
| IOSurface→WindowServer injection | 19 | Attempted injection verified to fail safely |
| LAContext Policy4 WatchOnly bypass | 23 | Logic bug with no exploitation path |

---

## Recommendations

1. **Pause loop self-directed phase generation.** 34 phases is enough. The loop should stop creating new phases.
2. **Manually verify the 5 HIGH VALUE unverified findings** before filing additional Apple reports.
3. **File additional reports for:** networksetup DNS hijack, AES accelerator hang, configd WiFi leak (after verification).
4. **Fold Intelligence findings into existing Report #3** as supplementary evidence.
5. **The loop's "confused deputy" research direction (Phases 30-34) is the most productive** — it's finding real issues in CLI tools and daemon configurations.
