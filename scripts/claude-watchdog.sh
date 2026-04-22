#!/bin/bash
# claude-watchdog.sh — Auto crash loop + Claude on success
#
# After each reboot:
#   1. Check latest panic log for stack corruption (DEAD in lr or stack_protector)
#   2. If found → start Claude to analyze and build exploit
#   3. If not found → run v047_lr_hunt again (will crash → reboot → repeat)
#
# Install: LaunchAgent com.research.claude-watchdog.plist (RunAtLoad + every 120s)

export PATH="/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin:$PATH"

REPO_DIR="$HOME/code/apple-vuln-research"
BINARY="$REPO_DIR/.tmp/v047_lr_hunt"
SOURCE="$REPO_DIR/tools/custom/iokit-discovery-fuzzer/v047_lr_hunt.m"
LOG="$REPO_DIR/.tmp/claude-watchdog.log"
TMUX_SESSION="neo2-claude"

mkdir -p "$REPO_DIR/.tmp"

# Don't run if Claude or lr_hunt is already running
if pgrep -f "v047_lr_hunt" > /dev/null 2>&1; then
    exit 0
fi
if tmux has-session -t "$TMUX_SESSION" 2>/dev/null; then
    exit 0
fi

echo "$(date): Watchdog checking panic logs..." >> "$LOG"

# Check latest panic for stack corruption (our breakthrough marker)
LATEST_PANIC=$(ls -t /Library/Logs/DiagnosticReports/*.panic 2>/dev/null | head -1)
if [ -n "$LATEST_PANIC" ]; then
    if grep -q "stack_protector\|stack memory corruption" "$LATEST_PANIC" 2>/dev/null; then
        # Check if lr contains our DEAD marker
        if grep -q "DEAD" "$LATEST_PANIC" 2>/dev/null; then
            echo "$(date): !!! STACK CORRUPTION WITH MARKERS FOUND !!!" >> "$LOG"
            echo "$(date): Starting Claude to analyze and exploit..." >> "$LOG"

            # Start Claude in tmux
            PROMPT="BREAKTHROUGH: Stack corruption with offset markers detected in latest panic. Read .tmp/RESUME_STATE.md. Check the latest panic at $LATEST_PANIC — look for DEAD markers in lr/fp. Extract the offset that controls the return address. Build the exploit."
            tmux new-session -d -s "$TMUX_SESSION" -c "$REPO_DIR" \
                "claude --dangerously-skip-permissions -p \"$PROMPT\" 2>&1 | tee -a $REPO_DIR/.tmp/claude-session.log"
            exit 0
        fi

        # Stack corruption but without our markers (like the 0x42 hit)
        echo "$(date): Stack corruption found but no DEAD markers yet" >> "$LOG"
    fi
fi

# No stack corruption — run another crash cycle
echo "$(date): No stack corruption yet. Running v047_lr_hunt..." >> "$LOG"

# Compile if needed
if [ ! -f "$BINARY" ]; then
    clang -framework Foundation -framework IOKit -O2 -fobjc-arc \
          -o "$BINARY" "$SOURCE" 2>/dev/null
fi

# Wait for system to settle
sleep 15

# Run it (will crash the kernel → reboot → this script runs again)
"$BINARY" >> "$LOG" 2>&1
