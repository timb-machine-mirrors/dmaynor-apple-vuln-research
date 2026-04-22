#!/bin/bash
#
# app-lsof-mapper.sh — Open each app, capture lsof delta, close app
#
# For each app in /Applications and /System/Applications:
#   1. Capture baseline lsof process list
#   2. Open the app
#   3. Wait for it to settle
#   4. Capture new lsof process list
#   5. Diff → what new processes did this app activate?
#   6. Close the app
#   7. Log results
#
# Usage: sudo ./scripts/app-lsof-mapper.sh [settle_seconds]
#   Default settle time: 5 seconds

set -uo pipefail

REPO="/Users/dmaynor/code/apple-vuln-research"
OUT_DIR="$REPO/artifacts/live-state/app-lsof-map"
SETTLE="${1:-5}"
TIMESTAMP=$(date +%Y%m%d-%H%M)

mkdir -p "$OUT_DIR"

LOG="$OUT_DIR/app-map-${TIMESTAMP}.log"
SUMMARY="$OUT_DIR/app-map-${TIMESTAMP}-summary.txt"

echo "=== App-to-Daemon Mapper ===" | tee "$LOG"
echo "Settle time: ${SETTLE}s" | tee -a "$LOG"
echo "Output: $OUT_DIR" | tee -a "$LOG"
echo "" | tee -a "$LOG"

# Baseline before any app opens
echo "[$(date +%H:%M:%S)] Capturing baseline..." | tee -a "$LOG"
sudo lsof -n -P 2>/dev/null | awk 'NR>1{print $1, $2, $3}' | sort -u > "$OUT_DIR/.baseline-procs.txt"
baseline_count=$(wc -l < "$OUT_DIR/.baseline-procs.txt")
echo "[$(date +%H:%M:%S)] Baseline: $baseline_count unique process entries" | tee -a "$LOG"
echo "" | tee -a "$LOG"

echo "App | New Processes | New Root Processes | Details" > "$SUMMARY"
echo "--- | --- | --- | ---" >> "$SUMMARY"

# Skip apps that are already running or known problematic
SKIP_APPS="Finder|System Settings|Terminal|Safari|Claude|iTerm|Activity Monitor"

app_count=0
total_new=0

for app_dir in /Applications/*.app /System/Applications/*.app /System/Applications/Utilities/*.app; do
    [ -d "$app_dir" ] || continue

    app_name=$(basename "$app_dir" .app)

    # Skip already-running or problematic apps
    if echo "$app_name" | grep -qE "$SKIP_APPS"; then
        echo "[SKIP] $app_name" | tee -a "$LOG"
        continue
    fi

    app_count=$((app_count + 1))
    echo "[$(date +%H:%M:%S)] [$app_count] Opening: $app_name" | tee -a "$LOG"

    # Capture pre-open state
    sudo lsof -n -P 2>/dev/null | awk 'NR>1{print $1, $2, $3}' | sort -u > "$OUT_DIR/.pre-procs.txt"

    # Open the app
    open -a "$app_name" 2>/dev/null

    # Wait for it to settle
    sleep "$SETTLE"

    # Capture post-open state
    sudo lsof -n -P 2>/dev/null | awk 'NR>1{print $1, $2, $3}' | sort -u > "$OUT_DIR/.post-procs.txt"

    # Diff: what's new?
    new_procs=$(comm -23 "$OUT_DIR/.post-procs.txt" "$OUT_DIR/.pre-procs.txt")
    new_count=$(echo "$new_procs" | grep -c . 2>/dev/null || echo 0)

    # Filter for new unique process names (not just PIDs)
    new_names=$(echo "$new_procs" | awk '{print $1}' | sort -u)
    new_root=$(echo "$new_procs" | awk '$3=="root"{print $1}' | sort -u)
    new_root_count=$(echo "$new_root" | grep -c . 2>/dev/null || echo 0)
    [ -z "$new_root" ] && new_root_count=0

    if [ "$new_count" -gt 0 ]; then
        echo "  New processes ($new_count entries):" | tee -a "$LOG"
        echo "$new_names" | while read name; do
            user=$(echo "$new_procs" | grep "^$name " | head -1 | awk '{print $3}')
            echo "    $name ($user)" | tee -a "$LOG"
        done

        if [ "$new_root_count" -gt 0 ]; then
            echo "  *** ROOT processes: $new_root" | tee -a "$LOG"
        fi

        # Save per-app detail
        echo "$new_procs" > "$OUT_DIR/app-${app_name}-new-procs.txt"

        total_new=$((total_new + new_count))
    else
        echo "  No new processes" | tee -a "$LOG"
    fi

    # Summary line
    new_names_oneline=$(echo "$new_names" | tr '\n' ', ' | sed 's/,$//')
    echo "$app_name | $new_count | $new_root_count | $new_names_oneline" >> "$SUMMARY"

    # Close the app (gentle)
    osascript -e "tell application \"$app_name\" to quit" 2>/dev/null &

    echo "" | tee -a "$LOG"

    # Brief pause between apps
    sleep 2
done

# Final full lsof capture with everything that's now running
echo "[$(date +%H:%M:%S)] Capturing final state..." | tee -a "$LOG"
sudo lsof -n -P > "$OUT_DIR/final-lsof-${TIMESTAMP}.txt" 2>&1
final_procs=$(awk 'NR>1{print $1}' "$OUT_DIR/final-lsof-${TIMESTAMP}.txt" | sort -u | wc -l)

echo "" | tee -a "$LOG"
echo "=== COMPLETE ===" | tee -a "$LOG"
echo "Apps tested: $app_count" | tee -a "$LOG"
echo "Total new process entries: $total_new" | tee -a "$LOG"
echo "Final unique processes: $final_procs" | tee -a "$LOG"
echo "Summary: $SUMMARY" | tee -a "$LOG"
echo "Log: $LOG" | tee -a "$LOG"

# Cleanup temp files
rm -f "$OUT_DIR/.baseline-procs.txt" "$OUT_DIR/.pre-procs.txt" "$OUT_DIR/.post-procs.txt"
