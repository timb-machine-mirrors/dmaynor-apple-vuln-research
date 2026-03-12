#!/bin/bash
# research-loop.sh — Restart-with-state research loop
# Each iteration launches Claude Code with a fresh context, pointed at the research prompt.
# State persists via files in the repo.
#
# Usage: ./scripts/research-loop.sh [max_iterations] [cooldown_seconds]
#   max_iterations: 0 = unlimited (default: 0)
#   cooldown:       seconds between iterations (default: 60)
#
# Recommended launch:
#   tmux new-session -d -s research './scripts/research-loop.sh 0 60'
#   Or: nohup ./scripts/research-loop.sh 0 60 > logs/loop-output.log 2>&1 &

set -euo pipefail

REPO_DIR="$HOME/code/apple-vuln-research"
PROMPT_FILE="$REPO_DIR/RESEARCH_PROMPT.md"
STATE_FILE="$REPO_DIR/RESEARCH_STATE.md"
LOG_DIR="$REPO_DIR/logs"
MAX_ITERATIONS="${1:-0}"  # 0 = unlimited
COOLDOWN="${2:-60}"       # seconds between iterations
PUSH_EVERY=3             # push to remote every N successful iterations

# Track consecutive failures for backoff
consecutive_failures=0
successful_since_push=0
MAX_CONSECUTIVE_FAILURES=3
BACKOFF_SECONDS=300  # 5 min backoff after repeated failures

mkdir -p "$LOG_DIR"

# Prevent sleep while loop is running
caffeinate -dims -w $$ &
CAFFEINATE_PID=$!
trap "kill $CAFFEINATE_PID 2>/dev/null; exit" EXIT INT TERM

iteration=0

echo "╔══════════════════════════════════════════════════════╗"
echo "║  Apple Vuln Research Loop                           ║"
echo "║  Target: MacBook Neo (A18 Pro)                      ║"
echo "║  Max iterations: $(printf '%-5s' "${MAX_ITERATIONS:-∞}")                            ║"
echo "║  Cooldown: ${COOLDOWN}s between iterations                ║"
echo "║  Push every: ${PUSH_EVERY} successful iterations              ║"
echo "║  Failure backoff: ${BACKOFF_SECONDS}s after ${MAX_CONSECUTIVE_FAILURES} consecutive       ║"
echo "║  caffeinate PID: ${CAFFEINATE_PID}                             ║"
echo "╚══════════════════════════════════════════════════════╝"
echo ""
echo "[$(date)] Loop PID: $$"
echo "[$(date)] Logs: $LOG_DIR/"
echo ""

while true; do
    iteration=$((iteration + 1))

    # Check max iterations
    if [[ "$MAX_ITERATIONS" -gt 0 ]] && [[ "$iteration" -gt "$MAX_ITERATIONS" ]]; then
        echo "[$(date)] Max iterations ($MAX_ITERATIONS) reached. Stopping."
        break
    fi

    # Check if all tasks are done
    remaining=$(grep -c '^\- \[ \]' "$STATE_FILE" 2>/dev/null || echo "0")
    if [[ "$remaining" -eq 0 ]]; then
        echo "[$(date)] All research tasks completed!"
        break
    fi

    echo "[$(date)] === Iteration $iteration === ($remaining tasks remaining)"

    LOG_FILE="$LOG_DIR/iteration-${iteration}-$(date +%Y%m%d-%H%M%S).log"

    # Ensure clean git state before starting iteration
    cd "$REPO_DIR"
    if ! git diff --quiet 2>/dev/null || ! git diff --cached --quiet 2>/dev/null; then
        echo "[$(date)] Cleaning up uncommitted changes from previous iteration..."
        git add -A
        git commit -m "Auto-commit: uncommitted changes before iteration $iteration" || true
    fi

    # Launch Claude Code non-interactively
    cat "$PROMPT_FILE" | claude --print \
        --dangerously-skip-permissions \
        --verbose \
        2>&1 | tee "$LOG_FILE"

    exit_code=${PIPESTATUS[0]}
    echo "[$(date)] Iteration $iteration completed (exit: $exit_code)"

    # Commit any leftover uncommitted work (agent may have crashed before committing)
    cd "$REPO_DIR"
    if ! git diff --quiet 2>/dev/null || ! git diff --cached --quiet 2>/dev/null; then
        git add -A
        git commit -m "Auto-commit: iteration $iteration cleanup (exit: $exit_code)" || true
    fi

    # Check for rate limit / quota exhaustion signals in output
    if grep -qi "rate.limit\|quota.*exceeded\|too many requests\|overloaded\|capacity" "$LOG_FILE" 2>/dev/null; then
        echo "[$(date)] ⚠ Detected rate limit or quota issue in output."
        consecutive_failures=$((consecutive_failures + 1))
    elif [[ "$exit_code" -ne 0 ]]; then
        echo "[$(date)] ⚠ Non-zero exit code: $exit_code"
        consecutive_failures=$((consecutive_failures + 1))
    else
        # Success — reset failure counter, track for push
        consecutive_failures=0
        successful_since_push=$((successful_since_push + 1))
    fi

    # Push to remote periodically
    if [[ "$successful_since_push" -ge "$PUSH_EVERY" ]]; then
        echo "[$(date)] Pushing to remote..."
        git push origin main 2>&1 || echo "[$(date)] ⚠ Push failed (non-fatal)"
        successful_since_push=0
    fi

    # Log a summary line for quick scanning
    echo "[$(date)] iter=$iteration exit=$exit_code failures=$consecutive_failures remaining=$remaining" >> "$LOG_DIR/summary.log"

    # Write a heartbeat file for external monitoring
    cat > "$REPO_DIR/.research-heartbeat" <<EOF
iteration=$iteration
timestamp=$(date -u +%Y-%m-%dT%H:%M:%SZ)
remaining=$remaining
consecutive_failures=$consecutive_failures
last_exit=$exit_code
pid=$$
EOF

    # Stop if too many consecutive failures (likely quota exhaustion)
    if [[ "$consecutive_failures" -ge "$MAX_CONSECUTIVE_FAILURES" ]]; then
        echo "[$(date)] ${MAX_CONSECUTIVE_FAILURES} consecutive failures. Likely quota/rate limited. Stopping gracefully."
        echo "[$(date)] Last log: $LOG_FILE"
        echo "[$(date)] Resume later with: $0 $MAX_ITERATIONS $COOLDOWN"
        # Final push before stopping
        git push origin main 2>&1 || true
        break
    fi

    # Backoff on failure, normal cooldown on success
    if [[ "$consecutive_failures" -gt 0 ]]; then
        echo "[$(date)] Backing off for ${BACKOFF_SECONDS}s after failure ($consecutive_failures/${MAX_CONSECUTIVE_FAILURES})..."
        sleep "$BACKOFF_SECONDS"
    elif [[ "$COOLDOWN" -gt 0 ]]; then
        echo "[$(date)] Cooling down for ${COOLDOWN}s..."
        sleep "$COOLDOWN"
    fi
done

# Final push
echo "[$(date)] Final push to remote..."
cd "$REPO_DIR"
git push origin main 2>&1 || echo "[$(date)] ⚠ Final push failed"

echo ""
echo "[$(date)] Research loop finished after $iteration iterations."
echo "Results in: $REPO_DIR/findings/"
echo "Progress:   $REPO_DIR/PROGRESS.md"
echo "Logs:       $LOG_DIR/"
echo "Summary:    $LOG_DIR/summary.log"
