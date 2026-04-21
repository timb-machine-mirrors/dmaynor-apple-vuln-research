#!/bin/bash
# pref_inject_probe.sh — Confirms com.apple.rapport cross-process
# writeability from an unprivileged process.
#
# Uses a benign MARKER KEY (`__iter_idea002_3_marker`) so rapportd's
# real behavior is not altered. We only demonstrate the WRITE
# primitive; semantic impact analysis is a separate pref-by-pref step.
#
# Cleanup: removes the marker before exit.
#
# Safety: no real rapportd knobs flipped; no LAN traffic; 127.0.0.1-irrelevant.
set -u

DOMAIN=com.apple.rapport
KEY=__iter_idea002_3_marker
VAL="iter3-$(date +%s)"

echo "=== whoami ==="
id

echo
echo "=== snapshot BEFORE ==="
defaults read "$DOMAIN" 2>&1

echo
echo "=== writing marker: $DOMAIN $KEY=$VAL ==="
defaults write "$DOMAIN" "$KEY" -string "$VAL"
ec=$?
echo "write exit=$ec"

echo
echo "=== read back ==="
readback=$(defaults read "$DOMAIN" "$KEY" 2>&1)
echo "readback=$readback"

echo
echo "=== on-disk plist ==="
plist="$HOME/Library/Preferences/$DOMAIN.plist"
ls -la "$plist" 2>&1
echo "-- mtime shift since write --"
stat -f "mtime=%Sm owner=%Su/%Sg perm=%Sp" "$plist" 2>&1

echo
echo "=== snapshot AFTER ==="
defaults read "$DOMAIN" 2>&1

echo
echo "=== cleanup ==="
defaults delete "$DOMAIN" "$KEY" 2>&1
echo "cleanup exit=$?"
final=$(defaults read "$DOMAIN" "$KEY" 2>&1)
echo "post-cleanup readback=$final"
