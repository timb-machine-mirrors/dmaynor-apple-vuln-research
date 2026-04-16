#!/usr/bin/env python3
"""
crash-analysis-loop.py — Autonomous Apple Silicon Crash Analysis Loop

Monitors /Library/Logs/DiagnosticReports for new crashes, categorizes them,
runs Ghidra headless analysis on crashing binaries, and maintains a running
findings report.

Usage:
    ./scripts/crash-analysis-loop.py                  # continuous monitoring
    ./scripts/crash-analysis-loop.py --once            # single pass
    ./scripts/crash-analysis-loop.py --backfill        # analyze existing crashes
    ./scripts/crash-analysis-loop.py --interval 30     # check every 30 seconds

Outputs:
    ~/research/findings.md          — running findings report
    ~/research/crashes/             — individual crash analysis files
    ~/research/ghidra_projects/     — Ghidra analysis databases
"""

import os
import sys
import json
import re
import time
import hashlib
import subprocess
import glob
from datetime import datetime
from pathlib import Path
from typing import Optional

# ============================================================================
# Configuration
# ============================================================================

REPORT_DIR = "/Library/Logs/DiagnosticReports"
RESEARCH_DIR = Path.home() / "research"
CRASHES_DIR = RESEARCH_DIR / "crashes"
GHIDRA_PROJECTS = RESEARCH_DIR / "ghidra_projects"
FINDINGS_MD = RESEARCH_DIR / "findings.md"
STATE_FILE = RESEARCH_DIR / ".crash_loop_state.json"
HEARTBEAT_FILE = RESEARCH_DIR / ".crash_loop_heartbeat"

GHIDRA_HOME = "/opt/homebrew/Cellar/ghidra/12.0.4/libexec"
ANALYZE_HEADLESS = f"{GHIDRA_HOME}/support/analyzeHeadless"

# Kernelcache for kext extraction
KC_DECOMPRESSED_PERSIST = str(Path("/Users/dmaynor/code/apple-vuln-research/artifacts/kernelcache-25E253-arm64e.macho"))
KC_DECOMPRESSED_TMP = "/tmp/kc_dec/kernelcache.im4p.decompressed"
KC_DECOMPRESSED = KC_DECOMPRESSED_PERSIST if os.path.exists(KC_DECOMPRESSED_PERSIST) else KC_DECOMPRESSED_TMP

# ============================================================================
# Crash Parser
# ============================================================================

class CrashReport:
    def __init__(self, path: str):
        self.path = path
        self.filename = os.path.basename(path)
        self.ext = self.filename.rsplit(".", 1)[-1] if "." in self.filename else ""
        self.mtime = os.path.getmtime(path)
        self.category = "UNKNOWN"
        self.severity = "LOW"
        self.process = ""
        self.signal = ""
        self.faulting_module = ""
        self.crash_address = ""
        self.crash_signature = ""
        self.is_kext = False
        self.is_dext = False
        self.is_kernel_panic = False
        self.raw_content = ""
        self.parsed = False

    def parse(self):
        """Parse the crash report and extract key fields."""
        try:
            with open(self.path, "r", errors="replace") as f:
                self.raw_content = f.read(500000)  # Cap at 500KB
        except Exception as e:
            self.crash_signature = f"READ_ERROR: {e}"
            return

        self.parsed = True

        if self.ext == "panic":
            self._parse_panic()
        elif self.ext == "ips":
            self._parse_ips()
        elif self.ext == "diag":
            self._parse_diag()
        elif self.ext == "shutdownStall":
            self._parse_stall()

        # Generate signature
        self._generate_signature()

    def _parse_panic(self):
        self.category = "KERNEL_PANIC"
        self.severity = "CRITICAL"
        self.is_kernel_panic = True

        # Extract panic string
        m = re.search(r'"panicString"\s*:\s*"(.*?)"', self.raw_content, re.DOTALL)
        panic_str = m.group(1) if m else self.raw_content

        # Extract faulting module from backtrace
        kext_match = re.search(
            r'Kernel Extensions in backtrace:.*?'
            r'(com\.apple\.\S+)\(([^)]+)\).*?@(0x[0-9a-f]+)->(0x[0-9a-f]+)',
            panic_str, re.DOTALL
        )
        if kext_match:
            self.faulting_module = kext_match.group(1)
            self.is_kext = True
            if "DriverKit" in self.faulting_module or "dext" in self.faulting_module.lower():
                self.is_dext = True

        # Extract crash PC
        pc_match = re.search(r'pc:\s*(0x[0-9a-f]+)', panic_str)
        if pc_match:
            self.crash_address = pc_match.group(1)

        # Extract panicked process
        proc_match = re.search(r'Panicked task.*?:\s*pid\s+(\d+):\s*(\S+)', panic_str)
        if proc_match:
            self.process = proc_match.group(2)

        # Extract FAR (fault address)
        far_match = re.search(r'far:\s*(0x[0-9a-f]+)', panic_str)
        if far_match:
            far = far_match.group(1)
            if far == "0x0000000000000000":
                self.signal = "NULL_DEREF"
            else:
                self.signal = f"FAR={far}"

        # Extract kernel slide
        slide_match = re.search(r'KernelCache slide:\s*(0x[0-9a-f]+)', panic_str)
        self.kernel_slide = slide_match.group(1) if slide_match else ""

    def _parse_ips(self):
        # Try to parse as JSON first
        try:
            # IPS files have a header line then JSON
            lines = self.raw_content.split("\n", 1)
            if len(lines) > 1:
                header = json.loads(lines[0])
                bug_type = header.get("bug_type", "")
                if bug_type == "309":
                    self.category = "CRASH"
                    self.severity = "HIGH"
                elif "Jetsam" in self.filename:
                    self.category = "JETSAM"
                    self.severity = "LOW"
                else:
                    self.category = "CRASH"
                    self.severity = "MEDIUM"
        except (json.JSONDecodeError, IndexError):
            self.category = "CRASH"
            self.severity = "MEDIUM"

        # Extract process name
        proc_match = re.match(r'([^_]+)_', self.filename)
        if proc_match:
            self.process = proc_match.group(1)

        # Check for exception type
        exc_match = re.search(r'"exception_type"\s*:\s*"([^"]+)"', self.raw_content)
        if exc_match:
            self.signal = exc_match.group(1)
            if "SEGV" in self.signal or "SIGBUS" in self.signal:
                self.severity = "CRITICAL"

        # Check if it's our research tools
        if any(t in self.raw_content for t in
               ["apple-vuln-research", "vuln_surface", "_probe", "_fuzz",
                "iokit_discovery", "xpc_discovery", "jpeg_poc"]):
            self.severity = "HIGH"
            self.category = "RESEARCH_TRIGGERED"

    def _parse_diag(self):
        if "cpu_resource" in self.filename:
            self.category = "CPU_RESOURCE"
            self.severity = "LOW"
        elif "disk" in self.filename:
            self.category = "DISK_RESOURCE"
            self.severity = "LOW"
        else:
            self.category = "DIAGNOSTIC"
            self.severity = "LOW"

        proc_match = re.match(r'([^_]+)_', self.filename)
        if proc_match:
            self.process = proc_match.group(1)

    def _parse_stall(self):
        self.category = "SHUTDOWN_STALL"
        self.severity = "MEDIUM"

    def _generate_signature(self):
        """Generate a unique crash signature for deduplication."""
        parts = [self.category, self.faulting_module or self.process, self.signal]
        if self.crash_address:
            # Use offset within module, not absolute address (KASLR-independent)
            parts.append(self.crash_address[-4:])  # Last 4 hex digits
        self.crash_signature = "|".join(filter(None, parts))

    @property
    def is_interesting(self):
        """Is this crash worth deep analysis?"""
        if self.is_kernel_panic:
            return True
        if self.is_kext or self.is_dext:
            return True
        if self.severity in ("CRITICAL", "HIGH"):
            return True
        if self.category == "RESEARCH_TRIGGERED":
            return True
        return False


# ============================================================================
# Ghidra Headless Analysis
# ============================================================================

class GhidraAnalyzer:
    def __init__(self):
        self.available = os.path.exists(ANALYZE_HEADLESS)
        self.kc_available = os.path.exists(KC_DECOMPRESSED)

    def extract_kext(self, bundle_id: str, output_dir: Path) -> Optional[str]:
        """Extract a kext from the kernelcache using ipsw."""
        if not self.kc_available:
            return None

        output_dir.mkdir(parents=True, exist_ok=True)
        try:
            result = subprocess.run(
                ["ipsw", "kernel", "extract", KC_DECOMPRESSED, bundle_id,
                 "-o", str(output_dir), "--imports"],
                capture_output=True, text=True, timeout=120
            )
            if result.returncode == 0:
                # Find the extracted binary
                for f in output_dir.iterdir():
                    if f.is_file() and not f.name.startswith("."):
                        return str(f)
        except (subprocess.TimeoutExpired, FileNotFoundError):
            pass
        return None

    def analyze_crash_address(self, binary_path: str, crash_offset: int,
                               project_dir: Path) -> dict:
        """Run Ghidra headless analysis on a binary at a specific offset."""
        if not self.available:
            return {"error": "Ghidra not available"}

        project_dir.mkdir(parents=True, exist_ok=True)
        project_name = f"analysis_{crash_offset:x}"

        # Write a Ghidra script to analyze the crash location
        script = project_dir / "analyze_crash.py"
        script.write_text(f'''
# Ghidra headless analysis script
# Analyzes function containing crash address

from ghidra.program.model.listing import CodeUnit
from ghidra.app.decompiler import DecompInterface
import json

crash_offset = {crash_offset}
results = {{}}

# Find the function containing the crash address
fm = currentProgram.getFunctionManager()
addr_space = currentProgram.getAddressFactory().getDefaultAddressSpace()

# Get base address of the program
base = currentProgram.getImageBase().getOffset()
target_addr = addr_space.getAddress(base + crash_offset)

func = fm.getFunctionContaining(target_addr)
if func:
    results["function_name"] = func.getName()
    results["function_addr"] = hex(func.getEntryPoint().getOffset())
    results["function_size"] = func.getBody().getNumAddresses()

    # Decompile
    decomp = DecompInterface()
    decomp.openProgram(currentProgram)
    dec_results = decomp.decompileFunction(func, 30, monitor)

    if dec_results.depiledFunction():
        c_code = dec_results.getDecompiledFunction().getC()
        results["decompiled"] = c_code[:5000]  # Cap at 5KB

    # Get calling functions
    callers = []
    refs = getReferencesTo(func.getEntryPoint())
    for ref in refs:
        caller_func = fm.getFunctionContaining(ref.getFromAddress())
        if caller_func:
            callers.append(caller_func.getName())
    results["callers"] = list(set(callers))[:10]

    # Classify the bug
    if "null" in results.get("decompiled", "").lower() or crash_offset == 0:
        results["bug_class"] = "NULL_DEREFERENCE"
    elif "memcpy" in results.get("decompiled", "") or "memmove" in results.get("decompiled", ""):
        results["bug_class"] = "POTENTIAL_BUFFER_OVERFLOW"
    else:
        results["bug_class"] = "UNKNOWN"
else:
    results["error"] = f"No function found at offset {{hex(crash_offset)}}"

# Write results
import java.io
fw = java.io.FileWriter(str("{project_dir}/results.json"))
fw.write(json.dumps(results, indent=2))
fw.close()
''')

        try:
            result = subprocess.run(
                [ANALYZE_HEADLESS, str(project_dir), project_name,
                 "-import", binary_path,
                 "-postScript", str(script),
                 "-deleteProject",  # Clean up after
                 "-noanalysis" if False else ""],  # Run full analysis
                capture_output=True, text=True, timeout=300
            )

            # Read results
            results_file = project_dir / "results.json"
            if results_file.exists():
                with open(results_file) as f:
                    return json.load(f)
        except (subprocess.TimeoutExpired, FileNotFoundError, json.JSONDecodeError) as e:
            return {"error": str(e)}

        return {"error": "Ghidra analysis produced no output"}


# ============================================================================
# Report Generator
# ============================================================================

class ReportGenerator:
    def __init__(self):
        self.findings = []

    def add_finding(self, crash: CrashReport, analysis: dict = None):
        self.findings.append({
            "crash": crash,
            "analysis": analysis,
            "timestamp": datetime.now().isoformat()
        })

    def generate(self):
        """Generate/update the findings markdown report."""
        lines = [
            "# Autonomous Crash Analysis Findings",
            "",
            f"**Last Updated:** {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}",
            f"**Total Crashes Analyzed:** {len(self.findings)}",
            f"**Critical:** {sum(1 for f in self.findings if f['crash'].severity == 'CRITICAL')}",
            f"**High:** {sum(1 for f in self.findings if f['crash'].severity == 'HIGH')}",
            "",
            "---",
            ""
        ]

        # Group by severity
        for severity in ["CRITICAL", "HIGH", "MEDIUM", "LOW"]:
            matching = [f for f in self.findings if f["crash"].severity == severity]
            if not matching:
                continue

            lines.append(f"## {severity} ({len(matching)})")
            lines.append("")

            for finding in matching:
                crash = finding["crash"]
                analysis = finding.get("analysis", {})

                lines.append(f"### {crash.filename}")
                lines.append(f"- **Category:** {crash.category}")
                lines.append(f"- **Process:** {crash.process}")
                lines.append(f"- **Signature:** `{crash.crash_signature}`")

                if crash.faulting_module:
                    lines.append(f"- **Faulting Module:** {crash.faulting_module}")
                if crash.crash_address:
                    lines.append(f"- **Crash Address:** {crash.crash_address}")
                if crash.signal:
                    lines.append(f"- **Signal/Fault:** {crash.signal}")

                if analysis and "error" not in analysis:
                    lines.append(f"- **Function:** {analysis.get('function_name', 'unknown')}")
                    lines.append(f"- **Bug Class:** {analysis.get('bug_class', 'unknown')}")
                    if "callers" in analysis:
                        lines.append(f"- **Called By:** {', '.join(analysis['callers'][:5])}")
                    if "decompiled" in analysis:
                        lines.append("")
                        lines.append("<details><summary>Decompiled Code</summary>")
                        lines.append("")
                        lines.append("```c")
                        lines.append(analysis["decompiled"][:3000])
                        lines.append("```")
                        lines.append("</details>")

                # Suggested test inputs
                if crash.is_interesting:
                    lines.append("")
                    lines.append("**Suggested Follow-up:**")
                    if crash.signal == "NULL_DEREF":
                        lines.append("- Fuzz the same selector with controlled pointer values")
                        lines.append("- Check if NULL can be replaced with attacker-controlled address")
                    if crash.is_kext:
                        lines.append(f"- Extract and disassemble {crash.faulting_module}")
                        lines.append("- Map the IOKit selector dispatch table")
                        lines.append("- Test adjacent selectors for similar bugs")
                    if crash.category == "RESEARCH_TRIGGERED":
                        lines.append("- Minimize the triggering input")
                        lines.append("- Determine if the crash is exploitable (write vs read)")

                lines.append("")

        FINDINGS_MD.write_text("\n".join(lines))
        print(f"[+] Report updated: {FINDINGS_MD}")


# ============================================================================
# State Management
# ============================================================================

def load_state() -> dict:
    if STATE_FILE.exists():
        with open(STATE_FILE) as f:
            return json.load(f)
    return {"seen_files": {}, "signatures": {}, "iteration": 0}

def save_state(state: dict):
    with open(STATE_FILE, "w") as f:
        json.dump(state, f, indent=2)

def update_heartbeat(iteration: int, phase: str, stats: dict):
    with open(HEARTBEAT_FILE, "w") as f:
        f.write(f"iteration={iteration}\n")
        f.write(f"phase={phase}\n")
        f.write(f"timestamp={datetime.utcnow().isoformat()}Z\n")
        for k, v in stats.items():
            f.write(f"{k}={v}\n")


# ============================================================================
# Main Loop
# ============================================================================

def scan_reports(state: dict) -> list:
    """Scan for new crash reports."""
    new_crashes = []

    patterns = ["*.panic", "*.ips", "*.diag", "*.shutdownStall", "*.crash"]
    for pattern in patterns:
        for path in glob.glob(os.path.join(REPORT_DIR, pattern)):
            filename = os.path.basename(path)
            mtime = os.path.getmtime(path)

            # Skip already-seen files (by name + mtime)
            key = f"{filename}:{mtime}"
            if key in state["seen_files"]:
                continue

            crash = CrashReport(path)
            crash.parse()

            # Deduplicate by signature
            if crash.crash_signature in state["signatures"]:
                state["seen_files"][key] = "duplicate"
                continue

            new_crashes.append(crash)
            state["seen_files"][key] = crash.crash_signature
            state["signatures"][crash.crash_signature] = {
                "first_seen": datetime.now().isoformat(),
                "file": filename,
                "severity": crash.severity
            }

    return new_crashes


def analyze_crash(crash: CrashReport, ghidra: GhidraAnalyzer) -> dict:
    """Run deep analysis on an interesting crash."""
    analysis = {
        "analyzed_at": datetime.now().isoformat(),
        "ghidra_available": ghidra.available
    }

    if not crash.is_kernel_panic or not crash.faulting_module:
        analysis["skip_reason"] = "Not a kernel panic with identifiable module"
        return analysis

    print(f"  [*] Extracting {crash.faulting_module} from kernelcache...")
    kext_dir = CRASHES_DIR / crash.crash_signature.replace("|", "_")
    binary = ghidra.extract_kext(crash.faulting_module, kext_dir)

    if not binary:
        analysis["skip_reason"] = "Could not extract kext binary"
        return analysis

    analysis["binary_path"] = binary
    print(f"  [*] Running Ghidra analysis on {binary}...")

    # Calculate crash offset within the kext
    # This requires knowing the kext load address from the panic log
    # For now, store the absolute address and note it needs KASLR adjustment
    if crash.crash_address:
        analysis["crash_address"] = crash.crash_address
        analysis["note"] = "Offset calculation requires kernel slide from panic log"

        # Try to extract kernel slide and compute offset
        slide_match = re.search(r'KernelCache slide:\s*(0x[0-9a-f]+)', crash.raw_content)
        kext_match = re.search(
            re.escape(crash.faulting_module) + r'.*?@(0x[0-9a-f]+)',
            crash.raw_content
        )
        if slide_match and kext_match:
            kext_base = int(kext_match.group(1), 16)
            crash_pc = int(crash.crash_address, 16)
            offset = crash_pc - kext_base
            analysis["crash_offset_from_kext"] = hex(offset)
            analysis["kext_load_addr"] = hex(kext_base)

            # Run Ghidra analysis at this offset
            ghidra_result = ghidra.analyze_crash_address(
                binary, offset, GHIDRA_PROJECTS / crash.faulting_module.replace(".", "_")
            )
            analysis.update(ghidra_result)

    return analysis


REPO_DIR = Path("/Users/dmaynor/code/apple-vuln-research")

def _auto_commit_push(iteration: int, new_count: int):
    """Auto-commit and push findings to protect against crashes."""
    try:
        # Add research findings and crash analysis artifacts
        files_to_add = [
            str(FINDINGS_MD),
            str(STATE_FILE),
            str(CRASHES_DIR),
        ]
        # Also add any findings in the repo
        repo_findings = REPO_DIR / "findings"
        if repo_findings.exists():
            files_to_add.append(str(repo_findings))

        for f in files_to_add:
            subprocess.run(["git", "-C", str(REPO_DIR), "add", f],
                          capture_output=True, timeout=10)

        # Check if there's anything to commit
        status = subprocess.run(
            ["git", "-C", str(REPO_DIR), "status", "--porcelain"],
            capture_output=True, text=True, timeout=10
        )
        if not status.stdout.strip():
            return  # Nothing to commit

        msg = f"Auto-commit: crash monitor iteration {iteration}"
        if new_count > 0:
            msg = f"Auto-commit: {new_count} new crash(es) analyzed (iteration {iteration})"

        subprocess.run(
            ["git", "-C", str(REPO_DIR), "commit", "-m", msg],
            capture_output=True, timeout=30
        )
        result = subprocess.run(
            ["git", "-C", str(REPO_DIR), "push", "origin", "main"],
            capture_output=True, text=True, timeout=60
        )
        if result.returncode == 0:
            print(f"  [git] Committed and pushed (iteration {iteration})")
        else:
            print(f"  [git] Push failed: {result.stderr[:100]}")

    except (subprocess.TimeoutExpired, Exception) as e:
        print(f"  [git] Auto-commit error: {e}")


def main():
    import argparse
    parser = argparse.ArgumentParser(description="Autonomous crash analysis loop")
    parser.add_argument("--once", action="store_true", help="Single pass, then exit")
    parser.add_argument("--backfill", action="store_true", help="Analyze all existing crashes")
    parser.add_argument("--interval", type=int, default=60, help="Seconds between checks")
    args = parser.parse_args()

    # Setup
    for d in [RESEARCH_DIR, CRASHES_DIR, GHIDRA_PROJECTS]:
        d.mkdir(parents=True, exist_ok=True)

    state = load_state() if not args.backfill else {"seen_files": {}, "signatures": {}, "iteration": 0}
    ghidra = GhidraAnalyzer()
    report = ReportGenerator()

    print("=" * 60)
    print("  Autonomous Apple Silicon Crash Analysis Loop")
    print(f"  Monitoring: {REPORT_DIR}")
    print(f"  Output:     {FINDINGS_MD}")
    print(f"  Ghidra:     {'available' if ghidra.available else 'NOT FOUND'}")
    print(f"  KC:         {'available' if ghidra.kc_available else 'NOT FOUND'}")
    print(f"  Interval:   {args.interval}s")
    print("=" * 60)

    while True:
        state["iteration"] += 1
        iteration = state["iteration"]
        ts = datetime.now().strftime("%Y-%m-%d %H:%M:%S")

        print(f"\n[{ts}] === Iteration {iteration} ===")
        update_heartbeat(iteration, "scanning", {})

        # Scan for new crashes
        new_crashes = scan_reports(state)
        print(f"  Found {len(new_crashes)} new crash reports")

        stats = {
            "new_crashes": len(new_crashes),
            "total_seen": len(state["seen_files"]),
            "total_signatures": len(state["signatures"])
        }

        # Analyze interesting crashes
        interesting = [c for c in new_crashes if c.is_interesting]
        if interesting:
            print(f"  {len(interesting)} are interesting (kext/DEXT/panic/research)")

        for crash in new_crashes:
            print(f"  [{crash.severity}] {crash.category}: {crash.filename}")
            if crash.faulting_module:
                print(f"    Module: {crash.faulting_module}")
            if crash.crash_address:
                print(f"    PC: {crash.crash_address}")
            if crash.signal:
                print(f"    Signal: {crash.signal}")

            analysis = {}
            if crash.is_interesting and ghidra.available:
                update_heartbeat(iteration, f"analyzing:{crash.filename}", stats)
                analysis = analyze_crash(crash, ghidra)

            report.add_finding(crash, analysis)

            # Save individual crash analysis
            crash_file = CRASHES_DIR / f"{crash.filename}.analysis.json"
            with open(crash_file, "w") as f:
                json.dump({
                    "filename": crash.filename,
                    "category": crash.category,
                    "severity": crash.severity,
                    "process": crash.process,
                    "signal": crash.signal,
                    "faulting_module": crash.faulting_module,
                    "crash_address": crash.crash_address,
                    "signature": crash.crash_signature,
                    "is_kext": crash.is_kext,
                    "is_dext": crash.is_dext,
                    "analysis": analysis
                }, f, indent=2)

        # Update report
        if new_crashes:
            report.generate()

        # Save state
        save_state(state)

        # Auto-commit and push research findings every 5 iterations or when new crashes found
        if new_crashes or iteration % 5 == 0:
            update_heartbeat(iteration, "committing", stats)
            _auto_commit_push(iteration, len(new_crashes))

        update_heartbeat(iteration, "idle", stats)

        if args.once or args.backfill:
            print(f"\nSingle pass complete. {len(new_crashes)} crashes processed.")
            break

        print(f"  Sleeping {args.interval}s...")
        time.sleep(args.interval)


if __name__ == "__main__":
    main()
