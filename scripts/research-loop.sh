#!/bin/bash
# research-loop.sh — Restart-with-state research loop
# Each iteration launches Claude Code with a fresh context, pointed at the research prompt.
# State persists via files in the repo.

set -euo pipefail

REPO_DIR="$HOME/code/apple-vuln-research"
PROMPT_FILE="$REPO_DIR/RESEARCH_PROMPT.md"
STATE_FILE="$REPO_DIR/RESEARCH_STATE.md"
LOG_DIR="$REPO_DIR/logs"
MAX_ITERATIONS="${1:-0}"  # 0 = unlimited
COOLDOWN="${2:-30}"       # seconds between iterations
BUDGET="${3:-5.00}"       # max USD per iteration (safety valve)

mkdir -p "$LOG_DIR"

iteration=0

echo "╔══════════════════════════════════════════════════════╗"
echo "║  Apple Vuln Research Loop                           ║"
echo "║  Target: MacBook Neo (A18 Pro)                      ║"
echo "║  Max iterations: $(printf '%-5s' "${MAX_ITERATIONS:-∞}")                            ║"
echo "║  Cooldown: ${COOLDOWN}s between iterations                ║"
echo "║  Budget/iteration: \$${BUDGET}                          ║"
echo "╚══════════════════════════════════════════════════════╝"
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

    # Launch Claude Code non-interactively
    # --print: non-interactive mode
    # --dangerously-skip-permissions: authorized R&D machine (skipDangerousModePermissionPrompt=true in settings)
    # --max-budget-usd: cost safety valve per iteration
    # --verbose: capture detailed output for debugging
    # Prompt is passed via stdin to avoid shell escaping issues
    cd "$REPO_DIR"
    cat "$PROMPT_FILE" | claude --print \
        --dangerously-skip-permissions \
        --max-budget-usd "$BUDGET" \
        --verbose \
        2>&1 | tee "$LOG_FILE"

    exit_code=${PIPESTATUS[0]}
    echo "[$(date)] Iteration $iteration completed (exit: $exit_code)"

    # Log a summary line for quick scanning
    echo "[$(date)] iter=$iteration exit=$exit_code remaining=$remaining" >> "$LOG_DIR/summary.log"

    # Cooldown between iterations
    if [[ "$COOLDOWN" -gt 0 ]]; then
        echo "[$(date)] Cooling down for ${COOLDOWN}s..."
        sleep "$COOLDOWN"
    fi
done

echo ""
echo "[$(date)] Research loop finished after $iteration iterations."
echo "Results in: $REPO_DIR/findings/"
echo "Progress:   $REPO_DIR/PROGRESS.md"
echo "Logs:       $LOG_DIR/"
