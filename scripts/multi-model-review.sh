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
trap "kill $CAFFEINATE_PID 2>/dev/null; kill $MONITOR_PID 2>/dev/null; exit" EXIT INT TERM

# Hot-reload: track script hash for self-restart
SELF_HASH=$(md5 -q "$0" 2>/dev/null || md5sum "$0" 2>/dev/null | awk '{print $1}')
ITERATION=${REVIEW_RESTART_ITERATION:-0}

# Check for hot-reload restart
if [[ -n "${REVIEW_RESTART_ITERATION:-}" ]]; then
    echo "[$(date)] ♻ Resumed from hot-reload at iteration $REVIEW_RESTART_ITERATION"
    unset REVIEW_RESTART_ITERATION
fi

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

# Write review prompt to temp file (avoids heredoc quoting issues in bash)
REVIEW_PROMPT_FILE=$(mktemp)
cat > "$REVIEW_PROMPT_FILE" << 'ENDPROMPT'
You are the orchestrator of a multi-model security research review.
You have access to three external AI agents via shell commands:

TOOLS:
- codex exec "prompt"                           -- OpenAI Codex (no stdin, content in prompt)
- echo "content" | gemini --prompt "question"   -- Google Gemini (stdin + --prompt)
- echo "content" | copilot -p "question" --yolo -- GitHub Copilot (stdin + -p + --yolo)

YOUR TASK:
Review the apple-vuln-research campaign in two phases.

PHASE 1: HIGH-LEVEL REVIEW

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

PHASE 2: ATOMIC FINDING REVIEW

For EACH of the top 10 findings in the vulnerability catalog:
1. Read the finding file
2. Send the finding text to all 3 agents asking:
   - Is the severity rating correct?
   - Is the PoC sufficient for a vendor report?
   - What is missing from the analysis?
   - Would you report this? Why or why not?
3. Collect all 3 responses
4. Write a per-finding review to:
   findings/analysis/multi-model-review/finding-VNNN-review.md

Include a consensus table in each review showing where models agree or disagree.

PHASE 3: SYNTHESIS

After both phases, write:
  findings/analysis/multi-model-review/synthesis.md

This should contain:
- Where all 3 models agree (high confidence findings)
- Where models disagree (needs human judgment)
- Consolidated list of missed attack surfaces
- Recommended next 5 reports to file (ranked by model consensus)
- Overall campaign grade (A-F) from each model

RULES:
- Run agents in parallel where possible (background with & and wait)
- Save raw agent responses to findings/analysis/multi-model-review/raw/
- If an agent times out (>60s), skip it and note TIMEOUT in the review
- Commit findings after each phase
- Update .review-heartbeat with current phase
- Do NOT modify any existing findings -- this is review only
ENDPROMPT

MAX_REVIEW_ITERATIONS=5  # review may need multiple passes

# Start a background progress monitor that prints status every 30s
(
    while true; do
        sleep 30
        TOTAL_FILES=$(find "$OUTPUT_DIR" -name "*.md" 2>/dev/null | wc -l | tr -d ' ')
        RAW_FILES=$(find "$OUTPUT_DIR/raw" -name "*.md" 2>/dev/null | wc -l | tr -d ' ')
        REVIEW_FILES=$(find "$OUTPUT_DIR" -maxdepth 1 -name "*.md" 2>/dev/null | wc -l | tr -d ' ')
        LOG_SIZE=$(du -sh "$LOG_FILE" 2>/dev/null | awk '{print $1}')
        HEARTBEAT_PHASE=$(grep "^phase:" "$HEARTBEAT" 2>/dev/null | cut -d: -f2 | tr -d ' ')
        HEARTBEAT_STATUS=$(grep "^status:" "$HEARTBEAT" 2>/dev/null | cut -d: -f2 | tr -d ' ')

        echo "[$(date)] ── PROGRESS ──────────────────────────────────────"
        echo "  Phase: $HEARTBEAT_PHASE | Status: $HEARTBEAT_STATUS"
        echo "  Raw responses: $RAW_FILES | Review files: $REVIEW_FILES | Total: $TOTAL_FILES"
        echo "  Log size: $LOG_SIZE | Iteration: $ITERATION/$MAX_REVIEW_ITERATIONS"

        # Show newest file
        NEWEST=$(find "$OUTPUT_DIR" -name "*.md" -newer "$HEARTBEAT" 2>/dev/null | tail -1)
        if [[ -n "$NEWEST" ]]; then
            echo "  Newest: $(basename "$NEWEST") ($(wc -l < "$NEWEST" | tr -d ' ') lines)"
        fi

        # Show what agents are running
        RUNNING_AGENTS=""
        pgrep -f "codex exec" >/dev/null 2>&1 && RUNNING_AGENTS+="codex "
        pgrep -f "gemini --prompt" >/dev/null 2>&1 && RUNNING_AGENTS+="gemini "
        pgrep -f "copilot -p" >/dev/null 2>&1 && RUNNING_AGENTS+="copilot "
        if [[ -n "$RUNNING_AGENTS" ]]; then
            echo "  Active agents: $RUNNING_AGENTS"
        fi
        echo ""
    done
) &
MONITOR_PID=$!

while true; do
    ITERATION=$((ITERATION + 1))

    if [[ "$ITERATION" -gt "$MAX_REVIEW_ITERATIONS" ]]; then
        echo "[$(date)] Max review iterations ($MAX_REVIEW_ITERATIONS) reached."
        break
    fi

    # Hot-reload: check if script changed
    NEW_SELF_HASH=$(md5 -q "$REPO_DIR/scripts/multi-model-review.sh" 2>/dev/null || md5sum "$REPO_DIR/scripts/multi-model-review.sh" 2>/dev/null | awk '{print $1}')
    if [[ "$NEW_SELF_HASH" != "$SELF_HASH" ]]; then
        echo "[$(date)] ♻ multi-model-review.sh changed — re-executing"
        kill $MONITOR_PID 2>/dev/null
        export REVIEW_RESTART_ITERATION="$ITERATION"
        exec "$REPO_DIR/scripts/multi-model-review.sh"
    fi

    # Check if review is already complete
    if [[ -f "$OUTPUT_DIR/synthesis.md" ]]; then
        echo "[$(date)] Synthesis already exists — review complete."
        break
    fi

    LOG_FILE="$LOG_DIR/multi-model-review-iter${ITERATION}-$(date +%Y%m%d-%H%M%S).log"

    echo "[$(date)] ═══ Review Iteration $ITERATION ═══"
    echo "[$(date)] Log: $LOG_FILE"
    echo "[$(date)] Output: $OUTPUT_DIR"
    echo ""

    # Write prompt to temp file
    REVIEW_PROMPT_FILE=$(mktemp)
    cat > "$REVIEW_PROMPT_FILE" << 'ENDPROMPT'
You are the orchestrator of a multi-model security research review.
You have access to three external AI agents via shell commands:

TOOLS:
- codex exec "prompt"                           -- OpenAI Codex (no stdin, content in prompt)
- echo "content" | gemini --prompt "question"   -- Google Gemini (stdin + --prompt)
- echo "content" | copilot -p "question" --yolo -- GitHub Copilot (stdin + -p + --yolo)

YOUR TASK:
Review the apple-vuln-research campaign. Check what already exists in
findings/analysis/multi-model-review/ and continue from where the last
iteration left off.

PHASE 1: HIGH-LEVEL REVIEW (if high-level-review.md does not exist)
- Read findings/analysis/vulnerability-catalog.md
- Send summary to each of the 3 agents asking for methodology assessment,
  filing priorities, missed surfaces, CVSS critique, and next phase priorities
- Save raw responses to findings/analysis/multi-model-review/raw/
- Write consolidated review to findings/analysis/multi-model-review/high-level-review.md
- Update .review-heartbeat with phase=1-high-level status=complete

PHASE 2: ATOMIC FINDING REVIEW (if high-level done but per-finding reviews missing)
- For each of the top 10 findings (V-001 through V-010):
  - Skip if finding-VNNN-review.md already exists
  - Read the finding, send to all 3 agents
  - Ask: severity correct? PoC sufficient? What is missing? Report or not?
  - Write per-finding review with consensus table
- Update .review-heartbeat with phase=2-atomic status=complete

PHASE 3: SYNTHESIS (if Phases 1+2 done but synthesis.md does not exist)
- Read all reviews, write findings/analysis/multi-model-review/synthesis.md
- Include: consensus points, disagreements, missed surfaces, recommended
  next 5 reports, campaign grade from each model
- Update .review-heartbeat with phase=3-synthesis status=complete

RULES:
- Run agents in parallel where possible (background with & and wait)
- Save raw responses to findings/analysis/multi-model-review/raw/
- If an agent times out (>60s), skip and note TIMEOUT
- Commit after each phase
- Do NOT modify existing findings -- review only
- Print what you are doing to stdout so the human can monitor progress
ENDPROMPT

    # Run orchestrator
    cat "$REVIEW_PROMPT_FILE" | env -u CLAUDECODE claude --print \
        --dangerously-skip-permissions \
        --verbose \
        2>&1 | tee "$LOG_FILE"

    EXIT_CODE=${PIPESTATUS[0]}
    rm -f "$REVIEW_PROMPT_FILE"

    echo "[$(date)] Iteration $ITERATION complete (exit: $EXIT_CODE)"

    # Commit any new output
    cd "$REPO_DIR"
    if [[ -n "$(git status --porcelain "$OUTPUT_DIR" 2>/dev/null)" ]]; then
        git add "$OUTPUT_DIR"
        git commit -m "Multi-model review: iteration $ITERATION output

Co-Authored-By: Claude Opus 4.6 (1M context) <noreply@anthropic.com>" || true
        git push origin main 2>&1 || true
    fi

    # Update heartbeat
    cat > "$HEARTBEAT" <<EOF
task=multi-model-review
iteration=$ITERATION
status=between-iterations
last_exit=$EXIT_CODE
timestamp=$(date -u +%Y-%m-%dT%H:%M:%SZ)
pid=$$
EOF

    # Check if synthesis is done
    if [[ -f "$OUTPUT_DIR/synthesis.md" ]]; then
        echo "[$(date)] Synthesis complete — review finished."
        break
    fi

    echo "[$(date)] Cooldown 10s before next iteration..."
    sleep 10
done

# Kill the monitor
kill $MONITOR_PID 2>/dev/null

EXIT_CODE=0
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
