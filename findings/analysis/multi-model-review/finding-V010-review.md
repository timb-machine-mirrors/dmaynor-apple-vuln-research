# Finding V-010 Review: registerassistantservice Root File Read Primitive
## Date: 2026-03-15

### Consensus Table

| Question | Codex | Gemini | Copilot | Consensus |
|----------|-------|--------|---------|-----------|
| Severity correct? | No - INFO/LOW, not MEDIUM | No - LOW, not MEDIUM | No - INFO/LOW, not MEDIUM | AGREE: Overstated. All three say INFO to LOW |
| PoC sufficient? | No - proves enumeration, not exploitation | No - needs functional exploit | No - needs end-to-end unauthorized action | AGREE: Insufficient. Attack surface inventory, not vulnerability demonstration |
| Would report? | No | No | No | AGREE: Do not report in current form |

### Severity Assessment

All three models agree MEDIUM is **not justified** by the current evidence. Consensus is INFO to LOW.

- **Codex**: INFO or LOW at most. "XPC service accepts connection" is not a vulnerability -- broker daemons intentionally accept unprivileged clients. CMIOObjectCreate is blocked, which undercuts the strongest exploitation path. Extension/provider methods are API surface, not proven reachable by unprivileged callers.
- **Gemini**: LOW. Broad attack surface (6 endpoints, 55 methods) but no security boundary violation demonstrated. Camera metadata leakage (UID/Model) is minor privacy concern, often considered intended behavior for hardware discovery.
- **Copilot**: INFO to LOW. Evidence is attack-surface inventory, not demonstrated bypass. The "root file read" angle is explicitly not reachable from UID 501 per follow-up probe. Connection acceptance is pre-auth reachability only.

### PoC Sufficiency

All models agree the PoC demonstrates **service enumeration and API surface mapping** but no unauthorized action.

**Missing items (consolidated):**
1. A single end-to-end unauthorized action from an unprivileged process
2. Exact XPC selector, message type, arguments, and reply for any vulnerable path
3. Proof of impact: root file read, TCC bypass, unauthorized device registration, persistent state change, or DoS
4. Repro environment details: macOS build, hardware, SIP state, user context, TCC state
5. Evidence bundle: unified logs, return codes, before/after state, minimal PoC binary Apple can run
6. For preference injection: which specific key changes which privileged behavior

### Missing Analysis

**Codex:**
- Per-method authorization analysis for each XPC endpoint (connection != method access)
- NSXPC interface/selector mapping showing which methods are exported to unprivileged clients
- Whether audit tokens are validated correctly on sensitive operations
- Whether writable preferences are user-scoped, cached, ignored, sanitized, or security-relevant
- Whether device metadata exposure is new or already obtainable via documented APIs
- Basic negative testing: malformed messages, type confusion, logic abuse, race conditions

**Gemini:**
- Audit token validation: does daemon strictly validate for every sensitive CMIOExtensionProvider method?
- Can authorizationStatusForClient:mediaType: probe TCC states of other PIDs?
- Preference impact: do writable prefs control eligibility/override lists that could load unsigned extensions?
- Continuity audio fuzzing: receiverhelper may be less scrutinized, test for memory corruption during stream setup
- Entitlement abuse: can unprivileged client proxy a request through the daemon's launchd job-manager entitlement?

**Copilot:**
- Per-endpoint, per-method authorization matrix
- Actual exported NSXPC interfaces vs. internal-only methods
- Whether writable prefs are consumed by daemon in security-relevant way
- Camera metadata: is it new/sensitive/unavailable via documented APIs?
- Targeted abuse testing of continuity audio endpoints

### Report Recommendation

**Unanimous: Do not report yet.** All three models recommend converting one hypothesis into a concrete bug before submission.

**Highest-value paths to a reportable finding:**
1. **Root file read**: Prove get-preference-image triggers arbitrary file read from unprivileged caller (Copilot, Codex)
2. **TCC probe abuse**: Use requestAccessForClient:mediaType: or authorizationStatusForClient:mediaType: to query or trigger TCC for another process (Gemini)
3. **Preference-to-privilege chain**: Write a preference key that changes privileged daemon behavior (e.g., loading unsigned extension, suppressing TCC prompt) (All three)
4. **Launchd job-manager proxy**: Check if any XPC method allows unprivileged client to start/stop arbitrary launchd jobs via the daemon's entitlement (Gemini)
5. **Continuity audio fuzzing**: Less-scrutinized endpoints may have memory corruption bugs (Gemini)

### Key Disagreements

- **No significant disagreements.** All three models converge tightly on INFO/LOW severity, insufficient PoC, and do-not-report.
- **Emphasis differences**: Gemini provides the most specific next-step suggestions (TCC probe, launchd proxy, continuity audio fuzzing). Codex focuses on systematic methodology gaps (per-method auth matrix, negative testing). Copilot emphasizes that the "root file read" claim was already disproven by follow-up testing.
- **Root file read status**: Copilot explicitly notes this was tested and found not reachable from UID 501. Codex and Gemini treat it as untested. This is an important clarification -- the title claim ("Root File Read Primitive") appears to be invalidated by the researcher's own follow-up probe.
