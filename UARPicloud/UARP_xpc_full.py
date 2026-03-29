#!/usr/bin/env python3
"""
uarp_xpc_probe.py — UARP / MobileAccessoryUpdater XPC Surface Probe
=====================================================================
Target:  macOS (Apple Silicon, bone-stock SIP+AMFI enabled)
Context: uid=501 user-space, no entitlements, no injected dylibs
Purpose: Map reachable XPC endpoints in the UARP subsystem and
         characterise each by its authentication/entitlement posture
         without triggering sandbox kills or sending protocol messages.

Probe strategy
--------------
Phase 1 — Bootstrap registry scan (launchctl / lsregister)
Phase 2 — Framework load + runtime class/protocol inventory delta
Phase 3 — XPC connection liveness test per candidate endpoint
Phase 4 — Entitlement posture fingerprinting via connection behaviour
Phase 5 — IORegistry coprocessor inventory (ioreg, no privesc needed)
Phase 6 — Report generation

Connection behaviour taxonomy
------------------------------
  OPEN          — connection stays alive > LIVENESS_TIMEOUT_SECONDS
  AUTH_GATE     — invalidated immediately (audit token / entitlement check)
  INTERRUPTED   — daemon closed transport (protocol expected but rejected)
  NO_SERVICE    — bootstrap lookup failed (service not registered)
  EXCEPTION     — Python/ObjC layer error before any IPC

All findings written to:
  ~/uarp_xpc_probe_<timestamp>.txt  (human-readable)
  ~/uarp_xpc_probe_<timestamp>.json (machine-readable)

Usage
-----
  python3 uarp_xpc_probe.py [--verbose] [--skip-ioreg] [--timeout SECONDS]

Requirements
------------
  pip3 install pyobjc-core pyobjc-framework-Cocoa
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
import threading
import time
from dataclasses import dataclass, field, asdict
from datetime import datetime
from pathlib import Path
from typing import Optional

# ---------------------------------------------------------------------------
# Constants — no magic literals in logic below
# ---------------------------------------------------------------------------

SCRIPT_VERSION: str = "1.0.0"

# Frameworks to attempt loading, in dependency order
FRAMEWORK_PATHS: list[str] = [
    "/System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework",
    "/System/Library/PrivateFrameworks/UARPKit.framework",
    "/System/Library/PrivateFrameworks/UARPUpdaterService.framework",
    "/System/Library/PrivateFrameworks/UARPAssetManager.framework",
]

# All known UARP / accessoryupdater XPC service names harvested from
# the probe output (section 8).  Divided into tiers based on expected
# entitlement requirements so we can validate the model.
XPC_SERVICES_TIER_OPEN: list[str] = [
    # No explicit entitlement gate observed in strings
    "com.apple.accessoryupdater.uarp",
    "com.apple.accessoryupdater.uarp.standaloneCommandListener",
    "com.apple.accessoryupdater.observer",
    "com.apple.mobileaccessoryupdater",
    "com.apple.MobileAccessoryUpdater",
    "com.apple.accessoryupdaterd",
    "com.apple.uarp",
    "com.apple.uarp.database",
]

XPC_SERVICES_TIER_ENTITLED: list[str] = [
    # Observed behind entitlement gate in binary strings
    "com.apple.MobileAccessoryUpdater.defaultClient",
    "com.apple.MobileAccessoryUpdater.defaultClient.restartPending",
    "com.apple.accessoryupdater.launchauhelper.entitled",
    "com.apple.MobileAccessoryUpdater.auInstaller",
    "com.apple.MobileAccessoryUpdater.auInstallerLaunch",
    "com.apple.MobileAccessoryUpdater.auInstallerStaged",
    "com.apple.accessoryupdater.launchauhelper",
    "com.apple.accessoryupdater.auhelper",
]

XPC_SERVICES_TIER_INTERNAL: list[str] = [
    # Staging / UAT / beta channels — may be disabled on production builds
    "com.apple.uarp.staging",
    "com.apple.uarp.staging.beta",
    "com.apple.uarp.staging.uat",
    "com.apple.uarp.beta",
    "com.apple.uarp.uat",
    "com.apple.uarp.embedded",
]

XPC_SERVICES_HELPER: list[str] = [
    # fudHelperAgent / EA-over-HID channels
    "com.apple.fud.personalizer",
    "com.apple.fud.statemachine",
    "com.apple.fud.eaOverHID.queue",
    "com.apple.accessoryupdater.eaoverhid.queue",
]

XPC_SERVICES_AAM: list[str] = [
    # Asset manager subsystem
    "com.apple.aam.uarpAssetManager",
    "com.apple.aam.uarpAssetManager.delegate",
    "com.apple.aam.uarpMobileAssetManager.queue",
    "com.apple.aam.UARPSoftwareUpdatePrefManager",
    "com.apple.aam.UARPSoftwareUpdatePrefManager.delegate",
    "com.apple.MobileAsset.UARP",
]

# Notification names to observe passively (no entitlement required)
DARWIN_NOTIFICATIONS: list[str] = [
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

# IOKit plane to search for coprocessors
IOREG_PLANE: str = "IOService"
IOREG_SEARCH_TERMS: list[str] = [
    "UARP",
    "FUD",
    "AccessoryUpdater",
    "MobileAccessory",
    "AirPods",
    "Pencil",
    "MagSafe",
    "USBPowerDelivery",
]

# Timing constants (seconds)
LIVENESS_TIMEOUT_SECONDS: float = 3.0
NOTIFICATION_LISTEN_SECONDS: float = 5.0
CONNECTION_SETTLE_SECONDS: float = 0.5

# Output
OUTPUT_DIR: Path = Path.home()
TIMESTAMP_FORMAT: str = "%Y%m%d_%H%M%S"

# ---------------------------------------------------------------------------
# Data model
# ---------------------------------------------------------------------------

ConnectionState = str
STATE_OPEN: ConnectionState = "OPEN"
STATE_AUTH_GATE: ConnectionState = "AUTH_GATE"
STATE_INTERRUPTED: ConnectionState = "INTERRUPTED"
STATE_NO_SERVICE: ConnectionState = "NO_SERVICE"
STATE_EXCEPTION: ConnectionState = "EXCEPTION"
STATE_UNKNOWN: ConnectionState = "UNKNOWN"


@dataclass
class EndpointResult:
    """Result record for a single XPC endpoint probe."""

    service_name: str
    tier: str
    state: ConnectionState = STATE_UNKNOWN
    invalidated_at_seconds: Optional[float] = None
    interrupted_at_seconds: Optional[float] = None
    exception_message: Optional[str] = None
    notes: list[str] = field(default_factory=list)


@dataclass
class NotificationResult:
    """Result record for a Darwin notification registration attempt."""

    notification_name: str
    registered: bool
    received_during_listen: bool = False
    exception_message: Optional[str] = None


@dataclass
class FrameworkLoadResult:
    """Result of attempting to load a private framework."""

    framework_path: str
    loaded: bool
    new_class_count: int = 0
    new_protocol_count: int = 0
    exception_message: Optional[str] = None


@dataclass
class IORegistryResult:
    """Result of scanning IORegistry for UARP-related nodes."""

    search_term: str
    entries: list[str] = field(default_factory=list)


@dataclass
class LaunchctlResult:
    """Result of a launchctl service query."""

    service_name: str
    registered: bool
    pid: Optional[int] = None
    label: Optional[str] = None
    raw_output: str = ""


@dataclass
class ProbeReport:
    """Top-level report container."""

    script_version: str = SCRIPT_VERSION
    timestamp: str = ""
    hostname: str = ""
    os_version: str = ""
    uid: int = 0
    euid: int = 0
    python_version: str = ""
    framework_loads: list[FrameworkLoadResult] = field(default_factory=list)
    launchctl_results: list[LaunchctlResult] = field(default_factory=list)
    endpoint_results: list[EndpointResult] = field(default_factory=list)
    notification_results: list[NotificationResult] = field(default_factory=list)
    ioreg_results: list[IORegistryResult] = field(default_factory=list)
    summary: dict = field(default_factory=dict)


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------

def run_subprocess(
    args: list[str],
    timeout_seconds: float = 10.0,
    capture_stderr: bool = False,
) -> tuple[int, str, str]:
    """Run a subprocess and return (returncode, stdout, stderr)."""
    try:
        result = subprocess.run(
            args,
            capture_output=True,
            text=True,
            timeout=timeout_seconds,
        )
        return result.returncode, result.stdout, result.stderr
    except subprocess.TimeoutExpired:
        return -1, "", f"timeout after {timeout_seconds}s"
    except FileNotFoundError:
        return -1, "", f"binary not found: {args[0]}"
    except Exception as exc:
        return -1, "", str(exc)


def banner(text: str, width: int = 72) -> str:
    """Return a section banner string."""
    border: str = "═" * width
    return f"\n{border}\n  {text}\n{border}"


def log(message: str, verbose_only: bool = False, verbose: bool = False) -> None:
    """Print a log message, respecting verbosity flag."""
    if verbose_only and not verbose:
        return
    timestamp: str = datetime.now().strftime("%H:%M:%S.%f")[:-3]
    print(f"[{timestamp}] {message}")


# ---------------------------------------------------------------------------
# Phase 1: Bootstrap registry scan
# ---------------------------------------------------------------------------

def phase_launchctl_scan(verbose: bool = False) -> list[LaunchctlResult]:
    """
    Query launchctl for UARP-related service registrations.
    Uses both system and user domains since the daemon runs in system
    but some helpers register in gui/<uid>.
    """
    log(banner("Phase 1 — launchctl Bootstrap Scan"))

    results: list[LaunchctlResult] = []
    search_terms: list[str] = [
        "uarp", "accessoryupdat", "fud", "mobileaccessory", "aam.uarp"
    ]

    for domain in (f"system", f"gui/{os.getuid()}"):
        log(f"  Scanning domain: {domain}", verbose_only=True, verbose=verbose)
        rc, stdout, stderr = run_subprocess(
            ["launchctl", "print", domain],
            timeout_seconds=15.0,
        )
        if rc != 0:
            log(f"  launchctl print {domain} failed: {stderr}", verbose_only=True, verbose=verbose)
            continue

        for line in stdout.splitlines():
            line_lower: str = line.lower()
            if any(term in line_lower for term in search_terms):
                # Extract service label and optional pid
                parts: list[str] = line.strip().split()
                label: str = parts[-1] if parts else line.strip()
                pid: Optional[int] = None
                if len(parts) >= 2:
                    try:
                        pid = int(parts[0])
                    except ValueError:
                        pass

                result: LaunchctlResult = LaunchctlResult(
                    service_name=label,
                    registered=True,
                    pid=pid,
                    label=label,
                    raw_output=line.strip(),
                )
                results.append(result)
                log(f"  FOUND  pid={pid or '?':>6}  {label}")

    # Also check specific service detail for the daemon itself
    rc, stdout, stderr = run_subprocess(
        ["launchctl", "print", "system/com.apple.accessoryupdaterd"],
        timeout_seconds=10.0,
    )
    if rc == 0:
        log(f"\n  accessoryupdaterd service detail:")
        for line in stdout.splitlines()[:40]:  # first 40 lines is enough
            log(f"    {line}", verbose_only=True, verbose=verbose)
        # Surface key fields always
        for line in stdout.splitlines():
            if any(kw in line for kw in ("pid", "state", "bundle", "program", "mach")):
                log(f"    {line.strip()}")

    log(f"\n  Total bootstrap entries found: {len(results)}")
    return results


# ---------------------------------------------------------------------------
# Phase 2: Framework load + runtime inventory
# ---------------------------------------------------------------------------

def phase_framework_load(verbose: bool = False) -> list[FrameworkLoadResult]:
    """
    Attempt to load each UARP-related private framework via PyObjC.
    Records the delta in registered ObjC classes and protocols before
    and after each load to quantify what each framework contributes.
    """
    log(banner("Phase 2 — Private Framework Load + Runtime Inventory"))

    try:
        import objc
        from Foundation import NSBundle
    except ImportError:
        log("  ERROR: pyobjc not available — skipping framework load phase")
        log("  Install with: pip3 install pyobjc-core pyobjc-framework-Cocoa")
        return []

    results: list[FrameworkLoadResult] = []

    for framework_path in FRAMEWORK_PATHS:
        framework_name: str = Path(framework_path).stem
        log(f"\n  Loading: {framework_name}")

        classes_before: set[str] = set(
            cls.__name__ for cls in objc.getClassList()
        )
        protocols_before: set[str] = set(
            p.__name__ for p in objc.protocolsForClass(type) 
            if hasattr(p, '__name__')
        ) if False else set()  # protocol enumeration done separately

        try:
            bundle = NSBundle.bundleWithPath_(framework_path)
            if bundle is None:
                result = FrameworkLoadResult(
                    framework_path=framework_path,
                    loaded=False,
                    exception_message="NSBundle returned nil",
                )
                log(f"    FAILED  (NSBundle nil)")
                results.append(result)
                continue

            load_ok: bool = bundle.load()
            classes_after: set[str] = set(
                cls.__name__ for cls in objc.getClassList()
            )
            new_classes: set[str] = classes_after - classes_before
            new_class_count: int = len(new_classes)

            result = FrameworkLoadResult(
                framework_path=framework_path,
                loaded=load_ok,
                new_class_count=new_class_count,
            )

            if load_ok:
                log(f"    OK     +{new_class_count} classes")
                if verbose and new_classes:
                    uarp_classes: list[str] = sorted(
                        c for c in new_classes if "UARP" in c or "uarp" in c.lower()
                    )
                    for cls_name in uarp_classes[:20]:
                        log(f"      + {cls_name}")
                    if len(uarp_classes) > 20:
                        log(f"      ... and {len(uarp_classes) - 20} more UARP classes")
            else:
                result.exception_message = "bundle.load() returned False"
                log(f"    FAILED  (bundle.load returned False)")

            results.append(result)

        except Exception as exc:
            result = FrameworkLoadResult(
                framework_path=framework_path,
                loaded=False,
                exception_message=str(exc),
            )
            log(f"    EXCEPTION: {exc}")
            results.append(result)

    return results


# ---------------------------------------------------------------------------
# Phase 3+4: XPC connection liveness + entitlement posture
# ---------------------------------------------------------------------------

def probe_single_endpoint(
    service_name: str,
    tier: str,
    liveness_timeout_seconds: float = LIVENESS_TIMEOUT_SECONDS,
    verbose: bool = False,
) -> EndpointResult:
    """
    Attempt to open an NSXPCConnection to service_name and characterise
    the response without sending any protocol messages.

    The connection invalidation/interruption handlers fire on a private
    GCD queue so we use threading.Event to synchronise back to our thread.
    """
    result = EndpointResult(service_name=service_name, tier=tier)

    try:
        from Foundation import NSXPCConnection
    except ImportError:
        result.state = STATE_EXCEPTION
        result.exception_message = "pyobjc Foundation not available"
        return result

    invalidated_event = threading.Event()
    interrupted_event = threading.Event()
    connect_time_seconds: float = time.monotonic()

    def on_invalidate() -> None:
        elapsed: float = time.monotonic() - connect_time_seconds
        result.invalidated_at_seconds = elapsed
        invalidated_event.set()

    def on_interrupt() -> None:
        elapsed: float = time.monotonic() - connect_time_seconds
        result.interrupted_at_seconds = elapsed
        interrupted_event.set()

    try:
        # NSXPCConnection with mach service name
        # Options: 0 = default, 4096 = privileged (we always use 0)
        connection = NSXPCConnection.alloc().initWithMachServiceName_options_(
            service_name, 0
        )

        if connection is None:
            result.state = STATE_NO_SERVICE
            result.notes.append("initWithMachServiceName returned nil")
            return result

        connection.setInvalidationHandler_(on_invalidate)
        connection.setInterruptionHandler_(on_interrupt)
        connection.resume()

        time.sleep(CONNECTION_SETTLE_SECONDS)

        # Wait for either event or timeout
        invalidated: bool = invalidated_event.wait(timeout=liveness_timeout_seconds)
        interrupted: bool = interrupted_event.is_set()

        if invalidated and not interrupted:
            # Invalidated without interruption = hard auth gate or no service
            result.state = STATE_AUTH_GATE
            result.notes.append(
                f"invalidated at {result.invalidated_at_seconds:.3f}s "
                f"(entitlement check or missing service)"
            )
        elif interrupted:
            # Interrupted = daemon accepted the connection but closed it
            # (audit token mismatch, wrong protocol, or expected message)
            result.state = STATE_INTERRUPTED
            result.notes.append(
                f"interrupted at {result.interrupted_at_seconds:.3f}s "
                f"(daemon closed transport — protocol expected)"
            )
        else:
            # Still alive after timeout = no immediate auth gate
            result.state = STATE_OPEN
            result.notes.append(
                f"connection alive after {liveness_timeout_seconds}s "
                f"(no entitlement gate detected)"
            )

        # Clean up
        try:
            connection.invalidate()
        except Exception:
            pass

    except Exception as exc:
        result.state = STATE_EXCEPTION
        result.exception_message = str(exc)

    return result


def phase_xpc_probe(
    liveness_timeout_seconds: float = LIVENESS_TIMEOUT_SECONDS,
    verbose: bool = False,
) -> list[EndpointResult]:
    """
    Probe all candidate XPC endpoints and record their access posture.
    """
    log(banner("Phase 3+4 — XPC Endpoint Liveness + Entitlement Posture"))

    all_services: list[tuple[str, str]] = (
        [(s, "open")      for s in XPC_SERVICES_TIER_OPEN]
        + [(s, "entitled") for s in XPC_SERVICES_TIER_ENTITLED]
        + [(s, "internal") for s in XPC_SERVICES_TIER_INTERNAL]
        + [(s, "helper")   for s in XPC_SERVICES_HELPER]
        + [(s, "aam")      for s in XPC_SERVICES_AAM]
    )

    results: list[EndpointResult] = []
    total: int = len(all_services)

    for idx, (service_name, tier) in enumerate(all_services, start=1):
        log(f"  [{idx:02d}/{total}]  {tier:9s}  {service_name}")
        result: EndpointResult = probe_single_endpoint(
            service_name=service_name,
            tier=tier,
            liveness_timeout_seconds=liveness_timeout_seconds,
            verbose=verbose,
        )
        results.append(result)

        state_indicator: str = {
            STATE_OPEN:       "  ✓ OPEN        ← INVESTIGATE",
            STATE_AUTH_GATE:  "  ✗ AUTH_GATE",
            STATE_INTERRUPTED:"  ~ INTERRUPTED ← PROTOCOL EXPECTED",
            STATE_NO_SERVICE: "  · NO_SERVICE",
            STATE_EXCEPTION:  "  ! EXCEPTION",
            STATE_UNKNOWN:    "  ? UNKNOWN",
        }.get(result.state, f"  ? {result.state}")

        log(f"           {state_indicator}")
        if result.notes and verbose:
            for note in result.notes:
                log(f"             note: {note}")
        if result.exception_message and verbose:
            log(f"             exc:  {result.exception_message}")

    return results


# ---------------------------------------------------------------------------
# Phase 5: Darwin notification registration
# ---------------------------------------------------------------------------

def phase_notification_probe(verbose: bool = False) -> list[NotificationResult]:
    """
    Attempt to register for each known UARP Darwin notification.
    Registration succeeding from uid=501 confirms the notification
    is not access-controlled — we can use it for passive event monitoring.
    We listen for NOTIFICATION_LISTEN_SECONDS and record any that fire.
    """
    log(banner("Phase 5 — Darwin Notification Registration"))

    try:
        from Foundation import NSDistributedNotificationCenter, NSNotificationCenter
        import objc
    except ImportError:
        log("  ERROR: pyobjc not available — skipping notification phase")
        return []

    results: list[NotificationResult] = []
    received_names: set[str] = set()
    center = NSDistributedNotificationCenter.defaultCenter()

    # Simple observer block
    def make_handler(notification_name: str):
        def handler(notification):
            received_names.add(notification_name)
            log(f"  FIRED  {notification_name}")
        return handler

    handlers: dict[str, object] = {}
    tokens: list[object] = []

    for notification_name in DARWIN_NOTIFICATIONS:
        result = NotificationResult(notification_name=notification_name, registered=False)
        try:
            handler = make_handler(notification_name)
            handlers[notification_name] = handler
            # addObserverForName returns an opaque token
            token = center.addObserverForName_object_queue_usingBlock_(
                notification_name, None, None, handler
            )
            tokens.append(token)
            result.registered = True
            log(f"  REGISTERED  {notification_name}", verbose_only=True, verbose=verbose)
        except Exception as exc:
            result.exception_message = str(exc)
            log(f"  FAILED  {notification_name}  ({exc})")

        results.append(result)

    log(f"\n  Listening for {NOTIFICATION_LISTEN_SECONDS}s...")
    time.sleep(NOTIFICATION_LISTEN_SECONDS)

    # Mark which fired
    for result in results:
        if result.notification_name in received_names:
            result.received_during_listen = True
            log(f"  RECEIVED DURING PROBE  {result.notification_name}")

    # Clean up observers
    for token in tokens:
        try:
            center.removeObserver_(token)
        except Exception:
            pass

    registered_count: int = sum(1 for r in results if r.registered)
    fired_count: int = sum(1 for r in results if r.received_during_listen)
    log(f"\n  Registered: {registered_count}/{len(results)}  Fired: {fired_count}")

    return results


# ---------------------------------------------------------------------------
# Phase 6: IORegistry scan
# ---------------------------------------------------------------------------

def phase_ioreg_scan(
    skip: bool = False,
    verbose: bool = False,
) -> list[IORegistryResult]:
    """
    Scan IORegistry for UARP-related device nodes.
    Uses ioreg(8) — no privileges required for reading.
    """
    log(banner("Phase 6 — IORegistry Coprocessor Inventory"))

    if skip:
        log("  Skipped (--skip-ioreg)")
        return []

    results: list[IORegistryResult] = []

    for search_term in IOREG_SEARCH_TERMS:
        result = IORegistryResult(search_term=search_term)
        rc, stdout, stderr = run_subprocess(
            ["ioreg", "-r", "-c", "IOService", "-l", "-w", "0"],
            timeout_seconds=20.0,
        )
        if rc == 0:
            entries: list[str] = [
                line.strip()
                for line in stdout.splitlines()
                if search_term.lower() in line.lower()
            ]
            result.entries = entries[:50]  # cap at 50 to avoid noise
            if entries:
                log(f"  {search_term:30s}  {len(entries)} matches")
                if verbose:
                    for entry in entries[:10]:
                        log(f"    {entry}")
            else:
                log(f"  {search_term:30s}  0 matches", verbose_only=True, verbose=verbose)
        else:
            log(f"  ioreg failed for {search_term}: {stderr}")

        results.append(result)

    # Also specifically look for UARP endpoint registry entries
    rc, stdout, _ = run_subprocess(
        ["ioreg", "-r", "-n", "UARP", "-w", "0"],
        timeout_seconds=10.0,
    )
    if rc == 0 and stdout.strip():
        log(f"\n  Direct UARP node query:")
        for line in stdout.splitlines()[:30]:
            log(f"    {line}")

    return results


# ---------------------------------------------------------------------------
# Phase 7: Summary + report generation
# ---------------------------------------------------------------------------

def build_summary(
    endpoint_results: list[EndpointResult],
    notification_results: list[NotificationResult],
    framework_loads: list[FrameworkLoadResult],
) -> dict:
    """Compute summary statistics and highlight findings of interest."""

    open_endpoints: list[str] = [
        r.service_name for r in endpoint_results if r.state == STATE_OPEN
    ]
    interrupted_endpoints: list[str] = [
        r.service_name for r in endpoint_results if r.state == STATE_INTERRUPTED
    ]
    auth_gated_endpoints: list[str] = [
        r.service_name for r in endpoint_results if r.state == STATE_AUTH_GATE
    ]
    no_service_endpoints: list[str] = [
        r.service_name for r in endpoint_results if r.state == STATE_NO_SERVICE
    ]

    return {
        "endpoint_counts": {
            "total": len(endpoint_results),
            STATE_OPEN: len(open_endpoints),
            STATE_INTERRUPTED: len(interrupted_endpoints),
            STATE_AUTH_GATE: len(auth_gated_endpoints),
            STATE_NO_SERVICE: len(no_service_endpoints),
            STATE_EXCEPTION: sum(
                1 for r in endpoint_results if r.state == STATE_EXCEPTION
            ),
        },
        "open_endpoints": open_endpoints,
        "interrupted_endpoints": interrupted_endpoints,
        "frameworks_loaded": sum(1 for r in framework_loads if r.loaded),
        "notifications_registered": sum(
            1 for r in notification_results if r.registered
        ),
        "notifications_fired": sum(
            1 for r in notification_results if r.received_during_listen
        ),
        "priority_findings": (
            [f"OPEN endpoint: {e}" for e in open_endpoints]
            + [f"INTERRUPTED (protocol expected): {e}" for e in interrupted_endpoints]
        ),
    }


def write_report(report: ProbeReport, output_dir: Path) -> tuple[Path, Path]:
    """Write human-readable and JSON reports to output_dir."""
    timestamp: str = datetime.now().strftime(TIMESTAMP_FORMAT)
    txt_path: Path = output_dir / f"uarp_xpc_probe_{timestamp}.txt"
    json_path: Path = output_dir / f"uarp_xpc_probe_{timestamp}.json"

    lines: list[str] = []
    lines.append(f"UARP XPC Probe Report — v{report.script_version}")
    lines.append(f"Timestamp:  {report.timestamp}")
    lines.append(f"Host:       {report.hostname}")
    lines.append(f"OS:         {report.os_version}")
    lines.append(f"uid/euid:   {report.uid}/{report.euid}")
    lines.append("")

    # Framework loads
    lines.append("═" * 72)
    lines.append("FRAMEWORK LOADS")
    lines.append("═" * 72)
    for fl in report.framework_loads:
        status: str = "OK" if fl.loaded else "FAIL"
        lines.append(
            f"  {status:4s}  +{fl.new_class_count:4d} classes  {Path(fl.framework_path).stem}"
        )
        if fl.exception_message:
            lines.append(f"         ERR: {fl.exception_message}")

    # Bootstrap
    lines.append("")
    lines.append("═" * 72)
    lines.append("BOOTSTRAP REGISTRY (launchctl)")
    lines.append("═" * 72)
    for lc in report.launchctl_results:
        lines.append(f"  pid={str(lc.pid or '?'):>6}  {lc.service_name}")

    # Endpoint results grouped by state
    lines.append("")
    lines.append("═" * 72)
    lines.append("XPC ENDPOINT RESULTS")
    lines.append("═" * 72)
    for state in (STATE_OPEN, STATE_INTERRUPTED, STATE_AUTH_GATE,
                  STATE_NO_SERVICE, STATE_EXCEPTION, STATE_UNKNOWN):
        subset: list[EndpointResult] = [
            r for r in report.endpoint_results if r.state == state
        ]
        if not subset:
            continue
        lines.append(f"\n  [{state}]")
        for r in subset:
            lines.append(f"    {r.tier:9s}  {r.service_name}")
            for note in r.notes:
                lines.append(f"               {note}")
            if r.exception_message:
                lines.append(f"               exc: {r.exception_message}")

    # Notifications
    lines.append("")
    lines.append("═" * 72)
    lines.append("DARWIN NOTIFICATIONS")
    lines.append("═" * 72)
    for nr in report.notification_results:
        status_str: str = (
            "FIRED    " if nr.received_during_listen else
            "SILENT   " if nr.registered else
            "DENIED   "
        )
        lines.append(f"  {status_str}  {nr.notification_name}")

    # IORegistry
    lines.append("")
    lines.append("═" * 72)
    lines.append("IOREG MATCHES")
    lines.append("═" * 72)
    for ir in report.ioreg_results:
        if ir.entries:
            lines.append(f"\n  Search: {ir.search_term}")
            for entry in ir.entries[:20]:
                lines.append(f"    {entry}")

    # Summary
    lines.append("")
    lines.append("═" * 72)
    lines.append("SUMMARY")
    lines.append("═" * 72)
    for key, value in report.summary.items():
        if key == "priority_findings":
            lines.append(f"\n  Priority findings:")
            for finding in value:
                lines.append(f"    ⚑  {finding}")
        else:
            lines.append(f"  {key}: {value}")

    txt_content: str = "\n".join(lines)
    txt_path.write_text(txt_content, encoding="utf-8")

    json_content: str = json.dumps(asdict(report), indent=2, default=str)
    json_path.write_text(json_content, encoding="utf-8")

    return txt_path, json_path


# ---------------------------------------------------------------------------
# System info helpers
# ---------------------------------------------------------------------------

def collect_system_info() -> dict[str, str]:
    """Collect basic system identification."""
    info: dict[str, str] = {}

    rc, stdout, _ = run_subprocess(["sw_vers", "-productVersion"])
    info["os_version"] = stdout.strip() if rc == 0 else "unknown"

    rc, stdout, _ = run_subprocess(["hostname"])
    info["hostname"] = stdout.strip() if rc == 0 else "unknown"

    rc, stdout, _ = run_subprocess(["sysctl", "-n", "hw.model"])
    info["hw_model"] = stdout.strip() if rc == 0 else "unknown"

    rc, stdout, _ = run_subprocess(["sysctl", "-n", "machdep.cpu.brand_string"])
    info["cpu"] = stdout.strip() if rc == 0 else "unknown"

    return info


# ---------------------------------------------------------------------------
# Entry point
# ---------------------------------------------------------------------------

def parse_args() -> argparse.Namespace:
    """Parse command-line arguments."""
    parser = argparse.ArgumentParser(
        description="UARP XPC surface probe — uid=501 bone-stock macOS",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__,
    )
    parser.add_argument(
        "--verbose", "-v",
        action="store_true",
        default=False,
        help="Enable verbose output",
    )
    parser.add_argument(
        "--skip-ioreg",
        action="store_true",
        default=False,
        help="Skip IORegistry scan (faster, use if ioreg is slow)",
    )
    parser.add_argument(
        "--timeout",
        type=float,
        default=LIVENESS_TIMEOUT_SECONDS,
        metavar="SECONDS",
        help=f"XPC liveness timeout in seconds (default: {LIVENESS_TIMEOUT_SECONDS})",
    )
    parser.add_argument(
        "--output-dir",
        type=Path,
        default=OUTPUT_DIR,
        metavar="DIR",
        help=f"Directory for output files (default: {OUTPUT_DIR})",
    )
    return parser.parse_args()


def main() -> int:
    """Main entry point. Returns exit code."""
    args = parse_args()

    print(f"\n{'═' * 72}")
    print(f"  UARP XPC Surface Probe  v{SCRIPT_VERSION}")
    print(f"  uid={os.getuid()}  euid={os.geteuid()}")
    print(f"  timeout={args.timeout}s  verbose={args.verbose}")
    print(f"{'═' * 72}\n")

    if os.geteuid() == 0:
        print("WARNING: Running as root. Results may not reflect uid=501 posture.")

    # Collect system info
    sysinfo: dict[str, str] = collect_system_info()
    log(f"Host:    {sysinfo.get('hostname', 'unknown')}")
    log(f"OS:      {sysinfo.get('os_version', 'unknown')}")
    log(f"Model:   {sysinfo.get('hw_model', 'unknown')}")
    log(f"CPU:     {sysinfo.get('cpu', 'unknown')}")

    # Initialise report
    report = ProbeReport(
        timestamp=datetime.now().isoformat(),
        hostname=sysinfo.get("hostname", "unknown"),
        os_version=sysinfo.get("os_version", "unknown"),
        uid=os.getuid(),
        euid=os.geteuid(),
        python_version=sys.version,
    )

    # Run phases
    report.launchctl_results = phase_launchctl_scan(verbose=args.verbose)
    report.framework_loads = phase_framework_load(verbose=args.verbose)
    report.endpoint_results = phase_xpc_probe(
        liveness_timeout_seconds=args.timeout,
        verbose=args.verbose,
    )
    report.notification_results = phase_notification_probe(verbose=args.verbose)
    report.ioreg_results = phase_ioreg_scan(
        skip=args.skip_ioreg,
        verbose=args.verbose,
    )

    # Build summary
    report.summary = build_summary(
        endpoint_results=report.endpoint_results,
        notification_results=report.notification_results,
        framework_loads=report.framework_loads,
    )

    # Print summary to terminal
    log(banner("RESULTS SUMMARY"))
    counts: dict = report.summary.get("endpoint_counts", {})
    log(f"  Endpoints probed:  {counts.get('total', 0)}")
    log(f"  OPEN:              {counts.get(STATE_OPEN, 0)}  ← primary targets")
    log(f"  INTERRUPTED:       {counts.get(STATE_INTERRUPTED, 0)}  ← protocol expected")
    log(f"  AUTH_GATE:         {counts.get(STATE_AUTH_GATE, 0)}")
    log(f"  NO_SERVICE:        {counts.get(STATE_NO_SERVICE, 0)}")

    priority_findings: list[str] = report.summary.get("priority_findings", [])
    if priority_findings:
        log(f"\n  ⚑ Priority findings:")
        for finding in priority_findings:
            log(f"    {finding}")
    else:
        log("\n  No OPEN or INTERRUPTED endpoints detected from uid=501.")

    # Write output files
    args.output_dir.mkdir(parents=True, exist_ok=True)
    txt_path, json_path = write_report(report, args.output_dir)
    log(f"\n  Report (text): {txt_path}")
    log(f"  Report (json): {json_path}")
    log("")

    return 0


if __name__ == "__main__":
    sys.exit(main())