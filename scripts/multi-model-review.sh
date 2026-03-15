#!/bin/bash
# multi-model-review.sh — Autonomous multi-model research review
#
# Spawns a Claude agent that orchestrates Codex, Gemini, and Copilot
# to review the apple-vuln-research findings at both high and atomic levels.
#
# Runs in tmux so it doesn't block the interactive Claude session.
#
# Usage:
#   tmux new-session -d -s review
#   tmux send-keys -t review './scripts/multi-model-review.sh' Enter
#
# Monitor:
#   tail -f logs/multi-model-review.log
#   cat .review-heartbeat

set -euo pipefail

REPO_DIR="${REPO_DIR:-$HOME/code/apple-vuln-research}"
LOG_DIR="$REPO_DIR/logs"
OUTPUT_DIR="$REPO_DIR/findings/analysis/multi-model-review"
LOG_FILE="$LOG_DIR/multi-model-review-$(date +%Y%m%d-%H%M%S).log"
HEARTBEAT="$REPO_DIR/.review-heartbeat"

mkdir -p "$LOG_DIR" "$OUTPUT_DIR"

caffeinate -dims -w $$ &
CAFFEINATE_PID=$!
trap "kill $CAFFEINATE_PID 2>/dev/null; exit" EXIT INT TERM

echo "╔══════════════════════════════════════════════════════╗"
echo "║  Multi-Model Research Review                         ║"
echo "║  Orchestrator: Claude Code                           ║"
echo "║  Reviewers: Codex, Gemini, Copilot                   ║"
echo "║  Output: findings/analysis/multi-model-review/       ║"
echo "╚══════════════════════════════════════════════════════╝"
echo ""
echo "[$(date)] Starting review orchestration..."

cat > "$HEARTBEAT" <<EOF
task=multi-model-review
status=running
started=$(date -u +%Y-%m-%dT%H:%M:%SZ)
pid=$$
EOF

# The review prompt fed to the orchestrating Claude instance
REVIEW_PROMPT=$(cat <<'PROMPT'
You are the orchestrator of a multi-model security research review.
You have access to three external AI agents via shell commands:

TOOLS:
- codex exec "prompt"                           # OpenAI Codex (no stdin, content in prompt)
- echo "content" | gemini --prompt "question"   # Google Gemini (stdin + --prompt)
- echo "content" | copilot -p "question" --yolo # GitHub Copilot (stdin + -p + --yolo)

YOUR TASK:
Review the apple-vuln-research campaign in two phases.

## PHASE 1: HIGH-LEVEL REVIEW

For each of the 3 external agents, send the research brief and ask:
1. Overall methodology assessment
2. Which unreported findings (#5-14) to file next
3. Missed attack surfaces
4. CVSS scoring critique
5. Top 3 priorities for next phase

Read findings/analysis/vulnerability-catalog.md for the brief.
Send relevant sections to each agent. Collect responses.
Write the consolidated high-level review to:
  findings/analysis/multi-model-review/high-level-review.md

## PHASE 2: ATOMIC FINDING REVIEW

For EACH of the top 10 findings in the vulnerability catalog:
1. Read the finding file
2. Send the finding text to all 3 agents asking:
   - Is the severity rating correct?
   - Is the PoC sufficient for a vendor report?
   - What's missing from the analysis?
   - Would you report this? Why/why not?
3. Collect all 3 responses
4. Write a per-finding review to:
   findings/analysis/multi-model-review/finding-V{NNN}-review.md

Include a consensus table in each review showing where models agree/disagree.

## PHASE 3: SYNTHESIS

After both phases, write:
  findings/analysis/multi-model-review/synthesis.md

This should contain:
- Where all 3 models agree (high confidence findings)
- Where models disagree (needs human judgment)
- Consolidated list of missed attack surfaces
- Recommended next 5 reports to file (ranked by model consensus)
- Overall campaign grade (A-F) from each model

## RULES
- Run agents in parallel where possible (background with & and wait)
- Save raw agent responses to findings/analysis/multi-model-review/raw/
- If an agent times out (>60s), skip it and note "TIMEOUT" in the review
- Commit findings after each phase
- Update .review-heartbeat with current phase
- Do NOT modify any existing findings — this is review only

## OUTPUT FORMAT
Each review file should have:
```
# [Title]
## Model Assessments
### Codex
[response]
### Gemini
[response]
### Copilot
[response]
## Consensus
| Question | Codex | Gemini | Copilot | Agreement |
## Human Action Items
[what the human should do based on this review]
```
PROMPT
)

echo "[$(date)] Launching Claude orchestrator..."
echo "$REVIEW_PROMPT" | env -u CLAUDECODE claude --print \
    --dangerously-skip-permissions \
    --verbose \
    2>&1 | tee "$LOG_FILE"

EXIT_CODE=${PIPESTATUS[0]}
echo "[$(date)] Review complete (exit: $EXIT_CODE)"

# Update heartbeat
cat > "$HEARTBEAT" <<EOF
task=multi-model-review
status=complete
started=$(date -u +%Y-%m-%dT%H:%M:%SZ)
finished=$(date -u +%Y-%m-%dT%H:%M:%SZ)
exit_code=$EXIT_CODE
pid=$$
EOF

# Commit results
cd "$REPO_DIR"
if [[ -d "$OUTPUT_DIR" ]] && [[ -n "$(ls -A "$OUTPUT_DIR" 2>/dev/null)" ]]; then
    git add "$OUTPUT_DIR"
    git commit -m "Multi-model review: Codex + Gemini + Copilot assess research campaign

Co-Authored-By: Claude Opus 4.6 (1M context) <noreply@anthropic.com>" || true
    git push origin main 2>&1 || true
fi

echo "[$(date)] Review script finished."
