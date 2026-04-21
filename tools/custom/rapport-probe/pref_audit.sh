#!/bin/bash
# pref_audit.sh — Passive preference-domain audit for rapportd.
#
# Audits which `com.apple.rapport` keys exist, enumerates rapportd's
# `_pref*Enabled` selectors, and confirms rapportd's sandbox profile
# grants `user-preference-read user-preference-write` on the domain.
#
# Safety: NO writes. Read-only.
#
# Usage:
#   ./pref_audit.sh           # full audit
#   ./pref_audit.sh keys-only # just the extracted keys
set -u

RAPPORTD=/usr/libexec/rapportd
SB=/System/Library/Sandbox/Profiles/com.apple.rapportd.sb

mode="${1:-full}"

if [ "$mode" = "full" ]; then
  echo "=== rapportd (PID) ==="
  launchctl list | awk '$3=="com.apple.rapportd"{print "  PID", $1}'
  echo
  echo "=== Sandbox preference grants ==="
  grep -n "user-preference\|preference-domain" "$SB"
  echo
  echo "=== Current com.apple.rapport values ==="
  defaults read com.apple.rapport 2>&1 | head -60
  echo
  echo "=== Obj-C _pref* selectors (rapportd) ==="
  nm -gU "$RAPPORTD" 2>/dev/null | awk '/_pref[A-Z]/{print "  " $NF}' | sort -u
  echo
  echo "=== Key-name strings (candidates) ==="
  strings "$RAPPORTD" | grep -E "^[a-z][A-Za-z]{3,}(Enabled|Disabled|Mode|Flag)$" | sort -u
  echo
  echo "=== Debug / test / auth-bypass keys ==="
  strings "$RAPPORTD" | grep -iE "^(allow|test|debug|skip|bypass|internal|force)(Un|Ed|Mode|Pair|Crypto|Auth|PIN)" | sort -u
fi

if [ "$mode" = "keys-only" ]; then
  strings "$RAPPORTD" | grep -E "^[a-z][A-Za-z]{3,}(Enabled|Mode)$" | sort -u
fi
