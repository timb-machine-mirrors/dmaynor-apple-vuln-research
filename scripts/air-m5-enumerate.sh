#!/bin/bash
# Air M5 Enumeration Script
# Run on the MacBook Air M5 to collect cross-platform comparison data
# Usage: ./scripts/air-m5-enumerate.sh
# Or let Claude Code run it: claude -p "Run ./scripts/air-m5-enumerate.sh then commit results"

set -e

OUTDIR="$(cd "$(dirname "$0")/.." && pwd)/artifacts/air-m5-baseline"
mkdir -p "$OUTDIR"

echo "=== MacBook Air M5 Enumeration ==="
echo "Output: $OUTDIR"
echo ""

# 1. Hardware/Software info
echo "[1/10] Hardware & software info..."
system_profiler SPHardwareDataType SPSoftwareDataType > "$OUTDIR/hw-info.txt" 2>&1

# 2. Kext inventory
echo "[2/10] Kernel extensions..."
kextstat > "$OUTDIR/kexts.txt" 2>&1 || true
find /System/Library/Extensions -name '*.kext' | sort > "$OUTDIR/kext-paths.txt" 2>&1

# 3. Full IORegistry
echo "[3/10] IORegistry (full)..."
ioreg -l > "$OUTDIR/ioreg-full.txt" 2>&1

# 4. UserClient access audit
echo "[4/10] UserClient access properties..."
ioreg -l | grep -B5 -A5 'allow-any-userclient-access' > "$OUTDIR/userclient-access.txt" 2>&1 || true

# 5. DEXT entitlements
echo "[5/10] DriverExtension entitlements..."
find /System/Library/DriverExtensions -name '*.dext' -exec sh -c 'echo "=== {} ===" && codesign -d --entitlements - "{}" 2>&1' \; > "$OUTDIR/dext-entitlements.txt" 2>&1 || true

# 6. Firmware inventory
echo "[6/10] Firmware inventory..."
find /usr/share/firmware/ -type f 2>/dev/null | sort > "$OUTDIR/firmware-inventory.txt" || true
find /System/Library/Firmware/ -type f 2>/dev/null | sort >> "$OUTDIR/firmware-inventory.txt" || true

# 7. IOUserService instances (key for BT comparison)
echo "[7/10] IOUserService instances..."
ioreg -c IOUserService -l > "$OUTDIR/iouser-services.txt" 2>&1 || true

# 8. Peripherals (BT, WiFi, NVMe)
echo "[8/10] Peripheral details..."
system_profiler SPBluetoothDataType SPWiFiDataType SPNVMeDataType > "$OUTDIR/peripherals.txt" 2>&1 || true

# 9. Bluetooth-specific
echo "[9/10] Bluetooth deep dive..."
ioreg -c IOBluetoothHCIController -l > "$OUTDIR/bt-controller.txt" 2>&1 || true
ioreg -l | grep -i -A10 'AppleSunriseBluetooth\|AppleBroadcom\|Bluetooth' > "$OUTDIR/bt-ioreg.txt" 2>&1 || true

# 10. IOKit class list
echo "[10/10] IOKit class summary..."
ioreg -l | grep '"IOClass"' | sort | uniq -c | sort -rn > "$OUTDIR/iokit-classes.txt" 2>&1 || true

# Summary
echo ""
echo "=== COLLECTION COMPLETE ==="
KEXT_COUNT=$(wc -l < "$OUTDIR/kext-paths.txt" | tr -d ' ')
IOREG_LINES=$(wc -l < "$OUTDIR/ioreg-full.txt" | tr -d ' ')
DEXT_COUNT=$(grep -c "^===" "$OUTDIR/dext-entitlements.txt" 2>/dev/null || echo 0)
FW_COUNT=$(wc -l < "$OUTDIR/firmware-inventory.txt" | tr -d ' ')

cat > "$OUTDIR/summary.txt" << EOF
MacBook Air M5 Enumeration Summary
===================================
Date: $(date)
Host: $(hostname)
Chip: $(sysctl -n machdep.cpu.brand_string 2>/dev/null || echo "unknown")
OS: $(sw_vers -productVersion)
Build: $(sw_vers -buildVersion)

Kexts: $KEXT_COUNT
IORegistry lines: $IOREG_LINES
DEXTs: $DEXT_COUNT
Firmware files: $FW_COUNT
EOF

cat "$OUTDIR/summary.txt"
echo ""
echo "Results in: $OUTDIR"
echo "Next: commit and push, then diff on the Neo"
