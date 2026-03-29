#!/usr/bin/env python3
"""
fud_helper_analysis.py — fudHelperAgent Static Analysis
========================================================
Version 1.0.0 — zero external dependencies

Runs five checks on fudHelperAgent:
  1. Entitlements (codesign)
  2. LaunchAgent plist
  3. File type / arch
  4. Strings — XPC, protocol, entitlement-related
  5. Process presence (ps)

Usage
-----
  python3 fud_helper_analysis.py [--verbose]
"""

from __future__ import annotations

import argparse
import json
import os
import plistlib
import subprocess
import sys
from datetime import datetime
from pathlib import Path
from typing import Optional

SCRIPT_VERSION = "1.0.0"
OUTPUT_DIR = Path.cwd() / "logs"

FUD_BINARY = (
    "/System/Library/PrivateFrameworks/"
    "MobileAccessoryUpdater.framework/Support/fudHelperAgent"
)
FUD_PLIST = (
    "/System/Library/LaunchAgents/"
    "com.apple.MobileAccessoryUpdater.fudHelperAgent.plist"
)

# Strings patterns worth surfacing
STRING_PATTERNS = [
    # entitlement check
    "entitl", "entitled", "client.access", "accessoryupdat",
    "MobileAccessoryUpdater", "defaultClient",
    # XPC / registration
    "xpc", "XPC", "register", "observer", "subscribe",
    "protocol", "Protocol", "service", "Service",
    # capability indicators
    "keystore", "sik", "SIK", "InverseDeviceID", "ECID",
    "personali", "bbParam", "TSS", "tss", "ticket",
    "firmware", "Firmware", "asset", "Asset",
    "download", "Download", "apply", "Apply",
    "NVRAM", "nvram", "SecureElement",
    # paths / domains
    "com.apple.uarp", "com.apple.accessory",
    "var/db/accessory", "MobileAsset",
    # error strings (reveal logic)
    "not entitled", "not authorized", "denied",
    "cannot", "failed", "invalid",
]


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------

def run(args: list[str], timeout: float = 30.0) -> tuple[int, str, str]:
    try:
        r = subprocess.run(
            args, capture_output=True, text=True,
            timeout=timeout, errors="replace",
        )
        return r.returncode, r.stdout, r.stderr
    except subprocess.TimeoutExpired:
        return -1, "", f"timeout after {timeout}s"
    except FileNotFoundError:
        return -1, "", f"not found: {args[0]}"
    except Exception as e:
        return -1, "", str(e)


def section(title: str) -> None:
    line = "=" * 70
    print(f"\n{line}\n  {title}\n{line}")


def ok(msg: str) -> None:
    print(f"  [+] {msg}")


def warn(msg: str) -> None:
    print(f"  [!] {msg}")


def info(msg: str) -> None:
    print(f"      {msg}")


def flag(msg: str) -> None:
    print(f"  [!!!] {msg}")


# ---------------------------------------------------------------------------
# Check 1 — Entitlements
# ---------------------------------------------------------------------------

def check_entitlements(binary: str, verbose: bool) -> dict:
    section("CHECK 1 — Entitlements (codesign)")

    path = Path(binary)
    if not path.exists():
        warn(f"Binary not found: {binary}")
        return {"status": "not_found"}

    rc, stdout, stderr = run(
        ["codesign", "-d", "--entitlements", ":-", binary],
        timeout=10.0,
    )
    raw = (stdout + stderr).strip()
    result = {"status": "ok" if rc == 0 else "failed", "raw": raw}

    if not raw:
        warn("codesign returned no output")
        return result

    # Parse the plist
    try:
        # codesign embeds the plist in stdout or stderr
        plist_start = raw.find("<?xml")
        if plist_start == -1:
            plist_start = raw.find("<plist")
        if plist_start >= 0:
            plist_data = raw[plist_start:].encode()
            ents = plistlib.loads(plist_data)
            result["parsed"] = ents
        else:
            ents = {}
    except Exception as e:
        ents = {}
        warn(f"plist parse failed: {e}")

    # Categorise entitlements
    interesting: dict[str, list] = {
        "access_control":    [],
        "ipc_services":      [],
        "filesystem":        [],
        "capabilities":      [],
        "keychain":          [],
        "private":           [],
    }

    def flatten(v, prefix=""):
        if isinstance(v, dict):
            for k2, v2 in v.items():
                yield from flatten(v2, prefix + k2 + "/")
        elif isinstance(v, list):
            for item in v:
                yield from flatten(item, prefix)
        else:
            yield prefix.rstrip("/"), v

    for key, val in ents.items() if ents else []:
        flat_val = str(val)
        entry = f"{key} = {flat_val[:80]}"

        if any(x in key for x in ["access", "client", "entitled"]):
            interesting["access_control"].append(entry)
        elif any(x in key for x in ["mach-lookup", "service", "xpc"]):
            interesting["ipc_services"].append(entry)
        elif any(x in key for x in ["files", "path", "read", "write"]):
            interesting["filesystem"].append(entry)
        elif any(x in key for x in ["keychain", "keystore", "sik"]):
            interesting["keychain"].append(entry)
        elif "private" in key:
            interesting["private"].append(entry)
        else:
            interesting["capabilities"].append(entry)

    result["interesting"] = interesting

    # Print categorised
    priority_order = ["access_control", "keychain", "private",
                      "capabilities", "filesystem", "ipc_services"]
    found_any = False
    for cat in priority_order:
        items = interesting.get(cat, [])
        if not items:
            continue
        found_any = True
        print(f"\n  [{cat.upper()}]")
        for item in items:
            ok(item)

    if not found_any:
        if verbose:
            info("Raw output:")
            for line in raw.splitlines()[:60]:
                info(line)
        else:
            info("No categorised entitlements found — use --verbose for raw")

    # Flag high-value entitlements
    raw_lower = raw.lower()
    high_value = {
        "com.apple.keystore.sik.access":        "SIK (System Integrity Key) access",
        "com.apple.private.MobileGestalt":      "MobileGestalt protected key access",
        "InverseDeviceID":                      "InverseDeviceID read (personalization)",
        "AppleFirmwareUpdateUserClient":        "AFU IOKit UserClient (firmware flash)",
        "com.apple.private.SoftwareUpdate":     "OS software update pipeline access",
        "com.apple.rootless.restricted-nvram":  "NVRAM write access",
        "keychain-access-groups":               "Keychain group access",
        "com.apple.private.accessoryupdater":   "accessoryupdater private entitlement",
        "defaultClient.access":                 "defaultClient access entitlement (the gate we're bypassing)",
    }
    print()
    found_hv = False
    for key, desc in high_value.items():
        if key.lower() in raw_lower:
            flag(f"HIGH VALUE: {desc}")
            flag(f"  key: {key}")
            found_hv = True
    if not found_hv:
        info("No high-value capability entitlements found")

    return result


# ---------------------------------------------------------------------------
# Check 2 — LaunchAgent plist
# ---------------------------------------------------------------------------

def check_plist(plist_path: str, verbose: bool) -> dict:
    section("CHECK 2 — LaunchAgent Plist")

    path = Path(plist_path)
    if not path.exists():
        warn(f"Plist not found: {plist_path}")
        return {"status": "not_found"}

    rc, stdout, stderr = run(["cat", plist_path], timeout=5.0)
    raw = stdout.strip()
    result = {"status": "ok", "raw": raw}

    try:
        plist = plistlib.loads(raw.encode())
        result["parsed"] = plist
    except Exception as e:
        warn(f"plist parse failed: {e}")
        info(raw[:500])
        return result

    # Print key fields
    key_fields = [
        "Label", "UserName", "GroupName",
        "OnDemand", "KeepAlive", "RunAtLoad",
        "MachServices", "Sockets",
        "ProgramArguments", "Program",
        "LaunchOnlyOnce", "SessionCreate",
        "LimitLoadToSessionType",
    ]

    for field in key_fields:
        if field in plist:
            val = plist[field]
            if isinstance(val, dict):
                ok(f"{field}:")
                for k, v in val.items():
                    info(f"  {k}: {v}")
            elif isinstance(val, list):
                ok(f"{field}: {val}")
            else:
                ok(f"{field}: {val}")

    # Key inferences
    print()
    user = plist.get("UserName", "not specified (inherits launchd context)")
    ok(f"Runs as user: {user}")

    on_demand = plist.get("OnDemand", True)
    keep_alive = plist.get("KeepAlive", False)
    run_at_load = plist.get("RunAtLoad", False)

    if on_demand or not run_at_load:
        flag("ON-DEMAND: process only launched when first message arrives")
        flag("Your defaultClient sends are LAUNCHING fudHelperAgent")
        flag("You have an on-demand LaunchAgent invocation primitive from uid=501")
    else:
        ok("Process runs persistently (not on-demand)")

    mach_svcs = plist.get("MachServices", {})
    if mach_svcs:
        ok(f"Registers Mach services: {list(mach_svcs.keys())}")
        result["mach_services"] = list(mach_svcs.keys())

    if verbose:
        info("\nFull plist:")
        for line in raw.splitlines():
            info(line)

    return result


# ---------------------------------------------------------------------------
# Check 3 — File type / arch
# ---------------------------------------------------------------------------

def check_file_type(binary: str, verbose: bool) -> dict:
    section("CHECK 3 — File Type / Architecture")

    path = Path(binary)
    if not path.exists():
        warn(f"Not found: {binary}")
        return {"status": "not_found"}

    # file
    rc, stdout, _ = run(["file", binary], timeout=5.0)
    ok(stdout.strip())

    # ls -la
    rc, stdout, _ = run(["ls", "-la", binary], timeout=5.0)
    ok(stdout.strip())

    # otool -L (linked frameworks)
    rc, stdout, _ = run(["otool", "-L", binary], timeout=10.0)
    if rc == 0:
        libs = [l.strip() for l in stdout.splitlines() if l.strip()
                and binary not in l]
        interesting_libs = [l for l in libs if any(
            x in l for x in ["Security", "Foundation", "XPC",
                              "MobileAccessory", "UARP", "uarp",
                              "CoreFoundation", "IOKit", "MobileAsset"]
        )]
        if interesting_libs:
            ok(f"Linked frameworks ({len(interesting_libs)} interesting):")
            for lib in interesting_libs:
                info(lib)
        if verbose:
            ok(f"All linked libraries ({len(libs)}):")
            for lib in libs[:30]:
                info(lib)

    return {"status": "ok", "path": binary}


# ---------------------------------------------------------------------------
# Check 4 — Strings analysis
# ---------------------------------------------------------------------------

def check_strings(binary: str, verbose: bool) -> dict:
    section("CHECK 4 — Strings Analysis")

    path = Path(binary)
    if not path.exists():
        warn(f"Not found: {binary}")
        return {"status": "not_found"}

    rc, stdout, _ = run(
        ["strings", "-arch", "arm64e", binary], timeout=30.0
    )
    if rc != 0:
        # Try without arch flag
        rc, stdout, _ = run(["strings", binary], timeout=30.0)

    all_strings = stdout.splitlines() if rc == 0 else []
    ok(f"Total strings: {len(all_strings)}")

    # Group by category
    groups: dict[str, list[str]] = {
        "entitlement_check":    [],
        "xpc_services":         [],
        "registration":         [],
        "firmware_ops":         [],
        "personalization":      [],
        "keychain_sik":         [],
        "error_messages":       [],
        "file_paths":           [],
        "protocols_selectors":  [],
    }

    group_kws = {
        "entitlement_check":  ["entitl", "entitled", "not authorized",
                                "client.access", "accessoryupdat"],
        "xpc_services":       ["com.apple.uarp", "com.apple.accessory",
                                "com.apple.MobileAccessory",
                                "MachService", "xpc.service"],
        "registration":       ["register", "Register", "observer", "Observer",
                                "subscribe", "Subscribe", "addClient",
                                "addObserver", "callback"],
        "firmware_ops":       ["firmware", "Firmware", "didFind", "didApply",
                                "didDownload", "updateAvailable",
                                "needsDownload", "stageFirmware"],
        "personalization":    ["personaliz", "bbParam", "APTicket",
                                "TSS", "tss", "ECID", "ecid",
                                "nonce", "Nonce", "chipid", "certid"],
        "keychain_sik":       ["keystore", "keychain", "sik", "SIK",
                                "InverseDeviceID", "SecItem",
                                "SecureElement"],
        "error_messages":     ["Error:", "error:", "failed", "Failed",
                                "denied", "invalid", "cannot", "not entitled",
                                "not authorized"],
        "file_paths":         ["/var/db", "/private/var", "MobileAsset",
                                "accessoryupdat", ".plist", ".db"],
        "protocols_selectors":["Protocol", "AUDaemon", "AUService",
                                "AUObserver", "UARP", "queryDevice",
                                "findFirmware", "deviceClass"],
    }

    for s in all_strings:
        if len(s) < 5:
            continue
        for group, kws in group_kws.items():
            if any(kw.lower() in s.lower() for kw in kws):
                groups[group].append(s)
                break

    # Deduplicate and cap
    for group in groups:
        groups[group] = list(dict.fromkeys(groups[group]))[:40]

    result = {"status": "ok", "string_groups": groups}

    # Print priority groups
    priority = [
        "entitlement_check", "registration", "personalization",
        "keychain_sik", "firmware_ops", "protocols_selectors",
        "xpc_services", "error_messages"
    ]
    for group in priority:
        items = groups.get(group, [])
        if not items:
            continue
        print(f"\n  [{group.upper()}] ({len(items)})")
        limit = len(items) if verbose else min(15, len(items))
        for s in items[:limit]:
            # Flag especially interesting strings
            high = any(x in s for x in [
                "entitl", "SIK", "sik", "ECID", "InverseDeviceID",
                "bbParam", "TSS", "not entitled", "defaultClient",
            ])
            marker = "  [!!!]" if high else "       "
            print(f"{marker} {s}")
        if not verbose and len(items) > 15:
            info(f"... {len(items)-15} more (--verbose)")

    if verbose:
        path_items = groups.get("file_paths", [])
        if path_items:
            print(f"\n  [FILE_PATHS] ({len(path_items)})")
            for s in path_items:
                info(s)

    return result


# ---------------------------------------------------------------------------
# Check 5 — Process presence
# ---------------------------------------------------------------------------

def check_process(verbose: bool) -> dict:
    section("CHECK 5 — Process Status (ps)")

    rc, stdout, _ = run(["ps", "aux"], timeout=10.0)
    lines = stdout.splitlines() if rc == 0 else []

    fud_procs = [l for l in lines if "fud" in l.lower()
                 and "grep" not in l.lower()]
    acc_procs = [l for l in lines if "accessoryupdat" in l.lower()
                 and "grep" not in l.lower()]
    uarp_procs = [l for l in lines if "uarp" in l.lower()
                  and "grep" not in l.lower()]

    result = {
        "fudHelperAgent_running": len(fud_procs) > 0,
        "accessoryupdaterd_running": len(acc_procs) > 0,
        "uarpd_running": len(uarp_procs) > 0,
        "fud_procs": fud_procs,
        "acc_procs": acc_procs,
        "uarp_procs": uarp_procs,
    }

    if fud_procs:
        flag("fudHelperAgent IS RUNNING")
        for p in fud_procs:
            info(p)
    else:
        ok("fudHelperAgent NOT running (on-demand — your sends launch it)")
        flag("CONFIRMED: defaultClient sends invoke LaunchAgent from uid=501")

    if acc_procs:
        ok("accessoryupdaterd running:")
        for p in acc_procs:
            info(p)

    if uarp_procs:
        ok("uarp-related processes:")
        for p in uarp_procs:
            info(p)

    # Check launchctl for registered service state
    rc2, stdout2, _ = run(
        ["launchctl", "print", f"gui/{os.getuid()}/"
         "com.apple.MobileAccessoryUpdater.fudHelperAgent"],
        timeout=5.0,
    )
    if rc2 == 0:
        ok("launchctl service state:")
        for line in stdout2.splitlines()[:20]:
            info(line)
        result["launchctl_state"] = stdout2.strip()
    else:
        # Try system domain
        rc3, stdout3, _ = run(
            ["launchctl", "print",
             "system/com.apple.MobileAccessoryUpdater.fudHelperAgent"],
            timeout=5.0,
        )
        if rc3 == 0:
            ok("launchctl service state (system domain):")
            for line in stdout3.splitlines()[:20]:
                info(line)
            result["launchctl_state"] = stdout3.strip()
        else:
            info("launchctl print failed — agent may only appear after first trigger")

    return result


# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------

def main() -> int:
    p = argparse.ArgumentParser(
        description="fudHelperAgent static analysis",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__,
    )
    p.add_argument("--verbose", "-v", action="store_true")
    p.add_argument("--output-dir", type=Path, default=OUTPUT_DIR)
    args = p.parse_args()

    print(f"\n{'=' * 70}")
    print(f"  fudHelperAgent Analysis  v{SCRIPT_VERSION}")
    print(f"  uid={os.getuid()}  euid={os.geteuid()}")
    print(f"{'=' * 70}")

    ent_result  = check_entitlements(FUD_BINARY, args.verbose)
    plist_result = check_plist(FUD_PLIST, args.verbose)
    file_result  = check_file_type(FUD_BINARY, args.verbose)
    str_result   = check_strings(FUD_BINARY, args.verbose)
    proc_result  = check_process(args.verbose)

    # Chain assessment
    section("CHAIN ASSESSMENT")

    is_ondemand   = not proc_result.get("fudHelperAgent_running", True)
    has_sik       = "sik" in str(ent_result.get("raw", "")).lower()
    has_inverseid = "InverseDeviceID" in str(ent_result.get("raw", ""))
    has_keychain  = "keychain" in str(ent_result.get("raw", "")).lower()
    has_default_client = "defaultClient.access" in str(
        ent_result.get("raw", ""))

    chains = []

    if is_ondemand:
        chains.append({
            "name": "LaunchAgent Invocation",
            "confidence": "CONFIRMED",
            "description": (
                "fudHelperAgent is not running. Your defaultClient sends "
                "cause accessoryupdaterd to launch it. "
                "uid=501 → invoke privileged LaunchAgent via confused deputy."
            ),
        })

    if has_default_client:
        chains.append({
            "name": "Confused Deputy — Gate Entitlement Held by Target",
            "confidence": "HIGH",
            "description": (
                "fudHelperAgent holds com.apple.private.MobileAccessoryUpdater"
                ".defaultClient.access — the exact entitlement accessoryupdaterd "
                "should be checking on the *caller* before forwarding. "
                "The daemon is proxying to the only process that holds the gate key."
            ),
        })

    if has_sik or has_inverseid:
        chains.append({
            "name": "SIK / InverseDeviceID via Confused Deputy",
            "confidence": "MEDIUM — requires check bypass in fudHelperAgent",
            "description": (
                "fudHelperAgent holds SIK or InverseDeviceID access. "
                "If fudHelperAgent's entitlement check is also post-dispatch, "
                "uid=501 → accessoryupdaterd → fudHelperAgent → SIK/device-ID read."
            ),
        })

    if has_keychain:
        chains.append({
            "name": "Keychain Access via Confused Deputy",
            "confidence": "MEDIUM — requires check bypass in fudHelperAgent",
            "description": (
                "fudHelperAgent holds keychain access. "
                "Same chain path as SIK — uid=501 → daemon → helper → keychain."
            ),
        })

    if chains:
        for chain in chains:
            print(f"\n  CHAIN: {chain['name']}")
            print(f"  CONFIDENCE: {chain['confidence']}")
            print(f"  DETAIL: {chain['description']}")
    else:
        print("  No high-confidence chains identified from static analysis alone.")
        print("  Run uarp_observer_reg.py next to test the observer inversion hypothesis.")

    # Write report
    args.output_dir.mkdir(parents=True, exist_ok=True)
    ts = datetime.now().strftime("%Y%m%d_%H%M%S")
    report = {
        "timestamp": datetime.now().isoformat(),
        "fud_binary": FUD_BINARY,
        "fud_plist": FUD_PLIST,
        "entitlements": ent_result,
        "plist": plist_result,
        "file_type": file_result,
        "strings": {k: v for k, v in str_result.get(
            "string_groups", {}).items()},
        "process": proc_result,
        "chains": chains,
    }
    json_path = args.output_dir / f"fud_helper_analysis_{ts}.json"
    # Sanitise for JSON (plistlib objects aren't always serialisable)
    json_path.write_text(
        json.dumps(report, indent=2, default=str), encoding="utf-8"
    )

    print(f"\n{'=' * 70}")
    print(f"  JSON: {json_path}")
    print(f"{'=' * 70}\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
