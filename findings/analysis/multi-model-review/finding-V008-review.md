# Finding V-008 Review: 15 UARP Firmware Services, All Report-Only Sandboxes
## Date: 2026-03-15

### Consensus Table

| Question | Codex | Gemini | Copilot | Consensus |
|----------|-------|--------|---------|-----------|
| Severity correct? | No - LOW/INFO, not Critical | No - premature Critical, LOW/INFO until boundary crossed | No - LOW/INFO unless fail-open proven | AGREE: Overstated. All three say LOW/INFO without demonstrated exploit |
| PoC sufficient? | No - proves enumeration only | No - needs unprivileged-to-privileged transition | No - needs end-to-end repro from normal user | AGREE: Insufficient. No unauthorized action demonstrated |
| Would report? | No | No | No | AGREE: Do not report in current form |

### Severity Assessment

All three models agree the Critical/High ratings are **overstated**. The consensus is LOW to Informational.

- **Codex**: Report-only sandboxes are defense-in-depth gaps, not vulnerabilities by themselves. bless/mount/NVRAM access are expected privileges for firmware update daemons. Only becomes high severity if attacker-controlled input reaches those operations.
- **Gemini**: Many root daemons have permissive sandboxes; Apple treats this as "hardening opportunity" not vulnerability. C1 (unsandboxed exec) is only Critical if unprivileged user can influence bless arguments. NVRAM access for a root daemon is expected.
- **Copilot**: Reviewed wrong finding (V-005 writeconfig due to methodology issues), but independently arrived at the same conclusion pattern -- attack surface enumeration without demonstrated impact is not reportable.

### PoC Sufficiency

All models agree the PoC proves **service enumeration and connection survivability**, not exploitation.

**Missing items (consolidated):**
1. Exact repro steps from a normal (non-root) user account
2. A concrete XPC request that causes a privileged effect (bless invocation, NVRAM write, firmware redirect)
3. Evidence that arguments to bless/mount are attacker-controlled (not just that the sandbox allows them)
4. Proof that "connection accepted" leads to actual method execution (per-message auth checks not tested)
5. For asset URL override: proof it is reachable in production builds, not dead/debug code
6. Logs, stack traces, observable side effects, before/after state

### Missing Analysis

**Codex:**
- Threat model undefined (local user vs. malicious USB accessory vs. post-compromise)
- Runtime validation that sandbox profiles are actually attached to running processes
- Method-level authorization checks on the 4 "open" XPC services
- End-to-end data flow from external input to sensitive sinks
- Platform mitigations: boot policy, authenticated root, TSS/personalization, signature verification

**Gemini:**
- Entitlement logic: reverse-engineer XPC message handlers to check for per-command entitlement checks
- Argument injection analysis: how are bless arguments constructed? Is there a path from XPC string to posix_spawn args?
- Signature verification: confirm whether SuperBinary parsing from USB lacks validation (high-value memory corruption target if so)
- TCC/SIP: does writing tbt-options actually bypass SIP or require additional entitlement?

**Copilot:**
- (Reviewed wrong finding; no UARP-specific analysis gaps identified)

### Report Recommendation

**Unanimous: Do not report yet.**

All three models recommend converting to a concrete, single-issue report before submission. Suggested paths to reportable state:

1. **Chain H2 with C1**: Use unprivileged XPC endpoint to trigger unsandboxed bless call with controlled path (Gemini)
2. **Weaponize H3**: Demonstrate assetURLOverride is settable via XPC, redirecting firmware downloads (Gemini)
3. **Prove one primitive**: "Unprivileged user invokes method X on service Y causing NVRAM variable Z to change" (Codex)
4. **Trace uarphidd to accessoryupdaterd**: Check if unprivileged HID endpoint can proxy a bless request (Gemini)

### Key Disagreements

- **No major disagreements on substance.** All three models converge on the same conclusion.
- **Copilot methodology failure**: Copilot reviewed the wrong finding entirely (V-005 writeconfig instead of V-008 UARP). Its review is not applicable to this finding. The other two models (Codex and Gemini) both correctly reviewed V-008 and agree closely.
- **Minor difference**: Gemini is slightly more specific about next steps (trace uarphidd communication path), while Codex emphasizes broader missing analysis categories.
