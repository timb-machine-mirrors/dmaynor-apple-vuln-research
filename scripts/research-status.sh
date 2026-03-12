#!/bin/bash
# research-status.sh — One-line status for tmux status bar
REPO="$HOME/code/apple-vuln-research"
STATE="$REPO/RESEARCH_STATE.md"
HB="$REPO/.research-heartbeat"

done=$(grep -c '\[x\]' "$STATE" 2>/dev/null || echo 0)
prog=$(grep -c '\[~\]' "$STATE" 2>/dev/null || echo 0)
todo=$(grep -c '\[ \]' "$STATE" 2>/dev/null || echo 0)
phase=$(grep 'Current Phase' "$STATE" 2>/dev/null | head -1 | sed 's/.*Current Phase: //')

if [[ -f "$HB" ]]; then
    source "$HB" 2>/dev/null
    printf "iter:%s | done:%d wip:%d todo:%d | %s" "$iteration" "$done" "$prog" "$todo" "$phase"
else
    printf "done:%d wip:%d todo:%d | %s" "$done" "$prog" "$todo" "$phase"
fi
