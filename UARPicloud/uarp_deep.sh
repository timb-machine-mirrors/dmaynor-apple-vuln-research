#!/usr/bin/env bash
# uarp_deep.sh — standaloneCommandListener + DASActivities + bver probe
# Run as: sudo bash uarp_deep.sh
# Output: ~/uarp_deep_<timestamp>.txt

set -euo pipefail

TIMESTAMP=$(date +%Y%m%d_%H%M%S)
OUTFILE="${HOME}/uarp_deep_${TIMESTAMP}.txt"
FTAB="/tmp/FTABHarvest/centauri-symlink-ftab.bin"
DB="/private/var/db/accessoryupdater/Library/Preferences/com.apple.uarp.database.plist"

log()     { echo "$*" | tee -a "${OUTFILE}"; }
section() {
    log ""
    log "════════════════════════════════════════════════════════════════"
    log "  $*"
    log "════════════════════════════════════════════════════════════════"
}

require_root() {
    [[ "${EUID}" -eq 0 ]] || { echo "[-] Requires sudo"; exit 1; }
}

require_root
log "uarp_deep.sh — $(date)"
log "Host: $(hostname)  macOS: $(sw_vers -productVersion) $(sw_vers -buildVersion)"
log "Output: ${OUTFILE}"

# ── 1. DASActivities decode ───────────────────────────────────────────────────

section "1. DASActivities — pre-populated binary plist decode"
python3 << 'PYEOF' | tee -a "${OUTFILE}"
import plistlib, json, sys

DB = "/private/var/db/accessoryupdater/Library/Preferences/com.apple.uarp.database.plist"

try:
    with open(DB, 'rb') as f:
        top = plistlib.load(f)
except Exception as e:
    print(f"[-] Could not open DB: {e}")
    sys.exit(0)

print(f"Top-level keys: {list(top.keys())}")

activities = top.get('DASActivities', {})
print(f"DASActivities entries: {len(activities)}")

for svc, blob in activities.items():
    print(f"\n{'─'*60}")
    print(f"Service: {svc}")
    print(f"Blob size: {len(blob)} bytes")
    raw = bytes(blob)
    print(f"Header hex: {raw[:16].hex()}")
    try:
        inner = plistlib.loads(raw)
        print(json.dumps(inner, default=str, indent=2))
    except Exception as e:
        print(f"Inner parse failed: {e}")
        # Try as raw plist text
        try:
            import subprocess
            import tempfile, os
            tmp = tempfile.NamedTemporaryFile(delete=False, suffix='.plist')
            tmp.write(raw)
            tmp.close()
            r = subprocess.run(
                ['plutil', '-convert', 'xml1', '-o', '-', tmp.name],
                capture_output=True, text=True
            )
            os.unlink(tmp.name)
            if r.returncode == 0:
                print(r.stdout)
            else:
                print(f"plutil failed: {r.stderr}")
                print(f"Raw bytes: {raw.hex()}")
        except Exception as e2:
            print(f"Fallback failed: {e2}")
            print(f"Raw bytes: {raw.hex()}")
PYEOF

# ── 2. bver — build version string ───────────────────────────────────────────

section "2. ftab bver component — build version"
python3 << 'PYEOF' | tee -a "${OUTFILE}"
import struct, sys

FTAB = "/tmp/FTABHarvest/centauri-symlink-ftab.bin"
try:
    with open(FTAB, 'rb') as f:
        data = f.read()
except Exception as e:
    print(f"[-] Could not open ftab: {e}")
    sys.exit(0)

# Parse table to find bver offset
offset = 0x30
bver_off = bver_sz = None
while offset + 16 <= len(data):
    tag = data[offset:offset+4]
    if all(b == 0 for b in tag):
        break
    comp_offset = struct.unpack_from('<I', data, offset+4)[0]
    comp_size   = struct.unpack_from('<I', data, offset+8)[0]
    try:
        tag_str = tag.decode('ascii')
    except Exception:
        tag_str = tag.hex()
    if tag_str == 'bver':
        bver_off, bver_sz = comp_offset, comp_size
    # Also grab ccaf and 2ftb
    if tag_str in ('ccaf', '2ftb', 'bver', '_osl'):
        chunk = data[comp_offset:comp_offset+min(comp_size,256)]
        print(f"\n── {tag_str} (offset=0x{comp_offset:X} size={comp_size}) ──")
        print(f"hex:    {chunk[:64].hex()}")
        try:
            s = chunk.decode('utf-8', errors='replace').strip('\x00')
            if any(c.isprintable() and not c.isspace() for c in s[:32]):
                print(f"string: {s[:128]!r}")
        except Exception:
            pass
    offset += 16
PYEOF

# ── 3. accessoryupdaterd service map ─────────────────────────────────────────

section "3. accessoryupdaterd — launchctl service detail"
launchctl print system/com.apple.accessoryupdaterd 2>&1 | tee -a "${OUTFILE}" || true

section "3b. uarpd service detail"
launchctl print system/com.apple.uarpd 2>&1 | tee -a "${OUTFILE}" || true

section "3c. uarpassetmanagerd service detail"
launchctl print system/com.apple.uarpassetmanagerd 2>&1 | tee -a "${OUTFILE}" || true

# ── 4. Mach service enumeration ──────────────────────────────────────────────

section "4. Mach services — bootstrap lookup"
python3 << 'PYEOF' | tee -a "${OUTFILE}"
import subprocess

services = [
    "com.apple.accessoryupdater.launchauhelper",
    "com.apple.accessoryupdater.observer",
    "com.apple.accessoryupdater.uarp",
    "com.apple.accessoryupdater.uarp.standaloneCommandListener",
    "com.apple.MobileAccessoryUpdater",
    "com.apple.MobileAccessoryUpdater.defaultClient",
    "com.apple.uarppersonalization",
    "com.apple.uarp.asset.personalization.complete",
    "com.apple.uarp.endpoint.control",
    "com.apple.uarp.endpoint.transport",
    "com.apple.uarpassetmanager.settings",
    "com.apple.uarpassetmanager.uarp",
]

for svc in services:
    r = subprocess.run(
        ['launchctl', 'print-disabled', f'system/{svc}'],
        capture_output=True, text=True
    )
    status = "ENABLED" if r.returncode == 0 else "NOT FOUND"
    # Try bootstrap check
    r2 = subprocess.run(
        ['launchctl', 'blame', f'system/{svc}'],
        capture_output=True, text=True
    )
    print(f"{svc:<55}  {status}")
    if r2.stdout.strip():
        print(f"  blame: {r2.stdout.strip()[:80]}")
PYEOF

# ── 5. standaloneCommandListener — symbol analysis ───────────────────────────

section "5. standaloneCommandListener — symbol extraction"
log "Searching MobileAccessoryUpdater binary for standaloneCommandListener references..."

strings /System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/Versions/A/MobileAccessoryUpdater \
    2>/dev/null | grep -i "standalone\|commandlisten\|standaloneCommand" \
    | tee -a "${OUTFILE}" || log "[-] no strings matches"

log ""
log "Searching accessoryupdaterd binary..."
strings /System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/Support/accessoryupdaterd \
    2>/dev/null | grep -i "standalone\|commandlisten" \
    | tee -a "${OUTFILE}" || log "[-] no strings matches"

log ""
log "All Mach service name strings in accessoryupdaterd:"
strings /System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/Support/accessoryupdaterd \
    2>/dev/null | grep "com\.apple\." | sort -u \
    | tee -a "${OUTFILE}"

# ── 6. standaloneCommandListener — direct Mach probe ─────────────────────────

section "6. standaloneCommandListener — direct connection probe"
PROBE=$(mktemp /tmp/scl_probe_XXXX.m)
cat > "${PROBE}" << 'OBJCEOF'
#import <Foundation/Foundation.h>
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <stdio.h>

// Attempt to look up and send a trivial message to each UARP Mach service
// to determine which are accessible from an unprivileged context

static void probe_service(const char *name) {
    mach_port_t port = MACH_PORT_NULL;
    kern_return_t kr = bootstrap_look_up(bootstrap_port, name, &port);

    if (kr == KERN_SUCCESS) {
        printf("[+] REACHABLE:  %s  port=0x%x\n", name, port);

        // Try sending a trivial message — no payload, just header
        mach_msg_header_t msg = {};
        msg.msgh_bits        = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
        msg.msgh_size        = sizeof(msg);
        msg.msgh_remote_port = port;
        msg.msgh_local_port  = MACH_PORT_NULL;
        msg.msgh_id          = 0;  // null message ID

        mach_msg_return_t mr = mach_msg(
            &msg, MACH_SEND_MSG | MACH_SEND_TIMEOUT,
            sizeof(msg), 0, MACH_PORT_NULL, 100, MACH_PORT_NULL
        );

        if (mr == MACH_MSG_SUCCESS) {
            printf("    [!] null message ACCEPTED — service received msgh_id=0\n");
        } else if (mr == MACH_SEND_INVALID_DEST) {
            printf("    [-] null message: invalid dest\n");
        } else if (mr == MACH_SEND_TIMED_OUT) {
            printf("    [~] null message: timed out (service may be blocking)\n");
        } else {
            printf("    [-] null message: mach_msg error 0x%x\n", mr);
        }

        mach_port_deallocate(mach_task_self(), port);
    } else if (kr == BOOTSTRAP_UNKNOWN_SERVICE) {
        printf("[-] NOT FOUND:  %s\n", name);
    } else if (kr == BOOTSTRAP_NOT_PRIVILEGED) {
        printf("[!] PRIV REQD:  %s\n", name);
    } else {
        printf("[?] ERROR %d:   %s\n", kr, name);
    }
}

int main(void) {
    const char *services[] = {
        "com.apple.accessoryupdater.launchauhelper",
        "com.apple.accessoryupdater.observer",
        "com.apple.accessoryupdater.uarp",
        "com.apple.accessoryupdater.uarp.standaloneCommandListener",
        "com.apple.MobileAccessoryUpdater",
        "com.apple.MobileAccessoryUpdater.defaultClient",
        "com.apple.uarppersonalization",
        "com.apple.uarp.asset.personalization.complete",
        "com.apple.uarp.endpoint.control",
        "com.apple.uarp.endpoint.transport",
        "com.apple.uarpassetmanager.settings",
        "com.apple.uarpassetmanager.uarp",
        NULL
    };

    printf("Running as uid=%d euid=%d\n\n", getuid(), geteuid());

    for (int i = 0; services[i]; i++) {
        probe_service(services[i]);
    }

    return 0;
}
OBJCEOF

BIN=$(mktemp /tmp/scl_probe_XXXX)
log "Compiling probe..."
if clang -framework Foundation -o "${BIN}" "${PROBE}" 2>&1 | tee -a "${OUTFILE}"; then
    log ""
    log "── Running as root ──"
    "${BIN}" 2>&1 | tee -a "${OUTFILE}"
    log ""
    log "── Running as user ${SUDO_USER:-dmaynor} ──"
    su "${SUDO_USER:-dmaynor}" -c "${BIN}" 2>&1 | tee -a "${OUTFILE}" || true
fi
rm -f "${PROBE}" "${BIN}"

# ── 7. uarpd endpoint control / transport — XPC interface probe ──────────────

section "7. uarp endpoint.control — XPC interface strings"
log "Searching uarpd for XPC message keys and command identifiers..."
strings /usr/libexec/uarpd 2>/dev/null \
    | grep -E "command|Command|endpoint|Endpoint|control|Control|transport|update|Update|firmware|Firmware" \
    | grep -v "^/\|^com\.\|^#" \
    | sort -u | head -60 \
    | tee -a "${OUTFILE}" || log "[-] uarpd not at /usr/libexec/uarpd"

# Try alternate path
if [[ -f /System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/Support/uarpd ]]; then
    strings /System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/Support/uarpd \
        2>/dev/null | grep -E "command|endpoint|control|transport|firmware" \
        | sort -u | head -40 | tee -a "${OUTFILE}"
fi

# ── 8. open file handles and IPC on running UARP daemons ─────────────────────

section "8. Live process — UARP daemon IPC handles"
for proc in uarpd uarphidd uarpassetmanagerd accessoryupdaterd; do
    pid=$(pgrep "${proc}" 2>/dev/null | head -1 || true)
    if [[ -n "${pid}" ]]; then
        log ""
        log "── ${proc} (pid ${pid}) ──"
        lsof -p "${pid}" 2>/dev/null \
            | grep -E "REG|PIPE|unix|Mach|KQUEUE" \
            | tee -a "${OUTFILE}" || true
    else
        log "── ${proc}: not running ──"
    fi
done

# ── 9. XPC service definitions ───────────────────────────────────────────────

section "9. XPC service Info.plist — each UARP XPC bundle"
for xpc in \
    /System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/XPCServices/*.xpc \
    /System/Library/PrivateFrameworks/UARPAssetManager.framework/XPCServices/*.xpc; do
    if [[ -d "${xpc}" ]]; then
        plist="${xpc}/Contents/Info.plist"
        log ""
        log "── $(basename ${xpc}) ──"
        if [[ -f "${plist}" ]]; then
            plutil -p "${plist}" 2>&1 | tee -a "${OUTFILE}"
        fi
        # Check for entitlements plist
        entplist="${xpc}/Contents/Resources/$(basename ${xpc} .xpc)Entitlements.plist"
        if [[ -f "${entplist}" ]]; then
            log "  Entitlements:"
            plutil -p "${entplist}" 2>&1 | tee -a "${OUTFILE}"
        fi
        # Extract entitlements from binary
        bin="${xpc}/Contents/MacOS/$(basename ${xpc} .xpc)"
        if [[ -f "${bin}" ]]; then
            log "  Embedded entitlements:"
            codesign -d --entitlements - "${bin}" 2>/dev/null | tee -a "${OUTFILE}" || true
        fi
    fi
done

# ── 10. accessoryupdaterd entitlements ───────────────────────────────────────

section "10. accessoryupdaterd — embedded entitlements"
codesign -d --entitlements - \
    /System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/Support/accessoryupdaterd \
    2>&1 | tee -a "${OUTFILE}" || true

log ""
log "── accessoryupdaterd code signature ──"
codesign -dvvv \
    /System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/Support/accessoryupdaterd \
    2>&1 | tee -a "${OUTFILE}" || true

# ── summary ──────────────────────────────────────────────────────────────────

section "SUMMARY"
log "Timestamp:  $(date)"
log "Output:     ${OUTFILE}"
log ""
log "Key questions answered by this run:"
log "  1. What is pre-populated in DASActivities before any pairing?"
log "  2. What does bver/ccaf/2ftb contain?"
log "  3. Which Mach services are reachable as root vs user?"
log "  4. Does standaloneCommandListener accept null messages?"
log "  5. What XPC interface strings exist in uarpd?"
log "  6. What entitlements do the XPC services require?"
log ""
log "Done."
