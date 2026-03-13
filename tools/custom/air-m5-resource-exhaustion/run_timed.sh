#!/bin/bash
# Run combined_exhaustion with a timeout, capturing all output
# Usage: ./run_timed.sh <timeout_seconds> <mode>
TIMEOUT=${1:-15}
MODE=${2:---measure}
TOOL_DIR="$(cd "$(dirname "$0")" && pwd)"
OUT="$TOOL_DIR/../../artifacts/air-m5/resource-exhaustion/$(echo $MODE | tr -d '-')_$(date +%s).txt"

echo "Running: $TOOL_DIR/combined_exhaustion $MODE (timeout: ${TIMEOUT}s)"
echo "Output: $OUT"

# Run in background, capture output
"$TOOL_DIR/combined_exhaustion" "$MODE" > "$OUT" 2>&1 &
PID=$!

# Wait for timeout
sleep "$TIMEOUT"

# Send INT for cleanup
kill -INT $PID 2>/dev/null
sleep 2

# Force kill if still alive
kill -9 $PID 2>/dev/null
wait $PID 2>/dev/null

echo "--- Output ---"
cat "$OUT"
echo "--- Done ---"
