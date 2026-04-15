#!/bin/bash
# discovery-loop.sh — Vulnerability Discovery Loop
#
# Cycles through: IOKit fuzzing -> XPC fuzzing -> crash triage -> task generation
# Each cycle runs fuzzers for a bounded time, then checks for new crashes.
# Designed to run alongside the research loop in a separate tmux session.
#
# Usage:
#   ./scripts/discovery-loop.sh                  # default settings
#   ./scripts/discovery-loop.sh --fuzz-time 600  # 10 min fuzz per tool
#   ./scripts/discovery-loop.sh --once           # single cycle
#
# tmux: tmux new-session -d -s discovery './scripts/discovery-loop.sh'

set -euo pipefail

REPO_DIR="$(cd "$(dirname "$0")/.." && pwd)"
IOKIT_FUZZER="$REPO_DIR/tools/custom/iokit-discovery-fuzzer/iokit_discovery_fuzz"
XPC_FUZZER="$REPO_DIR/tools/custom/xpc-discovery-fuzzer/xpc_discovery_fuzz"
CRASH_TRIAGE="$REPO_DIR/tools/custom/crash-triage/crash_triage.sh"
RESULTS_DIR="$REPO_DIR/artifacts/discovery-results"
LOG="$REPO_DIR/artifacts/discovery-loop.log"
HEARTBEAT="$REPO_DIR/.discovery-heartbeat"

FUZZ_TIME=300     # 5 min per fuzzer
COOLDOWN=120      # 2 min between cycles
ONCE=false

while [[ $# -gt 0 ]]; do
    case "$1" in
        --fuzz-time) FUZZ_TIME="$2"; shift 2 ;;
        --cooldown) COOLDOWN="$2"; shift 2 ;;
        --once) ONCE=true; shift ;;
        *) echo "Unknown: $1"; exit 1 ;;
    esac
done

mkdir -p "$RESULTS_DIR"

log() {
    local ts
    ts="$(date '+%Y-%m-%d %H:%M:%S')"
    echo "[$ts] $*" | tee -a "$LOG"
}

update_heartbeat() {
    cat > "$HEARTBEAT" <<EOF
discovery_iteration=$1
phase=$2
timestamp=$(date -u +%Y-%m-%dT%H:%M:%SZ)
iokit_interesting=$3
xpc_interesting=$4
new_crashes=$5
EOF
}

# Verify tools exist
for tool in "$IOKIT_FUZZER" "$XPC_FUZZER" "$CRASH_TRIAGE"; do
    if [[ ! -x "$tool" ]]; then
        log "ERROR: Tool not found or not executable: $tool"
        exit 1
    fi
done

# Prevent sleep
caffeinate -dims -w $$ &
CAFFEINATE_PID=$!
trap "kill $CAFFEINATE_PID 2>/dev/null; exit" EXIT INT TERM

iteration=0

log "========================================="
log "Vulnerability Discovery Loop"
log "Fuzz time: ${FUZZ_TIME}s per tool"
log "Cooldown:  ${COOLDOWN}s between cycles"
log "========================================="

while true; do
    iteration=$((iteration + 1))
    ts=$(date '+%Y%m%d_%H%M%S')
    iokit_interesting=0
    xpc_interesting=0
    new_crashes=0

    log "=== Discovery Cycle $iteration ==="

    # Phase 1: Crash triage (baseline before fuzzing)
    log "Phase 1: Pre-fuzz crash baseline"
    update_heartbeat "$iteration" "crash_baseline" 0 0 0
    "$CRASH_TRIAGE" 2>&1 | while IFS= read -r line; do log "  $line"; done || true

    # Phase 2: IOKit fuzzing
    log "Phase 2: IOKit discovery fuzzing (${FUZZ_TIME}s)"
    update_heartbeat "$iteration" "iokit_fuzz" 0 0 0
    iokit_output="$RESULTS_DIR/iokit-fuzz-${ts}.json"

    if "$IOKIT_FUZZER" --timeout "$FUZZ_TIME" --output "$iokit_output" 2>&1 | \
       while IFS= read -r line; do log "  $line"; done; then
        log "IOKit fuzzer completed normally"
    else
        exit_code=$?
        if [[ $exit_code -eq 2 ]]; then
            log "IOKit fuzzer found interesting results!"
        else
            log "IOKit fuzzer exited with code $exit_code"
        fi
    fi

    # Extract stats
    if [[ -f "$iokit_output" ]]; then
        iokit_interesting=$(python3 -c "import json; d=json.load(open('$iokit_output')); print(d.get('stats',{}).get('interesting',0))" 2>/dev/null || echo 0)
        log "IOKit interesting findings: $iokit_interesting"
    fi

    # Phase 3: XPC fuzzing
    log "Phase 3: XPC discovery fuzzing (${FUZZ_TIME}s)"
    update_heartbeat "$iteration" "xpc_fuzz" "$iokit_interesting" 0 0
    xpc_output="$RESULTS_DIR/xpc-fuzz-${ts}.json"

    if "$XPC_FUZZER" --timeout "$FUZZ_TIME" --output "$xpc_output" 2>&1 | \
       while IFS= read -r line; do log "  $line"; done; then
        log "XPC fuzzer completed normally"
    else
        exit_code=$?
        if [[ $exit_code -eq 2 ]]; then
            log "XPC fuzzer found interesting results!"
        else
            log "XPC fuzzer exited with code $exit_code"
        fi
    fi

    if [[ -f "$xpc_output" ]]; then
        xpc_interesting=$(python3 -c "import json; d=json.load(open('$xpc_output')); print(d.get('stats',{}).get('interesting',0))" 2>/dev/null || echo 0)
        log "XPC interesting findings: $xpc_interesting"
    fi

    # Phase 4: Post-fuzz crash triage
    log "Phase 4: Post-fuzz crash triage"
    update_heartbeat "$iteration" "crash_triage" "$iokit_interesting" "$xpc_interesting" 0

    triage_output=$("$CRASH_TRIAGE" --generate-tasks 2>&1) || true
    echo "$triage_output" | while IFS= read -r line; do log "  $line"; done

    # Extract new crash count
    new_crashes=$(echo "$triage_output" | grep -o '"new_crashes":[0-9]*' | grep -o '[0-9]*' || echo 0)
    new_panics=$(echo "$triage_output" | grep -o '"new_panics":[0-9]*' | grep -o '[0-9]*' || echo 0)

    if [[ "$new_panics" -gt 0 ]]; then
        log "!!! KERNEL PANIC DETECTED — check DiagnosticReports immediately !!!"
    fi
    if [[ "$new_crashes" -gt 0 ]]; then
        log "*** NEW CRASHES FOUND: $new_crashes — tasks generated ***"
    fi

    # Phase 5: Summary
    total_interesting=$((iokit_interesting + xpc_interesting + new_crashes))
    update_heartbeat "$iteration" "complete" "$iokit_interesting" "$xpc_interesting" "$new_crashes"

    log "=== Cycle $iteration Summary ==="
    log "  IOKit interesting: $iokit_interesting"
    log "  XPC interesting:   $xpc_interesting"
    log "  New crashes:       $new_crashes"
    log "  Total interesting: $total_interesting"

    # Commit results if anything interesting
    if [[ $total_interesting -gt 0 ]]; then
        log "Committing interesting results..."
        cd "$REPO_DIR"
        git add artifacts/discovery-results/ artifacts/crash-triage/ 2>/dev/null || true
        git commit -m "Discovery cycle $iteration: $total_interesting interesting findings (IOKit:$iokit_interesting, XPC:$xpc_interesting, crashes:$new_crashes)" 2>/dev/null || true
    fi

    log "=== Cycle $iteration complete ==="

    if $ONCE; then
        log "Single cycle mode — exiting"
        exit 0
    fi

    log "Cooling down for ${COOLDOWN}s..."
    sleep "$COOLDOWN"
done
