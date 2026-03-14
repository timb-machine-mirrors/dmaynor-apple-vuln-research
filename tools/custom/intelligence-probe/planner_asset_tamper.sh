#!/bin/bash
# planner_asset_tamper.sh — Test planner override preference manipulation
# Part of Apple Intelligence vulnerability research
# Date: 2026-03-14

set -euo pipefail

DOMAIN="com.apple.intelligenceflow"
SIDELOAD_DIR="$HOME/Library/IntelligenceFlow"
ASSET_BASE="/System/Library/AssetsV2/com_apple_MobileAsset_UAF_IF_PlannerOverrides/purpose_auto"

usage() {
    echo "Usage: $0 {set|get|reset|dump-catalog|dump-assets|check-daemon}"
    echo ""
    echo "Commands:"
    echo "  set          — Write attacker-controlled planner preferences"
    echo "  get          — Read current planner preferences"
    echo "  reset        — Delete all planner override preferences"
    echo "  dump-catalog — Export catalog.db contents"
    echo "  dump-assets  — List all planner override asset bundles"
    echo "  check-daemon — Check intelligenceflowd status and loaded assets"
    exit 1
}

cmd_set() {
    echo "[*] Writing planner override preferences to $DOMAIN..."
    defaults write "$DOMAIN" agenticPlannerEnabled -bool true
    defaults write "$DOMAIN" plannerMaxSteps -int 100
    defaults write "$DOMAIN" plannerType -string "agentic"
    defaults write "$DOMAIN" sideloadModelPath -string "$SIDELOAD_DIR/models/"
    defaults write "$DOMAIN" plannerModelOverride -string "tampered-model-v1"
    defaults write "$DOMAIN" IFPlannerOverrides -dict-add allowListPath "$SIDELOAD_DIR/overrides/allowList.trie"

    mkdir -p "$SIDELOAD_DIR/models" "$SIDELOAD_DIR/overrides"

    echo "[+] Preferences written:"
    defaults read "$DOMAIN"
    echo ""
    echo "[*] Sideload directories created at $SIDELOAD_DIR"
    echo "[!] Restart intelligenceflowd to test: launchctl kickstart -k gui/$(id -u)/com.apple.intelligenceflowd"
}

cmd_get() {
    echo "[*] Current planner preferences:"
    defaults read "$DOMAIN" 2>/dev/null || echo "(no preferences set)"
}

cmd_reset() {
    echo "[*] Removing all planner override preferences..."
    defaults delete "$DOMAIN" agenticPlannerEnabled 2>/dev/null || true
    defaults delete "$DOMAIN" plannerMaxSteps 2>/dev/null || true
    defaults delete "$DOMAIN" plannerType 2>/dev/null || true
    defaults delete "$DOMAIN" sideloadModelPath 2>/dev/null || true
    defaults delete "$DOMAIN" plannerModelOverride 2>/dev/null || true
    defaults delete "$DOMAIN" IFPlannerOverrides 2>/dev/null || true
    echo "[+] Preferences cleared."
    echo "[*] Current state:"
    defaults read "$DOMAIN" 2>/dev/null || echo "(empty)"
}

cmd_dump_catalog() {
    CATALOG="$ASSET_BASE/41f318489a615d28b8775b7fe68eb487e2a7f12f.asset/AssetData/catalog/catalog.db"
    if [ ! -f "$CATALOG" ]; then
        echo "[-] catalog.db not found at $CATALOG"
        exit 1
    fi
    echo "[*] Catalog.db schema:"
    sqlite3 "$CATALOG" ".schema"
    echo ""
    echo "[*] Row count: $(sqlite3 "$CATALOG" "SELECT COUNT(*) FROM responses;")"
    echo ""
    echo "[*] Bundle distribution:"
    sqlite3 "$CATALOG" "SELECT bundleID, COUNT(*) as cnt FROM responses GROUP BY bundleID ORDER BY cnt DESC;"
    echo ""
    echo "[*] Response type distribution:"
    sqlite3 "$CATALOG" "SELECT responseType, COUNT(*) as cnt FROM responses GROUP BY responseType ORDER BY cnt DESC;"
}

cmd_dump_assets() {
    echo "[*] Planner override asset bundles:"
    echo ""
    for asset_dir in "$ASSET_BASE"/*.asset; do
        [ -d "$asset_dir" ] || continue
        hash=$(basename "$asset_dir" .asset)
        info="$asset_dir/Info.plist"
        if [ -f "$info" ]; then
            specifier=$(plutil -extract MobileAssetProperties.AssetSpecifier raw "$info" 2>/dev/null || echo "n/a")
            version=$(plutil -extract CFBundleShortVersionString raw "$info" 2>/dev/null || echo "n/a")
            echo "  $hash"
            echo "    Specifier: $specifier"
            echo "    Version:   $version"
            echo "    Files:"
            find "$asset_dir/AssetData" -type f 2>/dev/null | head -5 | sed 's/^/      /'
            fcount=$(find "$asset_dir/AssetData" -type f 2>/dev/null | wc -l | tr -d ' ')
            echo "      ... ($fcount files total)"
        fi
        echo ""
    done

    echo "[*] Manifest decryption keys:"
    manifest="$ASSET_BASE/com_apple_MobileAsset_UAF_IF_PlannerOverrides.xml"
    if [ -f "$manifest" ]; then
        plutil -p "$manifest" | grep -A1 "ArchiveDecryptionKey"
    fi
}

cmd_check_daemon() {
    echo "[*] intelligenceflowd status:"
    launchctl list com.apple.intelligenceflowd 2>/dev/null || echo "  (not registered)"
    echo ""
    echo "[*] Process info:"
    ps aux | grep intelligenceflowd | grep -v grep || echo "  (not running)"
    echo ""
    echo "[*] Mach services:"
    echo "  com.apple.intelligenceflow.internal"
    echo "  com.apple.intelligenceflow.orchestrator"
    echo "  com.apple.intelligenceflow.querydecoration"
    echo "  com.apple.intelligenceflow.snippet-streaming"
    echo "  com.apple.intelligenceflow.toolbox"
    echo "  com.apple.intelligenceflow.transcript-entity-querying"
    echo ""
    echo "[*] Notification triggers:"
    echo "  com.apple.siri.uaf.tool_retrieval.denylist"
    echo "  com.apple.siri.uaf.tool_retrieval.embeddingModel"
    echo "  TKToolkitDatabaseChangedNotification"
}

case "${1:-}" in
    set)         cmd_set ;;
    get)         cmd_get ;;
    reset)       cmd_reset ;;
    dump-catalog) cmd_dump_catalog ;;
    dump-assets) cmd_dump_assets ;;
    check-daemon) cmd_check_daemon ;;
    *)           usage ;;
esac
