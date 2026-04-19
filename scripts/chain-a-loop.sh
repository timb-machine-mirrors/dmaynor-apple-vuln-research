#!/bin/bash
# chain-a-loop.sh — Run v047_chain_a repeatedly
# After each kernel panic + reboot, this script is re-launched.
# It checks for corruption evidence from the previous run.
#
# Usage: launchctl load /Library/LaunchDaemons/com.research.chain-a.plist
# Or: nohup ./scripts/chain-a-loop.sh &

EVIDENCE="/Users/dmaynor/v047-chain-a-evidence.bin"
LOG="/Users/dmaynor/v047-chain-a-runs.log"
BINARY="/tmp/v047_chain_a"
SOURCE="/Users/dmaynor/code/apple-vuln-research/tools/custom/iokit-discovery-fuzzer/v047_chain_a.m"

echo "$(date): chain-a-loop starting" >> "$LOG"

# Check if previous run found corruption
if [ -f "$EVIDENCE" ]; then
    echo "$(date): CORRUPTION EVIDENCE FOUND from previous run!" >> "$LOG"
    echo "$(date): File: $EVIDENCE ($(wc -c < "$EVIDENCE") bytes)" >> "$LOG"
    exit 0
fi

# Compile if needed
if [ ! -f "$BINARY" ]; then
    clang -framework Foundation -framework IOKit -framework IOSurface \
          -framework CoreFoundation -O2 -fobjc-arc \
          -o "$BINARY" "$SOURCE" -lpthread 2>/dev/null
fi

echo "$(date): running v047_chain_a" >> "$LOG"
"$BINARY" >> "$LOG" 2>&1
EXIT=$?

if [ $EXIT -eq 0 ]; then
    echo "$(date): CORRUPTION DETECTED (exit 0)" >> "$LOG"
else
    echo "$(date): no corruption (exit $EXIT), will retry after reboot" >> "$LOG"
fi
