#!/bin/bash
# capture-system-logs.sh — Capture system logs after a research phase
# Usage: ./scripts/capture-system-logs.sh <phase-name> [minutes-back]
#   phase-name: e.g., "phase-7.2-agx-probe" or "phase-8.3-centauri-bt"
#   minutes-back: how far back to capture (default: 60)
#
# Called by the research loop or manually after each major phase.

set -euo pipefail

PHASE="${1:?Usage: $0 <phase-name> [minutes-back]}"
MINUTES="${2:-60}"
REPO_DIR="$(cd "$(dirname "$0")/.." && pwd)"
TIMESTAMP=$(date +%Y%m%d-%H%M%S)
OUTDIR="$REPO_DIR/artifacts/system-logs/${PHASE}-${TIMESTAMP}"

mkdir -p "$OUTDIR"

echo "=== System Log Capture: $PHASE ==="
echo "Output: $OUTDIR"
echo "Window: last ${MINUTES} minutes"
echo ""

# 1. Unified log (last N minutes)
echo "[1/8] Unified log (last ${MINUTES}m)..."
log show --last "${MINUTES}m" --style compact > "$OUTDIR/unified-log.txt" 2>&1 || true

# 2. Kernel log
echo "[2/8] Kernel log..."
log show --last "${MINUTES}m" --predicate 'sender == "kernel"' --style compact > "$OUTDIR/kernel-log.txt" 2>&1 || true

# 3. IOKit/DriverKit logs
echo "[3/8] IOKit/DriverKit logs..."
log show --last "${MINUTES}m" --predicate 'subsystem BEGINSWITH "com.apple.iokit" OR subsystem BEGINSWITH "com.apple.driver" OR sender BEGINSWITH "IOUserServer" OR sender BEGINSWITH "AppleSunrise" OR sender BEGINSWITH "AppleCentauri"' --style compact > "$OUTDIR/iokit-driverkit-log.txt" 2>&1 || true

# 4. Bluetooth-specific
echo "[4/8] Bluetooth logs..."
log show --last "${MINUTES}m" --predicate 'subsystem BEGINSWITH "com.apple.bluetooth" OR subsystem BEGINSWITH "com.apple.AppleSunrise" OR subsystem BEGINSWITH "com.apple.AppleCentauri" OR message CONTAINS "Bluetooth"' --style compact > "$OUTDIR/bluetooth-log.txt" 2>&1 || true

# 5. Apple Intelligence / Siri logs
echo "[5/8] Intelligence/Siri logs..."
log show --last "${MINUTES}m" --predicate 'subsystem BEGINSWITH "com.apple.intelligence" OR subsystem BEGINSWITH "com.apple.siri" OR sender BEGINSWITH "intelligenceflow" OR sender BEGINSWITH "siri"' --style compact > "$OUTDIR/intelligence-siri-log.txt" 2>&1 || true

# 6. Crash reports (new since last capture)
echo "[6/8] Crash reports..."
mkdir -p "$OUTDIR/crash-reports"
find /Library/Logs/DiagnosticReports -name "*.panic" -newer "$REPO_DIR/.research-heartbeat" 2>/dev/null | while read f; do
    cp "$f" "$OUTDIR/crash-reports/" 2>/dev/null || true
done
find /Library/Logs/DiagnosticReports -name "*.ips" -newer "$REPO_DIR/.research-heartbeat" 2>/dev/null | while read f; do
    cp "$f" "$OUTDIR/crash-reports/" 2>/dev/null || true
done
# Also grab any from the Air heartbeat
find /Library/Logs/DiagnosticReports -name "*.panic" -newer "$REPO_DIR/.research-heartbeat-air" 2>/dev/null | while read f; do
    cp "$f" "$OUTDIR/crash-reports/" 2>/dev/null || true
done 2>/dev/null || true
echo "  $(ls "$OUTDIR/crash-reports/" 2>/dev/null | wc -l | tr -d ' ') reports captured"

# 7. Security-relevant logs (AMFI, sandbox, TCC)
echo "[7/8] Security subsystem logs..."
log show --last "${MINUTES}m" --predicate 'subsystem == "com.apple.sandbox" OR subsystem == "com.apple.MobileFileIntegrity" OR subsystem == "com.apple.TCC" OR sender == "amfid" OR sender == "secinitd" OR sender == "trustd"' --style compact > "$OUTDIR/security-log.txt" 2>&1 || true

# 8. System stats
echo "[8/8] System stats snapshot..."
cat > "$OUTDIR/system-snapshot.txt" << EOF
Phase: $PHASE
Captured: $(date)
Host: $(hostname)
Uptime: $(uptime)
Chip: $(sysctl -n machdep.cpu.brand_string 2>/dev/null || echo "unknown")
OS: $(sw_vers -productVersion) ($(sw_vers -buildVersion))
Kernel: $(uname -r)
Load: $(sysctl -n vm.loadavg 2>/dev/null || echo "unknown")
Memory pressure: $(memory_pressure 2>/dev/null | head -1 || echo "unknown")
Disk: $(df -h / | tail -1)
EOF

# Summary
echo ""
echo "=== CAPTURE COMPLETE ==="
TOTAL_SIZE=$(du -sh "$OUTDIR" | cut -f1)
echo "Phase: $PHASE"
echo "Output: $OUTDIR"
echo "Total size: $TOTAL_SIZE"
ls -la "$OUTDIR/"
