● Read RESEARCH_STATE.md
  └ 1 line read

● Read PROGRESS.md
  └ 1 line read

● Todo added: Identify target finding

● Check repo status and recent commits
  $ git --no-pager status --short && printf '\n---RECENT---\n' && git --no-pager log --oneline -n 10
  └ 18 lines...

● List directory findings/analysis/multi-model-review
  └ 2 files found

● Grep "V-014|NECP|finding|severity" (/Users/dmaynor/code/apple-vuln-research/PROGRESS.md)
  └ 80 lines found

● Grep "V-014|NECP|severity|pending|review"
(/Users/dmaynor/code/apple-vuln-research/RESEARCH_STATE.md)
  └ 32 lines found

● Grep "severity|CVSS|PoC|report|Apple"
(/Users/dmaynor/code/apple-vuln-research/findings/analysis/multi-model-review)
  └ 5 lines found

I’m narrowing in on the most likely target finding from recent work: `V-014 NECP Resource Exhaustion`, which was just re-rated in the latest commit. I’m checking the actual finding doc and review notes now so the assessment is grounded in the repo, not guesswork.

● Read findings/analysis/multi-model-review/high-level-review.md
  └ 160 lines read

● Grep "V-014|NECP Resource Exhaustion|CVSS|PoC|report"
(/Users/dmaynor/code/apple-vuln-research/findings/analysis/multi-model-review/raw)
  └ 5 lines found

● Glob "**/*V-014*" in /Users/dmaynor/code/apple-vuln-research
  └ No matches found

● Grep "V-014|NECP Resource Exhaustion|severity|CVSS|PoC|missing|report"
(/Users/dmaynor/code/apple-vuln-research/findings)
  └ 80 files found

✗ Read findings/analysis/multi-model-review/raw/copilot-v014.md
  Path does not exist

✗ Read findings/analysis/multi-model-review/raw/codex-v014.md
  Path does not exist

✗ Read findings/analysis/multi-model-review/raw/gemini-v014.md
  Path does not exist

● Read findings/analysis/vulnerability-catalog.md lines 1-220
  └ 220 lines read

● Read findings/os/necp-exploitation-deep-dive.md lines 1-260
  └ 210 lines read

● Grep "V-014|NECP Kernel Resource Exhaustion"
(/Users/dmaynor/code/apple-vuln-research/findings/analysis/multi-model-review/raw)
  └ 2 files found

● Glob "**/*necp*leak*" in /Users/dmaynor/code/apple-vuln-research
  └ 10 files found

● Grep "necp_leak_test|NO PERSISTENT LEAK|reclaims|same-process DoS"
(/Users/dmaynor/code/apple-vuln-research)
  └ 23 lines found

The key twist is real: the original NECP writeup claimed a kernel resource-exhaustion bug, but later verification says cleanup happens correctly after process exit. I’m comparing the original exploitation doc to the downgrade note so I can judge whether `LOW` is justified and what Apple would still need in a report.

● Read findings/analysis/vs9-unexercised-tool-verification.md lines 1-120
  └ 119 lines read

● Read artifacts/necp-leak-test/necp_leak_test_50mb.txt lines 1-120
  └ 19 lines read

● Read tools/custom/necp-leak-test/necp_leak_test.c lines 1-220
  └ 118 lines read

● Read findings/os/necp-leak-test-result.md lines 1-220
  └ 26 lines read

● Todo completed: identify-finding, assess-finding

● Grep "NO LEAK|PARTIAL LEAK|Delta after child exit|same-process DoS"
(/Users/dmaynor/code/apple-vuln-research/findings/os/necp-leak-test-result.md)
  └ 1 line found

● Grep "Delta after child exit|PARTIAL LEAK|NO LEAK|225 MB/sec|security daemons"
(/Users/dmaynor/code/apple-vuln-research/findings/os/necp-exploitation-deep-dive.md)
  └ 4 lines found

Assuming the finding is **V-014: NECP Kernel Resource Exhaustion**.

1. **Severity:** `LOW` is the safest current rating, possibly even “informational/low-quality DoS” until live impact is shown. The downgrade from MEDIUM makes sense because the later verification disproves the original “persistent kernel leak” claim. But the analysis is internally inconsistent: `necp-exploitation-deep-dive.md` claims **225 MB/sec wired memory** and possible daemon kills, while the later docs claim **same-process DoS only**. If you can prove sustained system-wide pressure, daemon termination, or degraded networking while the attacker stays alive, re-rate to **MEDIUM**.

2. **PoC quality for Apple:** **Not sufficient yet.** What’s missing:
   - One clean, minimal repro with exact syscalls, action IDs, parameter format, and expected output.
   - A **single consistent result**; right now the repo contains both “NO LEAK” and an artifact showing `VERDICT: PARTIAL LEAK`.
   - Demonstration of **user-visible/system-visible impact** while the process is running: memory pressure, daemon kill, watchdog event, networking degradation, or inability of other processes to allocate/use NECP.
   - Environment details: exact build, privileges, whether sandboxed app works, reboot/GC timing, and reproducibility rate.
   - `sysdiagnose`, panic/log evidence, and before/after `vm_stat` or equivalent.

3. **Missing analysis:**
   - Reconcile the contradiction between `necp-leak-test-result.md` and `artifacts/necp-leak-test/necp_leak_test_50mb.txt`.
   - Prove whether the effect is **global** or only self-inflicted.
   - Quantify upper bounds: per-process/per-UID limits, recovery latency, and whether process cycling can maintain pressure indefinitely.
   - Test impact on other subsystems, not just memory counters.
   - Clarify whether the PoC uses the same “fat” clients as the 225 MB/sec estimate; the leak-test code appears much simpler than the original exploit characterization.

4. **Would I report it?** **Not as a standalone Apple report in its current form.** Apple will likely view this as expected resource consumption unless you show a concrete boundary failure or reliable system-wide DoS. I would only report it after tightening the PoC and proving one of:
   - sustained cross-process/system impact, or
   - a meaningful exploit chain with another primitive.


Total usage est:        1 Premium request
API time spent:         1m 3s
Total session time:     1m 10s
Total code changes:     +0 -0
Breakdown by AI model:
 gpt-5.4                 274.6k in, 3.2k out, 248.2k cached (Est. 1 Premium request)
