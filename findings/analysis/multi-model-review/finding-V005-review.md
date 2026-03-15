# Finding V-005 Review: writeconfig TCC Manager + Sandbox
## Date: 2026-03-15

### Consensus Table

| Question | Codex | Gemini | Copilot | Consensus |
|----------|-------|--------|---------|-----------|
| Severity correct? | No -- Informational/Low | No -- Low/Informational | No -- Low/Informational | AGREE -- overstated, should be Low/Informational |
| PoC sufficient? | No | No | No | AGREE -- insufficient |
| Would report? | No | No | No | AGREE -- do not report yet |

### Severity Assessment

All three models agree the finding is overstated. The main bypass path requires SIP disabled or an internal build, which Apple considers non-standard/unsupported configurations. On production macOS with SIP enabled:
- The `/usr/` prefix check (which includes `/usr/local/`) is insufficient alone because the entitlement check follows
- No demonstrated privilege escalation, sandbox escape, or TCC bypass on a default system
- The finding is strong reverse engineering of architecture but does not cross a production security boundary

**Codex:** Informational at most; Low only if a production confused deputy is shown.
**Gemini:** Low/Medium; the `/usr/` prefix is a design flaw but mitigated by subsequent entitlement checks on production.
**Copilot:** Low/Informational; reads as "hardening debt" not a functional vulnerability.

### PoC Sufficiency

All three models identify the same core gap: no end-to-end privileged action from an unprivileged origin on stock macOS. Missing items:
- Reproduction on SIP-enabled production device
- Successful invocation of a sensitive method with observable privileged outcome (TCC grant, file write, process kill, service toggle)
- Concrete confused deputy chain (not just candidate binaries/extensions)
- Authorization forgery/replay demonstration if that is the claimed vector
- Before/after evidence with logs and return values

### Missing Analysis

- **Method-level authorization matrix:** Per-method testing for null/empty/replayed AuthorizationExternalForm handling (all three)
- **Confused deputy proof:** Can `networksetup`, `systemsetup`, Settings .appex, Finder, or VoiceOver be induced to make attacker-chosen writeconfig calls? (all three)
- **Production vs degraded-security split:** Explicitly separate SIP-disabled findings from stock macOS findings (Codex, Copilot)
- **Restricted protocol escape:** Verify limited entitlements (e.g., voiceover) cannot access broader XPCWriteConfigProtocol (Gemini, Copilot)
- **Path traversal in file methods:** `createFileWithContents:path:` -- does path allow `../` traversal? (Gemini)
- **TCC capability reachability:** Prove service-side TCC manager entitlements are actually exercisable through an exposed method (Codex, Copilot)
- **Raw NSXPCConnection significance:** The connection staying alive may just be framework behavior, not a security issue (Codex)

### Report Recommendation

**Unanimous: Do not report in current form.** Apple will likely close as expected behavior / works as designed for supported configurations. All three recommend converting to a report only after demonstrating:
1. A production client-validation bypass, OR
2. A real confused deputy through an entitled Apple client, OR
3. A method-level authorization flaw with privileged impact

### Key Disagreements

No significant disagreements. All three models converge on the same assessment. Minor differences:
- Gemini specifically highlights Settings .appex XPC proxying and authorization forgery as the highest-priority next steps
- Copilot emphasizes the need for explicit production/degraded-security boundary separation in the write-up
- Codex notes the raw NSXPCConnection persistence needs to be evaluated for security significance
