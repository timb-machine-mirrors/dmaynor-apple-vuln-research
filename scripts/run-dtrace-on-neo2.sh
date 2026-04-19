#!/bin/bash
# Deploy dtrace script to Neo #2 and run it
#
# Workflow:
#   1. Copy dtrace-jpeg-fuzz.d to Neo #2
#   2. Start dtrace in background via ssh (writing to /tmp/jpeg-trace.log)
#   3. User runs jpeg_fuzz manually on Neo #2 to trigger panic
#   4. After Neo #2 reboots, pull /tmp/jpeg-trace.log back
#
# dtrace log survives reboot because /tmp on macOS is on APFS (not tmpfs).
# Wait — actually it IS cleared on boot. Pull BEFORE reboot happens.
# Solution: write to ~/jpeg-trace.log (user home, persists).

set -e

NEO2_IP="10.10.10.85"
NEO2_USER="dmaynor"
LOCAL_SCRIPT="/Users/dmaynor/code/apple-vuln-research/scripts/dtrace-jpeg-fuzz.d"
REMOTE_SCRIPT="/Users/${NEO2_USER}/dtrace-jpeg-fuzz.d"
REMOTE_LOG="/Users/${NEO2_USER}/jpeg-trace.log"
LOCAL_OUTDIR="/Users/dmaynor/code/apple-vuln-research/artifacts/neo2-crashes/dtrace-$(date +%Y%m%d-%H%M%S)"

mkdir -p "$LOCAL_OUTDIR"

echo "=== Deploying dtrace script to Neo #2 ==="
scp "$LOCAL_SCRIPT" "${NEO2_USER}@${NEO2_IP}:${REMOTE_SCRIPT}"

echo ""
echo "=== dtrace ready to run on Neo #2 ==="
echo ""
echo "Next steps:"
echo ""
echo "1. SSH to Neo #2 in a new terminal:"
echo "   ssh ${NEO2_USER}@${NEO2_IP}"
echo ""
echo "2. Start dtrace as root (keep this running):"
echo "   sudo dtrace -s ${REMOTE_SCRIPT} -o ${REMOTE_LOG}"
echo "   (enter password: too1cool)"
echo ""
echo "3. In ANOTHER SSH session, run jpeg_fuzz:"
echo "   ssh ${NEO2_USER}@${NEO2_IP}"
echo "   ~/jpeg_fuzz  # or wherever it lives"
echo ""
echo "4. Let it run until panic. dtrace writes to ${REMOTE_LOG} as it goes."
echo ""
echo "5. AFTER Neo #2 reboots, pull the log:"
echo "   scp ${NEO2_USER}@${NEO2_IP}:${REMOTE_LOG} ${LOCAL_OUTDIR}/"
echo ""
echo "Output dir: ${LOCAL_OUTDIR}"
