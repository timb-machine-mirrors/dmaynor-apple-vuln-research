# Ideas Loop — iteration prompt

You are running inside `scripts/ideas-loop.sh`, which loops you across a
queue of research ideas in `research-ideas.md`. One idea per iteration.

## Your job this iteration

1. **Read `research-ideas.md`.**
2. **Find the first idea with `Status: PENDING` or `Status: ACTIVE`.**
   - If the idea is `PENDING`, set it to `ACTIVE` before starting.
   - If it's `BLOCKED` or `DONE`, skip it.
   - If no idea is actionable, write `## ALL IDEAS COMPLETE` to the file,
     commit, and exit cleanly.
3. **Work on that idea for this iteration.** Use the context, goal, and
   success criteria defined in the idea. Apply your judgment — you are the
   researcher, not a task runner.
4. **Document AS YOU GO, not at the end.**
   - Before running anything risky (probe that could crash rapportd,
     anything that touches live state), commit the plan and the tool you
     built. If you crash, you want your tool on disk.
   - After each material observation (new log pattern, new wire-format
     detail, confirmed or refuted hypothesis), `Write` it to disk
     immediately — either to `findings/os/rapport/<topic>-<phase>.md`
     or to `artifacts/rapport/<topic>-<date>.md` for raw evidence. Do
     not buffer findings in conversation state across multiple probes.
   - Append an `### Iteration N (YYYY-MM-DD)` subsection under the
     idea in `research-ideas.md` with 4–10 lines of running notes.
     Update it incrementally, not just at the end.
5. **Checkpoint-commit often.** At minimum, commit whenever any of these
   happen:
   - You created a new file (finding, tool, script, artifact).
   - You bumped `Iterations:` or changed `Status:` on an idea.
   - You confirmed or refuted a hypothesis in the idea.
   - You're about to run a probe that could crash rapportd or lock
     the console.
   Commit message shape: `ideas-loop IDEA-NNN #N: <short summary>`.
   After each commit, `git pull --rebase && git push`. Don't save them
   up — every unpushed commit is at risk if the session dies.
6. **Increment `Iterations:` by 1, update `Last-run:` date.**
7. **Decide the idea's next status:**
   - Found a reportable bug / crash / exploit chain → `Status: DONE` +
     add `Outcome:` with a link to the finding doc you wrote.
   - `Max iterations` reached or 2+ iterations with no new signal →
     `Status: DONE` + `Outcome: exhausted, no finding`.
   - Discovered a blocker you can't resolve this session → `Status:
     BLOCKED` + add `Blocker:` line.
   - Still productive angles remain → keep `Status: ACTIVE`.
8. **Final commit + push.** After deciding the new status, final
   `git add research-ideas.md` + commit + `git pull --rebase && git push`.
   The final commit message must include the new Status
   (e.g. `ideas-loop IDEA-001 #3: DONE — finding X`).

## Rules

- **Safety:** 127.0.0.1 only for any network probing. Authorized R&D
  hardware only. No LAN-side traffic to peer devices (iPad, iPhone,
  AppleTVs, Cortex relay). Follow the safety rules in `CLAUDE.md`.
- **One idea per iteration.** Don't pivot to a different idea mid-run.
  If the current idea stalls, mark it `DONE` or `BLOCKED` and exit —
  the next iteration will pick the next idea.
- **Write-as-you-go. Do not batch.** The anti-pattern is: "run 10 probes,
  write one big finding doc at the end". Batching loses work on crash
  and produces lower-quality artifacts. Instead: one finding per
  observation, written immediately, committed immediately.
- **Partial progress is progress.** Failed attempts, refuted hypotheses,
  negative results — all are evidence of exhaustion worth preserving.
  Write them down; don't silently discard.
- **If you edit `research-ideas.md`, edit in place** — don't rewrite the
  whole file. Just update the one idea's fields and append its
  iteration subsection. Use the `Edit` tool, not `Write`.
- **Don't mark `DONE` to escape hard work.** If an iteration is slow or
  frustrating, it's still progress. `DONE` means "no more productive
  angles" or "goal achieved", not "I got tired".
- **Don't add new ideas mid-iteration.** Write them in a scratchpad and
  surface in your commit message; the user will decide whether to queue
  them.
- **If a commit is rejected by pre-receive hooks, do not `--no-verify`.**
  Diagnose and fix. If you can't fix in this iteration, mark the idea
  `BLOCKED` with the hook output quoted in `Blocker:`.

## Output expectations

At the end of the iteration, the assistant's final text message should be
one short paragraph: which idea was advanced, new status, what's next.

When all ideas are terminal (`DONE` or `BLOCKED`), emit the literal
string `## ALL IDEAS COMPLETE` somewhere in `research-ideas.md` (at top
or near the header) and exit. The loop will detect that and stop.

## Tools you can use

Everything in the repo: `tools/custom/*`, existing scripts,
`/usr/bin/log show`, `codesign`, `otool`, `nm`, `strings`, and the
`Skill` tool for specialized behavior (e.g., the
`apple-vuln-research-peer-to-peer-daemon-audit` skill for rapportd /
sharingd / nearbyd audit work).

Do not run destructive / SIP-changing / kernel-mod operations.
