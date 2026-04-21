#!/usr/bin/env bash
# prepair_recon.sh -- rapportd pre-pair (_appSvcPrePair._tcp) recon helper.
# Checks whether the pre-pair listener is currently advertised, bound, and
# reachable. Does not send any traffic — passive observation only.
#
# Part of IDEA-002 / Phase 6 rapportd research.
# See findings/os/rapport/rapportd-phase6-prepair-distributed-actor-surface.md

set -u
BIN=${RAPPORTD_BIN:-/usr/libexec/rapportd}
PID=$(pgrep -x rapportd | head -1)

echo "=== rapportd_prepair_recon ==="
echo "binary              : $BIN ($(stat -f '%Sz' "$BIN" 2>/dev/null) bytes)"
echo "pid                 : ${PID:-<not running>}"

if [[ -n "$PID" ]]; then
  echo
  echo "-- open sockets (rapportd) --"
  lsof -p "$PID" 2>/dev/null | awk '$5=="IPv4"||$5=="IPv6"||$5=="UDP"'
fi

echo
echo "-- Bonjour browse _appSvcPrePair._tcp (2s) --"
(dns-sd -B _appSvcPrePair._tcp local. &) 2>/dev/null
sleep 2
pkill -f 'dns-sd -B _appSvcPrePair' 2>/dev/null
echo

echo "-- Bonjour zone _appSvcPrePair._tcp (2s) --"
(dns-sd -Z _appSvcPrePair._tcp local. &) 2>/dev/null
sleep 2
pkill -f 'dns-sd -Z _appSvcPrePair' 2>/dev/null
echo

echo "-- rapportd unified log (last 24h, prepair-related) --"
log show --predicate 'process == "rapportd"' --last 24h --style compact 2>/dev/null \
  | grep -iE 'prepair|appSvcPrePair|DistributedActor|resolveBonjour|pakeConfiguration' \
  | tail -40

echo
echo "=== summary ==="
if lsof -p "$PID" 2>/dev/null | grep -q 'LISTEN' | head -1; then
  :
fi
LISTEN_COUNT=$(lsof -p "$PID" 2>/dev/null | grep -c 'LISTEN')
echo "rapportd LISTEN sockets       : $LISTEN_COUNT"
echo "(expected 2 for CompanionLink 49152 IPv4+IPv6 only; 3+ suggests"
echo " prePairing listener is also active)"
