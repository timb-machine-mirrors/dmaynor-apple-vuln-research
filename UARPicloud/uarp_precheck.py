#!/usr/bin/env python3
"""
uarp_precheck.py — Pre-PoC Environment Check
=============================================
Version 1.0.0 — zero external dependencies

Runs four checks before executing the firmware injection PoC:

  1. FILESYSTEM  — UARP asset cache locations, recent modifications
  2. DAEMON LOGS — accessoryupdaterd activity since last probe run
  3. BINARY      — nm + strings on confirmed accessoryupdaterd path,
                   recover UARPEndpointControllerProtocol selectors
  4. ENTITLEMENTS — codesign -d on daemon + related binaries

Usage
-----
  python3 uarp_precheck.py [--since "2026-03-25 16:48:00"] [--verbose]
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
from datetime import datetime, timedelta
from pathlib import Path
from typing import Optional

# ---------------------------------------------------------------------------
# Constants
# ---------------------------------------------------------------------------

SCRIPT_VERSION = "1.0.0"
TIMESTAMP_FORMAT = "%Y%m%d_%H%M%S"
OUTPUT_DIR = Path.cwd() / "logs"

DAEMON_BINARY = (
    "/System/Library/PrivateFrameworks/"
    "MobileAccessoryUpdater.framework/"
    "Support/accessoryupdaterd"
)

RELATED_BINARIES = [
    "/System/Library/PrivateFrameworks/"
    "MobileAccessoryUpdater.framework/"
    "MobileAccessoryUpdater",
    "/usr/libexec/fudHelperAgent",
    "/usr/libexec/uarpassetmanagerd",
    "/usr/libexec/uarpd",
]

ASSET_CACHE_PATHS = [
    "/var/db/UARP",
    "/private/var/db/UARP",
    "/var/MobileAsset",
    "/private/var/MobileAsset",
    "/Library/Caches/com.apple.UARP",
    "/var/folders",   # searched via find
    Path.home() / "Library" / "Caches",
]

LOG_PREDICATE = (
    'subsystem CONTAINS "uarp" OR '
    'subsystem CONTAINS "accessoryupdat" OR '
    'subsystem CONTAINS "MobileAccessoryUpdater" OR '
    'process == "accessoryupdaterd" OR '
    'process == "uarpd" OR '
    'process == "uarpassetmanagerd" OR '
    'process == "fudHelperAgent"'
)

# Selectors that indicate interesting protocol methods when found in binary
INTERESTING_SELECTOR_PATTERNS = [
    "queryNumberOfEndpoints",
    "queryECID",
    "queryFirmwareVersion",
    "queryStagedFirmwareVersion",
    "queryNonce",
    "endpointController",
    "UARPEndpoint",
    "personalizationResponse",
    "downloadFirmware",
    "applyFirmware",
    "stageFirmware",
    "findFirmware",
    "setStaged",
    "commitUpdate",
    "abandonUpdate",
    "syncAssets",
    "requestPersonalization",
    "bbParameters",
    "coprocessor",
    "controllerMonitor",
    "remoteObject",
    "exportedObject",
]

# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------

def run(
    args: list[str],
    timeout: float = 30.0,
    input_text: Optional[str] = None,
) -> tuple[int, str, str]:
    try:
        r = subprocess.run(
            args,
            capture_output=True,
            text=True,
            timeout=timeout,
            input=input_text,
            errors="replace",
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


def subsection(title: str) -> None:
    print(f"\n  --- {title} ---")


def ok(msg: str) -> None:
    print(f"  [+] {msg}")


def warn(msg: str) -> None:
    print(f"  [!] {msg}")


def info(msg: str) -> None:
    print(f"      {msg}")


def ts() -> str:
    return datetime.now().strftime("%H:%M:%S.%f")[:-3]


# ---------------------------------------------------------------------------
# Check 1: Filesystem
# ---------------------------------------------------------------------------

def check_filesystem(verbose: bool) -> dict:
    section("CHECK 1 — Filesystem: UARP Asset Cache Locations")
    results: dict = {}

    # Direct paths
    for raw_path in ASSET_CACHE_PATHS:
        path = Path(raw_path) if isinstance(raw_path, str) else raw_path
        if str(path) == "/var/folders":
            continue  # handled separately
        if not path.exists():
            info(f"{path}  [not found]")
            results[str(path)] = {"status": "not_found", "entries": []}
            continue
        try:
            entries = sorted(path.iterdir())
            results[str(path)] = {
                "status": "found",
                "entry_count": len(entries),
                "entries": [],
            }
            ok(f"{path}  ({len(entries)} entries)")
            for e in entries[:20]:
                try:
                    stat = e.stat()
                    mtime = datetime.fromtimestamp(stat.st_mtime).strftime(
                        "%Y-%m-%d %H:%M:%S"
                    )
                    entry_str = f"{e.name}  {stat.st_size:>10,}B  {mtime}"
                    results[str(path)]["entries"].append(entry_str)
                    if verbose or len(entries) <= 5:
                        info(entry_str)
                except Exception:
                    results[str(path)]["entries"].append(f"{e.name}  [stat failed]")
            if not verbose and len(entries) > 5:
                info(f"... {len(entries) - 5} more (use --verbose)")
        except PermissionError:
            warn(f"{path}  [permission denied — run as root for full access]")
            results[str(path)] = {"status": "permission_denied", "entries": []}
        except Exception as e:
            warn(f"{path}  [error: {e}]")
            results[str(path)] = {"status": f"error: {e}", "entries": []}

    # find in /var/folders for UARP-related files
    subsection("find /var/folders for UARP/FUD files")
    rc, stdout, _ = run(
        [
            "find", "/var/folders", "-maxdepth", "6",
            "(", "-name", "*.uarp",
                 "-o", "-name", "*UARP*",
                 "-o", "-name", "*accessoryupdat*",
                 "-o", "-iname", "*fud*",
                 "-o", "-name", "*MobileAccessory*",
            ")",
            "-not", "-path", "*/T/*",
        ],
        timeout=15.0,
    )
    var_folders_hits = stdout.strip().splitlines() if rc == 0 else []
    results["/var/folders (UARP files)"] = var_folders_hits

    if var_folders_hits:
        ok(f"{len(var_folders_hits)} UARP-related files in /var/folders:")
        for f_ in var_folders_hits[:20]:
            info(f_)
    else:
        info("No UARP-related files found in /var/folders")

    # find recently modified files across all asset paths
    subsection("Recently modified files (last 24h)")
    rc, stdout, _ = run(
        [
            "find", "/var/db/UARP", "/var/MobileAsset",
            "-maxdepth", "5",
            "-newer", "/var/db",   # modified after /var/db itself (proxy for "recent")
        ],
        timeout=10.0,
    )
    recent = [l for l in stdout.strip().splitlines() if l] if rc == 0 else []
    results["recent_files"] = recent
    if recent:
        ok(f"{len(recent)} recently modified files:")
        for f_ in recent[:20]:
            info(f_)
    else:
        info("No recently modified files found (paths may not exist)")

    # Check ~/Library/Caches for any UARP/accessory content
    subsection("~/Library/Caches UARP content")
    home_caches = Path.home() / "Library" / "Caches"
    rc, stdout, _ = run(
        [
            "find", str(home_caches), "-maxdepth", "3",
            "(", "-name", "*UARP*",
                 "-o", "-name", "*accessoryupdat*",
                 "-o", "-name", "*MobileAccessory*",
            ")",
        ],
        timeout=10.0,
    )
    home_hits = stdout.strip().splitlines() if rc == 0 else []
    results["home_caches_uarp"] = home_hits
    if home_hits:
        ok(f"{len(home_hits)} UARP-related files in ~/Library/Caches:")
        for f_ in home_hits:
            info(f_)
    else:
        info("No UARP-related files in ~/Library/Caches")

    return results


# ---------------------------------------------------------------------------
# Check 2: Daemon Logs
# ---------------------------------------------------------------------------

def check_daemon_logs(since: str, verbose: bool) -> dict:
    section(f"CHECK 2 — Daemon Logs Since {since}")
    results: dict = {"since": since, "lines": [], "summary": {}}

    # Try with --info first (may need SIP off or log config for debug)
    rc, stdout, stderr = run(
        [
            "log", "show",
            "--predicate", LOG_PREDICATE,
            "--start", since,
            "--info",
            "--style", "compact",
        ],
        timeout=30.0,
    )

    lines = [l for l in stdout.splitlines() if l.strip()] if rc == 0 else []

    # Filter out the header line log show emits
    lines = [l for l in lines if not l.startswith("Filtering")]

    results["lines"] = lines
    results["rc"] = rc

    if rc != 0:
        warn(f"log show failed (rc={rc}): {stderr.strip()[:120]}")
        info("Try:  sudo log config --subsystem com.apple.MobileAccessoryUpdater --mode level:debug")
        results["summary"]["error"] = stderr.strip()[:200]
        return results

    if not lines:
        info("No daemon log activity found since probe run.")
        info("This is expected if logging is at default level.")
        info(
            "To enable debug logging:\n"
            "    sudo log config "
            "--subsystem com.apple.MobileAccessoryUpdater "
            "--mode level:debug"
        )
        return results

    ok(f"{len(lines)} log lines captured")

    # Categorise lines
    categories: dict[str, list[str]] = {
        "firmware":         [],
        "download":         [],
        "personalization":  [],
        "tss":              [],
        "error":            [],
        "asset":            [],
        "xpc":              [],
        "other":            [],
    }
    keywords = {
        "firmware":        ["firmware", "uarp", "UARP", "didFind", "didApply",
                            "didDownload", "stageFirmware"],
        "download":        ["download", "Download", "MobileAsset", "asset"],
        "personalization": ["personaliz", "bbParam", "APTicket", "TSS",
                            "persona"],
        "tss":             ["tss", "TSS", "ticket", "Ticket"],
        "error":           ["error", "Error", "fail", "Fail", "denied",
                            "invalid", "crash"],
        "asset":           ["assetID", "AssetID", "firmwareVersion",
                            "productGroup"],
        "xpc":             ["XPC", "xpc", "mach", "Mach", "service"],
    }

    for line in lines:
        matched = False
        for cat, kws in keywords.items():
            if any(kw in line for kw in kws):
                categories[cat].append(line)
                matched = True
                break
        if not matched:
            categories["other"].append(line)

    results["categories"] = {k: v for k, v in categories.items() if v}

    # Print interesting categories first
    priority_cats = ["firmware", "download", "personalization", "tss",
                     "error", "asset"]
    for cat in priority_cats:
        cat_lines = categories.get(cat, [])
        if not cat_lines:
            continue
        subsection(f"{cat.upper()} ({len(cat_lines)} lines)")
        limit = len(cat_lines) if verbose else min(10, len(cat_lines))
        for l in cat_lines[:limit]:
            info(l)
        if not verbose and len(cat_lines) > 10:
            info(f"... {len(cat_lines) - 10} more (use --verbose)")

    if verbose:
        xpc_lines = categories.get("xpc", [])
        other_lines = categories.get("other", [])
        if xpc_lines:
            subsection(f"XPC ({len(xpc_lines)} lines)")
            for l in xpc_lines[:20]:
                info(l)
        if other_lines:
            subsection(f"OTHER ({len(other_lines)} lines)")
            for l in other_lines[:20]:
                info(l)

    results["summary"] = {
        cat: len(lines_) for cat, lines_ in categories.items() if lines_
    }

    # Look specifically for any response to our injected assetID
    poc_hits = [l for l in lines if "poc-asset" in l.lower()
                or "99.0.0" in l
                or "poc-asset-001" in l]
    if poc_hits:
        subsection("!!! INJECTED PAYLOAD REFERENCED IN DAEMON LOGS !!!")
        for l in poc_hits:
            ok(l)
        results["injected_payload_hits"] = poc_hits
    else:
        results["injected_payload_hits"] = []

    return results


# ---------------------------------------------------------------------------
# Check 3: Binary Analysis
# ---------------------------------------------------------------------------

def check_binary(verbose: bool) -> dict:
    section("CHECK 3 — Binary Analysis: accessoryupdaterd")
    results: dict = {}

    # Confirm binary exists
    daemon_path = Path(DAEMON_BINARY)
    if not daemon_path.exists():
        warn(f"Binary not found at confirmed path:\n    {DAEMON_BINARY}")
        warn("Searching for it...")
        rc, stdout, _ = run(
            ["find", "/System/Library/PrivateFrameworks",
             "-name", "accessoryupdaterd"],
            timeout=15.0,
        )
        hits = stdout.strip().splitlines()
        if hits:
            ok(f"Found at: {hits[0]}")
            actual_path = Path(hits[0])
            results["binary_path"] = str(actual_path)
        else:
            warn("Binary not found anywhere under /System/Library/PrivateFrameworks")
            results["binary_path"] = None
            return results
    else:
        ok(f"Binary confirmed: {DAEMON_BINARY}")
        actual_path = daemon_path
        results["binary_path"] = str(actual_path)

    # File info
    rc, stdout, _ = run(["file", str(actual_path)], timeout=5.0)
    info(stdout.strip())
    results["file_type"] = stdout.strip()

    rc, stdout, _ = run(
        ["ls", "-la", str(actual_path)], timeout=5.0
    )
    info(stdout.strip())

    # --- nm: symbol table ---
    subsection("Symbol Table (nm -arch arm64)")
    rc, stdout, stderr = run(
        ["nm", "-arch", "arm64", str(actual_path)], timeout=30.0
    )
    nm_lines = stdout.splitlines() if rc == 0 else []

    # Filter to interesting selectors
    interesting: dict[str, list[str]] = {}
    for pattern in INTERESTING_SELECTOR_PATTERNS:
        hits = [l for l in nm_lines if pattern.lower() in l.lower()]
        if hits:
            interesting[pattern] = hits

    results["nm_interesting"] = interesting

    if interesting:
        ok(f"Found {len(interesting)} interesting selector groups:")
        for pattern, hits in interesting.items():
            subsection(f"  selector pattern: {pattern} ({len(hits)} symbols)")
            for hit in hits[:8]:
                info(hit.strip())
            if len(hits) > 8 and verbose:
                for hit in hits[8:]:
                    info(hit.strip())
            elif len(hits) > 8:
                info(f"... {len(hits) - 8} more (use --verbose)")
    else:
        info("No interesting selectors found via nm (binary may be stripped)")

    if rc != 0:
        warn(f"nm failed: {stderr.strip()[:120]}")

    # --- strings: UARPEndpointControllerProtocol recovery ---
    subsection("strings: UARPEndpointControllerProtocol recovery")
    rc, stdout, _ = run(
        ["strings", "-arch", "arm64", str(actual_path)], timeout=30.0
    )
    all_strings = stdout.splitlines() if rc == 0 else []
    results["string_count"] = len(all_strings)
    ok(f"Total strings extracted: {len(all_strings)}")

    # Group strings by category
    string_groups: dict[str, list[str]] = {
        "endpoint_protocol":   [],
        "xpc_service_names":   [],
        "firmware_keys":       [],
        "personalization_keys":[],
        "mach_services":       [],
        "asset_keys":          [],
        "error_strings":       [],
        "entitlement_strings": [],
    }

    group_keywords = {
        "endpoint_protocol":    ["Endpoint", "endpoint", "UARPEndpoint",
                                  "queryNumber", "queryECID", "queryFirmware",
                                  "queryNonce", "controllerMonitor",
                                  "UARPEndpointController"],
        "xpc_service_names":    ["com.apple.uarp", "com.apple.accessoryupdat",
                                  "com.apple.MobileAccessory",
                                  "com.apple.uarpassetmanager"],
        "firmware_keys":        ["firmwareVersion", "FirmwareVersion",
                                  "assetID", "AssetID", "stageFirmware",
                                  "commitUpdate", "abandonUpdate",
                                  "setStaged", "firmwareUpdate"],
        "personalization_keys": ["personaliz", "bbParameters", "APTicket",
                                  "tss", "TSS", "ecid", "ECID", "nonce",
                                  "Nonce", "chipid", "certid"],
        "mach_services":        ["com.apple.", "mach_service"],
        "asset_keys":           ["productGroup", "deviceClass", "MobileAsset",
                                  "AssetType", "catalogURL"],
        "error_strings":        ["error:", "Error:", "failed", "Failed",
                                  "denied", "invalid", "unauthorized"],
        "entitlement_strings":  ["com.apple.private", "entitlement",
                                  "sandbox", "com.apple.security"],
    }

    for s in all_strings:
        # Skip short strings
        if len(s) < 6:
            continue
        for group, kws in group_keywords.items():
            if any(kw.lower() in s.lower() for kw in kws):
                string_groups[group].append(s)
                break

    results["strings_by_group"] = {
        k: list(dict.fromkeys(v))[:50]  # deduplicate, cap at 50 each
        for k, v in string_groups.items()
        if v
    }

    # Print endpoint protocol strings — these are the primary target
    ep_strings = results["strings_by_group"].get("endpoint_protocol", [])
    if ep_strings:
        subsection(
            f"!!! UARPEndpointControllerProtocol candidates ({len(ep_strings)}) !!!"
        )
        for s in ep_strings:
            ok(s)
        results["endpoint_selectors_found"] = ep_strings
    else:
        info("No UARPEndpointControllerProtocol selectors found in strings")
        info("Binary may be fully stripped — try class-dump or frida-ps")
        results["endpoint_selectors_found"] = []

    # Print all other groups
    priority_groups = [
        "xpc_service_names", "firmware_keys", "personalization_keys",
        "asset_keys", "entitlement_strings"
    ]
    for group in priority_groups:
        group_strings = results["strings_by_group"].get(group, [])
        if not group_strings:
            continue
        subsection(f"{group.upper()} ({len(group_strings)})")
        limit = len(group_strings) if verbose else min(15, len(group_strings))
        for s in group_strings[:limit]:
            info(s)
        if not verbose and len(group_strings) > 15:
            info(f"... {len(group_strings) - 15} more (use --verbose)")

    if verbose:
        err_strings = results["strings_by_group"].get("error_strings", [])
        if err_strings:
            subsection(f"ERROR STRINGS ({len(err_strings)})")
            for s in err_strings[:30]:
                info(s)

    # --- Also run strings on the framework dylib ---
    subsection("strings: MobileAccessoryUpdater.framework dylib")
    fw_dylib = (
        "/System/Library/PrivateFrameworks/"
        "MobileAccessoryUpdater.framework/"
        "MobileAccessoryUpdater"
    )
    if Path(fw_dylib).exists():
        rc, stdout, _ = run(
            ["strings", "-arch", "arm64", fw_dylib], timeout=30.0
        )
        fw_strings = stdout.splitlines() if rc == 0 else []
        fw_ep = [
            s for s in fw_strings
            if "Endpoint" in s or "endpoint" in s
            or "queryECID" in s or "queryNonce" in s
            or "queryFirmware" in s or "queryNumber" in s
        ]
        fw_ep = list(dict.fromkeys(fw_ep))[:50]
        results["framework_endpoint_strings"] = fw_ep
        if fw_ep:
            ok(f"Framework dylib endpoint strings ({len(fw_ep)}):")
            for s in fw_ep:
                info(s)
        else:
            info("No endpoint strings in framework dylib (stripped)")
    else:
        info(f"Framework dylib not found: {fw_dylib}")
        results["framework_endpoint_strings"] = []

    return results


# ---------------------------------------------------------------------------
# Check 4: Entitlements
# ---------------------------------------------------------------------------

def check_entitlements(verbose: bool) -> dict:
    section("CHECK 4 — Entitlements")
    results: dict = {}

    all_binaries = [DAEMON_BINARY] + RELATED_BINARIES
    for binary in all_binaries:
        path = Path(binary)
        if not path.exists():
            info(f"{path.name}  [not found]")
            results[binary] = {"status": "not_found"}
            continue

        rc, stdout, stderr = run(
            ["codesign", "-d", "--entitlements", ":-", str(path)],
            timeout=10.0,
        )
        output = stdout.strip() or stderr.strip()

        subsection(path.name)

        if rc != 0 and not output:
            warn(f"codesign failed for {path.name}")
            results[binary] = {"status": "failed"}
            continue

        results[binary] = {"status": "ok", "raw": output}

        # Extract interesting entitlements
        interesting_ents: list[str] = []
        for line in output.splitlines():
            if any(kw in line for kw in [
                "private", "accessoryupdat", "MobileAccessory",
                "fud", "uarp", "personali", "defaultClient",
                "com.apple.security", "sandbox", "task_for_pid",
                "com.apple.springboard", "driver",
            ]):
                interesting_ents.append(line.strip())

        if interesting_ents:
            ok(f"{path.name} — {len(interesting_ents)} interesting entitlements:")
            for e in interesting_ents:
                info(e)
        else:
            info(f"{path.name} — no UARP-specific entitlements found")

        if verbose:
            info("Full entitlement output:")
            for line in output.splitlines():
                info(f"  {line}")

        results[binary]["interesting"] = interesting_ents

    # Also check what holds the defaultClient access entitlement
    subsection("Who holds com.apple.private.MobileAccessoryUpdater.defaultClient.access")
    rc, stdout, _ = run(
        [
            "find", "/System/Library", "/usr/libexec", "/usr/bin",
            "-maxdepth", "6", "-type", "f",
            "-name", "*.dylib", "-prune",
            "-o", "-type", "f", "-print",
        ],
        timeout=20.0,
    )
    binaries_to_check = [
        b.strip() for b in stdout.splitlines()
        if b.strip() and not b.endswith(".dylib")
    ][:300]  # cap for speed

    target_ent = "MobileAccessoryUpdater.defaultClient.access"
    holders: list[str] = []
    for b in binaries_to_check:
        rc2, out2, _ = run(
            ["codesign", "-d", "--entitlements", ":-", b],
            timeout=3.0,
        )
        combined = (out2 + _).lower()
        if target_ent.lower() in combined:
            holders.append(b)

    if holders:
        ok(f"Entitlement holders for defaultClient.access:")
        for h in holders:
            info(h)
        results["defaultclient_ent_holders"] = holders
    else:
        info("No additional holders found (fudHelperAgent confirmed sole holder)")
        results["defaultclient_ent_holders"] = []

    return results


# ---------------------------------------------------------------------------
# Report
# ---------------------------------------------------------------------------

def write_report(
    filesystem: dict,
    logs: dict,
    binary: dict,
    entitlements: dict,
    out_dir: Path,
) -> tuple[Path, Path]:
    ts = datetime.now().strftime(TIMESTAMP_FORMAT)
    txt_path  = out_dir / f"uarp_precheck_{ts}.txt"
    json_path = out_dir / f"uarp_precheck_{ts}.json"
    sep = "=" * 70

    lines = [
        f"UARP Pre-PoC Environment Check  v{SCRIPT_VERSION}",
        f"Timestamp:  {datetime.now().isoformat()}",
        f"Host:       {os.uname().nodename}",
        f"uid/euid:   {os.getuid()}/{os.geteuid()}",
        "",
    ]

    # Summary of findings
    lines += [sep, "FINDINGS SUMMARY", sep]

    # Filesystem
    fs_hits = filesystem.get("/var/folders (UARP files)", [])
    recent  = filesystem.get("recent_files", [])
    lines.append(
        f"  Filesystem: "
        f"{len(fs_hits)} UARP files in /var/folders, "
        f"{len(recent)} recently modified files"
    )

    # Daemon logs
    log_lines = logs.get("lines", [])
    poc_hits  = logs.get("injected_payload_hits", [])
    lines.append(
        f"  Daemon logs: {len(log_lines)} lines captured"
        + (f"  *** {len(poc_hits)} POC PAYLOAD REFERENCES ***" if poc_hits else "")
    )

    # Binary
    ep_sels = binary.get("endpoint_selectors_found", [])
    fw_ep   = binary.get("framework_endpoint_strings", [])
    lines.append(
        f"  Binary: "
        f"{len(ep_sels)} endpoint protocol selectors, "
        f"{len(fw_ep)} framework endpoint strings"
    )

    # Entitlements
    holders = entitlements.get("defaultclient_ent_holders", [])
    lines.append(
        f"  Entitlements: defaultClient.access holders: "
        + (", ".join(Path(h).name for h in holders) if holders else "fudHelperAgent only (unconfirmed)")
    )

    # Endpoint selector list (the most actionable output)
    if ep_sels or fw_ep:
        lines += ["", sep, "!!! ENDPOINT PROTOCOL SELECTORS RECOVERED !!!", sep]
        all_ep = list(dict.fromkeys(ep_sels + fw_ep))
        lines.append("  Use these to build UARPEndpointControllerProtocol probe:")
        for s in all_ep:
            lines.append(f"    {s}")

    # PoC hits
    if poc_hits:
        lines += ["", sep, "!!! INJECTED PAYLOAD REFERENCED IN DAEMON LOGS !!!", sep]
        lines.append("  The daemon logged activity referencing our injected assetID/version.")
        lines.append("  This confirms the daemon ACTED on injected events.")
        for l in poc_hits:
            lines.append(f"    {l}")

    # Full sections
    lines += ["", sep, "FILESYSTEM DETAIL", sep]
    for path, data in filesystem.items():
        if isinstance(data, list):
            lines.append(f"  {path}: {len(data)} entries")
            for e in data[:10]:
                lines.append(f"    {e}")
        elif isinstance(data, dict):
            lines.append(
                f"  {path}: status={data.get('status', '?')}  "
                f"entries={data.get('entry_count', 0)}"
            )
            for e in data.get("entries", [])[:10]:
                lines.append(f"    {e}")

    lines += ["", sep, "DAEMON LOG LINES", sep]
    for l in log_lines[:100]:
        lines.append(f"  {l}")
    if len(log_lines) > 100:
        lines.append(f"  ... {len(log_lines) - 100} more lines in JSON report")

    lines += ["", sep, "BINARY STRINGS BY GROUP", sep]
    for group, strings in binary.get("strings_by_group", {}).items():
        lines.append(f"\n  [{group.upper()}]")
        for s in strings[:20]:
            lines.append(f"    {s}")

    lines += ["", sep, "ENTITLEMENT DETAIL", sep]
    for binary_path, data in entitlements.items():
        if isinstance(data, dict) and "interesting" in data:
            lines.append(f"\n  {Path(binary_path).name}:")
            for e in data["interesting"]:
                lines.append(f"    {e}")

    txt_path.write_text("\n".join(lines), encoding="utf-8")

    combined = {
        "filesystem":   filesystem,
        "daemon_logs":  logs,
        "binary":       binary,
        "entitlements": entitlements,
    }
    json_path.write_text(
        json.dumps(combined, indent=2, default=str), encoding="utf-8"
    )
    return txt_path, json_path


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

def parse_args() -> argparse.Namespace:
    # Default: since last probe run (probe ran at 16:48:42 per transcript)
    default_since = (
        datetime.now() - timedelta(hours=2)
    ).strftime("%Y-%m-%d %H:%M:%S")

    p = argparse.ArgumentParser(
        description="UARP pre-PoC environment check",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__,
    )
    p.add_argument(
        "--since",
        default=default_since,
        metavar="DATETIME",
        help=f"Daemon log start time (default: 2h ago = {default_since})",
    )
    p.add_argument(
        "--skip-fs",         action="store_true", help="Skip filesystem check"
    )
    p.add_argument(
        "--skip-logs",       action="store_true", help="Skip daemon log check"
    )
    p.add_argument(
        "--skip-binary",     action="store_true", help="Skip binary analysis"
    )
    p.add_argument(
        "--skip-entitlements", action="store_true", help="Skip entitlement check"
    )
    p.add_argument(
        "--output-dir", type=Path, default=OUTPUT_DIR,
    )
    p.add_argument("--verbose", "-v", action="store_true")
    return p.parse_args()


def main() -> int:
    args = parse_args()

    print(f"\n{'=' * 70}")
    print(f"  UARP Pre-PoC Environment Check  v{SCRIPT_VERSION}")
    print(f"  uid={os.getuid()}  euid={os.geteuid()}")
    print(f"  log since: {args.since}")
    print(f"{'=' * 70}")

    filesystem   = check_filesystem(args.verbose)   if not args.skip_fs   else {}
    logs         = check_daemon_logs(args.since, args.verbose) \
                                                     if not args.skip_logs else {}
    binary       = check_binary(args.verbose)       if not args.skip_binary else {}
    entitlements = check_entitlements(args.verbose) \
                                                     if not args.skip_entitlements else {}

    args.output_dir.mkdir(parents=True, exist_ok=True)
    txt, jsn = write_report(filesystem, logs, binary, entitlements, args.output_dir)

    print(f"\n{'=' * 70}")
    print(f"  Report:  {txt}")
    print(f"  JSON:    {jsn}")
    print(f"{'=' * 70}\n")

    # Print the most actionable finding to stdout regardless of verbose
    ep_sels = binary.get("endpoint_selectors_found", [])
    fw_ep   = binary.get("framework_endpoint_strings", [])
    poc_hits = logs.get("injected_payload_hits", [])

    if poc_hits:
        print("!!! CRITICAL: daemon logs reference injected payload — "
              "daemon ACTED on injection !!!")
        for h in poc_hits:
            print(f"  {h}")

    all_ep = list(dict.fromkeys(ep_sels + fw_ep))
    if all_ep:
        print(f"\n[+] {len(all_ep)} endpoint protocol selectors recovered.")
        print("    Use these to build the endpoint.control probe.\n")

    return 0


if __name__ == "__main__":
    sys.exit(main())