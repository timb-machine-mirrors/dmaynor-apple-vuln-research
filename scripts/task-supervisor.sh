#!/bin/bash
# task-supervisor.sh — Background task supervisor for security research loop
#
# Tracks spawned processes, enforces timeouts, captures partial results,
# retries with reduced scope, and maintains health logs.
#
# Usage:
#   source scripts/task-supervisor.sh   # Load functions into current shell
#   supervised_run "probe_name" "command" [timeout_seconds]
#
# Or standalone:
#   ./scripts/task-supervisor.sh run "probe_name" "command" [timeout]
#   ./scripts/task-supervisor.sh status
#   ./scripts/task-supervisor.sh cleanup
#   ./scripts/task-supervisor.sh health

REPO_DIR="${REPO_DIR:-$HOME/code/apple-vuln-research}"
SUPERVISOR_DIR="$REPO_DIR/.task-supervisor"
HEALTH_LOG="$SUPERVISOR_DIR/task_health.json"
PID_REGISTRY="$SUPERVISOR_DIR/active_pids.json"
RESULTS_DIR="$SUPERVISOR_DIR/results"
DEFAULT_TIMEOUT=120
MAX_RETRIES=1
REDUCED_SCOPE_FLAG="--reduced-scope"

mkdir -p "$SUPERVISOR_DIR" "$RESULTS_DIR"

# Initialize health log if missing
if [[ ! -f "$HEALTH_LOG" ]]; then
    echo '{"tasks": {}, "last_updated": "'"$(date -u +%Y-%m-%dT%H:%M:%SZ)"'"}' > "$HEALTH_LOG"
fi

# Initialize PID registry if missing
if [[ ! -f "$PID_REGISTRY" ]]; then
    echo '{"active": {}, "last_cleanup": "'"$(date -u +%Y-%m-%dT%H:%M:%SZ)"'"}' > "$PID_REGISTRY"
fi

# ========== Core Functions ==========

supervised_run() {
    local probe_name="$1"
    local command="$2"
    local timeout="${3:-$DEFAULT_TIMEOUT}"
    local attempt="${4:-1}"

    # Check if probe is known-broken
    if is_broken "$probe_name"; then
        echo "[SUPERVISOR] SKIP: $probe_name is known-broken (see task_health.json)"
        return 2
    fi

    local result_file="$RESULTS_DIR/${probe_name}-$(date +%Y%m%d-%H%M%S).log"
    local start_time=$(date +%s)
    local start_iso=$(date -u +%Y-%m-%dT%H:%M:%SZ)

    echo "[SUPERVISOR] START: $probe_name (timeout=${timeout}s, attempt=$attempt)"
    echo "[SUPERVISOR] Output: $result_file"

    # Run command in background, enforce timeout via monitor
    bash -c "$command" > "$result_file" 2>&1 &
    local pid=$!

    # Register PID
    register_pid "$probe_name" "$pid" "$start_iso" "$timeout"

    # Monitor with timeout (macOS-compatible — no GNU timeout needed)
    local elapsed=0
    while kill -0 "$pid" 2>/dev/null; do
        sleep 1
        elapsed=$((elapsed + 1))
        if [[ "$elapsed" -ge "$timeout" ]]; then
            echo "[SUPERVISOR] Timeout reached (${timeout}s), killing PID $pid"
            kill -TERM "$pid" 2>/dev/null
            sleep 2
            kill -KILL "$pid" 2>/dev/null
            wait "$pid" 2>/dev/null
            local exit_code=124  # simulate timeout exit code
            break
        fi
    done

    # If loop ended naturally (process exited), get real exit code
    if [[ "$elapsed" -lt "$timeout" ]]; then
        wait "$pid" 2>/dev/null
        local exit_code=$?
    fi

    local end_time=$(date +%s)
    local duration=$((end_time - start_time))

    # Unregister PID
    unregister_pid "$probe_name"

    # Determine outcome
    local status="unknown"
    local result_size=$(wc -c < "$result_file" 2>/dev/null || echo 0)

    if [[ "$exit_code" -eq 0 ]]; then
        status="success"
        echo "[SUPERVISOR] SUCCESS: $probe_name (${duration}s, ${result_size} bytes)"
    elif [[ "$exit_code" -eq 124 ]]; then
        status="timeout"
        echo "[SUPERVISOR] TIMEOUT: $probe_name (killed after ${timeout}s, captured ${result_size} bytes)"
        # Save partial results to findings
        save_partial_results "$probe_name" "$result_file" "$duration"
    elif [[ "$exit_code" -eq 137 ]]; then
        status="killed"
        echo "[SUPERVISOR] KILLED: $probe_name (SIGKILL, captured ${result_size} bytes)"
        save_partial_results "$probe_name" "$result_file" "$duration"
    elif [[ "$exit_code" -eq 139 ]]; then
        status="segfault"
        echo "[SUPERVISOR] SEGFAULT: $probe_name (SIGSEGV — may confirm security boundary)"
        save_partial_results "$probe_name" "$result_file" "$duration"
    else
        status="failed"
        echo "[SUPERVISOR] FAILED: $probe_name (exit=$exit_code, ${duration}s)"
    fi

    # Update health log
    update_health "$probe_name" "$status" "$exit_code" "$duration" "$result_size" "$attempt"

    # Retry logic
    if [[ "$status" != "success" && "$attempt" -lt "$((MAX_RETRIES + 1))" ]]; then
        echo "[SUPERVISOR] RETRY: $probe_name (attempt $((attempt + 1)), reduced scope)"
        local reduced_timeout=$((timeout / 2))
        [[ "$reduced_timeout" -lt 30 ]] && reduced_timeout=30

        # Add reduced scope flag if command supports it
        local retry_command="$command"
        if [[ "$command" == *"--"* ]]; then
            retry_command="$command $REDUCED_SCOPE_FLAG"
        fi

        supervised_run "$probe_name" "$retry_command" "$reduced_timeout" "$((attempt + 1))"
        return $?
    fi

    # Mark as broken if all retries failed
    if [[ "$status" != "success" && "$attempt" -ge "$((MAX_RETRIES + 1))" ]]; then
        mark_broken "$probe_name" "$status" "$exit_code"
    fi

    return "$exit_code"
}

# ========== PID Registry ==========

register_pid() {
    local name="$1" pid="$2" start="$3" timeout="$4"
    # Use a simple file-per-pid approach for robustness
    echo "{\"name\": \"$name\", \"pid\": $pid, \"start\": \"$start\", \"timeout\": $timeout}" \
        > "$SUPERVISOR_DIR/pid_${pid}.json"
}

unregister_pid() {
    local name="$1"
    rm -f "$SUPERVISOR_DIR"/pid_*.json 2>/dev/null  # simple: clear matching
    # More precise: find by name
    for f in "$SUPERVISOR_DIR"/pid_*.json; do
        [[ -f "$f" ]] || continue
        if grep -q "\"$name\"" "$f" 2>/dev/null; then
            rm -f "$f"
        fi
    done
}

list_active_pids() {
    echo "Active supervised tasks:"
    local count=0
    for f in "$SUPERVISOR_DIR"/pid_*.json; do
        [[ -f "$f" ]] || continue
        local pid=$(basename "$f" .json | sed 's/pid_//')
        if kill -0 "$pid" 2>/dev/null; then
            cat "$f"
            count=$((count + 1))
        else
            # Stale PID file — process died
            echo "  STALE: $(cat "$f")"
            rm -f "$f"
        fi
    done
    echo "Total active: $count"
}

# ========== Health Log ==========

update_health() {
    local name="$1" status="$2" exit_code="$3" duration="$4" result_size="$5" attempt="$6"
    local timestamp=$(date -u +%Y-%m-%dT%H:%M:%SZ)

    # Append to a JSONL health log (simpler than modifying JSON in bash)
    echo "{\"task\": \"$name\", \"status\": \"$status\", \"exit_code\": $exit_code, \"duration_s\": $duration, \"result_bytes\": $result_size, \"attempt\": $attempt, \"timestamp\": \"$timestamp\"}" \
        >> "$SUPERVISOR_DIR/health.jsonl"

    # Update summary JSON
    python3 -c "
import json, os
health_file = '$HEALTH_LOG'
try:
    with open(health_file) as f:
        health = json.load(f)
except:
    health = {'tasks': {}}

name = '$name'
if name not in health['tasks']:
    health['tasks'][name] = {'runs': 0, 'successes': 0, 'failures': 0, 'timeouts': 0, 'broken': False}

t = health['tasks'][name]
t['runs'] += 1
t['last_status'] = '$status'
t['last_exit_code'] = $exit_code
t['last_duration_s'] = $duration
t['last_timestamp'] = '$timestamp'
if '$status' == 'success':
    t['successes'] += 1
    t['broken'] = False  # successful run clears broken flag
elif '$status' == 'timeout':
    t['timeouts'] += 1
else:
    t['failures'] += 1

t['reliability'] = round(t['successes'] / t['runs'], 2) if t['runs'] > 0 else 0.0
health['last_updated'] = '$timestamp'

with open(health_file, 'w') as f:
    json.dump(health, f, indent=2)
" 2>/dev/null || true
}

is_broken() {
    local name="$1"
    python3 -c "
import json
try:
    with open('$HEALTH_LOG') as f:
        health = json.load(f)
    task = health.get('tasks', {}).get('$name', {})
    if task.get('broken', False):
        exit(0)  # is broken
    exit(1)  # not broken
except:
    exit(1)  # assume not broken on error
" 2>/dev/null
}

mark_broken() {
    local name="$1" status="$2" exit_code="$3"
    python3 -c "
import json
try:
    with open('$HEALTH_LOG') as f:
        health = json.load(f)
except:
    health = {'tasks': {}}

if '$name' not in health.get('tasks', {}):
    health.setdefault('tasks', {})['$name'] = {}
health['tasks']['$name']['broken'] = True
health['tasks']['$name']['broken_reason'] = '$status (exit $exit_code)'

with open('$HEALTH_LOG', 'w') as f:
    json.dump(health, f, indent=2)
" 2>/dev/null || true
    echo "[SUPERVISOR] BROKEN: $name marked as broken in task_health.json"
}

# ========== Partial Results ==========

save_partial_results() {
    local name="$1" result_file="$2" duration="$3"
    local partial_dir="$REPO_DIR/artifacts/partial-results"
    mkdir -p "$partial_dir"

    local dest="$partial_dir/${name}-partial-$(date +%Y%m%d-%H%M%S).log"
    cp "$result_file" "$dest" 2>/dev/null || true

    local lines=$(wc -l < "$result_file" 2>/dev/null || echo 0)
    echo "[SUPERVISOR] Saved ${lines} lines of partial results to $dest"

    # If there's meaningful content, note it in the research state
    if [[ "$lines" -gt 5 ]]; then
        echo "[SUPERVISOR] Partial results have ${lines} lines — may contain useful data"
    fi
}

# ========== Cleanup ==========

cleanup_stale() {
    echo "[SUPERVISOR] Cleaning up stale tasks..."
    local cleaned=0
    for f in "$SUPERVISOR_DIR"/pid_*.json; do
        [[ -f "$f" ]] || continue
        local pid=$(basename "$f" .json | sed 's/pid_//')
        if ! kill -0 "$pid" 2>/dev/null; then
            local name=$(python3 -c "import json; print(json.load(open('$f'))['name'])" 2>/dev/null || echo "unknown")
            echo "  Cleaning stale: $name (PID $pid)"
            rm -f "$f"
            cleaned=$((cleaned + 1))
        fi
    done
    echo "[SUPERVISOR] Cleaned $cleaned stale entries"
}

kill_all_supervised() {
    echo "[SUPERVISOR] Killing all supervised tasks..."
    for f in "$SUPERVISOR_DIR"/pid_*.json; do
        [[ -f "$f" ]] || continue
        local pid=$(basename "$f" .json | sed 's/pid_//')
        if kill -0 "$pid" 2>/dev/null; then
            local name=$(python3 -c "import json; print(json.load(open('$f'))['name'])" 2>/dev/null || echo "unknown")
            echo "  Killing: $name (PID $pid)"
            kill -TERM "$pid" 2>/dev/null
            sleep 1
            kill -KILL "$pid" 2>/dev/null
            rm -f "$f"
        fi
    done
}

# ========== Health Report ==========

print_health_report() {
    echo "=== Task Health Report ==="
    echo ""
    if [[ -f "$HEALTH_LOG" ]]; then
        python3 -c "
import json
with open('$HEALTH_LOG') as f:
    health = json.load(f)

tasks = health.get('tasks', {})
if not tasks:
    print('No tasks recorded yet.')
else:
    print(f'{'Task':<35} {'Runs':>5} {'OK':>5} {'Fail':>5} {'TO':>5} {'Rel':>5} {'Broken':>7} Last')
    print('-' * 100)
    for name, t in sorted(tasks.items()):
        broken = 'BROKEN' if t.get('broken') else 'ok'
        rel = f\"{t.get('reliability', 0):.0%}\"
        last = t.get('last_status', '?')
        print(f\"{name:<35} {t.get('runs',0):>5} {t.get('successes',0):>5} {t.get('failures',0):>5} {t.get('timeouts',0):>5} {rel:>5} {broken:>7} {last}\")

print(f\"\\nLast updated: {health.get('last_updated', 'never')}\")
" 2>/dev/null || echo "Error reading health log"
    else
        echo "No health log found."
    fi
}

# ========== CLI Interface ==========

if [[ "${BASH_SOURCE[0]}" == "${0}" ]]; then
    case "${1:-help}" in
        run)
            supervised_run "$2" "$3" "${4:-$DEFAULT_TIMEOUT}"
            ;;
        status)
            list_active_pids
            ;;
        health)
            print_health_report
            ;;
        cleanup)
            cleanup_stale
            ;;
        killall)
            kill_all_supervised
            ;;
        reset)
            echo "Resetting all health data..."
            echo '{"tasks": {}, "last_updated": "'"$(date -u +%Y-%m-%dT%H:%M:%SZ)"'"}' > "$HEALTH_LOG"
            rm -f "$SUPERVISOR_DIR"/pid_*.json
            rm -f "$SUPERVISOR_DIR/health.jsonl"
            echo "Done."
            ;;
        help|*)
            echo "Usage: task-supervisor.sh <command>"
            echo ""
            echo "Commands:"
            echo "  run <name> <command> [timeout]  — Run command with supervision"
            echo "  status                          — List active supervised tasks"
            echo "  health                          — Print task health report"
            echo "  cleanup                         — Remove stale PID entries"
            echo "  killall                         — Kill all supervised tasks"
            echo "  reset                           — Reset health data"
            echo ""
            echo "Or source into your shell:"
            echo "  source scripts/task-supervisor.sh"
            echo "  supervised_run 'probe_name' './my_probe --args' 60"
            ;;
    esac
fi
