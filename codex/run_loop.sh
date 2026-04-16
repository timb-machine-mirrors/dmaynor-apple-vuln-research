#!/bin/zsh
set -euo pipefail

SCRIPT_DIR="${0:A:h}"
cd "$SCRIPT_DIR"

mkdir -p logs artifacts .state "$HOME/research"

exec /usr/bin/env python3 "$SCRIPT_DIR/crash_research_loop.py" \
  --report "$HOME/research/findings.md" \
  --report-mirror "$SCRIPT_DIR/artifacts/findings.md" \
  --state "$SCRIPT_DIR/.state/crash_research_state.json" \
  --poll-interval 30 \
  --workers 2 \
  --followup-workers 1 \
  --followup-timeout 180 \
  --campaign usb-uvdm-uarp \
  --git-sync-interval 60 \
  --status-interval 300 \
  --verbose
