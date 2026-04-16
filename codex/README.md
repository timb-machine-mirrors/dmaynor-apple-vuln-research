# Apple Silicon Crash Research Loop

`crash_research_loop.py` continuously watches `/Library/Logs/DiagnosticReports` and kernel panic locations, fingerprints unique crashes, and escalates new kext/DEXT signatures into Ghidra headless analysis.

## What it does

- Monitors crash and panic logs for new files.
- Extracts a crash signature based on faulting module, fault address, and top frames.
- Filters for kext/DEXT-related crashes.
- Runs Ghidra headless against the resolved binary and decompiles the function containing the crash address when possible.
- Classifies the likely bug class with lightweight heuristics.
- Appends a running report to `~/research/findings.md`.
- Mirrors the report into `artifacts/findings.md` and checkpoints `.state/` plus the mirror into git.
- Persists processed-file and processed-signature state in `.state/crash_research_state.json`.

## Run once

```bash
python3 crash_research_loop.py --once --verbose
```

## Run continuously

```bash
python3 crash_research_loop.py --poll-interval 30 --workers 2 --verbose
```

By default, each new finding triggers a scoped `git add`, `git commit`, and `git push` for the managed artifacts only. Use `--no-git-push` if you want local commits without pushing, or `--git-sync-interval` to raise the minimum sync cadence.

## Ghidra notes

- The script tries `GHIDRA_ANALYZE_HEADLESS`, then `analyzeHeadless` on `PATH`, then Homebrew Ghidra.
- It also checks `/opt/homebrew/opt/ghidra/libexec/support/analyzeHeadless`, which matches the alias you provided.

## Operational note

Run it directly from the CLI:

```bash
./run_loop.sh
```

The repo tracks only the managed runtime artifacts:

- `artifacts/findings.md`
- `.state/crash_research_state.json`

The main report still lives at `~/research/findings.md`, and the repo mirror is what gets committed and pushed automatically.
