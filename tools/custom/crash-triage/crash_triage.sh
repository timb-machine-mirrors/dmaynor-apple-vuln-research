#!/bin/bash
# crash_triage.sh — Automated crash report triage for discovery loop
#
# Scans /Library/Logs/DiagnosticReports/ for new crashes since last run,
# classifies them, copies to artifacts, and optionally generates tasks.
#
# Usage:
#   ./crash_triage.sh                    # triage new crashes, output summary
#   ./crash_triage.sh --generate-tasks   # also append tasks to RESEARCH_STATE.md
#   ./crash_triage.sh --since "2026-04-15 00:00"  # override time window

set -euo pipefail

REPO_DIR="$(cd "$(dirname "$0")/../../.." && pwd)"
REPORT_DIR="/Library/Logs/DiagnosticReports"
ARCHIVE_DIR="$REPO_DIR/artifacts/crash-triage"
STATE_FILE="$REPO_DIR/RESEARCH_STATE.md"
LAST_RUN_FILE="$ARCHIVE_DIR/.last_triage"
GENERATE_TASKS=false
SINCE=""

while [[ $# -gt 0 ]]; do
    case "$1" in
        --generate-tasks) GENERATE_TASKS=true; shift ;;
        --since) SINCE="$2"; shift 2 ;;
        *) echo "Unknown: $1"; exit 1 ;;
    esac
done

mkdir -p "$ARCHIVE_DIR"

# Determine time filter
if [[ -n "$SINCE" ]]; then
    SINCE_EPOCH=$(date -j -f "%Y-%m-%d %H:%M" "$SINCE" "+%s" 2>/dev/null || echo 0)
elif [[ -f "$LAST_RUN_FILE" ]]; then
    SINCE_EPOCH=$(cat "$LAST_RUN_FILE")
else
    # Default: last 24 hours
    SINCE_EPOCH=$(( $(date +%s) - 86400 ))
fi

echo "=== Crash Triage ==="
echo "Scanning since: $(date -r "$SINCE_EPOCH" '+%Y-%m-%d %H:%M:%S')"
echo ""

new_crashes=0
new_panics=0
new_hangs=0
new_resource=0
findings=""

# Process each report
for report in "$REPORT_DIR"/*.ips "$REPORT_DIR"/*.panic "$REPORT_DIR"/*.diag "$REPORT_DIR"/*.crash "$REPORT_DIR"/*.shutdownStall; do
    [[ -f "$report" ]] || continue

    file_epoch=$(stat -f %m "$report")
    [[ "$file_epoch" -le "$SINCE_EPOCH" ]] && continue

    basename=$(basename "$report")
    ext="${basename##*.}"

    # Skip already archived
    [[ -f "$ARCHIVE_DIR/$basename" ]] && continue

    # Classify
    category="unknown"
    severity="LOW"
    process=""
    signal=""

    case "$ext" in
        panic)
            category="KERNEL_PANIC"
            severity="CRITICAL"
            new_panics=$((new_panics + 1))
            ;;
        shutdownStall)
            category="SHUTDOWN_STALL"
            severity="MEDIUM"
            ;;
        ips)
            if [[ "$basename" == *"Jetsam"* ]]; then
                category="JETSAM"
                severity="LOW"
            elif head -5 "$report" 2>/dev/null | grep -q '"bug_type":"309"'; then
                category="CRASH"
                severity="HIGH"
                new_crashes=$((new_crashes + 1))
            else
                category="CRASH"
                severity="MEDIUM"
                new_crashes=$((new_crashes + 1))
            fi
            ;;
        diag)
            if [[ "$basename" == *"cpu_resource"* ]]; then
                category="CPU_RESOURCE"
                severity="LOW"
                new_resource=$((new_resource + 1))
            elif [[ "$basename" == *"disk"* ]]; then
                category="DISK_RESOURCE"
                severity="LOW"
                new_resource=$((new_resource + 1))
            else
                category="DIAGNOSTIC"
                severity="LOW"
            fi
            ;;
        crash)
            category="CRASH"
            severity="HIGH"
            new_crashes=$((new_crashes + 1))
            ;;
    esac

    # Extract process name from filename
    process=$(echo "$basename" | sed 's/_20[0-9][0-9]-.*//; s/\..*$//')

    # Extract signal from crash reports
    if [[ "$category" == "CRASH" ]]; then
        signal=$(grep -m1 "Exception Type:" "$report" 2>/dev/null | awk '{print $NF}' || echo "unknown")
        if [[ "$signal" == *"SEGV"* || "$signal" == *"SIGBUS"* ]]; then
            severity="CRITICAL"
        elif [[ "$signal" == *"ABORT"* ]]; then
            severity="HIGH"
        fi
    fi

    # Check if it's research-triggered (our custom tools)
    research_triggered="NO"
    if grep -q "apple-vuln-research\|vuln_surface\|_probe\|_fuzz" "$report" 2>/dev/null; then
        research_triggered="YES"
        severity="HIGH"  # Our tools triggered it = interesting
    fi

    # Archive
    cp "$report" "$ARCHIVE_DIR/$basename"

    # Record finding
    finding="[$severity] $category: $process"
    [[ -n "$signal" && "$signal" != "unknown" ]] && finding="$finding (signal: $signal)"
    [[ "$research_triggered" == "YES" ]] && finding="$finding [RESEARCH-TRIGGERED]"
    finding="$finding — $basename"

    findings="$findings\n$finding"
    echo "  NEW: $finding"
done

# Summary
echo ""
echo "=== Summary ==="
echo "New crashes:   $new_crashes"
echo "New panics:    $new_panics"
echo "New resource:  $new_resource"
total=$((new_crashes + new_panics + new_hangs + new_resource))
echo "Total new:     $total"

# Generate tasks if requested and there are interesting findings
if $GENERATE_TASKS && [[ $new_crashes -gt 0 || $new_panics -gt 0 ]]; then
    echo ""
    echo "=== Generating Tasks ==="

    tasks=""
    for report in "$ARCHIVE_DIR"/*.ips "$ARCHIVE_DIR"/*.panic "$ARCHIVE_DIR"/*.crash; do
        [[ -f "$report" ]] || continue
        file_epoch=$(stat -f %m "$report")
        [[ "$file_epoch" -le "$SINCE_EPOCH" ]] && continue

        basename=$(basename "$report")
        process=$(echo "$basename" | sed 's/_20[0-9][0-9]-.*//; s/\..*$//')

        # Only generate tasks for crashes, not resource reports
        ext="${basename##*.}"
        [[ "$ext" == "diag" ]] && continue

        tasks="$tasks\n- [ ] Triage $process crash: minimize repro, classify crash type (assertion/memory corruption), explore adjacent inputs — $basename"
    done

    if [[ -n "$tasks" ]]; then
        echo -e "\n### Auto-Generated Crash Triage Tasks ($(date '+%Y-%m-%d %H:%M'))" >> "$STATE_FILE"
        echo -e "$tasks" >> "$STATE_FILE"
        echo "Added $(echo -e "$tasks" | grep -c '^\- \[ \]') tasks to RESEARCH_STATE.md"
    fi
fi

# Update last run timestamp
date +%s > "$LAST_RUN_FILE"

# Output JSON for programmatic consumption
echo ""
echo "=== JSON ==="
cat <<ENDJSON
{"timestamp":"$(date -u +%Y-%m-%dT%H:%M:%SZ)","new_crashes":$new_crashes,"new_panics":$new_panics,"new_resource":$new_resource,"total":$total}
ENDJSON
