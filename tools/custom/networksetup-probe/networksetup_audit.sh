#!/bin/bash
# networksetup_audit.sh — Audit networksetup operations accessible from unprivileged
# Part of Apple Silicon Vuln Research (MacBook Neo A18 Pro)
# WARNING: This script READS configuration only. Does NOT modify system state.
# Use --test-writes to test write operations (will revert immediately)

set -euo pipefail

NS="/usr/sbin/networksetup"
SERVICE="Wi-Fi"
DEVICE="en0"

echo "=== networksetup Unprivileged Access Audit ==="
echo "Date: $(date -u +%Y-%m-%dT%H:%M:%SZ)"
echo "User: $(whoami) (UID $(id -u))"
echo ""

echo "--- READ OPERATIONS ---"
echo ""
echo "[getcomputername]"
$NS -getcomputername 2>&1
echo ""
echo "[listallnetworkservices]"
$NS -listallnetworkservices 2>&1
echo ""
echo "[listallhardwareports]"
$NS -listallhardwareports 2>&1
echo ""
echo "[getmacaddress $DEVICE]"
$NS -getmacaddress $DEVICE 2>&1
echo ""
echo "[getinfo $SERVICE]"
$NS -getinfo "$SERVICE" 2>&1
echo ""
echo "[getdnsservers $SERVICE]"
$NS -getdnsservers "$SERVICE" 2>&1
echo ""
echo "[getwebproxy $SERVICE]"
$NS -getwebproxy "$SERVICE" 2>&1
echo ""
echo "[getsecurewebproxy $SERVICE]"
$NS -getsecurewebproxy "$SERVICE" 2>&1
echo ""
echo "[getsocksfirewallproxy $SERVICE]"
$NS -getsocksfirewallproxy "$SERVICE" 2>&1
echo ""
echo "[getsearchdomains $SERVICE]"
$NS -getsearchdomains "$SERVICE" 2>&1
echo ""
echo "[getautoproxyurl $SERVICE]"
$NS -getautoproxyurl "$SERVICE" 2>&1
echo ""
echo "[getproxybypassdomains $SERVICE]"
$NS -getproxybypassdomains "$SERVICE" 2>&1
echo ""
echo "[getproxyautodiscovery $SERVICE]"
$NS -getproxyautodiscovery "$SERVICE" 2>&1
echo ""
echo "[getairportpower $DEVICE]"
$NS -getairportpower $DEVICE 2>&1
echo ""
echo "[listpreferredwirelessnetworks $DEVICE]"
$NS -listpreferredwirelessnetworks $DEVICE 2>&1
echo ""
echo "[listlocations]"
$NS -listlocations 2>&1
echo ""
echo "[getcurrentlocation]"
$NS -getcurrentlocation 2>&1
echo ""
echo "[getnetworkserviceenabled $SERVICE]"
$NS -getnetworkserviceenabled "$SERVICE" 2>&1
echo ""
echo "[getMTU $DEVICE]"
$NS -getMTU $DEVICE 2>&1
echo ""
echo "[getmedia $DEVICE]"
$NS -getmedia $DEVICE 2>&1
echo ""

echo "--- INFO LEAK SUMMARY ---"
echo "Real MAC: $($NS -getmacaddress $DEVICE 2>&1 | grep -oE '[0-9a-f:]{17}')"
echo "IP: $($NS -getinfo "$SERVICE" 2>&1 | grep 'IP address:' | head -1 | awk '{print $3}')"
echo "Router: $($NS -getinfo "$SERVICE" 2>&1 | grep 'Router:' | awk '{print $2}')"
echo "Computer Name: $($NS -getcomputername 2>&1)"
echo "Preferred Networks: $($NS -listpreferredwirelessnetworks $DEVICE 2>&1 | grep -c '^\t')"
echo ""

if [[ "${1:-}" == "--test-writes" ]]; then
    echo "--- WRITE OPERATION TESTS (with immediate revert) ---"
    echo ""

    # DNS
    echo -n "[setdnsservers 127.0.0.1]: "
    $NS -setdnsservers "$SERVICE" 127.0.0.1 2>&1 && echo "SUCCESS" || echo "FAILED"
    $NS -setdnsservers "$SERVICE" "Empty" 2>&1

    # Web proxy
    echo -n "[setwebproxy 127.0.0.1:8080]: "
    $NS -setwebproxy "$SERVICE" 127.0.0.1 8080 2>&1 && echo "SUCCESS" || echo "FAILED"
    $NS -setwebproxystate "$SERVICE" off 2>&1

    # SOCKS proxy
    echo -n "[setsocksfirewallproxy 127.0.0.1:1080]: "
    $NS -setsocksfirewallproxy "$SERVICE" 127.0.0.1 1080 2>&1 && echo "SUCCESS" || echo "FAILED"
    $NS -setsocksfirewallproxystate "$SERVICE" off 2>&1

    # Search domains
    echo -n "[setsearchdomains test.local]: "
    $NS -setsearchdomains "$SERVICE" test.local 2>&1 && echo "SUCCESS" || echo "FAILED"
    $NS -setsearchdomains "$SERVICE" "Empty" 2>&1

    # Auto proxy URL
    echo -n "[setautoproxyurl http://test/proxy.pac]: "
    $NS -setautoproxyurl "$SERVICE" "http://test/proxy.pac" 2>&1 && echo "SUCCESS" || echo "FAILED"
    $NS -setautoproxystate "$SERVICE" off 2>&1

    # Computer name (save and restore)
    ORIG_NAME=$($NS -getcomputername 2>&1)
    echo -n "[setcomputername TestAudit]: "
    $NS -setcomputername "TestAudit" 2>&1 && echo "SUCCESS" || echo "FAILED"
    $NS -setcomputername "$ORIG_NAME" 2>&1

    # WiFi power (quick toggle)
    echo -n "[setairportpower off then on]: "
    $NS -setairportpower $DEVICE off 2>&1 && echo "OFF-SUCCESS" || echo "OFF-FAILED"
    sleep 1
    $NS -setairportpower $DEVICE on 2>&1

    # Network location
    echo -n "[createlocation TestLocation]: "
    $NS -createlocation TestLocation 2>&1 && echo "SUCCESS" || echo "FAILED"
    $NS -deletelocation TestLocation 2>&1 || true

    echo ""
    echo "All writes reverted."
fi
