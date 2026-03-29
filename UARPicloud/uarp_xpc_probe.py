#!/usr/bin/env python3
"""
uarp_xpc_probe.py — UARP / MobileAccessoryUpdater XPC Surface Probe
=====================================================================
Version 2.0.0 — zero external dependencies (no pyobjc required)

Target:  macOS (Apple Silicon, bone-stock SIP+AMFI enabled)
Context: uid=501, no entitlements, no injected dylibs
Requires: Python 3.6+, clang (ships with Xcode CLT), standard macOS tools

Strategy
--------
  Phase 1  — launchctl bootstrap registry scan
  Phase 2  — Compile + run ObjC XPC liveness probe (no pyobjc)
  Phase 3  — IORegistry coprocessor scan (ioreg, no privesc)
  Phase 4  — Darwin notification registration check (notifyutil)
  Phase 5  — Binary static analysis (nm / strings on framework + daemon)
  Phase 6  — Report generation (.txt + .json)

XPC connection behaviour taxonomy
----------------------------------
  OPEN          alive > timeout -> no immediate auth gate
  AUTH_GATE     invalidated immediately -> entitlement / audit-token check
  INTERRUPTED   interrupted before timeout -> daemon accepted, closed transport
  NO_SERVICE    bootstrap lookup failed
  COMPILE_ERR   ObjC helper failed to compile
  EXCEPTION     unexpected error

Usage
-----
  python3 uarp_xpc_probe.py [--verbose] [--skip-ioreg] [--timeout SECONDS]

Output
------
  ~/uarp_xpc_probe_<timestamp>.txt
  ~/uarp_xpc_probe_<timestamp>.json
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field, asdict
from datetime import datetime
from pathlib import Path
from typing import Optional

# ---------------------------------------------------------------------------
# Constants
# ---------------------------------------------------------------------------

SCRIPT_VERSION = "2.0.0"

FRAMEWORK_PATHS = [
    "/System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework",
    "/System/Library/PrivateFrameworks/UARPKit.framework",
    "/System/Library/PrivateFrameworks/UARPUpdaterService.framework",
    "/System/Library/PrivateFrameworks/UARPAssetManager.framework",
]

# XPC service names grouped by expected access tier
XPC_SERVICES: dict[str, list[str]] = {
    "open": [
        "com.apple.accessoryupdater.uarp",
        "com.apple.accessoryupdater.uarp.standaloneCommandListener",
        "com.apple.accessoryupdater.observer",
        "com.apple.mobileaccessoryupdater",
        "com.apple.MobileAccessoryUpdater",
        "com.apple.accessoryupdaterd",
        "com.apple.uarp",
        "com.apple.uarp.database",
    ],
    "entitled": [
        "com.apple.MobileAccessoryUpdater.defaultClient",
        "com.apple.MobileAccessoryUpdater.defaultClient.restartPending",
        "com.apple.accessoryupdater.launchauhelper.entitled",
        "com.apple.MobileAccessoryUpdater.auInstaller",
        "com.apple.MobileAccessoryUpdater.auInstallerLaunch",
        "com.apple.MobileAccessoryUpdater.auInstallerStaged",
        "com.apple.accessoryupdater.launchauhelper",
        "com.apple.accessoryupdater.auhelper",
    ],
    "internal": [
        "com.apple.uarp.staging",
        "com.apple.uarp.staging.beta",
        "com.apple.uarp.staging.uat",
        "com.apple.uarp.beta",
        "com.apple.uarp.uat",
        "com.apple.uarp.embedded",
    ],
    "helper": [
        "com.apple.fud.personalizer",
        "com.apple.fud.statemachine",
        "com.apple.fud.eaOverHID.queue",
        "com.apple.accessoryupdater.eaoverhid.queue",
    ],
    "aam": [
        "com.apple.aam.uarpAssetManager",
        "com.apple.aam.uarpAssetManager.delegate",
        "com.apple.aam.uarpMobileAssetManager.queue",
        "com.apple.aam.UARPSoftwareUpdatePrefManager",
        "com.apple.aam.UARPSoftwareUpdatePrefManager.delegate",
        "com.apple.MobileAsset.UARP",
    ],
}

DARWIN_NOTIFICATIONS = [
    "com.apple.fud.updateAvailable",
    "com.apple.fud.updateCompleted",
    "com.apple.fud.updateFailed",
    "com.apple.fud.updateInterrupted",
    "com.apple.fud.updateResumed",
    "com.apple.fud.updateStarted",
    "com.apple.accessoryUpdater.uarp.firmareUpdateApplied",
    "com.apple.accessoryUpdater.uarp.urgentFirmwareUpdateApplied",
    "com.apple.accessoryUpdater.uarp.periodicFirmwareCheck",
    "com.apple.accessoryUpdater.uarp.supportedAccessoriesMetadataAvailable",
    "com.apple.accessoryUpdater.uarp.attestationCertificatesAvailable",
    "com.apple.SoftwareUpdate.ExternalUpdateConsentReceived",
    "com.apple.uarp.disabledConsent.complete",
    "com.apple.uarp.disabledConsent.start",
]

IOREG_SEARCH_TERMS = [
    "UARP", "FUD", "AccessoryUpdater", "MobileAccessory",
    "AirPods", "Pencil", "MagSafe", "USBPowerDelivery",
]

BINARIES_TO_INSPECT = [
    "/System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/Versions/A/MobileAccessoryUpdater",
    "/System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/Support/fudHelperAgent",
    "/usr/libexec/accessoryupdaterd",
    "/System/Library/PrivateFrameworks/UARPKit.framework/Versions/A/UARPKit",
]

LIVENESS_TIMEOUT_SECONDS = 3.0
OUTPUT_DIR = Path.cwd() / "logs"
TIMESTAMP_FORMAT = "%Y%m%d_%H%M%S"

# ---------------------------------------------------------------------------
# ObjC XPC probe helper source
# ---------------------------------------------------------------------------
#
# Compiled at runtime via clang. Reads service names from argv, opens
# NSXPCConnection to each, classifies result, prints structured output.
#
# Output format per service:
#   SERVICE_NAME|STATE|ELAPSED_MS|NOTE
# STATE in: OPEN, AUTH_GATE, INTERRUPTED, NO_SERVICE

OBJC_PROBE_SOURCE = r"""
#import <Foundation/Foundation.h>

static double g_timeout_ms = 3000.0;

static void probe_service(NSString *serviceName) {
    __block NSString *state = @"UNKNOWN";
    __block NSString *note  = @"";
    __block double elapsed  = 0.0;

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    NSDate *startTime = [NSDate date];

    NSXPCConnection *conn =
        [[NSXPCConnection alloc] initWithMachServiceName:serviceName
                                                 options:0];
    if (!conn) {
        printf("%s|NO_SERVICE|0|initWithMachServiceName returned nil\n",
               [serviceName UTF8String]);
        return;
    }

    conn.invalidationHandler = ^{
        elapsed = -[startTime timeIntervalSinceNow] * 1000.0;
        state   = @"AUTH_GATE";
        note    = @"invalidated immediately";
        dispatch_semaphore_signal(sem);
    };

    conn.interruptionHandler = ^{
        elapsed = -[startTime timeIntervalSinceNow] * 1000.0;
        state   = @"INTERRUPTED";
        note    = @"daemon closed transport - protocol expected";
        dispatch_semaphore_signal(sem);
    };

    [conn resume];

    dispatch_time_t deadline = dispatch_time(
        DISPATCH_TIME_NOW,
        (int64_t)(g_timeout_ms * NSEC_PER_MSEC));
    long fired = dispatch_semaphore_wait(sem, deadline);

    if (fired != 0) {
        elapsed = -[startTime timeIntervalSinceNow] * 1000.0;
        state   = @"OPEN";
        note    = [NSString stringWithFormat:@"alive after %.0fms timeout",
                   g_timeout_ms];
    }

    [conn invalidate];
    conn = nil;

    printf("%s|%s|%.0f|%s\n",
           [serviceName UTF8String],
           [state UTF8String],
           elapsed,
           [note UTF8String]);
    fflush(stdout);

    [NSThread sleepForTimeInterval:0.15];
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        if (argc < 3) {
            fprintf(stderr,
                "Usage: %s <timeout_ms> <svc> [<svc> ...]\n", argv[0]);
            return 1;
        }
        g_timeout_ms = atof(argv[1]);
        if (g_timeout_ms <= 0.0) g_timeout_ms = 3000.0;
        for (int i = 2; i < argc; i++) {
            NSString *name = [NSString stringWithUTF8String:argv[i]];
            probe_service(name);
        }
    }
    return 0;
}
"""

# ---------------------------------------------------------------------------
# Data model
# ---------------------------------------------------------------------------

@dataclass
class EndpointResult:
    service_name: str
    tier: str
    state: str = "UNKNOWN"
    elapsed_ms: float = 0.0
    note: str = ""


@dataclass
class NotificationResult:
    name: str
    registered: bool
    fired: bool = False


@dataclass
class IORegistryEntry:
    search_term: str
    matches: list[str] = field(default_factory=list)


@dataclass
class BinaryInspection:
    path: str
    exists: bool
    uarp_symbols: list[str] = field(default_factory=list)
    entitlements: list[str] = field(default_factory=list)
    xpc_services: list[str] = field(default_factory=list)


@dataclass
class ProbeReport:
    script_version: str = SCRIPT_VERSION
    timestamp: str = ""
    hostname: str = ""
    os_version: str = ""
    hw_model: str = ""
    uid: int = 0
    euid: int = 0
    python_version: str = ""
    launchctl_lines: list[str] = field(default_factory=list)
    endpoint_results: list[EndpointResult] = field(default_factory=list)
    notification_results: list[NotificationResult] = field(default_factory=list)
    ioreg_results: list[IORegistryEntry] = field(default_factory=list)
    binary_inspections: list[BinaryInspection] = field(default_factory=list)
    summary: dict = field(default_factory=dict)


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------

def run(args: list[str], timeout: float = 15.0,
        input_text: Optional[str] = None) -> tuple[int, str, str]:
    try:
        r = subprocess.run(
            args, capture_output=True, text=True,
            timeout=timeout, input=input_text,
        )
        return r.returncode, r.stdout, r.stderr
    except subprocess.TimeoutExpired:
        return -1, "", f"timeout after {timeout}s"
    except FileNotFoundError:
        return -1, "", f"not found: {args[0]}"
    except Exception as e:
        return -1, "", str(e)


def banner(text: str) -> str:
    line = "=" * 70
    return f"\n{line}\n  {text}\n{line}"


def log(msg: str, v: bool = False, verbose: bool = False) -> None:
    if v and not verbose:
        return
    ts = datetime.now().strftime("%H:%M:%S.%f")[:-3]
    print(f"[{ts}] {msg}")


# ---------------------------------------------------------------------------
# Phase 1: launchctl scan
# ---------------------------------------------------------------------------

def phase_launchctl(verbose: bool = False) -> list[str]:
    log(banner("Phase 1 - launchctl Bootstrap Scan"))
    results: list[str] = []
    terms = ["uarp", "accessoryupdat", "fud.", "mobileaccessory", "aam.uarp"]
    uid = os.getuid()

    for domain in (f"system", f"gui/{uid}"):
        rc, stdout, stderr = run(["launchctl", "print", domain], timeout=20.0)
        if rc != 0:
            log(f"  launchctl print {domain}: {stderr.strip()}", v=True, verbose=verbose)
            continue
        for line in stdout.splitlines():
            ll = line.lower()
            if any(t in ll for t in terms):
                results.append(line.strip())
                log(f"  FOUND  {line.strip()}")

    # Detailed print for accessoryupdaterd
    rc, stdout, _ = run(
        ["launchctl", "print", "system/com.apple.accessoryupdaterd"], timeout=10.0
    )
    if rc == 0:
        log(f"\n  accessoryupdaterd detail (key fields):")
        for line in stdout.splitlines():
            kws = ("pid =", "state =", "program =", "mach-services", "bundle-id")
            if any(k in line.lower() for k in kws):
                log(f"    {line.strip()}")

    log(f"\n  Total entries found: {len(results)}")
    return results


# ---------------------------------------------------------------------------
# Phase 2: compile ObjC helper + run XPC probes
# ---------------------------------------------------------------------------

def compile_objc_helper(src: str, out_path: str) -> tuple[bool, str]:
    """Compile the ObjC XPC probe helper. Returns (success, error_message)."""
    with tempfile.NamedTemporaryFile(suffix=".m", mode="w", delete=False) as f:
        f.write(src)
        src_path = f.name

    rc, stdout, stderr = run(
        [
            "clang",
            "-fobjc-arc",
            "-framework", "Foundation",
            "-o", out_path,
            src_path,
            "-O0",
        ],
        timeout=30.0,
    )
    os.unlink(src_path)

    if rc != 0:
        return False, stderr.strip()
    return True, ""


def parse_probe_output(stdout: str, tier_map: dict[str, str]) -> list[EndpointResult]:
    """Parse SERVICE|STATE|ELAPSED_MS|NOTE lines."""
    results = []
    for line in stdout.strip().splitlines():
        parts = line.split("|", 3)
        if len(parts) < 4:
            continue
        svc, state, elapsed_str, note = parts
        svc = svc.strip()
        try:
            elapsed = float(elapsed_str)
        except ValueError:
            elapsed = 0.0
        results.append(EndpointResult(
            service_name=svc,
            tier=tier_map.get(svc, "?"),
            state=state.strip(),
            elapsed_ms=elapsed,
            note=note.strip(),
        ))
    return results


def phase_xpc_probe(
    timeout_seconds: float = LIVENESS_TIMEOUT_SECONDS,
    verbose: bool = False,
) -> list[EndpointResult]:
    log(banner("Phase 2 - XPC Endpoint Liveness Probe (compiled ObjC)"))

    # Build tier map and flat service list
    tier_map: dict[str, str] = {}
    all_services: list[str] = []
    for tier, services in XPC_SERVICES.items():
        for svc in services:
            tier_map[svc] = tier
            all_services.append(svc)

    # Compile helper to a temp file
    with tempfile.NamedTemporaryFile(suffix="_uarp_probe", delete=False) as f:
        helper_path = f.name

    log("  Compiling ObjC XPC probe helper via clang...")
    ok, err = compile_objc_helper(OBJC_PROBE_SOURCE, helper_path)
    if not ok:
        log(f"  COMPILE ERROR:\n{err}")
        os.unlink(helper_path)
        return [
            EndpointResult(
                service_name=svc,
                tier=tier_map.get(svc, "?"),
                state="COMPILE_ERR",
                note=err[:120],
            )
            for svc in all_services
        ]

    log("  Compiled OK.")

    timeout_ms = int(timeout_seconds * 1000)
    total = len(all_services)
    log(f"  Probing {total} endpoints (timeout={timeout_seconds}s each)...")
    log(f"  Estimated wall-clock: ~{total * (timeout_seconds + 0.25):.0f}s worst-case")

    all_results: list[EndpointResult] = []
    batch_size = 6

    for batch_start in range(0, total, batch_size):
        batch = all_services[batch_start:batch_start + batch_size]
        batch_timeout = timeout_seconds * len(batch) + 15.0
        rc, stdout, stderr = run(
            [helper_path, str(timeout_ms)] + batch,
            timeout=batch_timeout,
        )

        if rc not in (0, 1) and not stdout.strip():
            log(f"  Helper error on batch {batch_start}: {stderr.strip()[:80]}")
            for svc in batch:
                all_results.append(EndpointResult(
                    service_name=svc,
                    tier=tier_map.get(svc, "?"),
                    state="EXCEPTION",
                    note=stderr.strip()[:80],
                ))
            continue

        batch_results = parse_probe_output(stdout, tier_map)
        result_map = {r.service_name: r for r in batch_results}

        for svc in batch:
            if svc in result_map:
                r = result_map[svc]
                all_results.append(r)
                indicator = {
                    "OPEN":       "OK   OPEN         <- INVESTIGATE",
                    "AUTH_GATE":  "NO   AUTH_GATE",
                    "INTERRUPTED":"~~   INTERRUPTED  <- PROTOCOL EXPECTED",
                    "NO_SERVICE": "--   NO_SERVICE",
                }.get(r.state, f"?? {r.state}")
                log(f"  [{r.tier:9s}]  {indicator:38s}  {svc}")
                if r.note and verbose:
                    log(f"               {r.note}")
            else:
                all_results.append(EndpointResult(
                    service_name=svc,
                    tier=tier_map.get(svc, "?"),
                    state="UNKNOWN",
                    note="no output from helper",
                ))

        pct = min(100, int((batch_start + len(batch)) / total * 100))
        log(f"  [{pct:3d}%]  batch {batch_start + 1}-{batch_start + len(batch)} done",
            v=True, verbose=verbose)

    try:
        os.unlink(helper_path)
    except OSError:
        pass

    open_count = sum(1 for r in all_results if r.state == "OPEN")
    interrupted_count = sum(1 for r in all_results if r.state == "INTERRUPTED")
    log(f"\n  Done.  OPEN={open_count}  INTERRUPTED={interrupted_count}")
    return all_results


# ---------------------------------------------------------------------------
# Phase 3: IORegistry scan
# ---------------------------------------------------------------------------

def phase_ioreg(skip: bool = False, verbose: bool = False) -> list[IORegistryEntry]:
    log(banner("Phase 3 - IORegistry Coprocessor Inventory"))
    results = []

    if skip:
        log("  Skipped (--skip-ioreg)")
        return results

    log("  Dumping IORegistry (may take a moment)...")
    rc, stdout, stderr = run(
        ["ioreg", "-r", "-c", "IOService", "-l", "-w", "0"],
        timeout=45.0,
    )
    if rc != 0:
        log(f"  ioreg failed: {stderr.strip()}")
        return results

    lines = stdout.splitlines()
    log(f"  Loaded {len(lines):,} ioreg lines.")

    for term in IOREG_SEARCH_TERMS:
        matches = [l.strip() for l in lines if term.lower() in l.lower()]
        entry = IORegistryEntry(search_term=term, matches=matches[:50])
        results.append(entry)
        if matches:
            log(f"  {term:30s}  {len(matches)} matches")
            if verbose:
                for m in matches[:5]:
                    log(f"    {m}")
        else:
            log(f"  {term:30s}  0 matches", v=True, verbose=verbose)

    # Targeted UARP node
    rc, out, _ = run(["ioreg", "-r", "-n", "UARP", "-w", "0"], timeout=10.0)
    if rc == 0 and out.strip():
        log(f"\n  Direct UARP node query:")
        for l in out.splitlines()[:20]:
            log(f"    {l}")

    return results


# ---------------------------------------------------------------------------
# Phase 4: Darwin notification probe
# ---------------------------------------------------------------------------

def phase_notifications(verbose: bool = False) -> list[NotificationResult]:
    log(banner("Phase 4 - Darwin Notification Probe (notifyutil)"))
    results = []

    rc, _, _ = run(["which", "notifyutil"])
    if rc != 0:
        log("  notifyutil not found - skipping")
        for name in DARWIN_NOTIFICATIONS:
            results.append(NotificationResult(name=name, registered=False))
        return results

    for name in DARWIN_NOTIFICATIONS:
        # notifyutil -g queries the uint64 state of a notification name.
        # Exit code 0 = name exists in the notification system.
        rc, stdout, stderr = run(["notifyutil", "-g", name], timeout=3.0)
        registered = (rc == 0)
        result = NotificationResult(name=name, registered=registered)
        results.append(result)
        status = "REGISTERED  " if registered else "UNREGISTERED"
        log(f"  {status}  {name}",
            v=(not registered), verbose=verbose)

    # Brief listen window
    log("\n  Listening 3s for spontaneous notification activity...")
    rc, stdout, _ = run(
        ["notifyutil", "-1"] + DARWIN_NOTIFICATIONS,
        timeout=5.0,
    )
    if rc == 0 and stdout.strip():
        for r in results:
            if r.name in stdout:
                r.fired = True
                log(f"  FIRED  {r.name}")

    reg = sum(1 for r in results if r.registered)
    log(f"\n  Registered: {reg}/{len(results)}")
    return results


# ---------------------------------------------------------------------------
# Phase 5: Binary static analysis
# ---------------------------------------------------------------------------

def phase_binary_analysis(verbose: bool = False) -> list[BinaryInspection]:
    log(banner("Phase 5 - Binary Static Analysis (nm + strings + codesign)"))
    results = []

    for path in BINARIES_TO_INSPECT:
        p = Path(path)
        insp = BinaryInspection(path=path, exists=p.exists())
        if not p.exists():
            log(f"  NOT FOUND  {p.name}", v=True, verbose=verbose)
            results.append(insp)
            continue

        log(f"\n  {p.name}")

        # nm - UARP/FUD symbols
        rc, stdout, _ = run(["nm", "-arch", "arm64", str(p)], timeout=20.0)
        if rc == 0:
            syms = [
                l.strip() for l in stdout.splitlines()
                if "UARP" in l or "uarp" in l.lower()
                or "FUD" in l or "Fud" in l
            ]
            insp.uarp_symbols = syms[:40]
            log(f"    nm UARP/FUD symbols:  {len(syms)}")
            if verbose:
                for s in syms[:10]:
                    log(f"      {s}")

        # codesign - entitlements
        rc, stdout, _ = run(
            ["codesign", "-d", "--entitlements", "-", str(p)], timeout=10.0
        )
        if rc == 0 and stdout.strip():
            ent_lines = [
                l.strip() for l in stdout.splitlines()
                if l.strip() and l.strip() not in (
                    "<dict>", "</dict>", "<plist", "</plist>",
                ) and not l.strip().startswith("<?")
                and not l.strip().startswith("<!")
            ]
            insp.entitlements = ent_lines[:30]
            log(f"    Entitlements ({len(ent_lines)} lines):")
            for l in ent_lines[:12]:
                log(f"      {l}")

        # strings - XPC service names
        rc, stdout, _ = run(
            ["strings", "-arch", "arm64", str(p)], timeout=20.0
        )
        if rc == 0:
            xpc = sorted(set(
                l.strip() for l in stdout.splitlines()
                if l.startswith("com.apple.") and (
                    "uarp" in l.lower()
                    or "accessoryupdat" in l.lower()
                    or "fud" in l.lower()
                    or "mobileaccessory" in l.lower()
                )
            ))
            insp.xpc_services = xpc[:30]
            if xpc:
                log(f"    XPC service strings: {len(xpc)}")
                if verbose:
                    for x in xpc[:10]:
                        log(f"      {x}")

        results.append(insp)

    return results


# ---------------------------------------------------------------------------
# System info
# ---------------------------------------------------------------------------

def sysinfo() -> dict[str, str]:
    info: dict[str, str] = {}
    for cmd, key in [
        (["sw_vers", "-productVersion"], "os_version"),
        (["hostname"], "hostname"),
        (["sysctl", "-n", "hw.model"], "hw_model"),
        (["sysctl", "-n", "machdep.cpu.brand_string"], "cpu"),
    ]:
        rc, out, _ = run(cmd, timeout=5.0)
        info[key] = out.strip() if rc == 0 else "unknown"
    return info


# ---------------------------------------------------------------------------
# Summary
# ---------------------------------------------------------------------------

def build_summary(report: ProbeReport) -> dict:
    ers = report.endpoint_results
    counts: dict[str, int] = {}
    for r in ers:
        counts[r.state] = counts.get(r.state, 0) + 1

    open_eps = [r.service_name for r in ers if r.state == "OPEN"]
    int_eps  = [r.service_name for r in ers if r.state == "INTERRUPTED"]

    findings = (
        [f"OPEN endpoint: {e}" for e in open_eps]
        + [f"INTERRUPTED (protocol expected): {e}" for e in int_eps]
    )

    return {
        "total_endpoints": len(ers),
        "state_counts": counts,
        "open_endpoints": open_eps,
        "interrupted_endpoints": int_eps,
        "notifications_registered": sum(
            1 for n in report.notification_results if n.registered
        ),
        "notifications_fired": sum(
            1 for n in report.notification_results if n.fired
        ),
        "priority_findings": findings,
    }


# ---------------------------------------------------------------------------
# Report output
# ---------------------------------------------------------------------------

def write_reports(report: ProbeReport, out_dir: Path) -> tuple[Path, Path]:
    ts = datetime.now().strftime(TIMESTAMP_FORMAT)
    txt_path  = out_dir / f"uarp_xpc_probe_{ts}.txt"
    json_path = out_dir / f"uarp_xpc_probe_{ts}.json"

    sep = "=" * 70
    lines: list[str] = [
        f"UARP XPC Probe Report  v{report.script_version}",
        f"Timestamp:   {report.timestamp}",
        f"Host:        {report.hostname}",
        f"OS:          {report.os_version}  ({report.hw_model})",
        f"uid/euid:    {report.uid}/{report.euid}",
        "",
    ]

    lines += [sep, "BOOTSTRAP REGISTRY", sep]
    lines += [f"  {l}" for l in report.launchctl_lines] or ["  (none found)"]

    lines += ["", sep, "XPC ENDPOINT RESULTS", sep]
    for state in (
        "OPEN", "INTERRUPTED", "AUTH_GATE", "NO_SERVICE",
        "COMPILE_ERR", "EXCEPTION", "UNKNOWN",
    ):
        subset = [r for r in report.endpoint_results if r.state == state]
        if not subset:
            continue
        lines.append(f"\n  [{state}]")
        for r in subset:
            lines.append(
                f"    {r.tier:9s}  {r.elapsed_ms:6.0f}ms  {r.service_name}"
            )
            if r.note:
                lines.append(f"               {r.note}")

    lines += ["", sep, "DARWIN NOTIFICATIONS", sep]
    for n in report.notification_results:
        if n.fired:
            status = "FIRED      "
        elif n.registered:
            status = "REGISTERED "
        else:
            status = "UNREGISTERED"
        lines.append(f"  {status}  {n.name}")

    lines += ["", sep, "IOREG MATCHES", sep]
    for entry in report.ioreg_results:
        if entry.matches:
            lines.append(f"\n  [{entry.search_term}]  {len(entry.matches)} matches")
            lines += [f"    {m}" for m in entry.matches[:10]]

    lines += ["", sep, "BINARY ANALYSIS", sep]
    for b in report.binary_inspections:
        name = Path(b.path).name
        if not b.exists:
            lines.append(f"\n  NOT FOUND  {b.path}")
            continue
        lines.append(f"\n  {name}")
        lines.append(f"    UARP/FUD symbols:  {len(b.uarp_symbols)}")
        lines.append(f"    XPC strings:       {len(b.xpc_services)}")
        if b.entitlements:
            lines.append("    Entitlements:")
            lines += [f"      {e}" for e in b.entitlements[:10]]
        if b.xpc_services:
            lines.append("    XPC services found in binary:")
            lines += [f"      {x}" for x in b.xpc_services[:10]]

    lines += ["", sep, "SUMMARY", sep]
    s = report.summary
    lines.append(f"  Total endpoints:   {s.get('total_endpoints', 0)}")
    for state, count in sorted(s.get("state_counts", {}).items()):
        lines.append(f"  {state:20s}  {count}")
    lines.append(
        f"  Notifications registered:  {s.get('notifications_registered', 0)}"
    )
    lines.append("")
    findings = s.get("priority_findings", [])
    if findings:
        lines.append("  PRIORITY FINDINGS:")
        for f_ in findings:
            lines.append(f"    * {f_}")
    else:
        lines.append("  No OPEN or INTERRUPTED endpoints detected from uid=501.")

    txt_path.write_text("\n".join(lines), encoding="utf-8")
    json_path.write_text(
        json.dumps(asdict(report), indent=2, default=str), encoding="utf-8"
    )
    return txt_path, json_path


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(
        description="UARP XPC surface probe - zero pip deps, uid=501 bone-stock macOS",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__,
    )
    p.add_argument("--verbose", "-v", action="store_true",
                   help="Enable verbose output")
    p.add_argument("--skip-ioreg", action="store_true",
                   help="Skip IORegistry scan")
    p.add_argument("--timeout", type=float, default=LIVENESS_TIMEOUT_SECONDS,
                   metavar="SECONDS",
                   help=f"XPC liveness timeout (default: {LIVENESS_TIMEOUT_SECONDS}s)")
    p.add_argument("--output-dir", type=Path, default=OUTPUT_DIR,
                   metavar="DIR")
    return p.parse_args()


def main() -> int:
    args = parse_args()
    v = args.verbose

    print(f"\n{'=' * 70}")
    print(f"  UARP XPC Surface Probe  v{SCRIPT_VERSION}  (zero pip dependencies)")
    print(f"  uid={os.getuid()}  euid={os.geteuid()}"
          f"  timeout={args.timeout}s  verbose={v}")
    print(f"{'=' * 70}\n")

    si = sysinfo()
    log(f"Host:   {si['hostname']}")
    log(f"OS:     {si['os_version']}")
    log(f"Model:  {si['hw_model']}")
    log(f"CPU:    {si['cpu']}")

    report = ProbeReport(
        timestamp=datetime.now().isoformat(),
        hostname=si["hostname"],
        os_version=si["os_version"],
        hw_model=si["hw_model"],
        uid=os.getuid(),
        euid=os.geteuid(),
        python_version=sys.version,
    )

    report.launchctl_lines      = phase_launchctl(verbose=v)
    report.endpoint_results     = phase_xpc_probe(args.timeout, verbose=v)
    report.ioreg_results        = phase_ioreg(skip=args.skip_ioreg, verbose=v)
    report.notification_results = phase_notifications(verbose=v)
    report.binary_inspections   = phase_binary_analysis(verbose=v)
    report.summary              = build_summary(report)

    log(banner("RESULTS SUMMARY"))
    sc = report.summary.get("state_counts", {})
    log(f"  Endpoints:    {report.summary.get('total_endpoints', 0)}")
    log(f"  OPEN:         {sc.get('OPEN', 0)}   <- primary targets")
    log(f"  INTERRUPTED:  {sc.get('INTERRUPTED', 0)}   <- protocol expected")
    log(f"  AUTH_GATE:    {sc.get('AUTH_GATE', 0)}")
    log(f"  NO_SERVICE:   {sc.get('NO_SERVICE', 0)}")
    for finding in report.summary.get("priority_findings", []):
        log(f"  * {finding}")

    args.output_dir.mkdir(parents=True, exist_ok=True)
    txt, jsn = write_reports(report, args.output_dir)
    log(f"\n  Report:  {txt}")
    log(f"  JSON:    {jsn}\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
