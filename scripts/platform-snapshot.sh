#!/bin/bash
#
# platform-snapshot.sh — Zero-dependency platform security snapshot
#
# Captures hardware security features, DART config, kext inventory,
# security policy, and kernel state for cross-platform comparison.
#
# Requirements: stock macOS, no Xcode/Homebrew/Python needed.
# Output: plain text key-value file, diffable with diff(1).
#
# Usage: ./platform-snapshot.sh [output_dir]
#   Default output: ./snapshot-<hostname>-<date>/
#

set -uo pipefail

HOSTNAME_STR="$(hostname -s 2>/dev/null || echo unknown)"
DATE_STR="$(date -u +%Y%m%dT%H%M%SZ)"
OUT_DIR="${1:-./snapshot-${HOSTNAME_STR}-${DATE_STR}}"

mkdir -p "$OUT_DIR"

SUMMARY="$OUT_DIR/summary.txt"
> "$SUMMARY"

log() { echo "[$(date -u +%H:%M:%S)] $*"; }
section() { echo "" >> "$SUMMARY"; echo "=== $1 ===" >> "$SUMMARY"; }
kv() { echo "$1 = $2" >> "$SUMMARY"; }

log "Platform snapshot starting: $OUT_DIR"

# ── Identity ──────────────────────────────────────────────────────

section "IDENTITY"
kv "hostname" "$HOSTNAME_STR"
kv "timestamp" "$DATE_STR"
kv "uname" "$(uname -a 2>/dev/null)"

if command -v sw_vers >/dev/null 2>&1; then
    kv "product_name" "$(sw_vers -productName 2>/dev/null)"
    kv "product_version" "$(sw_vers -productVersion 2>/dev/null)"
    kv "build_version" "$(sw_vers -buildVersion 2>/dev/null)"
fi

# ── Security Policy ──────────────────────────────────────────────

section "SECURITY_POLICY"

if command -v csrutil >/dev/null 2>&1; then
    kv "csrutil_status" "$(csrutil status 2>/dev/null | head -1)"
fi

if command -v bputil >/dev/null 2>&1; then
    bputil -d > "$OUT_DIR/bputil.txt" 2>&1 || true
    # Extract key fields
    while IFS= read -r line; do
        case "$line" in
            *"Security Mode"*) kv "security_mode" "$(echo "$line" | sed 's/.*: *//')" ;;
            *"SIP Status"*) kv "sip_status" "$(echo "$line" | sed 's/.*: *//')" ;;
            *"Kernel CTRR"*) kv "kernel_ctrr" "$(echo "$line" | sed 's/.*: *//')" ;;
            *"3rd Party Kexts"*) kv "third_party_kexts" "$(echo "$line" | sed 's/.*: *//')" ;;
            *"Boot Args Filtering"*) kv "boot_args_filtering" "$(echo "$line" | sed 's/.*: *//')" ;;
            *"Chip ID"*) kv "chip_id" "$(echo "$line" | sed 's/.*: *//')" ;;
            *"Board ID"*) kv "board_id" "$(echo "$line" | sed 's/.*: *//')" ;;
        esac
    done < "$OUT_DIR/bputil.txt"
fi

# ── ARM Hardware Security Features ───────────────────────────────

section "ARM_FEATURES"

# These are silicon-level — not affected by SIP
arm_features=(
    hw.optional.arm.FEAT_MTE
    hw.optional.arm.FEAT_MTE2
    hw.optional.arm.FEAT_MTE3
    hw.optional.arm.FEAT_MTE4
    hw.optional.arm.FEAT_MTE_NO_ADDRESS_TAGS
    hw.optional.arm.FEAT_SSBS
    hw.optional.arm.FEAT_SSBS2
    hw.optional.arm.FEAT_SPECRES
    hw.optional.arm.FEAT_SPECRES2
    hw.optional.arm.FEAT_ECBHB
    hw.optional.arm.FEAT_CSV2
    hw.optional.arm.FEAT_CSV3
    hw.optional.arm.FEAT_BTI
    hw.optional.arm.FEAT_PAuth
    hw.optional.arm.FEAT_PAuth2
    hw.optional.arm.FEAT_FPAC
    hw.optional.arm.FEAT_FPACCOMBINE
    hw.optional.arm.FEAT_DIT
    hw.optional.arm.FEAT_LSE
    hw.optional.arm.FEAT_LSE2
    hw.optional.arm.FEAT_SME
    hw.optional.arm.FEAT_SME2
    hw.optional.arm.FEAT_RNG
    hw.optional.arm.FEAT_SHA256
    hw.optional.arm.FEAT_SHA512
    hw.optional.arm.FEAT_AES
)

for feat in "${arm_features[@]}"; do
    val=$(sysctl -n "$feat" 2>/dev/null)
    if [ -n "$val" ]; then
        kv "$feat" "$val"
    else
        kv "$feat" "ABSENT"
    fi
done

# ── CPU Topology ─────────────────────────────────────────────────

section "CPU_TOPOLOGY"
kv "hw.ncpu" "$(sysctl -n hw.ncpu 2>/dev/null)"
kv "hw.physicalcpu" "$(sysctl -n hw.physicalcpu 2>/dev/null)"
kv "hw.perflevel0.physicalcpu" "$(sysctl -n hw.perflevel0.physicalcpu 2>/dev/null)"
kv "hw.perflevel1.physicalcpu" "$(sysctl -n hw.perflevel1.physicalcpu 2>/dev/null)"
kv "hw.memsize" "$(sysctl -n hw.memsize 2>/dev/null)"
kv "hw.cachelinesize" "$(sysctl -n hw.cachelinesize 2>/dev/null)"
kv "machdep.cpu.brand_string" "$(sysctl -n machdep.cpu.brand_string 2>/dev/null)"

# ── Kernel Security Sysctls ──────────────────────────────────────

section "KERNEL_SECURITY"

security_sysctls=(
    security.mac.sandbox.audio_active
    security.mac.amfi.hsp_enable
    security.mac.amfi.trust_cache_count
    security.codesigning.security_boot_mode_complete
    kern.hv_vmm_present
    kern.secure_kernel
    kern.development
    kern.willshutdown
    debug.toggle_address_reuse
    vfs.nspace.prevent_materialization
    vm.panic_ws_crash
    kern.exclaves_boot_stage
    kern.usrstack64
)

for sc in "${security_sysctls[@]}"; do
    val=$(sysctl -n "$sc" 2>/dev/null)
    if [ -n "$val" ]; then
        kv "$sc" "$val"
    else
        kv "$sc" "ABSENT"
    fi
done

# Writable test for known candidates (safe: write current value back)
section "SYSCTL_WRITABLE"
writable_candidates=(
    security.mac.sandbox.audio_active
    debug.toggle_address_reuse
    vfs.nspace.prevent_materialization
    vm.panic_ws_crash
)

for sc in "${writable_candidates[@]}"; do
    current=$(sysctl -n "$sc" 2>/dev/null)
    if [ -z "$current" ]; then
        kv "${sc}.writable" "ABSENT"
        continue
    fi
    # Try to write current value back — tests writability without changing state
    if sysctl -w "$sc=$current" >/dev/null 2>&1; then
        kv "${sc}.writable" "YES"
    else
        kv "${sc}.writable" "NO"
    fi
done

# ── DART Configuration ───────────────────────────────────────────

section "DART_CONFIG"

# Count DARTs
dart_count=$(ioreg -l 2>/dev/null | grep -c '"dart-options"' || echo 0)
kv "dart_count" "$dart_count"

# Extract DART details to raw file, parse key fields
ioreg -l 2>/dev/null | grep -B5 -A20 '"compatible" = <"dart,' > "$OUT_DIR/dart-ioreg-raw.txt" 2>/dev/null || true

# Per-DART: name, compatible string, bypass SIDs, DAPF presence
ioreg -rl -k "dart-options" 2>/dev/null > "$OUT_DIR/dart-full.txt" 2>/dev/null || true

# Extract DART names and bypass info
dart_idx=0
while IFS= read -r name; do
    name_clean=$(echo "$name" | tr -d ' "' | sed 's/.*=//')
    kv "dart.${dart_idx}.name" "$name_clean"
    dart_idx=$((dart_idx + 1))
done < <(ioreg -l 2>/dev/null | grep '"IORegistryEntryName"' | grep -i dart || true)

# Count bypass SIDs from ioreg
bypass_count=$(ioreg -l 2>/dev/null | grep -c "bypass" || echo 0)
kv "dart_bypass_references" "$bypass_count"

# DAPF presence
dapf_count=$(ioreg -l 2>/dev/null | grep -ci "dapf" || echo 0)
kv "dart_dapf_references" "$dapf_count"

# ── SPTM / TXM ──────────────────────────────────────────────────

section "SPTM_TXM"

# Hash the SPTM and TXM binaries if accessible
for component in SPTM TXM; do
    path=$(find /System/Volumes/Preboot -name "${component}" -type f 2>/dev/null | head -1)
    if [ -n "$path" ]; then
        hash=$(shasum -a 256 "$path" 2>/dev/null | awk '{print $1}')
        kv "${component}.path" "$path"
        kv "${component}.sha256" "$hash"
        kv "${component}.size" "$(stat -f%z "$path" 2>/dev/null || echo unknown)"
    else
        kv "${component}.path" "NOT_FOUND"
    fi
done

# Check for stability_hacks string
for f in $(find /System/Volumes/Preboot -name "SPTM" -type f 2>/dev/null); do
    if strings "$f" 2>/dev/null | grep -q "stability_hacks"; then
        kv "sptm_stability_hacks" "PRESENT"
    else
        kv "sptm_stability_hacks" "ABSENT"
    fi
done

# ── Kext Inventory ───────────────────────────────────────────────

section "KEXT_SUMMARY"

kmutil showloaded 2>/dev/null > "$OUT_DIR/kmutil-showloaded.txt" || true
kext_count=$(grep -c "com\." "$OUT_DIR/kmutil-showloaded.txt" 2>/dev/null || echo 0)
kv "loaded_kext_count" "$kext_count"

# Chip-specific kexts (look for t8140/t8142/t8103 etc in kext names)
for chip in t8140 t8142 t8110 t8103 t8132; do
    count=$(grep -ci "$chip" "$OUT_DIR/kmutil-showloaded.txt" 2>/dev/null || echo 0)
    kv "kexts_referencing_${chip}" "$count"
done

# Key security kexts with versions
security_kexts=(
    com.apple.driver.AppleMobileFileIntegrity
    com.apple.security.sandbox
    com.apple.security.AppleImage4
    com.apple.kext.CoreTrust
    com.apple.kec.corecrypto
    com.apple.driver.AppleSEPManager
    com.apple.driver.AppleCredentialManager
    com.apple.AppleSystemPolicy
    com.apple.security.quarantine
)

for kext in "${security_kexts[@]}"; do
    ver=$(grep "$kext" "$OUT_DIR/kmutil-showloaded.txt" 2>/dev/null | awk '{print $NF}' | head -1)
    kv "kext.${kext}" "${ver:-NOT_LOADED}"
done

# ── IOKit UserClient Quick Audit ─────────────────────────────────

section "IOKIT_SERVICES"

# Count total IOKit services
svc_count=$(ioreg -l 2>/dev/null | grep -c '"IOClass"' || echo 0)
kv "iokit_service_count" "$svc_count"

# Key services: do they exist?
key_services=(
    AppleJPEGDriver
    AppleKeyStore
    IOAESAccelerator
    AppleMobileFileIntegrity
    AppleSEPManager
    IOSurfaceRoot
    AppleANELoadBalancer
    AppleH16ANEInterface
)

for svc in "${key_services[@]}"; do
    present=$(ioreg -l 2>/dev/null | grep -c "\"$svc\"" || echo 0)
    kv "iokit.${svc}" "$present"
done

# WiFi/BT chipset identification
section "WIRELESS"
wifi_driver=$(ioreg -l 2>/dev/null | grep -o '"IOClass" = "[^"]*[Ww]i[Ff]i[^"]*"' | head -1 | sed 's/.*= "//;s/"//')
kv "wifi_driver_class" "${wifi_driver:-UNKNOWN}"

bt_driver=$(ioreg -l 2>/dev/null | grep -o '"IOClass" = "[^"]*[Bb]luetooth[^"]*"' | head -1 | sed 's/.*= "//;s/"//')
kv "bt_driver_class" "${bt_driver:-UNKNOWN}"

# MediaTek vs Broadcom vs Centauri
if ioreg -l 2>/dev/null | grep -qi "sunrise\|mediatek\|mt7932"; then
    kv "wifi_bt_vendor" "MediaTek_MT7932"
elif ioreg -l 2>/dev/null | grep -qi "centauri"; then
    kv "wifi_bt_vendor" "Apple_Centauri"
elif ioreg -l 2>/dev/null | grep -qi "broadcom\|bcm"; then
    kv "wifi_bt_vendor" "Broadcom"
else
    kv "wifi_bt_vendor" "UNKNOWN"
fi

# ── Exclave State ────────────────────────────────────────────────

section "EXCLAVE"
kv "exclaves_boot_stage" "$(sysctl -n kern.exclaves_boot_stage 2>/dev/null || echo ABSENT)"

exclave_kext_count=$(grep -ci "exclave\|exclavekit" "$OUT_DIR/kmutil-showloaded.txt" 2>/dev/null || echo 0)
kv "exclave_kexts_loaded" "$exclave_kext_count"

# ── USB / Thunderbolt ────────────────────────────────────────────

section "CONNECTIVITY"

if ioreg -l 2>/dev/null | grep -qi "thunderbolt"; then
    kv "thunderbolt" "PRESENT"
    tb_ver=$(ioreg -l 2>/dev/null | grep -o '"USB4 Version[^"]*"' | head -1 || echo "unknown")
    kv "thunderbolt_version" "$tb_ver"
else
    kv "thunderbolt" "ABSENT"
fi

usb_controller=$(ioreg -l 2>/dev/null | grep -o '"IOClass" = "[^"]*USBXHCI[^"]*"' | head -1 | sed 's/.*= "//;s/"//')
kv "usb_controller" "${usb_controller:-UNKNOWN}"

# ── Full Dumps (raw files for deeper analysis) ───────────────────

log "Capturing raw dumps..."

sysctl -a > "$OUT_DIR/sysctl-all.txt" 2>&1 || true
sysctl hw.optional > "$OUT_DIR/sysctl-hw-optional.txt" 2>&1 || true
ioreg -l > "$OUT_DIR/ioreg-full.txt" 2>&1 || true
mount > "$OUT_DIR/mount.txt" 2>&1 || true
diskutil list > "$OUT_DIR/diskutil-list.txt" 2>&1 || true

if command -v system_profiler >/dev/null 2>&1; then
    system_profiler SPHardwareDataType > "$OUT_DIR/hw-profile.txt" 2>&1 || true
fi

# ── Summary ──────────────────────────────────────────────────────

log "Snapshot complete: $OUT_DIR"
log "Summary: $SUMMARY"
log "Raw dumps: $(ls "$OUT_DIR"/*.txt | wc -l | tr -d ' ') files"

echo ""
echo "=== KEY FINDINGS ==="

# Highlight critical features for quick eyeball comparison
echo ""
echo "MTE:        $(sysctl -n hw.optional.arm.FEAT_MTE 2>/dev/null || echo ABSENT)"
echo "MTE4:       $(sysctl -n hw.optional.arm.FEAT_MTE4 2>/dev/null || echo ABSENT)"
echo "SSBS:       $(sysctl -n hw.optional.arm.FEAT_SSBS 2>/dev/null || echo ABSENT)"
echo "SPECRES:    $(sysctl -n hw.optional.arm.FEAT_SPECRES 2>/dev/null || echo ABSENT)"
echo "ECBHB:      $(sysctl -n hw.optional.arm.FEAT_ECBHB 2>/dev/null || echo ABSENT)"
echo "FPAC:       $(sysctl -n hw.optional.arm.FEAT_FPAC 2>/dev/null || echo ABSENT)"
echo "Chip:       $(sysctl -n machdep.cpu.brand_string 2>/dev/null || echo unknown)"
echo "WiFi/BT:    $(ioreg -l 2>/dev/null | grep -qi sunrise && echo MediaTek || echo Other)"
echo "Thunderbolt:$(ioreg -l 2>/dev/null | grep -qi thunderbolt && echo YES || echo NO)"
echo "SIP:        $(csrutil status 2>/dev/null | head -1)"
echo ""
