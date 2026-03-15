# Finding V-001 Review: MT7932 Bluetooth DEXT Kernel Panic
## Date: 2026-03-15

### Consensus Table

| Question | Codex | Gemini | Copilot | Consensus |
|----------|-------|--------|---------|-----------|
| Severity correct? | No — MEDIUM, not HIGH; CVSS 7.5 wrong for local DoS | Yes — HIGH (7.5) correct; Apple treats unpriv kernel panics as High | No — overstated as MEDIUM unless sandbox repro proven | DISAGREE (2:1 say MEDIUM) |
| PoC sufficient? | No — needs single deterministic reproducer per bug | No — needs standalone .c file with exact selector/inputs | No — needs reachable path proof from unprivileged userspace | AGREE (all say insufficient) |
| Would report? | Yes, after tightening | Yes, immediately | Yes, as supporting evidence in BT panic report | AGREE (all say yes) |

### Severity Assessment
- **Codex** rates MEDIUM: local availability only, no code exec/privesc/data access. Notes the CVSS vector given does not actually compute to 7.5. Suggests HIGH only if sandbox reachability and persistent boot-loop are proven.
- **Gemini** rates HIGH (7.5) correct: Apple treats unprivileged kernel panics as High-severity boundary violations. Notes sandbox reachability and 100% reliability support the rating.
- **Copilot** rates MEDIUM: sees it as a design weakness / potential primitive, not a confirmed boundary break. Wants proof of the reachable MT7932 path and real impact before upgrading.

**Net assessment:** 2 of 3 models say MEDIUM is more accurate. The gap is whether Apple's operational treatment of unpriv kernel panics overrides the CVSS class.

### PoC Sufficiency
All three models agree the PoC is **not sufficient** for a vendor report. Common gaps:
- No standalone, minimal .c reproducer with exact service name, selector, scalar/struct inputs, and sizes
- No clean end-to-end repro from fresh boot to panic with iteration count and timing
- No proof that IOServiceOpen/IOConnectCallMethod succeed from an unentitled and/or sandboxed process
- Missing preconditions: Bluetooth state, radio enablement, hardware presence
- Full panic + crash logs need to be attached (they exist but not packaged for submission)

### Missing Analysis
- **Root cause separation:** All models note the finding blurs multiple crash vectors (NULL deref in hci_ipc_send_frame, assertion in SendImage, crash-threshold-to-panic). These should be filed as distinct issues or clearly separated.
- **Confidence per vector:** SendImage path is evidenced; HCI/ACL/SCO/ISO paths lack equally concrete proof (Codex, Copilot).
- **Reachability analysis:** Which UserClients/services are actually exposed and whether all selectors are callable by unprivileged clients (Codex).
- **Crash backtrace detail:** Last frame in AppleSunriseBluetooth before abort() not included (Gemini).
- **Entitlement audit:** Verify allow-any-userclient-access=true in the DEXT's embedded Info.plist (Gemini).
- **Affected scope:** Other models/builds, whether bug requires MT7932 hardware presence or just DEXT installation (Codex).

### Report Recommendation
All three models agree this should be reported to Apple. The disagreement is on timing and framing:
- **Codex:** Report after tightening. Frame as "AppleSunriseBluetooth local DoS via unprivileged UserClient methods." Do not lead with HIGH or boot-loop claims without direct evidence.
- **Gemini:** Report immediately. Consolidate comprehensive details, attach C PoC and IPS/panic logs.
- **Copilot:** Report as supporting evidence in the broader BT panic report, not as a standalone Critical.

### Key Disagreements
1. **Severity (MEDIUM vs HIGH):** Codex and Copilot want MEDIUM based on CVSS class; Gemini says HIGH based on Apple's operational treatment of unpriv kernel panics.
2. **Urgency:** Gemini says report immediately; Codex and Copilot say tighten first.
3. **Framing:** Codex wants one precise bug/PoC/impact statement per report. Copilot sees this as best bundled with other BT findings. Gemini wants it standalone with full artifacts.
