#!/usr/bin/env python3
"""
fud_trace.py — fudHelperAgent Startup Behavior Tracer
======================================================
Version 1.0.0

Uses dtrace to catch every file open, IPC connection, and XPC
message from fudHelperAgent from first instruction regardless
of process lifetime.

Answers: what state file does fudHelperAgent read on startup,
and what does it do when it finds (or doesn't find) pending work?

Usage
-----
  sudo python3 fud_trace.py [--verbose]
  (requires sudo for dtrace)
"""

from __future__ import annotations

import argparse
import os
import subprocess
import sys
import tempfile
import threading
import time
from datetime import datetime
from pathlib import Path

SCRIPT_VERSION = "1.0.0"
OUTPUT_DIR = Path.cwd() / "logs"

FUD_AGENT_LABEL = "com.apple.MobileAccessoryUpdater.fudHelperAgent"
FUD_NOTIFICATION = (
    "com.apple.MobileAccessoryUpdater.defaultClient.restartPending"
)

# ---------------------------------------------------------------------------
# dtrace scripts
# ---------------------------------------------------------------------------

# Catches all syscalls from fudHelperAgent by name
DTRACE_SCRIPT = r"""
/* fudHelperAgent syscall tracer */

/* File opens */
syscall::open*:entry
/execname == "fudHelperAgent"/
{
    self->path = copyinstr(arg0);
    printf("OPEN|%s\n", self->path);
}

/* openat variant */
syscall::openat*:entry
/execname == "fudHelperAgent"/
{
    self->path = (arg0 == -2) ?
        strjoin("//", copyinstr(arg1)) :
        copyinstr(arg1);
    printf("OPENAT|%s\n", self->path);
}

/* stat calls reveal what it checks for existence */
syscall::stat*:entry
/execname == "fudHelperAgent"/
{
    printf("STAT|%s\n", copyinstr(arg0));
}

syscall::access:entry
/execname == "fudHelperAgent"/
{
    printf("ACCESS|%s\n", copyinstr(arg0));
}

/* XPC / mach port connections */
syscall::mach_msg*:entry
/execname == "fudHelperAgent"/
{
    printf("MACH_MSG|id=%d\n", arg1);
}

/* connect calls */
syscall::connect*:entry
/execname == "fudHelperAgent"/
{
    printf("CONNECT|fd=%d\n", arg0);
}

/* Process start/exit */
proc:::exec-success
/execname == "fudHelperAgent"/
{
    printf("EXEC|pid=%d|%s\n", pid, execname);
}

proc:::exit
/execname == "fudHelperAgent"/
{
    printf("EXIT|pid=%d|code=%d\n", pid, arg0);
}

/* Objc method calls — catch the state-check method */
pid$target::*fudHelper*:entry
{
    printf("OBJC_ENTRY|%s\n", probefunc);
}

pid$target::*pending*:entry
{
    printf("PENDING_CHECK|%s\n", probefunc);
}

pid$target::*defaultClient*:entry
{
    printf("DEFAULT_CLIENT|%s\n", probefunc);
}

pid$target::*restart*:entry
{
    printf("RESTART_FUNC|%s\n", probefunc);
}
"""

# Simpler script that just watches file system activity by name
# (more reliable than pid$ probes for short-lived processes)
DTRACE_SIMPLE = r"""
syscall::open*:entry
/execname == "fudHelperAgent"/
{ printf("OPEN|%s\n", copyinstr(arg0)); }

syscall::openat*:entry
/execname == "fudHelperAgent"/
{ printf("OPENAT|%s\n", copyinstr(arg1)); }

syscall::stat64:entry
/execname == "fudHelperAgent"/
{ printf("STAT|%s\n", copyinstr(arg0)); }

syscall::access:entry
/execname == "fudHelperAgent"/
{ printf("ACCESS|%s\n", copyinstr(arg0)); }

syscall::getattrlist:entry
/execname == "fudHelperAgent"/
{ printf("GETATTRLIST|%s\n", copyinstr(arg0)); }

proc:::exec-success
/execname == "fudHelperAgent"/
{ printf("EXEC|pid=%d\n", pid); }

proc:::exit
/execname == "fudHelperAgent"/
{ printf("EXIT|pid=%d|code=%d\n", pid, arg0); }
"""

# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------

def run(args, timeout=30.0, input_text=None):
    try:
        r = subprocess.run(args, capture_output=True, text=True,
                           timeout=timeout, input=input_text,
                           errors="replace")
        return r.returncode, r.stdout, r.stderr
    except subprocess.TimeoutExpired:
        return -1, "", f"timeout"
    except FileNotFoundError:
        return -1, "", f"not found: {args[0]}"
    except Exception as e:
        return -1, "", str(e)


def section(title):
    print(f"\n{'=' * 70}\n  {title}\n{'=' * 70}")


def ok(msg):   print(f"  [+] {msg}")
def warn(msg): print(f"  [!] {msg}")
def info(msg): print(f"      {msg}")
def flag(msg): print(f"  [!!!] {msg}")


def kill_fud():
    rc, stdout, _ = run(["pgrep", "-x", "fudHelperAgent"], timeout=3.0)
    if rc == 0 and stdout.strip():
        pid = stdout.strip().split()[0]
        run(["launchctl", "kill", "SIGTERM",
             f"gui/{os.getuid()}/{FUD_AGENT_LABEL}"], timeout=3.0)
        run(["kill", "-9", pid], timeout=3.0)
        time.sleep(0.5)
        return True
    return False


def fud_running():
    rc, stdout, _ = run(["pgrep", "-x", "fudHelperAgent"], timeout=3.0)
    return rc == 0 and bool(stdout.strip())


# ---------------------------------------------------------------------------
# Main trace run
# ---------------------------------------------------------------------------

def run_trace(observe_seconds: float, verbose: bool) -> dict:
    section("fudHelperAgent Startup Tracer")

    if os.geteuid() != 0:
        warn("dtrace requires root. Re-run with sudo.")
        return {"error": "not root"}

    # Kill any existing instance
    if fud_running():
        ok("Killing existing fudHelperAgent...")
        kill_fud()
        time.sleep(0.8)

    ok("Starting dtrace watcher (by execname — catches from first instruction)")

    # Write dtrace script to temp file
    with tempfile.NamedTemporaryFile(
            suffix=".d", mode="w", delete=False) as f:
        f.write(DTRACE_SIMPLE)
        dtrace_script = f.name

    dtrace_output_lines: list[str] = []
    dtrace_done = threading.Event()

    def run_dtrace():
        proc = subprocess.Popen(
            ["dtrace", "-q", "-s", dtrace_script],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            errors="replace",
        )
        try:
            while not dtrace_done.is_set():
                line = proc.stdout.readline()
                if not line:
                    break
                line = line.strip()
                if line:
                    dtrace_output_lines.append(line)
                    if verbose or any(x in line for x in [
                        "EXEC", "EXIT", "OPEN", "STAT", "ACCESS",
                        "db/accessory", "UARP", "uarp", "defaultClient",
                        "pending", "restart", "firmware",
                    ]):
                        ts = datetime.now().strftime("%H:%M:%S.%f")[:-3]
                        print(f"  [{ts}] dtrace: {line}")
        finally:
            proc.terminate()
            try:
                proc.wait(timeout=2.0)
            except Exception:
                proc.kill()

    dtrace_thread = threading.Thread(target=run_dtrace, daemon=True)
    dtrace_thread.start()

    # Give dtrace time to attach
    time.sleep(1.5)
    ok("dtrace attached. Triggering fudHelperAgent...")

    trigger_time = datetime.now()

    # Post the notification
    rc, _, _ = run(
        ["notifyutil", "-p", FUD_NOTIFICATION], timeout=3.0)
    ok(f"Notification posted at {trigger_time.strftime('%H:%M:%S.%f')[:-3]}")

    # Wait for process to start and finish
    started = False
    for _ in range(20):
        time.sleep(0.1)
        if fud_running():
            pid_rc, pid_out, _ = run(["pgrep", "-x", "fudHelperAgent"],
                                     timeout=2.0)
            pid = pid_out.strip().split()[0] if pid_rc == 0 else "?"
            ok(f"fudHelperAgent started (pid={pid})")
            started = True
            break

    if not started:
        warn("fudHelperAgent did not start — notification may not be the trigger")

    # Observe for the specified window
    ok(f"Observing for {observe_seconds}s...")
    time.sleep(observe_seconds)

    # Signal dtrace to stop
    dtrace_done.set()
    dtrace_thread.join(timeout=3.0)

    try:
        os.unlink(dtrace_script)
    except OSError:
        pass

    # Parse and categorise results
    section("Trace Results")

    categories: dict[str, list[str]] = {
        "exec_exit":       [],
        "state_files":     [],
        "preference_files":[],
        "system_files":    [],
        "xpc_ipc":         [],
        "interesting":     [],
        "other":           [],
    }

    state_keywords = [
        "accessoryupdat", "UARP", "uarp", "fudHelper", "MobileAccessory",
        "MobileAsset", "defaultClient", "pending", "restart", "firmware",
        "var/db", "var/lib", "Caches", "Preferences",
    ]

    for line in dtrace_output_lines:
        if line.startswith("EXEC") or line.startswith("EXIT"):
            categories["exec_exit"].append(line)
        elif any(kw in line for kw in state_keywords):
            if any(kw in line for kw in ["var/db", "accessory", "UARP",
                                          "uarp", "pending", "firmware",
                                          "defaultClient", "restart"]):
                categories["state_files"].append(line)
            else:
                categories["interesting"].append(line)
        elif "Preferences" in line or "plist" in line.lower():
            categories["preference_files"].append(line)
        elif line.startswith("OPEN") or line.startswith("STAT"):
            categories["system_files"].append(line)
        elif "MACH" in line or "CONNECT" in line:
            categories["xpc_ipc"].append(line)
        else:
            categories["other"].append(line)

    # Print exec/exit first
    for line in categories["exec_exit"]:
        ok(line)

    # State files are the money
    if categories["state_files"]:
        flag(f"STATE/UARP FILE ACCESS ({len(categories['state_files'])}):")
        for line in categories["state_files"]:
            flag(f"  {line}")
    else:
        warn("No UARP/accessory state file access detected")
        warn("Agent may have exited before reading state, OR")
        warn("state is checked via XPC call rather than direct file read")

    if categories["interesting"]:
        ok(f"Interesting file access ({len(categories['interesting'])}):")
        for line in categories["interesting"]:
            info(line)

    if verbose:
        if categories["preference_files"]:
            ok(f"Preference files ({len(categories['preference_files'])}):")
            for line in categories["preference_files"][:20]:
                info(line)
        if categories["system_files"]:
            ok(f"System file access ({len(categories['system_files'])}) "
               f"(first 20):")
            for line in categories["system_files"][:20]:
                info(line)

    ok(f"Total dtrace events: {len(dtrace_output_lines)}")

    # Also check if fudHelperAgent is still alive
    if fud_running():
        flag("fudHelperAgent still running — XPC activity pending (T+60s)")
        flag("Run this to watch the activity fire:")
        flag("  log stream --predicate 'process == \"fudHelperAgent\"' "
             "--level debug --style compact")
    else:
        ok("fudHelperAgent exited (found no pending work)")

    return {
        "triggered": started,
        "events": len(dtrace_output_lines),
        "state_files": categories["state_files"],
        "interesting": categories["interesting"],
        "all_lines": dtrace_output_lines,
    }


# ---------------------------------------------------------------------------
# Also: check what accessoryupdaterd writes when we inject
# ---------------------------------------------------------------------------

def watch_injection_writes(verbose: bool) -> dict:
    """
    Run fs_usage on accessoryupdaterd during a firmware injection
    to find what it writes to /private/var/db/accessoryupdater/.
    This is what fudHelperAgent reads.
    """
    section("Injection Write Tracer — What Does accessoryupdaterd Write?")

    if os.geteuid() != 0:
        warn("Requires sudo for fs_usage. Skipping.")
        return {}

    # Find accessoryupdaterd PID
    rc, stdout, _ = run(["pgrep", "-x", "accessoryupdaterd"], timeout=3.0)
    if rc != 0 or not stdout.strip():
        warn("accessoryupdaterd not running")
        return {}

    daemon_pid = stdout.strip().split()[0]
    ok(f"accessoryupdaterd pid: {daemon_pid}")

    # Also watch uarpassetmanagerd and uarpd
    rc2, stdout2, _ = run(["pgrep", "-x", "uarpassetmanagerd"], timeout=3.0)
    rc3, stdout3, _ = run(["pgrep", "-x", "uarpd"], timeout=3.0)
    pids = [daemon_pid]
    if rc2 == 0 and stdout2.strip():
        pids.append(stdout2.strip().split()[0])
    if rc3 == 0 and stdout3.strip():
        pids.append(stdout3.strip().split()[0])

    ok(f"Watching PIDs: {pids}")
    ok("Starting fs_usage, then sending firmware injection...")

    write_lines: list[str] = []
    fs_done = threading.Event()

    def run_fs_usage():
        cmd = ["fs_usage", "-f", "pathname"] + pids
        proc = subprocess.Popen(
            cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
            text=True, errors="replace",
        )
        try:
            while not fs_done.is_set():
                line = proc.stdout.readline()
                if not line:
                    break
                # Filter to writes and interesting reads
                if any(x in line for x in [
                    "write", "WrData", "pwrite",
                    "accessory", "UARP", "uarp", "MobileAsset",
                    "var/db", "fud", "pending", "restart",
                ]):
                    ts = datetime.now().strftime("%H:%M:%S.%f")[:-3]
                    write_lines.append(line.strip())
                    print(f"  [{ts}] fs: {line.strip()[:120]}")
        finally:
            proc.terminate()
            try:
                proc.wait(timeout=2.0)
            except Exception:
                proc.kill()

    fs_thread = threading.Thread(target=run_fs_usage, daemon=True)
    fs_thread.start()
    time.sleep(1.0)  # let fs_usage attach

    # Compile and send firmware injection
    ok("Sending firmware injection (didFind:YES needsDownload:YES)...")

    INJECT_SRC = r"""
#import <Foundation/Foundation.h>
#import <dlfcn.h>
@protocol AUDaemonProbe <NSObject>
@optional
- (void)didFind:(BOOL)ok info:(id)i updateAvailable:(BOOL)av
   needsDownload:(BOOL)nd error:(id)e;
- (void)didDownload:(BOOL)ok info:(id)i error:(id)e;
- (void)didApply:(BOOL)ok info:(id)i error:(id)e;
- (void)personalizationRequest:(id)r;
@end
int main(void) {
    @autoreleasepool {
        dlopen("/System/Library/PrivateFrameworks/"
               "MobileAccessoryUpdater.framework/MobileAccessoryUpdater",
               RTLD_NOW|RTLD_GLOBAL);
        Protocol *proto =
            NSProtocolFromString(@"AUDaemonProtocol")
         ?: @protocol(AUDaemonProbe);

        NSString *svc = @"com.apple.MobileAccessoryUpdater";
        NSXPCConnection *conn =
            [[NSXPCConnection alloc]
             initWithMachServiceName:svc options:0];
        conn.remoteObjectInterface =
            [NSXPCInterface interfaceWithProtocol:proto];
        [conn resume];
        [NSThread sleepForTimeInterval:0.5];

        NSDictionary *info = @{
            @"productGroup":    @"com.apple.accessory.pencil",
            @"assetID":         @"state-probe-001",
            @"firmwareVersion": @"99.0.0",
            @"deviceClass":     @"Pencil",
        };

        id p = [conn remoteObjectProxy];

        /* Full lifecycle sequence */
        [(id<AUDaemonProbe>)p
            didFind:YES info:info
            updateAvailable:YES needsDownload:YES error:nil];
        [NSThread sleepForTimeInterval:0.3];

        [(id<AUDaemonProbe>)p
            didDownload:YES info:info error:nil];
        [NSThread sleepForTimeInterval:0.3];

        [(id<AUDaemonProbe>)p
            didApply:YES info:info error:nil];
        [NSThread sleepForTimeInterval:0.3];

        /* personalizationRequest — most likely to trigger state write */
        [(id<AUDaemonProbe>)p
            personalizationRequest:@{
                @"personalizationRequired": @YES,
                @"assetID": @"state-probe-001",
            }];
        [NSThread sleepForTimeInterval:1.0];

        [conn invalidate];
    }
    return 0;
}
"""

    import tempfile as tmp
    with tmp.NamedTemporaryFile(suffix=".m", mode="w", delete=False) as f:
        f.write(INJECT_SRC)
        src = f.name
    with tmp.NamedTemporaryFile(suffix="_inject", delete=False) as f:
        exe = f.name

    rc_c, _, err_c = run(
        ["clang", "-fobjc-arc", "-framework", "Foundation",
         "-O0", "-o", exe, src], timeout=15.0)
    os.unlink(src)

    if rc_c == 0:
        run([exe], timeout=10.0)
        os.unlink(exe)
        ok("Injection sent")
    else:
        warn(f"Compile failed: {err_c[:80]}")

    # Watch for 5 more seconds
    time.sleep(5.0)
    fs_done.set()
    fs_thread.join(timeout=3.0)

    if write_lines:
        flag(f"WRITE ACTIVITY DETECTED ({len(write_lines)} lines):")
        for l in write_lines:
            flag(f"  {l}")
        flag("These are the files fudHelperAgent looks for!")
    else:
        ok("No write activity detected in monitored paths")
        info("State may be stored via XPC call to uarpassetmanagerd")
        info("Try: sudo opensnoop -n accessoryupdaterd | grep -v /usr/lib")

    return {"write_lines": write_lines}


# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------

def main() -> int:
    p = argparse.ArgumentParser(
        description="fudHelperAgent startup behavior tracer",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__,
    )
    p.add_argument("--verbose", "-v", action="store_true")
    p.add_argument("--observe", type=float, default=5.0,
                   help="Seconds to observe after launch (default: 5)")
    p.add_argument("--skip-trace",   action="store_true",
                   help="Skip dtrace startup trace")
    p.add_argument("--skip-writes",  action="store_true",
                   help="Skip injection write tracer")
    p.add_argument("--output-dir", type=Path, default=OUTPUT_DIR)
    args = p.parse_args()

    if os.geteuid() != 0:
        print("\n[!!!] This script requires sudo for dtrace and fs_usage.")
        print(f"      Run: sudo python3 {sys.argv[0]}\n")
        return 1

    print(f"\n{'=' * 70}")
    print(f"  fudHelperAgent Behavior Tracer  v{SCRIPT_VERSION}")
    print(f"  uid={os.getuid()}  euid={os.geteuid()}")
    print(f"{'=' * 70}")

    trace_result  = {}
    write_result  = {}

    if not args.skip_trace:
        trace_result = run_trace(args.observe, args.verbose)

    if not args.skip_writes:
        write_result = watch_injection_writes(args.verbose)

    section("SUMMARY")
    state_files = trace_result.get("state_files", [])
    write_lines = write_result.get("write_lines", [])

    if state_files:
        flag("fudHelperAgent reads these state files on startup:")
        for f_ in state_files:
            flag(f"  {f_}")
    if write_lines:
        flag("accessoryupdaterd writes to these paths during injection:")
        for l in write_lines:
            flag(f"  {l}")
    if state_files and write_lines:
        flag("CROSS-REFERENCE: do injections write what fudHelperAgent reads?")

    if not state_files and not write_lines:
        info("No direct file I/O found for state check.")
        info("State is likely stored via uarpassetmanagerd XPC call.")
        info("Next step: probe uarpassetmanagerd directly.")

    args.output_dir.mkdir(parents=True, exist_ok=True)
    ts = datetime.now().strftime("%Y%m%d_%H%M%S")
    report = {
        "timestamp": datetime.now().isoformat(),
        "trace":  trace_result,
        "writes": write_result,
    }
    out = args.output_dir / f"fud_trace_{ts}.json"
    out.write_text(__import__("json").dumps(report, indent=2, default=str))
    print(f"\n  JSON: {out}\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
