#!/bin/bash
#
# log-collector-daemon.sh — Continuous security + system log collector
#
# Captures: unified security logs, dmesg, /var/log/* changes,
# crash reports — every N minutes with timestamped snapshots.
#
# Usage: ./scripts/log-collector-daemon.sh [interval_minutes]
#   Default interval: 5 minutes
#
# Run in tmux: tmux new-session -d -s logs './scripts/log-collector-daemon.sh 5'

set -uo pipefail

REPO="/Users/dmaynor/code/apple-vuln-research"
OUT_DIR="$REPO/artifacts/live-state/log-collector"
INTERVAL="${1:-5}"

mkdir -p "$OUT_DIR"

echo "=== Log Collector Daemon ==="
echo "Interval: ${INTERVAL} minutes"
echo "Output: $OUT_DIR"
echo "PID: $$"
echo ""

# Baselines
find /Library/Logs/DiagnosticReports ~/Library/Logs/DiagnosticReports -type f 2>/dev/null | sort > "$OUT_DIR/.crash-baseline.txt"
sudo dmesg > "$OUT_DIR/.dmesg-baseline.txt" 2>/dev/null
ls -la /var/log/*.log /var/log/system.log* /var/log/wifi.log* /var/log/install.log 2>/dev/null | awk '{print $5, $9}' > "$OUT_DIR/.varlog-baseline.txt"

iteration=0

while true; do
    iteration=$((iteration + 1))
    ts=$(date +%Y%m%d-%H%M%S)

    echo "[$(date +%H:%M:%S)] Iteration $iteration — collecting..."

    # ── 1. Unified security logs ──
    log show --last "${INTERVAL}m" \
        --predicate 'eventMessage contains "deny" OR eventMessage contains "violation" OR eventMessage contains "sandbox" OR eventMessage contains "AMFI" OR eventMessage contains "crash" OR eventMessage contains "XProtect" OR eventMessage contains "codesign" OR eventMessage contains "entitlement" OR eventMessage contains "quarantine" OR subsystem == "com.apple.sandbox" OR subsystem == "com.apple.MobileFileIntegrity"' \
        --style compact \
        > "$OUT_DIR/security-${ts}.txt" 2>/dev/null

    sec_lines=$(wc -l < "$OUT_DIR/security-${ts}.txt" 2>/dev/null || echo 0)

    if [ "$sec_lines" -le 1 ]; then
        rm -f "$OUT_DIR/security-${ts}.txt"
        sec_lines=0
    fi

    # ── 2. dmesg delta ──
    sudo dmesg > "$OUT_DIR/.dmesg-current.txt" 2>/dev/null
    dmesg_new=$(diff "$OUT_DIR/.dmesg-baseline.txt" "$OUT_DIR/.dmesg-current.txt" 2>/dev/null | grep "^>" | sed 's/^> //')
    dmesg_count=$(echo "$dmesg_new" | grep -c . 2>/dev/null || echo 0)
    [ -z "$dmesg_new" ] && dmesg_count=0

    if [ "$dmesg_count" -gt 0 ]; then
        echo "$dmesg_new" > "$OUT_DIR/dmesg-delta-${ts}.txt"
        echo "  dmesg: $dmesg_count new lines"
        # Check for interesting kernel messages
        interesting=$(echo "$dmesg_new" | grep -iE "panic|fault|error|assert|violation|deny|corrupt|overflow|oob|uaf|use.after|double.free|null.deref|watchdog|reset|abort" || true)
        if [ -n "$interesting" ]; then
            echo "  *** INTERESTING dmesg ***"
            echo "$interesting" | head -5 | sed 's/^/    /'
        fi
        cp "$OUT_DIR/.dmesg-current.txt" "$OUT_DIR/.dmesg-baseline.txt"
    fi

    # ── 3. /var/log changes ──
    ls -la /var/log/*.log /var/log/system.log* /var/log/wifi.log* /var/log/install.log 2>/dev/null | awk '{print $5, $9}' > "$OUT_DIR/.varlog-current.txt"
    varlog_diff=$(diff "$OUT_DIR/.varlog-baseline.txt" "$OUT_DIR/.varlog-current.txt" 2>/dev/null | grep "^[<>]" || true)
    varlog_changes=0

    if [ -n "$varlog_diff" ]; then
        echo "$varlog_diff" > "$OUT_DIR/varlog-delta-${ts}.txt"
        varlog_changes=$(echo "$varlog_diff" | grep -c "^>" 2>/dev/null || echo 0)
        echo "  /var/log: $varlog_changes file size changes"

        # Capture tail of changed log files
        echo "$varlog_diff" | grep "^>" | awk '{print $NF}' | while read logfile; do
            if [ -f "$logfile" ]; then
                echo "--- $logfile (last 20 lines) ---" >> "$OUT_DIR/varlog-tails-${ts}.txt"
                tail -20 "$logfile" >> "$OUT_DIR/varlog-tails-${ts}.txt" 2>/dev/null
                echo "" >> "$OUT_DIR/varlog-tails-${ts}.txt"
            fi
        done
        cp "$OUT_DIR/.varlog-current.txt" "$OUT_DIR/.varlog-baseline.txt"
    fi

    # ── 4. system.log recent entries ──
    if [ -f /var/log/system.log ]; then
        # Get lines from the last interval
        syslog_recent=$(sudo log show --last "${INTERVAL}m" --predicate 'subsystem == "com.apple.kernel" OR process == "kernel" OR eventMessage contains "IOKit" OR eventMessage contains "kext" OR eventMessage contains "panic" OR eventMessage contains "watchdog"' --style compact 2>/dev/null | tail -50)
        syslog_count=$(echo "$syslog_recent" | grep -c . 2>/dev/null || echo 0)
        if [ "$syslog_count" -gt 1 ]; then
            echo "$syslog_recent" > "$OUT_DIR/kernel-${ts}.txt"
            echo "  Kernel/IOKit events: $syslog_count"
        fi
    fi

    # ── 5. Crash reports ──
    find /Library/Logs/DiagnosticReports ~/Library/Logs/DiagnosticReports -type f 2>/dev/null | sort > "$OUT_DIR/.crash-current.txt"
    new_crashes=$(comm -23 "$OUT_DIR/.crash-current.txt" "$OUT_DIR/.crash-baseline.txt" 2>/dev/null)
    crash_count=$(echo "$new_crashes" | grep -c . 2>/dev/null || echo 0)
    [ -z "$new_crashes" ] && crash_count=0

    if [ "$crash_count" -gt 0 ]; then
        echo "  *** $crash_count NEW crash reports ***"
        echo "$new_crashes" | while read f; do
            echo "    $(basename "$f")"
            cp "$f" "$OUT_DIR/" 2>/dev/null
        done
        cp "$OUT_DIR/.crash-current.txt" "$OUT_DIR/.crash-baseline.txt"
    fi

    # ── 6. Summary line ──
    denials=0
    [ "$sec_lines" -gt 0 ] && denials=$(grep -c "deny" "$OUT_DIR/security-${ts}.txt" 2>/dev/null || echo 0)

    echo "$ts iter=$iteration sec=$sec_lines deny=$denials dmesg=$dmesg_count varlog=$varlog_changes crashes=$crash_count" >> "$OUT_DIR/collector-summary.log"

    echo "  Summary: sec=$sec_lines deny=$denials dmesg=$dmesg_count varlog=$varlog_changes crashes=$crash_count"
    echo ""

    sleep $((INTERVAL * 60))
done
