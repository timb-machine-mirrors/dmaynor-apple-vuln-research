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
4. **Record what you did.** Append an `### Iteration N (YYYY-MM-DD)`
   subsection under the idea with 4–10 lines summarizing: what you tried,
   what you observed, and whether it changed your assessment of the idea.
5. **Increment `Iterations:` by 1, update `Last-run:` date.**
6. **Decide the idea's next status:**
   - Found a reportable bug / crash / exploit chain → `Status: DONE` +
     add `Outcome:` with a link to the finding doc you wrote.
   - `Max iterations` reached or 2+ iterations with no new signal →
     `Status: DONE` + `Outcome: exhausted, no finding`.
   - Discovered a blocker you can't resolve this session → `Status:
     BLOCKED` + add `Blocker:` line.
   - Still productive angles remain → keep `Status: ACTIVE`.
7. **Commit and push.** One commit per iteration:
   - `git add research-ideas.md` and any new findings / artifacts / tools
     you created.
   - Commit message: `ideas-loop IDEA-NNN #N: <one-line summary>`.
   - `git pull --rebase && git push`.

## Rules

- **Safety:** 127.0.0.1 only for any network probing. Authorized R&D
  hardware only. No LAN-side traffic to peer devices (iPad, iPhone,
  AppleTVs, Cortex relay). Follow the safety rules in `CLAUDE.md`.
- **One idea per iteration.** Don't pivot to a different idea mid-run.
  If the current idea stalls, mark it `DONE` or `BLOCKED` and exit —
  the next iteration will pick the next idea.
- **Commit whenever you write something.** Even partial progress. Failed
  attempts are evidence of exhaustion.
- **If you edit `research-ideas.md`, edit in place** — don't rewrite the
  whole file. Just update the one idea's fields and append its
  iteration subsection.
- **Don't mark `DONE` to escape hard work.** If an iteration is slow or
  frustrating, it's still progress. `DONE` means "no more productive
  angles" or "goal achieved", not "I got tired".
- **Don't add new ideas mid-iteration.** Write them in a scratchpad and
  surface in your commit message; the user will decide whether to queue
  them.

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
