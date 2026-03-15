# Finding V-006 Review: Apple Intelligence Preference Injection
## Date: 2026-03-15

### Consensus Table

| Question | Codex | Gemini | Copilot | Consensus |
|----------|-------|--------|---------|-----------|
| Severity correct? | No -- Low/Informational | Yes -- High (security feature bypass) | No -- Low/Informational | DISAGREE (2:1 say overstated) |
| PoC sufficient? | No | No | No | AGREE -- insufficient |
| Would report? | No (hold for concrete exploit) | Yes (Apple Intelligence security promise) | No (hold for concrete exploit) | DISAGREE (2:1 say hold) |

### Severity Assessment

**Codex** rates Low/Informational. The PoC proves same-user preference write/read/persistence but not a broken security boundary. On Apple platforms, user-writable prefs consumed by a user-context daemon are often configuration hardening issues. No privilege escalation, sandbox escape, TCC bypass, or cross-user impact demonstrated. Could move to Medium if a key flip causes a concrete blocked-tool execution or consent-UI suppression.

**Gemini** rates High. Apple Intelligence markets itself on "Safe" and "Curated" tool execution. Disabling the ToolBoxAllowList or SearchPlusActConfirmation undermines core security promises. If `intelligenceflowd` runs with elevated privileges, this constitutes a sandbox/policy escape. Apple is likely to consider this bounty-eligible given their Private Cloud Compute security positioning.

**Copilot** rates Low/Informational. Same assessment as Codex: write/read/persistence is proven but no security boundary is demonstrably broken. Calls it "hardening debt" until a concrete security consequence is shown.

### PoC Sufficiency

All three agree the PoC is incomplete. It proves preferences are writable and persist, but not that they cause security-relevant behavioral changes. Missing:
- **End-to-end exploit for one key:** e.g., set `disableToolBoxAllowList=true`, trigger a non-whitelisted tool, show it executes where it previously failed
- **Before/after behavioral evidence:** Logs, traces, or packet captures showing the daemon consumed the malicious value and changed behavior
- **SSRF validation:** Point `agenticPlannerZincUrl` to a local listener, capture incoming request from daemon
- **Confirmation bypass:** Script a Siri request requiring Search+Act confirmation, show it executes silently after pref change
- **Environment details:** Exact reproduction steps, cleanup procedure, expected vs actual results

### Missing Analysis

- **Threat model:** Who can set these prefs? If the attacker is the same user as the victim, is this a meaningful boundary? (Codex, Copilot)
- **Daemon privilege analysis:** Does `intelligenceflowd` run with extra entitlements or elevated privileges that make same-user pref injection meaningful? (Codex, Copilot)
- **Preference domain clarification:** Which NSUserDefaults domain -- user domain (`~/Library/Preferences`) vs system domain? (Gemini)
- **Sandbox profile review:** Does the daemon's sandbox allow `user-preference-read` for this domain? If so, the flaw is in sandbox policy trusting user-controlled prefs for security decisions (Gemini)
- **Key-by-key dataflow to sink:** Which properties are actually read in production code paths, under what trigger, and with what downstream effect? Especially `agenticPlannerZincUrl`, `disableToolBoxAllowList`, `bypassTranscriptWriteRedaction` (Codex)
- **Lazy-read verification per key:** "Lazy read" claimed but not proven for each individual key (Codex)
- **Disassembly snippet:** Include decompiled `Preference.wrappedValue` getter showing direct NSUserDefaults call without validation branch (Gemini)

### Report Recommendation

**Split: 2:1 against reporting now.** Codex and Copilot recommend holding until one concrete exploit chain is demonstrated. Gemini recommends reporting now, arguing Apple Intelligence's security marketing creates a higher bar for preference validation and this represents a systematic design flaw.

**Compromise path:** Focus on one high-impact key (e.g., `disableToolBoxAllowList` or `agenticPlannerZincUrl`) and build an end-to-end demo showing real behavioral change. If confirmed, report immediately -- Apple Intelligence findings carry reputational weight for Apple.

### Key Disagreements

1. **Same-user boundary significance:** Codex and Copilot question whether same-user preference writes cross a meaningful security boundary. Gemini argues the boundary is between "user intent" (curated tool list, confirmation dialogs) and "programmatic manipulation" (silent preference injection).
2. **Apple Intelligence context:** Gemini gives significant weight to Apple's security marketing around AI features, arguing the bar for validation is higher. Codex and Copilot apply standard platform-level severity criteria regardless of product marketing.
3. **Evidence threshold for reporting:** Gemini accepts architectural analysis as sufficient for a design-flaw report. Codex and Copilot require demonstrated behavioral impact.
