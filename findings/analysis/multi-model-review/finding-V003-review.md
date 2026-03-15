# Finding V-003 Review: IOAESAccelerator Uninterruptible Kernel Hang
## Date: 2026-03-15

### Consensus Table

| Question | Codex | Gemini | Copilot | Consensus |
|----------|-------|--------|---------|-----------|
| Severity correct? | No — LOW, not HIGH; local availability only, no system-wide crypto impact | No — MEDIUM (~5.5 CVSS); unpriv reboot-required DoS but limited scope | No — not yet a standalone vulnerability without scope proof | AGREE (all say overrated; range LOW to MEDIUM) |
| PoC sufficient? | No — internal inconsistency between direct hang and fork-only hang | Nearly ready — needs kernel backtrace and sandbox confirmation | No — needs clean minimal repro and proof of system-wide impact | AGREE (all say insufficient) |
| Would report? | Not yet — tighten to falsifiable claim first | Yes — unpriv unkillable process bug Apple generally fixes | Not as-is — needs boundary failure or system-wide DoS proof | DISAGREE (Gemini says yes; Codex/Copilot say not yet) |

### Severity Assessment
- **Codex** rates LOW: local availability issue against a user-accessible IOKit client. No privilege escalation, memory corruption, sandbox escape, data exposure, or system-wide crypto break. Could move to MEDIUM if hardware channel is globally wedged for other clients.
- **Gemini** rates MEDIUM (~5.5 CVSS): reachable from unprivileged context, requires reboot to recover, but no EoP/info leak/RCE. Notes it is a local DoS affecting a specific hardware peripheral, not a kernel crash.
- **Copilot** suggests LOW/informational until live system-wide impact is shown. The downgrade from the original rating makes sense since the finding is self-inflicted DoS.

**Net assessment:** All three agree the current severity is overrated. Range is LOW (Codex, Copilot) to MEDIUM (Gemini). The key differentiator is whether the AES hardware lock is global or per-client.

### PoC Sufficiency
All three models agree the PoC is **not sufficient**. Key gaps:

- **Internal inconsistency (Codex, critical):** The finding says selector 2 hangs immediately from unprivileged process, but aes_dos_poc.c shows the parent can call selector 2 successfully and the hang appears only in a forked child. aes_deep_probe.c uses an inherited connection in the child. Apple needs clarity: does the bug require fork(), inherited Mach ports, or just an invalid input contract?
- **Kernel backtrace (Gemini):** Apple engineers need the exact kernel hang point. Provide via sysdiagnose or lldb.
- **Sandbox confirmation (Gemini):** Test reachability from com.apple.security.app-sandbox or WebContent sandbox.
- **Persistence proof (Codex):** Show via sample/spindump/stackshot/sysdiagnose that the process truly survives SIGKILL. Show reboot is truly required (not just process exit / service close / watchdog timeout).
- **Environment details (all):** Exact device model, OS build, SIP/Developer Mode state, reproducibility rate.
- **Single minimal PoC (all):** One trigger path only, not multiple tools with different approaches.

### Missing Analysis
- **Root cause is speculative (Codex):** "Missing key/IV/data buffer" is not demonstrated from code or kernel traces. Need actual kernel stack showing where the thread blocks.
- **fork() vs direct call (Codex):** No distinction between a service-level bug and unsafe post-fork() use of an IOKit connection. This fundamentally changes the bug class.
- **Global vs per-client lock (Codex, Gemini):** No confirmation whether the stuck thread holds a global hardware lock (system-wide AES unusable) or only its own client state. This is the key severity differentiator.
- **Interruptibility analysis (Gemini):** Identify if kext uses IOLockLock, non-interruptible msleep/IOWait, or similar. Explain why the wait is uninterruptible.
- **Watchdog behavior (Gemini):** Does the system eventually kernel panic from spinlock timeout or watchdog? If it never panics but hardware remains locked, suggests hardware semaphore leak.
- **Terminology (Codex):** "Unkillable zombie" is inaccurate; 'U' means uninterruptible sleep, not zombie. Fix for vendor report.
- **Cross-platform claim (Codex):** "Likely on all Apple Silicon / iPhone" is too broad without validation on other devices.
- **Test matrix (Codex):** Need results across fresh process, post-fork(), post-exec(), multiple connections, and sandboxed app context.

### Report Recommendation
- **Codex:** Do not report yet. Tighten into a reproducible, falsifiable claim: "post-fork() use of AppleS8000AESAccelerator selector 2 can wedge the calling thread in uninterruptible sleep on build X." Then report.
- **Gemini:** Report. An unprivileged user should never be able to put a kernel thread into an uninterruptible state that ignores SIGKILL. Apple generally fixes these. Caveat: may not qualify for high bounty unless sandbox-reachable or system-wide impact shown.
- **Copilot:** Do not report as standalone. Wait until there is a concrete boundary failure or reliable system-wide DoS proof.

### Key Disagreements
1. **Reportability now vs later:** Gemini says report now (Apple fixes unkillable-process bugs). Codex and Copilot say wait until the trigger mechanism is clarified (fork-dependent or not) and impact scope is proven.
2. **Severity floor:** Codex says LOW; Gemini says MEDIUM. The gap is whether "reboot required to recover" alone is enough to elevate from LOW.
3. **Root cause clarity:** Codex flagged a critical inconsistency — the finding claims direct hang but the PoC code shows fork-dependent behavior. This must be resolved before any report. Gemini and Copilot did not catch this specific contradiction.
4. **Bug class:** If fork-dependent, this may be an IOKit-post-fork misuse bug (lower severity, known class). If direct-call, it is a genuine kernel DoS in the AES driver (higher severity). This distinction drives the entire assessment.
