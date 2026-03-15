# Finding V-009 Review: secinitd (allow file*) + Jetsam Kill (IOSurface Jetsam Bypass)
## Date: 2026-03-15

### Consensus Table

| Question | Codex | Gemini | Copilot | Consensus |
|----------|-------|--------|---------|-----------|
| Severity correct? | No - LOW-MEDIUM, not MEDIUM-HIGH | No - MEDIUM pending fail-open test, not MEDIUM-HIGH | No - LOW/MEDIUM pending re-test | AGREE: Overstated. Downgrade to MEDIUM pending validation of security impact |
| PoC sufficient? | No - daemon death proven, security impact not | No - stops at "last mile" | No - contradictory evidence, no system impact proof | AGREE: Insufficient. Daemon kill demonstrated but security consequence unproven |
| Would report? | No | No | No | AGREE: Do not report until security boundary violation proven |

### Severity Assessment

All three models agree MEDIUM-HIGH is **premature**. The finding proves daemon termination via memory pressure but not a security boundary violation.

- **Codex**: LOW to MEDIUM DoS. Demonstrated memory-pressure kills but not security bypass or durable degradation. The "sandbox bypass window" and "trust gap" claims are hypothetical. Apple will classify as reliability/resource-exhaustion unless attacker-controlled security impact is proven.
- **Gemini**: MEDIUM (DoS) if secinitd fails closed (processes block until restart). HIGH/CRITICAL if secinitd fails open (processes launch unsandboxed). Recommends downgrade to MEDIUM until sandbox bypass window is empirically verified.
- **Copilot**: LOW/MEDIUM pending re-test. Notes internally contradictory evidence in the repo (some artifacts say "NO LEAK", others say "PARTIAL LEAK" +14MB, others say "LEAK" +92MB). Also flags methodology issue: leak-test tools hardcode 4096 page size while A18 Pro uses 16384.

### PoC Sufficiency

All models agree the PoC proves **daemon death** but stops short of proving **security impact**.

**Missing items (consolidated):**
1. **Sandbox bypass proof**: Launch a sandboxed binary during secinitd restart window; check if sandbox_check returns false (Gemini)
2. **Resource attribution proof**: footprint -a / vmmap -summary showing attacker process has low PhysFootprint while IOSurface memory is pegged (Gemini)
3. **Deterministic reproducer**: Exact parameters -- surface count, dimensions, pixel format, allocation rate, baseline free memory, success rate across reboots (Codex)
4. **Unified logs / crash evidence**: Kill reason, timestamps, PID transitions (Codex)
5. **Impact validation per daemon**: What happens when trustd is dead? Does TLS fail-open or fail-closed? (All three)
6. **Consistent test results**: Reconcile contradictory NO LEAK vs PARTIAL LEAK vs LEAK artifacts (Copilot)
7. **Fix methodology**: Use host_page_size() not hardcoded 4K on ARM64 (Copilot)

### Missing Analysis

**Codex:**
- Is this meaningfully different from any unprivileged memory exhaustion DoS?
- Does attacker need app sandbox exceptions or special entitlements?
- How reproducible across runs, memory states, and hardware variants?
- No proof secinitd absence permits unsandboxed launch
- No proof trustd failure causes unsafe accept/reject behavior
- IOSurface memory under-attribution claim is unproven (central to novelty)

**Gemini:**
- secinit blocking behavior: does libsystem_secinit.dylib wait for Mach port response? If so, system hangs rather than bypasses
- trustd fallback: does Security.framework default to "trusted" or "untrusted" when unreachable?
- Entitlement requirements: does it work from a hardened App Store sandbox?
- Kernel accounting: verify IOSurface is actually exempt from memorystatus_jiffies calculation

**Copilot:**
- Reconcile contradictory evidence across test artifacts
- Fix page size methodology (4K vs 16K)
- Determine if impact is global or only attacker-process-held kernel memory
- Quantify recovery latency, per-process/per-UID limits
- Validate claimed chain to daemon kills independently from IOSurface work

### Report Recommendation

**Unanimous: Do not report yet.** All three models recommend proving one of two things first:

1. **Case A - Fail-open proof**: Process launches without sandbox during secinitd downtime (makes this HIGH/CRITICAL)
2. **Case B - Resource accounting bypass**: IOSurface memory is misaccounted, allowing attacker to force pressured-exit kills while surviving (makes this a novel DoS mechanism)

If neither can be proven, this is a generic local memory-pressure DoS that Apple will likely dismiss.

### Key Disagreements

- **Severity floor**: Codex says LOW-MEDIUM; Gemini says MEDIUM (DoS); Copilot says LOW/MEDIUM. Minor spread but all below the finding's self-assessed MEDIUM-HIGH.
- **Fail-open vs fail-closed**: Gemini explicitly frames this as the pivotal question and recommends testing it immediately. Codex treats it as one of several missing items. Copilot focuses more on evidence consistency issues.
- **Novelty question**: Codex asks whether this is meaningfully different from any memory exhaustion DoS. Gemini implicitly accepts the IOSurface mechanism as somewhat novel. This is a key question -- if it is just generic memory pressure, the finding loses most of its value regardless of daemon impact.
- **Evidence quality**: Only Copilot flagged the internal contradictions in test results and the page-size methodology bug. The other two models did not examine the artifacts deeply enough to catch this.
