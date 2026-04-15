#!/bin/bash
# vuln-surface-loop.sh — Periodic vulnerability surface scanner with diff reporting
#
# Runs vuln_surface_scan on an interval, diffs against previous scan,
# and writes findings to a report file for monitoring.
#
# Usage:
#   ./scripts/vuln-surface-loop.sh                  # default 30m interval
#   ./scripts/vuln-surface-loop.sh --interval 3600  # 1 hour
#   ./scripts/vuln-surface-loop.sh --once            # single run, no loop
#
# Monitor: tail -f artifacts/vuln-surface-monitor.log
# tmux:    tmux new-session -d -s scanner './scripts/vuln-surface-loop.sh'

set -euo pipefail

REPO_DIR="$(cd "$(dirname "$0")/.." && pwd)"
SCANNER="$REPO_DIR/tools/custom/vuln-surface-scanner/vuln_surface_scan"
SCAN_DIR="$REPO_DIR/artifacts/vuln-surface-scans"
LOG="$REPO_DIR/artifacts/vuln-surface-monitor.log"
HEARTBEAT="$REPO_DIR/.scanner-heartbeat"
INTERVAL=1800  # 30 minutes default
ONCE=false

while [[ $# -gt 0 ]]; do
    case "$1" in
        --interval) INTERVAL="$2"; shift 2 ;;
        --once) ONCE=true; shift ;;
        *) echo "Unknown: $1"; exit 1 ;;
    esac
done

mkdir -p "$SCAN_DIR"

log() {
    local ts
    ts="$(date '+%Y-%m-%d %H:%M:%S')"
    echo "[$ts] $*" | tee -a "$LOG"
}

update_heartbeat() {
    echo "$(date -u +%Y-%m-%dT%H:%M:%SZ) scanner iteration=$1 changes=$2" > "$HEARTBEAT"
}

analyze_diff() {
    local new_scan="$1"
    local old_scan="$2"

    python3 - "$old_scan" "$new_scan" <<'PYEOF'
import json, sys

old = json.load(open(sys.argv[1]))
new = json.load(open(sys.argv[2]))

changes = []

# IOKit diff
old_io = {s["class"]: s for s in old.get("iokit", {}).get("services", [])}
new_io = {s["class"]: s for s in new.get("iokit", {}).get("services", [])}
added_io = [k for k in new_io if k not in old_io]
removed_io = [k for k in old_io if k not in new_io]
status_changed = [k for k in new_io if k in old_io and new_io[k].get("status") != old_io[k].get("status")]
if added_io:
    changes.append(f"IOKit: {len(added_io)} NEW services: {', '.join(added_io[:5])}")
if removed_io:
    changes.append(f"IOKit: {len(removed_io)} REMOVED services: {', '.join(removed_io[:5])}")
if status_changed:
    for k in status_changed[:5]:
        changes.append(f"IOKit: {k} status {old_io[k].get('status')} -> {new_io[k].get('status')}")

# Sysctl diff
old_sc = {s["name"]: s for s in old.get("sysctls", {}).get("sysctls", [])}
new_sc = {s["name"]: s for s in new.get("sysctls", {}).get("sysctls", [])}
for name in new_sc:
    if name in old_sc:
        if new_sc[name].get("writable") != old_sc[name].get("writable"):
            changes.append(f"SYSCTL: {name} writability changed: {old_sc[name].get('status')} -> {new_sc[name].get('status')}")
        if new_sc[name].get("value") != old_sc[name].get("value"):
            changes.append(f"SYSCTL: {name} value changed: {old_sc[name].get('value')} -> {new_sc[name].get('value')}")

# Mach service diff
old_ms = {s["service"]: s for s in old.get("mach_services", {}).get("services", [])}
new_ms = {s["service"]: s for s in new.get("mach_services", {}).get("services", [])}
for svc in new_ms:
    if svc in old_ms and new_ms[svc].get("reachable") != old_ms[svc].get("reachable"):
        changes.append(f"MACH: {svc} reachability changed: {old_ms[svc].get('reachable')} -> {new_ms[svc].get('reachable')}")

# Sandbox diff
old_sb = {s["profile"]: s for s in old.get("sandbox", {}).get("profiles", [])}
new_sb = {s["profile"]: s for s in new.get("sandbox", {}).get("profiles", [])}
added_sb = [k for k in new_sb if k not in old_sb]
if added_sb:
    changes.append(f"SANDBOX: {len(added_sb)} NEW profiles: {', '.join(added_sb[:5])}")
for p in new_sb:
    if p in old_sb and new_sb[p].get("enforcement") != old_sb[p].get("enforcement"):
        changes.append(f"SANDBOX: {p} enforcement {old_sb[p].get('enforcement')} -> {new_sb[p].get('enforcement')}")

# Kext diff
old_kx = {k["bundle_id"]: k for k in old.get("kexts", {}).get("kexts", [])}
new_kx = {k["bundle_id"]: k for k in new.get("kexts", {}).get("kexts", [])}
added_kx = [k for k in new_kx if k not in old_kx]
removed_kx = [k for k in old_kx if k not in new_kx]
if added_kx:
    changes.append(f"KEXT: {len(added_kx)} NEW: {', '.join(added_kx[:5])}")
if removed_kx:
    changes.append(f"KEXT: {len(removed_kx)} REMOVED: {', '.join(removed_kx[:5])}")

# Binary hash diff
old_bin = {b["path"]: b for b in old.get("binaries", {}).get("binaries", [])}
new_bin = {b["path"]: b for b in new.get("binaries", {}).get("binaries", [])}
hash_changed = []
for p in new_bin:
    if p in old_bin and new_bin[p].get("sha256") and old_bin[p].get("sha256"):
        if new_bin[p]["sha256"] != old_bin[p]["sha256"]:
            hash_changed.append(p)
if hash_changed:
    changes.append(f"BINARY: {len(hash_changed)} hashes changed: {', '.join(hash_changed[:3])}")

# Summary stats comparison
for section in ["iokit", "sysctls", "mach_services", "sandbox"]:
    old_stats = old.get(section, {}).get("stats", {})
    new_stats = new.get(section, {}).get("stats", {})
    for key in new_stats:
        if key in old_stats and new_stats[key] != old_stats[key]:
            changes.append(f"STATS: {section}.{key}: {old_stats[key]} -> {new_stats[key]}")

if changes:
    print(f"CHANGES DETECTED ({len(changes)}):")
    for c in changes:
        print(f"  ! {c}")
else:
    print("NO CHANGES — surface identical to previous scan")

sys.exit(0 if not changes else 2)
PYEOF
}

run_scan() {
    local iteration="$1"
    local ts
    ts="$(date '+%Y%m%d_%H%M%S')"
    local scan_file="$SCAN_DIR/scan-${ts}.json"
    local latest_link="$SCAN_DIR/latest.json"
    local previous=""

    # Find previous scan for diff
    if [[ -L "$latest_link" ]] && [[ -f "$latest_link" ]]; then
        previous="$(readlink -f "$latest_link")"
    fi

    log "=== Iteration $iteration: scanning ==="

    # Run scanner
    if ! "$SCANNER" --output "$scan_file" --summary 2>>"$LOG"; then
        log "ERROR: scanner failed with exit code $?"
        update_heartbeat "$iteration" "error"
        return 1
    fi

    local size
    size="$(wc -c < "$scan_file" | tr -d ' ')"
    log "Scan saved: $scan_file ($size bytes)"

    # Update latest symlink
    ln -sf "$scan_file" "$latest_link"

    # Diff against previous
    if [[ -n "$previous" ]] && [[ -f "$previous" ]] && [[ "$previous" != "$scan_file" ]]; then
        log "Diffing against: $(basename "$previous")"
        local diff_output
        diff_output="$(analyze_diff "$scan_file" "$previous" 2>&1)" || true
        local diff_exit=$?

        echo "$diff_output" | while IFS= read -r line; do
            log "  $line"
        done

        if [[ $diff_exit -eq 2 ]]; then
            update_heartbeat "$iteration" "changes_detected"
            log "*** CHANGES DETECTED — review log ***"
        else
            update_heartbeat "$iteration" "no_changes"
        fi
    else
        log "First scan — no previous baseline for diff"
        update_heartbeat "$iteration" "first_scan"
    fi

    # Quick stats to log
    if command -v python3 &>/dev/null; then
        python3 -c "
import json
d = json.load(open('$scan_file'))
io = d.get('iokit',{}).get('stats',{})
sc = d.get('sysctls',{}).get('stats',{})
ms = d.get('mach_services',{}).get('stats',{})
sb = d.get('sandbox',{}).get('stats',{})
print(f\"  IOKit: {io.get('openable_unprivileged',0)} open/{io.get('total_classes',0)} total\")
print(f\"  Sysctls: {sc.get('writable_unprivileged',0)} writable/{sc.get('tested',0)} tested\")
print(f\"  Mach: {ms.get('reachable_unprivileged',0)} reachable/{ms.get('tested',0)} tested\")
print(f\"  Sandbox: {sb.get('report_only_or_commented',0)} report-only/{sb.get('total_profiles',0)} total\")
" 2>/dev/null | while IFS= read -r line; do log "$line"; done
    fi

    log "=== Iteration $iteration complete ==="
    return 0
}

# Main
log "========================================="
log "Vulnerability Surface Scanner Loop"
log "Interval: ${INTERVAL}s | Once: $ONCE"
log "Scanner: $SCANNER"
log "Output: $SCAN_DIR/"
log "========================================="

if [[ ! -x "$SCANNER" ]]; then
    log "ERROR: Scanner binary not found or not executable: $SCANNER"
    exit 1
fi

iteration=1
while true; do
    run_scan "$iteration"

    if $ONCE; then
        log "Single run mode — exiting"
        exit 0
    fi

    log "Sleeping ${INTERVAL}s until next scan..."
    sleep "$INTERVAL"
    iteration=$((iteration + 1))
done
