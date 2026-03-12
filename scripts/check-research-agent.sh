#!/bin/bash
# check-research-agent.sh — Monitor and auto-restart research loop
# Runs via cron every 5 minutes. If loop is not running and tasks remain, restart it.

REPO_DIR="$HOME/code/apple-vuln-research"
STATE_FILE="$REPO_DIR/RESEARCH_STATE.md"
HEARTBEAT="$REPO_DIR/.research-heartbeat"
LOG="$REPO_DIR/agent-monitor.log"
LOOP_SCRIPT="$REPO_DIR/scripts/research-loop.sh"
TMUX_SESSION="research"

# Check if there are tasks remaining
remaining=$(grep -c '^\- \[ \]' "$STATE_FILE" 2>/dev/null || echo "0")
if [[ "$remaining" -eq 0 ]]; then
    echo "[$(date)] All tasks complete. Nothing to do." >> "$LOG"
    exit 0
fi

# Check if research loop is already running (tmux session exists)
if tmux has-session -t "$TMUX_SESSION" 2>/dev/null; then
    # Session exists — check heartbeat for staleness
    if [[ -f "$HEARTBEAT" ]]; then
        source "$HEARTBEAT"
        now=$(date +%s)
        heartbeat_epoch=$(date -j -f "%Y-%m-%dT%H:%M:%SZ" "$timestamp" "+%s" 2>/dev/null || echo "0")
        age=$((now - heartbeat_epoch))
        echo "[$(date)] OK: tmux=$TMUX_SESSION iter=$iteration remaining=$remaining age=${age}s exit=$last_exit" >> "$LOG"
    else
        echo "[$(date)] OK: tmux=$TMUX_SESSION running (no heartbeat yet)" >> "$LOG"
    fi
    exit 0
fi

# No tmux session — loop is not running. Restart it.
echo "[$(date)] Research loop not running. $remaining tasks remain. Restarting..." >> "$LOG"
cd "$REPO_DIR"
tmux new-session -d -s "$TMUX_SESSION" "$LOOP_SCRIPT 0 60"
echo "[$(date)] Restarted research loop in tmux session '$TMUX_SESSION'" >> "$LOG"
