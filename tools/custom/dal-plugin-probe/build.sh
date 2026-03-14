#!/bin/bash
# Build and install the DAL plugin probe
# Phase 22.1 — Legacy DAL Camera Plugin Injection Test
set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PLUGIN_NAME="ResearchProbeDAL"
BUNDLE_DIR="${SCRIPT_DIR}/${PLUGIN_NAME}.plugin"
INSTALL_DIR="${HOME}/Library/CoreMediaIO/Plug-Ins/DAL"

echo "[*] Building ${PLUGIN_NAME}..."

# Clean
rm -rf "${BUNDLE_DIR}"
mkdir -p "${BUNDLE_DIR}/Contents/MacOS"

# Compile
clang -dynamiclib -o "${BUNDLE_DIR}/Contents/MacOS/${PLUGIN_NAME}" \
    "${SCRIPT_DIR}/dal_plugin_stub.m" \
    -framework CoreFoundation \
    -framework CoreMediaIO \
    -framework CoreMedia \
    -arch arm64 \
    -mmacosx-version-min=15.0 \
    -Wno-deprecated-declarations

# Copy Info.plist
cp "${SCRIPT_DIR}/Info.plist" "${BUNDLE_DIR}/Contents/"

echo "[+] Built: ${BUNDLE_DIR}"
echo ""
echo "[*] Installing to ${INSTALL_DIR}..."

# Create install directory
mkdir -p "${INSTALL_DIR}"

# Copy plugin bundle
cp -R "${BUNDLE_DIR}" "${INSTALL_DIR}/"

echo "[+] Installed: ${INSTALL_DIR}/${PLUGIN_NAME}.plugin"
echo ""
echo "[*] Clear probe marker..."
rm -f /tmp/.dal_plugin_probe_result
echo ""
echo "[*] Now run a camera-using app or AVCaptureDevice enumeration to test if plugin loads."
echo "    Check: cat /tmp/.dal_plugin_probe_result"
echo "    Check: log stream --predicate 'eventMessage contains \"DAL_PROBE\"' --level warning"
