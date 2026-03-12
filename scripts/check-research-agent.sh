#!/bin/bash
# check-research-agent.sh — Monitor research loop health
# Runs via cron. Checks heartbeat staleness and logs status.

REPO_DIR="$HOME/code/apple-vuln-research"
HEARTBEAT="$REPO_DIR/.research-heartbeat"
LOG="$REPO_DIR/agent-monitor.log"
STALE_THRESHOLD=600  # 10 minutes without heartbeat = stale

now=$(date +%s)

if [[ ! -f "$HEARTBEAT" ]]; then
    echo "[$(date)] No heartbeat file found. Research loop may not be running." >> "$LOG"
    exit 0
fi

# Read heartbeat
source "$HEARTBEAT"
heartbeat_epoch=$(date -j -f "%Y-%m-%dT%H:%M:%SZ" "$timestamp" "+%s" 2>/dev/null || echo "0")
age=$((now - heartbeat_epoch))

if [[ "$age" -gt "$STALE_THRESHOLD" ]]; then
    echo "[$(date)] STALE heartbeat (${age}s old). Loop may have stopped. Last: iter=$iteration remaining=$remaining failures=$consecutive_failures" >> "$LOG"
else
    echo "[$(date)] OK: iter=$iteration remaining=$remaining age=${age}s exit=$last_exit" >> "$LOG"
fi
