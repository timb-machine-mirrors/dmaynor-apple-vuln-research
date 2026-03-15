#!/bin/bash
# research-loop-neo.sh — Dual-machine research loop for MacBook Neo (A18 Pro)
# Handles git pull/push coordination with Air running concurrently.
#
# Usage: tmux new-session -d -s research './scripts/research-loop-neo.sh'

set -euo pipefail

REPO_DIR="$HOME/code/apple-vuln-research"
PROMPT_FILE="$REPO_DIR/RESEARCH_PROMPT.md"
STATE_FILE="$REPO_DIR/RESEARCH_STATE.md"
LOG_DIR="$REPO_DIR/logs"
MACHINE="neo"
MAX_ITERATIONS="${1:-0}"
COOLDOWN="${2:-60}"
PUSH_EVERY=1  # push every iteration since Air needs our results

# Load task supervisor
source "$REPO_DIR/scripts/task-supervisor.sh"

# Cleanup stale supervised tasks from previous runs
cleanup_stale 2>/dev/null || true

consecutive_failures=${LOOP_RESTART_FAILURES:-0}
successful_since_push=0
MAX_CONSECUTIVE_FAILURES=3
BACKOFF_SECONDS=300

# If re-execed from hot-reload, restore iteration counter
if [[ -n "${LOOP_RESTART_ITERATION:-}" ]]; then
    echo "[$(date)] ♻ Resumed from hot-reload at iteration $LOOP_RESTART_ITERATION"
    unset LOOP_RESTART_ITERATION LOOP_RESTART_FAILURES
fi

mkdir -p "$LOG_DIR"

caffeinate -dims -w $$ &
CAFFEINATE_PID=$!
trap "kill $CAFFEINATE_PID 2>/dev/null; exit" EXIT INT TERM

iteration=${LOOP_RESTART_ITERATION:-0}

echo "╔══════════════════════════════════════════════════════╗"
echo "║  Research Loop — MacBook Neo (A18 Pro)              ║"
echo "║  Focus: Phase 7 (BT deep analysis) + Phase 6.3/6.4 ║"
echo "║  Dual-machine mode: pulls before, pushes after      ║"
echo "║  Max iterations: $(printf '%-5s' "${MAX_ITERATIONS:-∞}")                            ║"
echo "║  Cooldown: ${COOLDOWN}s | Push every: ${PUSH_EVERY} iteration(s)     ║"
echo "╚══════════════════════════════════════════════════════╝"
echo ""
echo "[$(date)] Loop PID: $$ | caffeinate PID: $CAFFEINATE_PID"
echo ""

SELF_HASH=$(md5 -q "$0" 2>/dev/null || md5sum "$0" | awk '{print $1}')
SUPERVISOR_HASH=$(md5 -q "$REPO_DIR/scripts/task-supervisor.sh" 2>/dev/null || echo "none")

while true; do
    iteration=$((iteration + 1))

    if [[ "$MAX_ITERATIONS" -gt 0 ]] && [[ "$iteration" -gt "$MAX_ITERATIONS" ]]; then
        echo "[$(date)] Max iterations ($MAX_ITERATIONS) reached. Stopping."
        break
    fi

    # Hot-reload check: re-source supervisor if changed
    NEW_SUPERVISOR_HASH=$(md5 -q "$REPO_DIR/scripts/task-supervisor.sh" 2>/dev/null || echo "none")
    if [[ "$NEW_SUPERVISOR_HASH" != "$SUPERVISOR_HASH" ]]; then
        echo "[$(date)] ♻ task-supervisor.sh changed — hot-reloading"
        source "$REPO_DIR/scripts/task-supervisor.sh"
        SUPERVISOR_HASH="$NEW_SUPERVISOR_HASH"
    fi

    # Hot-reload check: re-exec self if loop script changed
    NEW_SELF_HASH=$(md5 -q "$REPO_DIR/scripts/research-loop-neo.sh" 2>/dev/null || md5sum "$REPO_DIR/scripts/research-loop-neo.sh" | awk '{print $1}')
    if [[ "$NEW_SELF_HASH" != "$SELF_HASH" ]]; then
        echo "[$(date)] ♻ research-loop-neo.sh changed — re-executing with current state"
        export LOOP_RESTART_ITERATION="$iteration"
        export LOOP_RESTART_FAILURES="$consecutive_failures"
        exec "$REPO_DIR/scripts/research-loop-neo.sh" "$MAX_ITERATIONS" "$COOLDOWN"
    fi

    # Stash any dirty state, pull, then pop
    cd "$REPO_DIR"
    echo "[$(date)] Pulling latest from remote..."
    git stash --include-untracked -q 2>/dev/null || true
    git pull --rebase origin main 2>&1 || {
        echo "[$(date)] ⚠ Rebase failed, trying merge..."
        git rebase --abort 2>/dev/null || true
        git pull --no-rebase origin main 2>&1 || {
            echo "[$(date)] ⚠ Pull failed entirely. Continuing with local state."
        }
    }
    git stash pop -q 2>/dev/null || true

    remaining=$(grep -c '^\- \[ \]' "$STATE_FILE" 2>/dev/null || echo "0")
    if [[ "$remaining" -eq 0 ]]; then
        echo "[$(date)] All research tasks completed!"
        break
    fi

    echo "[$(date)] === Iteration $iteration === ($remaining tasks remaining)"

    LOG_FILE="$LOG_DIR/${MACHINE}-iteration-${iteration}-$(date +%Y%m%d-%H%M%S).log"

    # Clean uncommitted changes
    cd "$REPO_DIR"
    if ! git diff --quiet 2>/dev/null || ! git diff --cached --quiet 2>/dev/null; then
        echo "[$(date)] Cleaning up uncommitted changes..."
        git add -A
        git commit -m "[$MACHINE] Auto-commit: uncommitted changes before iteration $iteration" || true
    fi

    # Launch Claude Code via task supervisor (handles timeout + partial result capture)
    supervised_run "claude-iteration-$iteration" \
        "cat '$PROMPT_FILE' | env -u CLAUDECODE claude --print --dangerously-skip-permissions --verbose 2>&1 | tee '$LOG_FILE'" \
        3600  # 1 hour timeout per iteration

    exit_code=$?
    echo "[$(date)] Iteration $iteration completed (exit: $exit_code)"

    # Capture system logs for this phase
    cd "$REPO_DIR"
    CURRENT_PHASE=$(grep '^\- \[~\]' "$STATE_FILE" 2>/dev/null | head -1 | sed 's/.*\] //' | tr ' /' '-' | tr '[:upper:]' '[:lower:]' | cut -c1-50 || echo "iteration-$iteration")
    PHASE_NAME="${MACHINE}-${CURRENT_PHASE:-iteration-$iteration}"
    echo "[$(date)] Capturing system logs for: $PHASE_NAME"
    bash "$REPO_DIR/scripts/capture-system-logs.sh" "$PHASE_NAME" 120 2>&1 || echo "[$(date)] ⚠ Log capture failed (non-fatal)"

    # Commit leftovers + captured logs
    cd "$REPO_DIR"
    if ! git diff --quiet 2>/dev/null || ! git diff --cached --quiet 2>/dev/null; then
        git add -A
        git commit -m "[$MACHINE] Auto-commit: iteration $iteration cleanup + system logs (exit: $exit_code)" || true
    fi
    # Also add any new untracked log artifacts
    if [[ -n "$(git ls-files --others --exclude-standard artifacts/system-logs/ 2>/dev/null)" ]]; then
        git add artifacts/system-logs/
        git commit -m "[$MACHINE] System logs: $PHASE_NAME" || true
    fi

    # Failure tracking
    if grep -qi "rate.limit\|quota.*exceeded\|too many requests\|overloaded\|capacity" "$LOG_FILE" 2>/dev/null; then
        echo "[$(date)] ⚠ Rate limit detected."
        consecutive_failures=$((consecutive_failures + 1))
    elif [[ "$exit_code" -ne 0 ]]; then
        echo "[$(date)] ⚠ Non-zero exit: $exit_code"
        consecutive_failures=$((consecutive_failures + 1))
    else
        consecutive_failures=0
        successful_since_push=$((successful_since_push + 1))
    fi

    # Push after every successful iteration (Air needs results)
    if [[ "$successful_since_push" -ge "$PUSH_EVERY" ]]; then
        echo "[$(date)] Pushing to remote..."
        git stash --include-untracked -q 2>/dev/null || true
        git pull --rebase origin main 2>&1 || { git rebase --abort 2>/dev/null || true; git pull --no-rebase origin main 2>&1 || true; }
        git stash pop -q 2>/dev/null || true
        git push origin main 2>&1 || echo "[$(date)] ⚠ Push failed (non-fatal)"
        successful_since_push=0
    fi

    # Heartbeat
    cat > "$REPO_DIR/.research-heartbeat" <<EOF
machine=$MACHINE
iteration=$iteration
timestamp=$(date -u +%Y-%m-%dT%H:%M:%SZ)
remaining=$remaining
consecutive_failures=$consecutive_failures
last_exit=$exit_code
pid=$$
EOF

    echo "[$(date)] $MACHINE iter=$iteration exit=$exit_code failures=$consecutive_failures remaining=$remaining" >> "$LOG_DIR/summary.log"

    # Supervisor: cleanup stale tasks and log health between iterations
    cleanup_stale 2>/dev/null || true

    if [[ "$consecutive_failures" -ge "$MAX_CONSECUTIVE_FAILURES" ]]; then
        echo "[$(date)] ${MAX_CONSECUTIVE_FAILURES} consecutive failures. Stopping."
        git push origin main 2>&1 || true
        break
    fi

    if [[ "$consecutive_failures" -gt 0 ]]; then
        echo "[$(date)] Backing off ${BACKOFF_SECONDS}s..."
        sleep "$BACKOFF_SECONDS"
    elif [[ "$COOLDOWN" -gt 0 ]]; then
        echo "[$(date)] Cooldown ${COOLDOWN}s..."
        sleep "$COOLDOWN"
    fi
done

echo "[$(date)] Final push..."
cd "$REPO_DIR"
git push origin main 2>&1 || true
echo "[$(date)] Neo loop finished after $iteration iterations."
