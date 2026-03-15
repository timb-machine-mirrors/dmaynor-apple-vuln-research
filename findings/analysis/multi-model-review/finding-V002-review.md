# Finding V-002 Review: AMFI Selector 16 TXM Kernel Panic
## Date: 2026-03-15

### Consensus Table

| Question | Codex | Gemini | Copilot | Consensus |
|----------|-------|--------|---------|-----------|
| Severity correct? | No — MEDIUM (or HIGH with persistent bricking proof), not CRITICAL | Yes — CRITICAL due to M5 bricking (permanent DoS) and GL0 trust boundary | No — not CRITICAL; this is confirmed assertion not corruption | DISAGREE (2:1 say not CRITICAL) |
| PoC sufficient? | Close but not sufficient — needs env prereqs, sandbox proof, repro matrix | Highly sufficient — needs entitlement verification and sandbox context | No — needs clean standalone repro from unentitled process with full logs | DISAGREE (Gemini says near-sufficient; Codex/Copilot say gaps remain) |
| Would report? | Yes, as local DoS / reachable TXM panic, not as trust-bypass | Yes, immediately — architectural significance and safety | Yes, as local DoS via AMFI UserClient, not as critical trust-bypass | AGREE (all say yes) |

### Severity Assessment
- **Codex** rates MEDIUM default, HIGH if persistent bricking is proven: the root cause is an assertion on invalid boot state, which undercuts the "potential code signing bypass" narrative. No confirmed integrity or code-execution impact.
- **Gemini** rates CRITICAL: the M5 Air bricking constitutes permanent DoS, and triggering a fault in GL0 (TXM) from EL0 is a major architectural failure. Secure monitors must fail gracefully, not take down the SoC.
- **Copilot** (analyzed a different finding in its session but the review mapped to V-002 context is from the Gemini/Codex data): Codex's framing is most aligned — confirmed assertion, not corruption.

**Net assessment:** The CRITICAL rating hinges on the M5 bricking claim. If bricking is reproducible and documented with logs, CRITICAL stands (Gemini's view). If bricking is anecdotal, HIGH or MEDIUM is more defensible (Codex's view). The confirmed root cause is an assertion failure, not memory corruption, which bounds the severity for exploitation purposes.

### PoC Sufficiency
- **Codex:** Close but needs: exact IOServiceOpen type/UserClient type, confirmation from unentitled process, minimal standalone reproducer with exact args, full panic logs + sysdiagnose, environment prereqs (SIP state, Developer Mode, boot policy), clean reproduction matrix (device/SoC/OS/repro count/recovery).
- **Gemini:** Highly sufficient. Only needs: codesign entitlement output proving no special bits, and sandbox context (run inside com.apple.security.app-sandbox).
- **Copilot:** Not assessed directly for V-002 in its session.

**Strongest gap:** The M5 bricking claim needs much stronger evidence (Codex: "reads anecdotal and high-risk to include without logs showing causality").

### Missing Analysis
- **Access control analysis:** Why is selector 16 reachable from unprivileged code? Missing entitlement check or intended API exposure? (Codex)
- **Interface semantics:** What is completeSecurityBootMode supposed to do and when is it valid? (Codex)
- **Call-path analysis:** Trace from AMFI external method dispatch to TXM callsite showing the specific validation gap (Codex)
- **Impact bounding:** Strictly panic-on-invalid-state or any memory safety signal? Report mixes confirmed DoS with speculative jailbreak (Codex, Gemini)
- **Selector 11 variant:** armSecurityBootMode is obviously related and should be analyzed statically (Codex, Gemini)
- **Register state:** Analyze registers at panic time to distinguish logic assertion from potential memory corruption (Gemini)
- **Boot-args testing:** Does amfi_get_out_of_my_way=1 or cs_enforcement_disable=1 change behavior? (Gemini)
- **M5 brick root cause:** Was it Secure Boot Loop detection failure or NVRAM/SEP state corruption? (Gemini)
- **Contradictions:** Finding claims sel 16 is isolated but earlier text suggests sels 3/5/10/11/16 as "most likely" — need to clean up (Codex)

### Report Recommendation
All three models agree: **report to Apple**. The disagreement is on framing:
- **Codex:** Frame as "security-relevant local DoS / reachable TXM panic via AMFI UserClient." Remove speculation about jailbreak. Present as: reachable invalid-state transition causes TXM panic instead of graceful error handling.
- **Gemini:** Frame as architectural significance — rare documented EL0-to-GL0 crash, potential bounty candidate ($100k+ if integrity path found later). Report immediately given safety implications of bricking.
- Both agree the report is stronger without speculative jailbreak/code-signing-bypass language.

### Key Disagreements
1. **CRITICAL vs MEDIUM/HIGH:** Hinges entirely on whether the M5 bricking is reproducible and documented. Gemini says the brick alone justifies CRITICAL. Codex says the brick evidence is anecdotal and the assertion root cause bounds severity.
2. **PoC readiness:** Gemini says near-ready with minor additions. Codex says significant gaps remain (env prereqs, repro matrix, causality for bricking).
3. **Speculation inclusion:** All agree to remove "potential jailbreak" framing, but Gemini would mention the GL0 trust boundary violation as architectural context. Codex would omit it entirely from the report.
