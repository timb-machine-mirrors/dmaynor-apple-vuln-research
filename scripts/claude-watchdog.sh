#!/bin/bash
# claude-watchdog.sh — Auto-restart Claude Code after kernel panic reboot
export PATH="/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin:$PATH"
#
# Checks if a Claude Code session is running from ~/code/apple-vuln-research/
# If not, starts one with -c (continue) flag in a tmux session.
#
# Install: crontab -e → add:
#   * * * * * /Users/dmaynor/code/apple-vuln-research/scripts/claude-watchdog.sh
#
# Or as a LaunchAgent (more reliable after login):
#   ~/Library/LaunchAgents/com.research.claude-watchdog.plist

REPO_DIR="$HOME/code/apple-vuln-research"
TMUX_SESSION="neo2-claude"
LOG="$REPO_DIR/.tmp/claude-watchdog.log"
PROMPT="You are on Neo #2 (sacrificial MacBook Neo). The machine just rebooted from a kernel panic. Read .tmp/RESUME_STATE.md for exactly where we left off and what to do next. Also check the latest panic log in /Library/Logs/DiagnosticReports/ for new crash data. Update RESUME_STATE.md before triggering any new crashes. Weapons free — keep working toward the goal in RESUME_STATE.md."

mkdir -p "$REPO_DIR/.tmp"

# Check if tmux session exists with claude running
if tmux has-session -t "$TMUX_SESSION" 2>/dev/null; then
    # Session exists — check if claude process is alive inside it
    CLAUDE_PID=$(pgrep -f "claude.*apple-vuln-research" 2>/dev/null)
    if [ -n "$CLAUDE_PID" ]; then
        # Claude is running, nothing to do
        exit 0
    fi
fi

# No claude session found — start one
echo "$(date): Starting Claude Code session (post-reboot recovery)" >> "$LOG"

# Wait a bit for system to settle after boot
sleep 30

# Create tmux session and run claude with continue prompt
tmux new-session -d -s "$TMUX_SESSION" -c "$REPO_DIR" \
    "echo \"$PROMPT\" | claude --dangerously-skip-permissions -c 2>&1 | tee -a $REPO_DIR/.tmp/claude-session.log; sleep 86400"

echo "$(date): Claude session started in tmux '$TMUX_SESSION'" >> "$LOG"
