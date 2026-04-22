#!/bin/bash
#
# cli-binary-mapper.sh — Enumerate CLI binaries and capture metadata
#
# For each binary in /usr/bin, /usr/sbin, /usr/libexec, /bin, /sbin:
#   - entitlements, suid/sgid bits, file size
#   - --help output (what does it accept?)
#   - linked frameworks (what subsystems does it touch?)
#   - flag interesting ones for deeper analysis
#
# Usage: sudo ./scripts/cli-binary-mapper.sh [max_per_dir]
#   Default: 0 = all binaries
#
# Output: artifacts/cli-binary-map/

set -uo pipefail

REPO="/Users/dmaynor/code/apple-vuln-research"
OUT="$REPO/artifacts/cli-binary-map"
MAX="${1:-0}"
TS=$(date +%Y%m%d-%H%M)

mkdir -p "$OUT"

LOG="$OUT/mapper-${TS}.log"
SUMMARY="$OUT/summary-${TS}.txt"
INTERESTING="$OUT/interesting-${TS}.txt"
SUID="$OUT/suid-sgid-${TS}.txt"
ENTITLED="$OUT/entitled-${TS}.txt"
PARSERS="$OUT/file-parsers-${TS}.txt"
NETWORK="$OUT/network-capable-${TS}.txt"

echo "=== CLI Binary Mapper ===" | tee "$LOG"
echo "Output: $OUT" | tee -a "$LOG"
echo "" | tee -a "$LOG"

echo "Binary | Size | SUID | Entitlements | Frameworks | Flags" > "$SUMMARY"
echo "--- | --- | --- | --- | --- | ---" >> "$SUMMARY"

total=0
interesting=0

for dir in /usr/bin /usr/sbin /bin /sbin /usr/libexec; do
    [ -d "$dir" ] || continue
    echo "[$(date +%H:%M:%S)] Scanning $dir..." | tee -a "$LOG"

    count=0
    for bin in "$dir"/*; do
        [ -f "$bin" ] || continue
        [ -x "$bin" ] || continue

        # Skip directories and non-Mach-O
        file_type=$(file -b "$bin" 2>/dev/null | head -1)
        echo "$file_type" | grep -qiE "Mach-O|script|text" || continue

        count=$((count + 1))
        total=$((total + 1))
        [ "$MAX" -gt 0 ] && [ "$count" -gt "$MAX" ] && break

        name=$(basename "$bin")
        size=$(stat -f%z "$bin" 2>/dev/null || echo 0)
        perms=$(stat -f%p "$bin" 2>/dev/null || echo 0)

        # Check SUID/SGID
        suid=""
        ls -la "$bin" 2>/dev/null | grep -q "^-..s" && suid="SUID"
        ls -la "$bin" 2>/dev/null | grep -q "^-....s" && { [ -n "$suid" ] && suid="$suid+SGID" || suid="SGID"; }

        # Check entitlements (quick)
        ent_count=0
        ent_summary=""
        ent_raw=$(codesign -d --entitlements - "$bin" 2>/dev/null)
        if [ -n "$ent_raw" ]; then
            ent_count=$(echo "$ent_raw" | grep -c "<key>" 2>/dev/null || echo 0)
            # Flag dangerous entitlements
            for danger in "root" "allow-jit" "clear-library-validation" "mach-priv" "task-for-pid" "nvram" "disk-device" "storage.cvms" "tcc.manager" "extract-password" "rootless"; do
                if echo "$ent_raw" | grep -qi "$danger"; then
                    ent_summary="${ent_summary}${danger},"
                fi
            done
            ent_summary=$(echo "$ent_summary" | sed 's/,$//')
        fi

        # Check linked frameworks (quick — just count and flag interesting ones)
        fw_count=0
        fw_flags=""
        fw_raw=$(otool -L "$bin" 2>/dev/null | tail -n +2)
        if [ -n "$fw_raw" ]; then
            fw_count=$(echo "$fw_raw" | wc -l | tr -d ' ')
            # Flag security-relevant frameworks
            for fwname in "Security" "IOKit" "OpenDirectory" "DiskArbitration" "CoreBluetooth" "Network" "SystemConfiguration" "LocalAuthentication" "CryptoTokenKit"; do
                if echo "$fw_raw" | grep -qi "$fwname"; then
                    fw_flags="${fw_flags}${fwname},"
                fi
            done
            fw_flags=$(echo "$fw_flags" | sed 's/,$//')
        fi

        # Capture --help output (timeout 2s, won't block)
        help_out=$(timeout 2 "$bin" --help 2>&1 | head -30 || true)
        # Also try -h if --help failed
        [ -z "$help_out" ] && help_out=$(timeout 2 "$bin" -h 2>&1 | head -30 || true)

        # Detect file parser patterns from help text
        parser_flags=""
        if echo "$help_out" | grep -qiE "file|input|read|parse|load|import|decode|open|format"; then
            parser_flags="file-input"
        fi
        if echo "$help_out" | grep -qiE "host|port|connect|listen|socket|url|http|tcp|udp|ssh|ftp"; then
            parser_flags="${parser_flags:+$parser_flags,}network"
        fi

        # Build flags
        flags=""
        [ -n "$suid" ] && flags="${flags}${suid},"
        [ "$ent_count" -gt 0 ] && flags="${flags}ent:${ent_count},"
        [ -n "$ent_summary" ] && flags="${flags}DANGER:${ent_summary},"
        [ -n "$fw_flags" ] && flags="${flags}fw:${fw_flags},"
        [ -n "$parser_flags" ] && flags="${flags}${parser_flags},"
        [ "$size" -gt 1048576 ] && flags="${flags}large,"
        flags=$(echo "$flags" | sed 's/,$//')

        # Summary line
        echo "$bin | $size | ${suid:-none} | ${ent_count} | ${fw_count} | ${flags:-none}" >> "$SUMMARY"

        # Save to category files
        [ -n "$suid" ] && echo "$bin ($suid) size=$size" >> "$SUID"
        [ -n "$ent_summary" ] && echo "$bin ent=$ent_count [$ent_summary]" >> "$ENTITLED"
        [ -n "$parser_flags" ] && echo "$bin [$parser_flags] $(echo "$help_out" | head -1)" >> "$PARSERS"
        echo "$help_out" | grep -qiE "host|port|connect|listen|url|http" && echo "$bin $(echo "$help_out" | grep -iE 'host|port|connect|listen|url|http' | head -1)" >> "$NETWORK"

        # Is this interesting?
        if [ -n "$suid" ] || [ -n "$ent_summary" ] || [ -n "$fw_flags" ] || [ "$size" -gt 5242880 ]; then
            echo "$bin | suid=$suid | ent=$ent_count [$ent_summary] | fw=[$fw_flags] | size=$size | parse=[$parser_flags]" >> "$INTERESTING"
            interesting=$((interesting + 1))
        fi

        # Save detailed metadata for interesting binaries
        if [ -n "$suid" ] || [ -n "$ent_summary" ] || [ -n "$fw_flags" ] || [ "$size" -gt 5242880 ]; then
            mkdir -p "$OUT/help" "$OUT/metadata"

            # Help output
            echo "$help_out" > "$OUT/help/${name}-help.txt" 2>/dev/null

            # Full linked libraries
            echo "=== Linked Libraries ===" > "$OUT/metadata/${name}-meta.txt"
            otool -L "$bin" 2>/dev/null >> "$OUT/metadata/${name}-meta.txt"
            echo "" >> "$OUT/metadata/${name}-meta.txt"

            # Readable strings — filter out hex blobs and keep meaningful text
            echo "=== Readable Strings (filtered) ===" >> "$OUT/metadata/${name}-meta.txt"
            strings "$bin" 2>/dev/null | \
                grep -vE '^[0-9a-fA-F]{8,}$' | \
                grep -vE '^\s*$' | \
                grep -E '[a-zA-Z]{3,}' | \
                grep -vE '^[_A-Z][_A-Z0-9]{20,}$' | \
                head -200 >> "$OUT/metadata/${name}-meta.txt"

            echo "" >> "$OUT/metadata/${name}-meta.txt"

            # Full entitlements
            echo "=== Entitlements ===" >> "$OUT/metadata/${name}-meta.txt"
            codesign -d --entitlements - "$bin" 2>&1 >> "$OUT/metadata/${name}-meta.txt"
        fi

    done
    echo "  Scanned $count binaries in $dir" | tee -a "$LOG"
done

echo "" | tee -a "$LOG"
echo "=== COMPLETE ===" | tee -a "$LOG"
echo "Total binaries: $total" | tee -a "$LOG"
echo "Interesting: $interesting" | tee -a "$LOG"
echo "SUID/SGID: $(wc -l < "$SUID" 2>/dev/null || echo 0)" | tee -a "$LOG"
echo "Entitled (dangerous): $(wc -l < "$ENTITLED" 2>/dev/null || echo 0)" | tee -a "$LOG"
echo "File parsers: $(wc -l < "$PARSERS" 2>/dev/null || echo 0)" | tee -a "$LOG"
echo "Network-capable: $(wc -l < "$NETWORK" 2>/dev/null || echo 0)" | tee -a "$LOG"
echo "" | tee -a "$LOG"
echo "Files:" | tee -a "$LOG"
echo "  Summary:     $SUMMARY" | tee -a "$LOG"
echo "  Interesting: $INTERESTING" | tee -a "$LOG"
echo "  SUID/SGID:   $SUID" | tee -a "$LOG"
echo "  Entitled:    $ENTITLED" | tee -a "$LOG"
echo "  Parsers:     $PARSERS" | tee -a "$LOG"
echo "  Network:     $NETWORK" | tee -a "$LOG"
