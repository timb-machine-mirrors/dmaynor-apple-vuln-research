#!/usr/bin/env python3
from __future__ import annotations

import argparse
import concurrent.futures
import dataclasses
import hashlib
import json
import logging
import os
import pathlib
import plistlib
import re
import shlex
import shutil
import subprocess
import tempfile
import textwrap
import threading
import time
from datetime import datetime, timezone
from typing import Iterable


LOG = logging.getLogger("crash_research_loop")

DEFAULT_DIAGNOSTIC_DIRS = [
    pathlib.Path("/Library/Logs/DiagnosticReports"),
]

DEFAULT_PANIC_DIRS = [
    pathlib.Path("/Library/Logs/DiagnosticReports"),
    pathlib.Path("/Library/Logs/PanicReporter"),
]
DEFAULT_PERSISTED_KERNELCACHE_NAME = "kernelcache-25E253-arm64e.macho"

DEFAULT_BINARY_ROOTS = [
    pathlib.Path("/System/Library/Extensions"),
    pathlib.Path("/Library/Extensions"),
    pathlib.Path("/Library/SystemExtensions"),
    pathlib.Path("/System/Library/DriverExtensions"),
]

GHIDRA_RELATIVE_SCRIPT = pathlib.Path("ghidra_scripts") / "CrashDecompiler.java"
DEFAULT_REPORT_PATH = pathlib.Path("~/research/findings.md").expanduser()
DEFAULT_STATE_PATH = pathlib.Path(".state/crash_research_state.json")
DEFAULT_REPORT_MIRROR_PATH = pathlib.Path("artifacts/findings.md")
DEFAULT_FOLLOWUP_OUTPUT_ROOT = pathlib.Path("artifacts/followup-jobs")
USB_UVDM_UARP_CAMPAIGN = "usb-uvdm-uarp"
SUPPORTED_CAMPAIGNS = (USB_UVDM_UARP_CAMPAIGN,)

CRASH_FILE_SUFFIXES = {
    ".crash",
    ".ips",
    ".panic",
}


@dataclasses.dataclass
class CrashRecord:
    source_path: str
    report_type: str
    process_name: str | None
    event_time: str | None
    exception_type: str | None
    exception_codes: str | None
    signal: str | None
    fault_address: str | None
    faulting_module: str | None
    faulting_binary: str | None
    module_load_address: str | None
    module_end_address: str | None
    module_kind: str | None
    signature: str
    backtrace: list[str]
    raw_excerpt: str
    binary_candidates: list[str]
    metadata: dict[str, str]


@dataclasses.dataclass
class AnalysisResult:
    crash: CrashRecord
    ghidra_status: str
    ghidra_function: str | None
    ghidra_entry: str | None
    ghidra_decompilation: str | None
    ghidra_instruction_window: list[str]
    bug_class: str
    severity: str
    root_cause: str
    test_inputs: list[str]
    analysis_time: str
    notes: list[str]
    finding_status: str
    analysis_target: str | None
    provenance: list["CrashProvenance"]


@dataclasses.dataclass
class CrashProvenance:
    job_id: str
    recipe: str
    title: str
    confidence: str
    matched_by: list[str]
    status_at_observation: str
    observed_at: str
    service_name: str | None
    command: list[str]


@dataclasses.dataclass
class FollowupJob:
    job_id: str
    signature: str
    title: str
    rationale: str
    recipe: str
    command: list[str]
    cwd: str
    timeout_seconds: int
    artifact_dir: str
    service_name: str | None
    success_exit_codes: list[int] = dataclasses.field(default_factory=lambda: [0])
    status: str = "queued"
    created_at: str = dataclasses.field(default_factory=lambda: datetime.now(timezone.utc).isoformat())
    started_at: str | None = None
    completed_at: str | None = None
    exit_code: int | None = None
    stdout_path: str | None = None
    stderr_path: str | None = None
    summary: str | None = None
    observed_crash_signatures: list[str] = dataclasses.field(default_factory=list)


class StateStore:
    def __init__(self, path: pathlib.Path) -> None:
        self.path = path
        self.path.parent.mkdir(parents=True, exist_ok=True)
        self._lock = threading.Lock()
        self._state = {
            "processed_files": {},
            "signature_reports": {},
            "followup_jobs": {},
            "crash_provenance": {},
        }
        if self.path.exists():
            self._state = json.loads(self.path.read_text())
        self._state.setdefault("processed_files", {})
        self._state.setdefault("signature_reports", {})
        self._state.setdefault("followup_jobs", {})
        self._state.setdefault("crash_provenance", {})

    def processed_signature(self, crash: CrashRecord) -> str | None:
        return self._state["signature_reports"].get(crash.signature)

    def should_process_file(self, path: pathlib.Path) -> bool:
        stat = path.stat()
        fingerprint = f"{stat.st_mtime_ns}:{stat.st_size}"
        previous = self._state["processed_files"].get(str(path))
        return previous != fingerprint

    def mark_file_processed(self, path: pathlib.Path) -> None:
        stat = path.stat()
        fingerprint = f"{stat.st_mtime_ns}:{stat.st_size}"
        with self._lock:
            self._state["processed_files"][str(path)] = fingerprint
            self._flush()

    def mark_signature_reported(self, analysis: AnalysisResult) -> None:
        with self._lock:
            self._state["signature_reports"][analysis.crash.signature] = analysis.analysis_time
            self._flush()

    def has_followup_job(self, job_id: str) -> bool:
        return job_id in self._state["followup_jobs"]

    def upsert_followup_job(self, job: FollowupJob) -> None:
        with self._lock:
            self._state["followup_jobs"][job.job_id] = dataclasses.asdict(job)
            self._flush()

    def get_followup_job(self, job_id: str) -> FollowupJob | None:
        payload = self._state["followup_jobs"].get(job_id)
        if not payload:
            return None
        return FollowupJob(**payload)

    def jobs_for_signature(self, signature: str) -> list[FollowupJob]:
        jobs = [
            FollowupJob(**payload)
            for payload in self._state["followup_jobs"].values()
            if payload.get("signature") == signature
        ]
        jobs.sort(key=lambda job: (job.created_at, job.recipe, job.job_id))
        return jobs

    def recoverable_followup_jobs(self) -> list[FollowupJob]:
        jobs = []
        for payload in self._state["followup_jobs"].values():
            if payload.get("status") in {"queued", "running"}:
                payload = dict(payload)
                payload["status"] = "queued"
                payload["started_at"] = None
                jobs.append(FollowupJob(**payload))
        jobs.sort(key=lambda job: (job.created_at, job.recipe, job.job_id))
        return jobs

    def followup_status_counts(self) -> dict[str, int]:
        counts = {
            "queued": 0,
            "running": 0,
            "succeeded": 0,
            "failed": 0,
            "blocked": 0,
            "timed_out": 0,
        }
        for payload in self._state["followup_jobs"].values():
            status = payload.get("status", "queued")
            counts[status] = counts.get(status, 0) + 1
        return counts

    def all_followup_jobs(self) -> list[FollowupJob]:
        jobs = [FollowupJob(**payload) for payload in self._state["followup_jobs"].values()]
        jobs.sort(key=lambda job: (job.created_at, job.recipe, job.job_id))
        return jobs

    def record_crash_provenance(self, signature: str, provenance: list[CrashProvenance]) -> None:
        if not provenance:
            return
        with self._lock:
            existing = {
                entry["job_id"]: entry for entry in self._state["crash_provenance"].get(signature, [])
            }
            for item in provenance:
                existing[item.job_id] = dataclasses.asdict(item)
                job_payload = self._state["followup_jobs"].get(item.job_id)
                if job_payload is not None:
                    observed = list(job_payload.get("observed_crash_signatures", []))
                    if signature not in observed:
                        observed.append(signature)
                    job_payload["observed_crash_signatures"] = observed
            merged = sorted(existing.values(), key=lambda entry: (entry["observed_at"], entry["job_id"]))
            self._state["crash_provenance"][signature] = merged
            self._flush()

    def provenance_for_signature(self, signature: str) -> list[CrashProvenance]:
        entries = self._state["crash_provenance"].get(signature, [])
        provenance = [CrashProvenance(**entry) for entry in entries]
        provenance.sort(key=lambda item: (item.observed_at, item.job_id))
        return provenance

    def _flush(self) -> None:
        self.path.write_text(json.dumps(self._state, indent=2, sort_keys=True))


class ReportWriter:
    def __init__(self, path: pathlib.Path, mirror_path: pathlib.Path | None = None) -> None:
        self.path = path
        self.mirror_path = mirror_path
        self.path.parent.mkdir(parents=True, exist_ok=True)
        if self.mirror_path:
            self.mirror_path.parent.mkdir(parents=True, exist_ok=True)
        self._lock = threading.Lock()
        self._ensure_report_file(self.path)
        if self.mirror_path:
            self._ensure_report_file(self.mirror_path)

    def append(
        self,
        analysis: AnalysisResult,
        followup_jobs: list[FollowupJob] | None = None,
        provenance: list[CrashProvenance] | None = None,
    ) -> None:
        entry = self._render_entry(
            analysis,
            followup_jobs=followup_jobs or [],
            provenance=provenance or [],
        )
        with self._lock:
            for target in filter(None, [self.path, self.mirror_path]):
                text = target.read_text() if target.exists() else ""
                if text and not text.endswith("\n"):
                    text += "\n"
                updated = self._upsert_entry(text, analysis.crash.signature, entry)
                target.write_text(updated)

    def _ensure_report_file(self, path: pathlib.Path) -> None:
        if path.exists() and path.stat().st_size > 0:
            return
        path.write_text(
            "# Apple Silicon Security Research Findings\n\n"
            "This report is maintained automatically by `crash_research_loop.py`.\n\n"
        )

    def _render_entry(
        self,
        analysis: AnalysisResult,
        followup_jobs: list[FollowupJob],
        provenance: list[CrashProvenance],
    ) -> str:
        if analysis.crash.report_type == "campaign":
            return self._render_campaign_entry(analysis, followup_jobs)
        crash = analysis.crash
        binary = crash.faulting_binary or "unresolved"
        crash_time = crash.event_time or "unknown"
        decomp = analysis.ghidra_decompilation or "Ghidra did not return decompiled output."
        decomp = decomp.strip()
        if len(decomp) > 3000:
            decomp = decomp[:3000].rstrip() + "\n/* truncated */"
        instruction_block = "\n".join(analysis.ghidra_instruction_window) or "No nearby instructions captured."
        test_inputs = "\n".join(f"- {item}" for item in analysis.test_inputs) or "- No follow-on input ideas extracted."
        notes = "\n".join(f"- {item}" for item in analysis.notes) or "- None."
        backtrace = "\n".join(f"- `{frame}`" for frame in crash.backtrace[:8]) or "- Not captured."
        followup_jobs_block = format_followup_jobs_markdown(followup_jobs)
        provenance_block = format_crash_provenance_markdown(provenance)

        return textwrap.dedent(
            f"""\
            ## {crash.signature}

            - First seen: `{crash_time}`
            - Report source: `{crash.source_path}`
            - Process: `{crash.process_name or "unknown"}`
            - Faulting module: `{crash.faulting_module or "unknown"}`
            - Faulting binary: `{binary}`
            - Analysis target: `{analysis.analysis_target or "unresolved"}`
            - Module kind: `{crash.module_kind or "unknown"}`
            - Fault address: `{crash.fault_address or "unknown"}`
            - Finding status: `{analysis.finding_status}`
            - Bug class: `{analysis.bug_class}`
            - Severity: `{analysis.severity}`
            - Ghidra status: `{analysis.ghidra_status}`
            - Function: `{analysis.ghidra_function or "unresolved"}`
            - Function entry: `{analysis.ghidra_entry or "unknown"}`

            ### Root Cause Analysis

            {analysis.root_cause}

            ### Crash Context

            - Exception type: `{crash.exception_type or "unknown"}`
            - Exception summary: `{summarize_exception_codes(crash.exception_codes)}`
            - Signal: `{crash.signal or "unknown"}`
            - Key metadata: `{json.dumps(crash.metadata, sort_keys=True)}`

            ### Stack Summary

            {backtrace}

            ### Decompiled Function

            ```c
            {decomp}
            ```

            ### Nearby Instructions

            ```asm
            {instruction_block}
            ```

            ### Additional Test Inputs

            {test_inputs}

            ### Follow-up Provenance

            {provenance_block}

            ### Autonomous Follow-up Jobs

            {followup_jobs_block}

            ### Notes

            {notes}
            """
        ) + "\n"

    def _render_campaign_entry(
        self,
        analysis: AnalysisResult,
        followup_jobs: list[FollowupJob],
    ) -> str:
        crash = analysis.crash
        test_inputs = "\n".join(f"- {item}" for item in analysis.test_inputs) or "- None."
        notes = "\n".join(f"- {item}" for item in analysis.notes) or "- None."
        followup_jobs_block = format_followup_jobs_markdown(followup_jobs)
        return textwrap.dedent(
            f"""\
## {crash.signature}

- Kind: `campaign`
- First queued: `{crash.event_time or "unknown"}`
- Target cluster: `{crash.faulting_module or "unknown"}`
- Analysis target: `{analysis.analysis_target or "unknown"}`
- Finding status: `{analysis.finding_status}`
- Priority: `{analysis.severity}`

### Why This Target

{analysis.root_cause}

### Planned Inputs

{test_inputs}

### Autonomous Follow-up Jobs

{followup_jobs_block}

### Notes

{notes}
"""
        ) + "\n"

    def _upsert_entry(self, report_text: str, signature: str, entry: str) -> str:
        pattern = re.compile(
            rf"(?ms)^\s*## {re.escape(signature)}\n.*?(?=^\s*## |\Z)"
        )
        if pattern.search(report_text):
            return pattern.sub(entry, report_text, count=1).rstrip() + "\n"
        if not report_text:
            return entry
        return report_text.rstrip() + "\n\n" + entry


class CrashParser:
    FAULT_ADDRESS_PATTERNS = [
        re.compile(r"KERN_INVALID_ADDRESS at 0x([0-9a-fA-F]+)"),
        re.compile(r"Fault CR2:\s*0x([0-9a-fA-F]+)"),
        re.compile(r"pc:\s*0x([0-9a-fA-F]+)"),
        re.compile(r"Exception Subtype:\s*KERN_INVALID_ADDRESS at 0x([0-9a-fA-F]+)"),
        re.compile(r"VM Fault.*?address 0x([0-9a-fA-F]+)", re.IGNORECASE),
    ]

    def parse(self, path: pathlib.Path) -> CrashRecord | None:
        text = path.read_text(errors="replace")
        if "panic(" in text or path.suffix == ".panic" or "Kernel Extensions in backtrace" in text:
            return self._parse_panic(path, text)
        if "Exception Type:" not in text and '"exception"' not in text.lower():
            return None
        return self._parse_crash(path, text)

    def _parse_crash(self, path: pathlib.Path, text: str) -> CrashRecord | None:
        process_name = self._search_value(text, r"^Process:\s+(.+?)(?: \[|\n)", multiline=True)
        event_time = self._search_value(text, r"^Date/Time:\s+(.+)$", multiline=True)
        exception_type = self._search_value(text, r"^Exception Type:\s+(.+)$", multiline=True)
        exception_codes = self._search_value(text, r"^Exception Codes:\s+(.+)$", multiline=True)
        signal = self._search_value(text, r"^Exception Note:\s+(.+)$", multiline=True)
        fault_address = self._find_fault_address(text)
        backtrace = self._extract_crash_backtrace(text)
        module, binary, kind, candidates = self._resolve_module_from_frames(backtrace, text)
        signature = self._build_signature(module, exception_type, fault_address, backtrace)

        return CrashRecord(
            source_path=str(path),
            report_type="crash",
            process_name=process_name,
            event_time=event_time,
            exception_type=exception_type,
            exception_codes=exception_codes,
            signal=signal,
            fault_address=fault_address,
            faulting_module=module,
            faulting_binary=binary,
            module_load_address=self._find_module_load_address(text, module),
            module_end_address=self._find_module_end_address(text, module),
            module_kind=kind,
            signature=signature,
            backtrace=backtrace,
            raw_excerpt=self._excerpt(text),
            binary_candidates=candidates,
            metadata={
                "termination": self._search_value(text, r"^Termination Reason:\s+(.+)$", multiline=True) or "",
                "thread": self._search_value(text, r"^Triggered by Thread:\s+(.+)$", multiline=True) or "",
            },
        )

    def _parse_panic(self, path: pathlib.Path, text: str) -> CrashRecord | None:
        event_time = (
            self._search_value(text, r"^Date/Time:\s+(.+)$", multiline=True)
            or self._search_value(text, r'"date"\s*:\s*"([^"]+)"')
            or self._search_value(text, r'"timestamp"\s*:\s*"([^"]+)"')
        )
        raw_panic_string = (
            self._search_value(text, r"^panic\(cpu .*?\):\s+(.+)$", multiline=True)
            or self._search_value(text, r'"panicString"\s*:\s*"((?:[^"\\]|\\.)*)"')
        )
        panic_string = decode_escaped_panic_string(raw_panic_string)
        panic_source = "\n".join(filter(None, [panic_string, text]))
        fault_address = self._find_fault_address(panic_source)
        backtrace = self._extract_panic_backtrace(panic_source)
        module, binary, kind, candidates = self._resolve_module_from_panic(panic_source, backtrace)
        signature = self._build_signature(module, panic_string, fault_address, backtrace)

        return CrashRecord(
            source_path=str(path),
            report_type="panic",
            process_name="kernel_task",
            event_time=event_time,
            exception_type="kernel panic",
            exception_codes=panic_string,
            signal=None,
            fault_address=fault_address,
            faulting_module=module,
            faulting_binary=binary,
            module_load_address=self._find_module_load_address(panic_source, module),
            module_end_address=self._find_module_end_address(panic_source, module),
            module_kind=kind,
            signature=signature,
            backtrace=backtrace,
            raw_excerpt=self._excerpt(text),
            binary_candidates=candidates,
            metadata={
                "panicked_task": self._search_value(text, r"Panicked task .*?:\s+(.+)$", multiline=True) or "",
                "loaded_kexts": str(len(candidates)),
            },
        )

    def _search_value(self, text: str, pattern: str, multiline: bool = False) -> str | None:
        flags = re.MULTILINE if multiline else 0
        match = re.search(pattern, text, flags)
        if not match:
            return None
        return match.group(1).strip()

    def _extract_crash_backtrace(self, text: str) -> list[str]:
        match = re.search(r"Thread \d+ Crashed:\n(?P<body>.*?)(?:\n\n|\Z)", text, re.DOTALL)
        if not match:
            return []
        frames = []
        for line in match.group("body").splitlines():
            stripped = line.strip()
            if re.match(r"^\d+\s+", stripped):
                frames.append(stripped)
        return frames

    def _extract_panic_backtrace(self, text: str) -> list[str]:
        frames: list[str] = []
        block = self._search_value(
            text,
            r"Kernel Extensions in backtrace:\n(?P<body>(?:\s+.+\n)+)",
        )
        if block:
            for line in block.splitlines():
                stripped = line.strip()
                if stripped:
                    frames.append(stripped)
        if frames:
            return frames
        for line in text.splitlines():
            stripped = line.strip()
            if stripped.startswith("Panicked task"):
                frames.append(stripped)
            if stripped.startswith("lr:") or stripped.startswith("fp:"):
                frames.append(stripped)
        return frames

    def _resolve_module_from_frames(
        self, backtrace: list[str], text: str
    ) -> tuple[str | None, str | None, str | None, list[str]]:
        candidates: list[str] = []
        for frame in backtrace:
            match = re.match(r"^\d+\s+(\S+)\s+", frame)
            if not match:
                continue
            image = match.group(1)
            if ".kext" in frame.lower() or ".dext" in frame.lower() or image.endswith(("dext", "kext")):
                candidates.append(image)
        for image in candidates:
            binary = resolve_binary_path(image)
            kind = module_kind(image, binary)
            return image, binary, kind, unique_list(candidates)

        binary_images = re.findall(r"^\s*(0x[0-9a-f]+ - 0x[0-9a-f]+)\s+(.+?)\s+<", text, re.MULTILINE | re.IGNORECASE)
        for _, image in binary_images:
            if ".kext" in image.lower() or ".dext" in image.lower():
                candidates.append(image.strip())
        for image in candidates:
            binary = resolve_binary_path(image)
            kind = module_kind(image, binary)
            return image, binary, kind, unique_list(candidates)

        top_frame = backtrace[0] if backtrace else None
        module = None
        if top_frame:
            match = re.match(r"^\d+\s+(\S+)\s+", top_frame)
            if match:
                module = match.group(1)
        binary = resolve_binary_path(module) if module else None
        return module, binary, module_kind(module, binary), unique_list(candidates)

    def _resolve_module_from_panic(
        self, text: str, backtrace: list[str]
    ) -> tuple[str | None, str | None, str | None, list[str]]:
        candidates = []
        for line in backtrace:
            module_match = re.match(r"^([A-Za-z0-9._-]+)(?:\(|:)", line)
            if module_match:
                candidates.append(module_match.group(1))
        if not candidates:
            kext_matches = re.findall(
                r"^\s*([A-Za-z0-9._-]+)\([^)]*\)\[[^\]]+\]@",
                text,
                re.MULTILINE | re.IGNORECASE,
            )
            candidates.extend(kext_matches)
        if not candidates:
            dext_matches = re.findall(
                r"([A-Za-z0-9._/-]+\.dext(?:/[A-Za-z0-9._/-]+)?)",
                text,
                re.IGNORECASE,
            )
            candidates.extend(dext_matches)
        candidates = unique_list(
            module
            for module in candidates
            if ".apple." in module or ".driver." in module or ".dext" in module.lower()
        )
        module = candidates[0] if candidates else None
        binary = resolve_binary_path(module) if module else None
        return module, binary, module_kind(module, binary), candidates

    def _find_fault_address(self, text: str) -> str | None:
        for pattern in self.FAULT_ADDRESS_PATTERNS:
            match = pattern.search(text)
            if match:
                return f"0x{match.group(1).lower()}"
        return None

    def _build_signature(
        self,
        module: str | None,
        exception: str | None,
        fault_address: str | None,
        backtrace: list[str],
    ) -> str:
        material = "|".join(
            [
                module or "unknown-module",
                exception or "unknown-exception",
                normalize_address_for_signature(fault_address),
                "|".join(normalize_frame(frame) for frame in backtrace[:4]),
            ]
        )
        digest = hashlib.sha256(material.encode()).hexdigest()[:12]
        return f"{(module or 'unknown').replace(' ', '_')}:{digest}"

    def _excerpt(self, text: str) -> str:
        lines = [line.rstrip() for line in text.splitlines()[:40]]
        return "\n".join(lines)

    def _find_module_load_address(self, text: str, module: str | None) -> str | None:
        if not module:
            return None
        patterns = [
            rf"{re.escape(module)}[^@\n]*@0x([0-9a-fA-F]+)->0x([0-9a-fA-F]+)",
            rf"^\s*(0x[0-9a-fA-F]+)\s*-\s*(0x[0-9a-fA-F]+)\s+.*{re.escape(module)}.*$",
        ]
        for pattern in patterns:
            match = re.search(pattern, text, re.MULTILINE)
            if match:
                return normalize_hex(match.group(1))
        return None

    def _find_module_end_address(self, text: str, module: str | None) -> str | None:
        if not module:
            return None
        patterns = [
            rf"{re.escape(module)}[^@\n]*@0x([0-9a-fA-F]+)->0x([0-9a-fA-F]+)",
            rf"^\s*(0x[0-9a-fA-F]+)\s*-\s*(0x[0-9a-fA-F]+)\s+.*{re.escape(module)}.*$",
        ]
        for pattern in patterns:
            match = re.search(pattern, text, re.MULTILINE)
            if match:
                return normalize_hex(match.group(2))
        return None


class GhidraAnalyzer:
    def __init__(self, script_dir: pathlib.Path, repo_root: pathlib.Path) -> None:
        self.script_dir = script_dir
        self.repo_root = repo_root
        self.analyze_headless = self._find_analyze_headless()
        self.ipsw = shutil.which("ipsw")

    def available(self) -> bool:
        return self.analyze_headless is not None

    def analyze(self, crash: CrashRecord) -> tuple[str, dict[str, object], list[str], str | None]:
        if not crash.faulting_binary and not crash.faulting_module:
            return "skipped-no-binary", {}, ["No resolved binary path or module for crash."], None
        if not crash.fault_address:
            return "skipped-no-address", {}, ["Crash report did not expose a fault address."], None
        if not self.analyze_headless:
            return "skipped-no-ghidra", {}, ["Could not locate Ghidra analyzeHeadless."], None

        target = self._prepare_analysis_target(crash)
        if target["status"] != "ok":
            return target["status"], {}, target["notes"], target["description"]

        binary = pathlib.Path(target["binary"])
        target_address = str(target["address"])
        notes: list[str] = list(target["notes"])

        project_root = pathlib.Path(tempfile.mkdtemp(prefix="ghidra-crash-"))
        ghidra_home = project_root / "home"
        ghidra_home.mkdir(parents=True, exist_ok=True)
        output_root = pathlib.Path(tempfile.mkdtemp(prefix="ghidra-output-"))
        json_output = output_root / "analysis.json"
        script = self.script_dir / GHIDRA_RELATIVE_SCRIPT.name
        project_name = sanitize_project_name(binary.stem)
        cmd = [
            str(self.analyze_headless),
            str(project_root),
            project_name,
            "-import",
            str(binary),
            "-scriptPath",
            str(self.script_dir),
            "-postScript",
            script.name,
            target_address,
            str(json_output),
            "-deleteProject",
        ]
        try:
            env = os.environ.copy()
            env["HOME"] = str(ghidra_home)
            env["USER_HOME"] = str(ghidra_home)
            existing_java_opts = env.get("JAVA_TOOL_OPTIONS", "").strip()
            injected_java_opts = f"-Duser.home={ghidra_home}"
            env["JAVA_TOOL_OPTIONS"] = f"{existing_java_opts} {injected_java_opts}".strip()
            proc = subprocess.run(cmd, capture_output=True, text=True, timeout=900, check=False, env=env)
            if proc.returncode != 0:
                notes.append(summarize_ghidra_process_output(proc.stdout, proc.stderr))
                return "ghidra-failed", {}, notes, target["description"]
            if not json_output.exists():
                notes.append("Ghidra completed without producing analysis JSON.")
                process_output = summarize_ghidra_process_output(proc.stdout, proc.stderr)
                if process_output:
                    notes.append(process_output)
                return "ghidra-no-output", {}, notes, target["description"]
            payload = json.loads(json_output.read_text())
            payload["target_address"] = target_address
            return "ok", payload, notes, target["description"]
        except subprocess.TimeoutExpired:
            notes.append("Ghidra headless analysis timed out after 900 seconds.")
            return "ghidra-timeout", {}, notes, target["description"]
        finally:
            shutil.rmtree(project_root, ignore_errors=True)
            shutil.rmtree(output_root, ignore_errors=True)
            cleanup_dir = target.get("cleanup_dir")
            if cleanup_dir:
                shutil.rmtree(pathlib.Path(cleanup_dir), ignore_errors=True)

    def _find_analyze_headless(self) -> pathlib.Path | None:
        if os.environ.get("GHIDRA_ANALYZE_HEADLESS"):
            candidate = pathlib.Path(os.environ["GHIDRA_ANALYZE_HEADLESS"]).expanduser()
            if candidate.exists():
                return candidate

        from_path = shutil.which("analyzeHeadless")
        if from_path:
            return pathlib.Path(from_path)

        ghidra_run = shutil.which("ghidraRun")
        if ghidra_run:
            libexec = pathlib.Path(os.path.realpath(ghidra_run)).parent.parent / "libexec" / "support" / "analyzeHeadless"
            if libexec.exists():
                return libexec

        for candidate in [
            pathlib.Path("/opt/homebrew/opt/ghidra/libexec/support/analyzeHeadless"),
            pathlib.Path("/opt/homebrew/Cellar/ghidra/12.0.4/libexec/support/analyzeHeadless"),
            pathlib.Path("/Applications/Ghidra.app/Contents/MacOS/support/analyzeHeadless"),
        ]:
            if candidate.exists():
                return candidate
        return None

    def _prepare_analysis_target(self, crash: CrashRecord) -> dict[str, object]:
        if crash.faulting_binary:
            binary = pathlib.Path(crash.faulting_binary)
            if binary.exists() and binary.is_file():
                return {
                    "status": "ok",
                    "binary": str(binary),
                    "address": crash.fault_address,
                    "description": str(binary),
                    "notes": [],
                }

        if crash.faulting_module and crash.module_kind == "kext":
            kernelcache = self._find_persisted_kernelcache()
            if not kernelcache:
                return {
                    "status": "skipped-missing-kernelcache",
                    "description": None,
                    "notes": ["No persisted arm64e kernelcache artifact was found for Apple-driver extraction."],
                }
            if not self.ipsw:
                return {
                    "status": "skipped-no-ipsw",
                    "description": str(kernelcache),
                    "notes": ["`ipsw` is not installed, so the loop cannot extract individual kexts from the persisted kernelcache."],
                }

            extraction_dir = pathlib.Path(tempfile.mkdtemp(prefix="ipsw-kext-"))
            extracted = self._extract_kext_from_kernelcache(kernelcache, crash.faulting_module, extraction_dir)
            if not extracted:
                shutil.rmtree(extraction_dir, ignore_errors=True)
                return {
                    "status": "skipped-kext-extract-failed",
                    "description": str(kernelcache),
                    "notes": [f"Failed to extract {crash.faulting_module} from {kernelcache} with ipsw."],
                }

            translated = translate_kernelcache_address(
                binary=extracted,
                crash_address=crash.fault_address,
                module_load_address=crash.module_load_address,
            )
            if not translated:
                shutil.rmtree(extraction_dir, ignore_errors=True)
                return {
                    "status": "skipped-address-translation",
                    "description": f"{crash.faulting_module} extracted from {kernelcache}",
                    "notes": [
                        "Extracted kext successfully, but could not translate the panic PC into the extracted image's address space."
                    ],
                }

            return {
                "status": "ok",
                "binary": str(extracted),
                "address": translated,
                "description": f"{crash.faulting_module} extracted from {kernelcache}",
                "notes": [
                    f"Using kernelcache-backed extraction path for {crash.faulting_module}.",
                    f"Translated crash PC {crash.fault_address} using load base {crash.module_load_address} -> {translated}.",
                ],
                "cleanup_dir": str(extraction_dir),
            }

        if crash.faulting_binary:
            binary = pathlib.Path(crash.faulting_binary)
            if binary.exists() and not binary.is_file():
                return {
                    "status": "skipped-nonimportable-bundle",
                    "description": str(binary),
                    "notes": [f"Resolved path is a driver bundle without an importable on-disk Mach-O: {binary}"],
                }

        return {
            "status": "skipped-no-binary",
            "description": None,
            "notes": ["No analyzable binary target could be prepared for this crash."],
        }

    def _find_persisted_kernelcache(self) -> pathlib.Path | None:
        repo_root = find_git_root(self.repo_root) or self.repo_root
        candidates = [
            repo_root / "artifacts" / DEFAULT_PERSISTED_KERNELCACHE_NAME,
            self.repo_root / "artifacts" / DEFAULT_PERSISTED_KERNELCACHE_NAME,
        ]
        for candidate in candidates:
            if candidate.exists():
                return candidate
        return None

    def _extract_kext_from_kernelcache(
        self,
        kernelcache: pathlib.Path,
        bundle_id: str,
        output_dir: pathlib.Path,
    ) -> pathlib.Path | None:
        cmd = [
            str(self.ipsw),
            "kernel",
            "extract",
            str(kernelcache),
            bundle_id,
            "-o",
            str(output_dir),
            "--force",
        ]
        proc = subprocess.run(cmd, capture_output=True, text=True, check=False)
        if proc.returncode != 0:
            LOG.warning("ipsw kernel extract failed for %s: %s", bundle_id, (proc.stderr or proc.stdout).strip())
            return None
        extracted = output_dir / bundle_id
        if extracted.exists():
            return extracted
        matches = sorted(output_dir.iterdir())
        return matches[0] if matches else None


class GitSync:
    def __init__(
        self,
        repo_root: pathlib.Path,
        tracked_paths: Iterable[pathlib.Path],
        push: bool,
        min_interval: int,
    ) -> None:
        self.repo_root = repo_root
        self.tracked_paths = [path for path in tracked_paths if path is not None]
        self.push = push
        self.min_interval = min_interval
        self._last_sync = 0.0

    @classmethod
    def from_repo(
        cls,
        repo_root: pathlib.Path,
        tracked_paths: Iterable[pathlib.Path],
        push: bool,
        min_interval: int,
    ) -> "GitSync | None":
        actual_repo_root = find_git_root(repo_root)
        if not actual_repo_root:
            return None
        return cls(repo_root=actual_repo_root, tracked_paths=tracked_paths, push=push, min_interval=min_interval)

    def checkpoint(self, reason: str, force: bool = False) -> None:
        now = time.time()
        if not force and now - self._last_sync < self.min_interval:
            return

        rel_paths = [rel for rel in (self._repo_relative(path) for path in self.tracked_paths if path.exists()) if rel]
        if not rel_paths:
            return
        if not self._has_changes(rel_paths):
            return

        self._run_git(["add", "--", *rel_paths])
        if not self._has_staged_changes():
            return

        commit_message = f"research: checkpoint {reason}"
        self._run_git(["commit", "-m", commit_message], check=False)
        if self.push:
            self._run_git(["push", "origin", self._current_branch()], check=False)
        self._last_sync = now

    def _has_changes(self, rel_paths: list[str]) -> bool:
        proc = self._run_git(["status", "--short", "--", *rel_paths], capture_output=True)
        return bool(proc.stdout.strip())

    def _has_staged_changes(self) -> bool:
        proc = self._run_git(["diff", "--cached", "--name-only"], capture_output=True)
        return bool(proc.stdout.strip())

    def _current_branch(self) -> str:
        proc = self._run_git(["branch", "--show-current"], capture_output=True)
        branch = proc.stdout.strip()
        return branch or "main"

    def _repo_relative(self, path: pathlib.Path) -> str | None:
        try:
            return str(path.resolve().relative_to(self.repo_root.resolve()))
        except ValueError:
            return None

    def _run_git(
        self,
        args: list[str],
        capture_output: bool = False,
        check: bool = True,
    ) -> subprocess.CompletedProcess[str]:
        proc = subprocess.run(
            ["git", *args],
            cwd=self.repo_root,
            text=True,
            capture_output=capture_output,
            check=False,
        )
        if check and proc.returncode != 0:
            raise RuntimeError(f"git {' '.join(args)} failed: {proc.stderr or proc.stdout}")
        if proc.returncode != 0:
            LOG.warning("git %s failed: %s", " ".join(args), (proc.stderr or proc.stdout).strip())
        return proc


class CrashResearchLoop:
    def __init__(
        self,
        report_path: pathlib.Path,
        report_mirror_path: pathlib.Path | None,
        state_path: pathlib.Path,
        poll_interval: int,
        workers: int,
        followup_workers: int,
        followup_timeout: int,
        campaigns: Iterable[str],
        diagnostic_dirs: Iterable[pathlib.Path],
        panic_dirs: Iterable[pathlib.Path],
        git_push: bool,
        git_sync_interval: int,
        status_interval: int,
    ) -> None:
        self.repo_root = pathlib.Path(__file__).resolve().parent
        resolved_state_path = resolve_runtime_path(self.repo_root, state_path)
        resolved_report_mirror = resolve_runtime_path(self.repo_root, report_mirror_path) if report_mirror_path else None
        self.parser = CrashParser()
        self.reporter = ReportWriter(report_path.expanduser(), mirror_path=resolved_report_mirror)
        self.state = StateStore(resolved_state_path)
        self.poll_interval = poll_interval
        self.diagnostic_dirs = list(diagnostic_dirs)
        self.panic_dirs = list(panic_dirs)
        self.analyzer = GhidraAnalyzer(pathlib.Path(__file__).with_name("ghidra_scripts"), repo_root=self.repo_root)
        self.git_sync = GitSync.from_repo(
            repo_root=self.repo_root,
            tracked_paths=filter(None, [resolved_state_path, resolved_report_mirror]),
            push=git_push,
            min_interval=git_sync_interval,
        )
        self.executor = concurrent.futures.ThreadPoolExecutor(max_workers=workers)
        self.followup_executor = concurrent.futures.ThreadPoolExecutor(max_workers=followup_workers)
        self.pending: dict[str, concurrent.futures.Future[AnalysisResult | None]] = {}
        self.pending_followups: dict[str, concurrent.futures.Future[FollowupJob]] = {}
        self.analysis_cache: dict[str, AnalysisResult] = {}
        self.status_interval = status_interval
        self.followup_timeout = followup_timeout
        self.campaigns = list(dict.fromkeys(campaigns))
        self._last_status_log = 0.0
        self._last_observed_signature: str | None = None
        self._last_completed_signature: str | None = None
        self._resume_followup_jobs()
        self._seed_campaign_jobs()

    def run_forever(self) -> None:
        self._log_status(force=True, reason="startup")
        while True:
            self.scan_once()
            time.sleep(self.poll_interval)

    def scan_once(self) -> None:
        self._collect_finished_work()
        self._collect_finished_followups()
        for path in self._discover_candidate_files():
            try:
                self._handle_file(path)
                self.state.mark_file_processed(path)
            except Exception as exc:  # pragma: no cover - defensive loop guard
                LOG.exception("Failed to process %s: %s", path, exc)
        self._collect_finished_work()
        self._collect_finished_followups()
        self._log_status()

    def wait_for_pending(self) -> None:
        for signature, future in list(self.pending.items()):
            try:
                future.result()
            except Exception as exc:  # pragma: no cover - defensive loop guard
                LOG.exception("Pending analysis failed for %s: %s", signature, exc)
        self._collect_finished_work()
        for job_id, future in list(self.pending_followups.items()):
            try:
                future.result()
            except Exception as exc:  # pragma: no cover - defensive loop guard
                LOG.exception("Pending follow-up job failed for %s: %s", job_id, exc)
        self._collect_finished_followups()

    def _discover_candidate_files(self) -> list[pathlib.Path]:
        seen: set[pathlib.Path] = set()
        paths: list[pathlib.Path] = []
        for directory in self.diagnostic_dirs + self.panic_dirs:
            if not directory.exists():
                continue
            for entry in sorted(directory.iterdir(), key=lambda item: item.stat().st_mtime_ns):
                if not entry.is_file():
                    continue
                if entry.name.startswith("."):
                    continue
                if entry.suffix not in CRASH_FILE_SUFFIXES and "panic" not in entry.name.lower():
                    continue
                if entry in seen:
                    continue
                if not self.state.should_process_file(entry):
                    continue
                paths.append(entry)
                seen.add(entry)
        return paths

    def _handle_file(self, path: pathlib.Path) -> None:
        crash = self.parser.parse(path)
        if not crash:
            return
        observed_at = datetime.now(timezone.utc)
        provenance = infer_crash_provenance(crash, observed_at, self.state.all_followup_jobs())
        if provenance:
            self.state.record_crash_provenance(crash.signature, provenance)
            LOG.info(
                "Crash %s likely overlaps follow-up jobs: %s",
                crash.signature,
                ", ".join(item.job_id for item in provenance),
            )
        LOG.info("Observed %s -> %s", path.name, crash.signature)
        self._last_observed_signature = crash.signature
        if not is_driver_crash(crash):
            LOG.info("Skipping non-driver crash %s", crash.signature)
            return
        if self.state.processed_signature(crash):
            if provenance and crash.signature not in self.pending:
                LOG.info("Refreshing documented crash signature with provenance: %s", crash.signature)
                self.pending[crash.signature] = self.executor.submit(self._analyze_signature, crash)
            else:
                LOG.info("Crash signature already documented: %s", crash.signature)
            return
        if crash.signature in self.pending:
            return
        self.pending[crash.signature] = self.executor.submit(self._analyze_signature, crash)

    def _collect_finished_work(self) -> None:
        finished = [sig for sig, future in self.pending.items() if future.done()]
        for signature in finished:
            future = self.pending.pop(signature)
            result = future.result()
            if not result:
                continue
            self.analysis_cache[signature] = result
            self._schedule_followup_jobs(result)
            self.reporter.append(
                result,
                followup_jobs=self.state.jobs_for_signature(signature),
                provenance=self.state.provenance_for_signature(signature),
            )
            self.state.mark_signature_reported(result)
            if self.git_sync:
                self.git_sync.checkpoint(reason=sanitize_project_name(signature), force=True)
            self._last_completed_signature = signature
            LOG.info("Updated findings report for %s", signature)

    def _collect_finished_followups(self) -> None:
        finished = [job_id for job_id, future in self.pending_followups.items() if future.done()]
        for job_id in finished:
            future = self.pending_followups.pop(job_id)
            job = future.result()
            analysis = self.analysis_cache.get(job.signature)
            if analysis:
                self.reporter.append(
                    analysis,
                    followup_jobs=self.state.jobs_for_signature(job.signature),
                    provenance=self.state.provenance_for_signature(job.signature),
                )
            if self.git_sync:
                self.git_sync.checkpoint(reason=sanitize_project_name(f"followup-{job.recipe}"), force=True)
            LOG.info("Follow-up job %s finished with status=%s", job.job_id, job.status)

    def _log_status(self, force: bool = False, reason: str = "heartbeat") -> None:
        now = time.time()
        if not force and now - self._last_status_log < self.status_interval:
            return
        self._last_status_log = now
        followup_counts = self.state.followup_status_counts()
        LOG.info(
            "Status [%s]: pending_jobs=%d tracked_signatures=%d processed_files=%d last_observed=%s last_completed=%s followups=queued:%d running:%d ok:%d failed:%d blocked:%d timed_out:%d",
            reason,
            len(self.pending),
            len(self.state._state["signature_reports"]),
            len(self.state._state["processed_files"]),
            self._last_observed_signature or "none",
            self._last_completed_signature or "none",
            followup_counts.get("queued", 0),
            followup_counts.get("running", 0),
            followup_counts.get("succeeded", 0),
            followup_counts.get("failed", 0),
            followup_counts.get("blocked", 0),
            followup_counts.get("timed_out", 0),
        )

    def _analyze_signature(self, crash: CrashRecord) -> AnalysisResult | None:
        ghidra_status, ghidra_payload, notes, analysis_target = self.analyzer.analyze(crash)
        bug_class = classify_bug(crash, ghidra_payload)
        severity = rate_severity(crash, bug_class)
        root_cause = summarize_root_cause(crash, ghidra_payload, bug_class)
        test_inputs = suggest_test_inputs(crash, ghidra_payload, bug_class)
        return AnalysisResult(
            crash=crash,
            ghidra_status=ghidra_status,
            ghidra_function=string_or_none(ghidra_payload.get("function_name")),
            ghidra_entry=string_or_none(ghidra_payload.get("function_entry")),
            ghidra_decompilation=string_or_none(ghidra_payload.get("decompiled_code")),
            ghidra_instruction_window=list_of_strings(ghidra_payload.get("instructions")),
            bug_class=bug_class,
            severity=severity,
            root_cause=root_cause,
            test_inputs=test_inputs,
            analysis_time=datetime.now(timezone.utc).isoformat(),
            notes=notes,
            finding_status=finding_status_for(ghidra_status, ghidra_payload),
            analysis_target=analysis_target,
            provenance=self.state.provenance_for_signature(crash.signature),
        )

    def _resume_followup_jobs(self) -> None:
        for job in self.state.recoverable_followup_jobs():
            self.state.upsert_followup_job(job)
            self.pending_followups[job.job_id] = self.followup_executor.submit(self._run_followup_job, job)

    def _schedule_followup_jobs(self, analysis: AnalysisResult) -> list[FollowupJob]:
        jobs = self.state.jobs_for_signature(analysis.crash.signature)
        if jobs:
            return jobs
        jobs = build_followup_jobs(analysis, self.repo_root, self.followup_timeout)
        for job in jobs:
            if self.state.has_followup_job(job.job_id):
                continue
            self.state.upsert_followup_job(job)
            self.pending_followups[job.job_id] = self.followup_executor.submit(self._run_followup_job, job)
            LOG.info("Queued follow-up job %s for %s", job.recipe, analysis.crash.signature)
        return self.state.jobs_for_signature(analysis.crash.signature)

    def _seed_campaign_jobs(self) -> None:
        for campaign in self.campaigns:
            seeded = build_campaign_seed(campaign, self.repo_root, self.followup_timeout)
            if not seeded:
                LOG.warning("Unknown campaign requested: %s", campaign)
                continue
            analysis, jobs = seeded
            signature = analysis.crash.signature
            self.analysis_cache[signature] = analysis
            for job in jobs:
                if self.state.has_followup_job(job.job_id):
                    continue
                self.state.upsert_followup_job(job)
                self.pending_followups[job.job_id] = self.followup_executor.submit(self._run_followup_job, job)
                LOG.info("Queued campaign job %s for %s", job.recipe, signature)
            self.reporter.append(
                analysis,
                followup_jobs=self.state.jobs_for_signature(signature),
                provenance=[],
            )
            self.state.mark_signature_reported(analysis)
            if self.git_sync:
                self.git_sync.checkpoint(reason=sanitize_project_name(signature), force=True)

    def _run_followup_job(self, job: FollowupJob) -> FollowupJob:
        job = dataclasses.replace(job, status="running", started_at=datetime.now(timezone.utc).isoformat())
        artifact_dir = pathlib.Path(job.artifact_dir)
        artifact_dir.mkdir(parents=True, exist_ok=True)
        stdout_path = artifact_dir / "stdout.txt"
        stderr_path = artifact_dir / "stderr.txt"
        self.state.upsert_followup_job(job)
        try:
            proc = subprocess.run(
                job.command,
                cwd=job.cwd,
                text=True,
                capture_output=True,
                timeout=job.timeout_seconds,
                check=False,
            )
            stdout_path.write_text(proc.stdout or "")
            stderr_path.write_text(proc.stderr or "")
            status = classify_followup_job_status(job, proc.returncode, proc.stdout, proc.stderr)
            summary = summarize_followup_job_output(job, proc.returncode, artifact_dir, proc.stdout, proc.stderr)
            completed = dataclasses.replace(
                job,
                status=status,
                completed_at=datetime.now(timezone.utc).isoformat(),
                exit_code=proc.returncode,
                stdout_path=str(stdout_path),
                stderr_path=str(stderr_path),
                summary=summary,
            )
        except subprocess.TimeoutExpired as exc:
            stdout_path.write_text(exc.stdout or "")
            stderr_path.write_text(exc.stderr or "")
            completed = dataclasses.replace(
                job,
                status="timed_out",
                completed_at=datetime.now(timezone.utc).isoformat(),
                exit_code=None,
                stdout_path=str(stdout_path),
                stderr_path=str(stderr_path),
                summary=f"Timed out after {job.timeout_seconds}s.",
            )
        self.state.upsert_followup_job(completed)
        return completed


def resolve_binary_path(module_name: str | None) -> str | None:
    if not module_name:
        return None
    candidate = pathlib.Path(module_name)
    if candidate.exists():
        return bundle_executable_path(candidate)

    simple = module_name.split("/")[-1]
    bundle_name = simple.split(".")[-1]
    if "." in simple:
        basename = simple.rsplit(".", 1)[0]
    else:
        basename = simple

    search_terms = [module_name, simple, basename, bundle_name]
    for root in DEFAULT_BINARY_ROOTS:
        if not root.exists():
            continue
        for term in search_terms:
            if not term:
                continue
            exact = list(root.rglob(term))
            if exact:
                return bundle_executable_path(exact[0])
            suffix = list(root.rglob(f"{term}*"))
            if suffix:
                return bundle_executable_path(suffix[0])
        bundle_match = resolve_bundle_id_under_root(root, module_name)
        if bundle_match:
            return str(bundle_match)
    return None


def module_kind(module_name: str | None, binary_path: str | None) -> str | None:
    material = " ".join(filter(None, [module_name, binary_path])).lower()
    if ".dext" in material or "systemextensions" in material or "driverextensions" in material:
        return "dext"
    if ".kext" in material or "extensions" in material:
        return "kext"
    return None


def is_driver_crash(crash: CrashRecord) -> bool:
    if crash.module_kind in {"kext", "dext"}:
        return True
    material = " ".join(
        filter(
            None,
            [
                crash.faulting_module,
                crash.faulting_binary,
                *crash.binary_candidates,
                crash.raw_excerpt,
            ],
        )
    ).lower()
    driver_markers = [
        ".kext",
        ".dext",
        "systemextensions",
        "driverextensions",
        "com.apple.driver.",
        "com.apple.iokit.",
    ]
    return any(marker in material for marker in driver_markers)


def normalize_address_for_signature(value: str | None) -> str:
    if not value:
        return "unknown-address"
    try:
        address = int(value, 16)
        return f"0x{address & ~0xF:x}"
    except ValueError:
        return value


def normalize_hex(value: str | None) -> str | None:
    if not value:
        return None
    try:
        return hex(int(value, 16))
    except ValueError:
        return value


def normalize_frame(frame: str) -> str:
    frame = re.sub(r"0x[0-9a-fA-F]+", "ADDR", frame)
    frame = re.sub(r"\s+", " ", frame)
    return frame.strip()


def unique_list(values: Iterable[str]) -> list[str]:
    seen = set()
    result = []
    for value in values:
        if value in seen:
            continue
        seen.add(value)
        result.append(value)
    return result


def sanitize_project_name(value: str) -> str:
    return re.sub(r"[^A-Za-z0-9._-]+", "_", value)[:80]


def resolve_runtime_path(repo_root: pathlib.Path, path: pathlib.Path) -> pathlib.Path:
    path = path.expanduser()
    if path.is_absolute():
        return path
    return repo_root / path


def find_git_root(start: pathlib.Path) -> pathlib.Path | None:
    current = start.resolve()
    for candidate in [current, *current.parents]:
        if (candidate / ".git").exists():
            return candidate
    return None


def parse_iso_datetime(value: str | None) -> datetime | None:
    if not value:
        return None
    try:
        return datetime.fromisoformat(value)
    except ValueError:
        return None


def infer_crash_provenance(
    crash: CrashRecord,
    observed_at: datetime,
    jobs: list[FollowupJob],
) -> list[CrashProvenance]:
    service_name = derive_service_name(crash)
    task_name = crash_task_name(crash)
    matches: list[CrashProvenance] = []
    for job in jobs:
        if not is_job_temporally_relevant(job, observed_at):
            continue
        matched_by: list[str] = []
        confidence_score = 0
        signal_matches = 0

        if service_name and job.service_name and service_name == job.service_name:
            matched_by.append(f"service:{service_name}")
            confidence_score += 2
            signal_matches += 1
        elif service_name and job.service_name and job.service_name in (crash.faulting_module or ""):
            matched_by.append(f"module:{job.service_name}")
            confidence_score += 1
            signal_matches += 1

        command_name = pathlib.Path(job.command[0]).name.lower() if job.command else ""
        if task_name and command_name and command_name in task_name.lower():
            matched_by.append(f"task:{task_name}")
            confidence_score += 2
            signal_matches += 1
        elif crash.process_name and command_name and command_name in crash.process_name.lower():
            matched_by.append(f"process:{crash.process_name}")
            confidence_score += 1
            signal_matches += 1

        if signal_matches == 0:
            continue

        if job.status == "running":
            matched_by.append("time_window:running")
            confidence_score += 2
        else:
            matched_by.append("time_window:recent")
            confidence_score += 1

        if confidence_score <= 0:
            continue
        matches.append(
            CrashProvenance(
                job_id=job.job_id,
                recipe=job.recipe,
                title=job.title,
                confidence=provenance_confidence(confidence_score),
                matched_by=matched_by,
                status_at_observation=job.status,
                observed_at=observed_at.isoformat(),
                service_name=job.service_name,
                command=job.command,
            )
        )
    matches.sort(key=lambda item: (provenance_sort_key(item.confidence), item.job_id))
    return matches


def is_job_temporally_relevant(job: FollowupJob, observed_at: datetime, recent_seconds: int = 180) -> bool:
    started_at = parse_iso_datetime(job.started_at)
    completed_at = parse_iso_datetime(job.completed_at)
    if job.status == "running":
        return started_at is None or started_at <= observed_at
    if completed_at is not None and 0 <= (observed_at - completed_at).total_seconds() <= recent_seconds:
        return True
    if started_at is not None and 0 <= (observed_at - started_at).total_seconds() <= recent_seconds:
        return True
    return False


def provenance_confidence(score: int) -> str:
    if score >= 5:
        return "high"
    if score >= 3:
        return "medium"
    return "low"


def provenance_sort_key(confidence: str) -> int:
    order = {"high": 0, "medium": 1, "low": 2}
    return order.get(confidence, 3)


def crash_task_name(crash: CrashRecord) -> str | None:
    panicked_task = crash.metadata.get("panicked_task") if crash.metadata else None
    if panicked_task:
        first_line = panicked_task.splitlines()[0]
        if ":" in first_line:
            return first_line.rsplit(":", 1)[-1].strip()
        return first_line.strip()
    return crash.process_name


def derive_service_name(crash: CrashRecord) -> str | None:
    candidates: list[str] = []
    if crash.faulting_module:
        candidates.append(crash.faulting_module.split("/")[-1])
        candidates.append(crash.faulting_module.rsplit(".", 1)[-1])
    if crash.faulting_binary:
        candidates.append(pathlib.Path(crash.faulting_binary).stem)
    for candidate in candidates:
        cleaned = candidate.replace(".kext", "").replace(".dext", "").strip()
        if not cleaned:
            continue
        if cleaned.startswith("com.apple."):
            cleaned = cleaned.rsplit(".", 1)[-1]
        return cleaned
    return None


def stable_followup_job_id(signature: str, recipe: str, service_name: str | None) -> str:
    digest = hashlib.sha1(f"{signature}:{recipe}:{service_name or 'none'}".encode("utf-8")).hexdigest()[:12]
    return f"{sanitize_project_name(signature)}-{sanitize_project_name(recipe)}-{digest}"


def campaign_signature(campaign: str) -> str:
    return f"campaign:{campaign}"


def build_followup_jobs(
    analysis: AnalysisResult,
    repo_root: pathlib.Path,
    default_timeout: int,
) -> list[FollowupJob]:
    crash = analysis.crash
    service_name = derive_service_name(crash)
    if not service_name:
        return []

    git_root = find_git_root(repo_root) or repo_root
    tool_root = git_root / "tools" / "custom" / "iokit-discovery-fuzzer"
    output_root = repo_root / DEFAULT_FOLLOWUP_OUTPUT_ROOT / sanitize_project_name(crash.signature)
    jobs: list[FollowupJob] = []

    def add_job(
        recipe: str,
        title: str,
        rationale: str,
        command: list[str],
        artifact_leaf: str,
        success_exit_codes: list[int] | None = None,
        timeout_seconds: int | None = None,
    ) -> None:
        artifact_dir = output_root / artifact_leaf
        jobs.append(
            FollowupJob(
                job_id=stable_followup_job_id(crash.signature, recipe, service_name),
                signature=crash.signature,
                title=title,
                rationale=rationale,
                recipe=recipe,
                command=command,
                cwd=str(git_root),
                timeout_seconds=timeout_seconds or default_timeout,
                artifact_dir=str(artifact_dir),
                service_name=service_name,
                success_exit_codes=success_exit_codes or [0],
            )
        )

    if service_name == "AppleJPEGDriver":
        selector_probe = tool_root / "jpeg_selector_probe"
        if selector_probe.exists():
            add_job(
                recipe="applejpeg-safe-selector-probe",
                title="Safe selector minimization",
                rationale="Map which AppleJPEGDriver selectors accept empty or zero inputs without replaying the known panic payload.",
                command=[
                    str(selector_probe),
                    "--range",
                    "0",
                    "63",
                    "--output",
                    str(output_root / "applejpeg-safe-selector-probe" / "selector_probe.json"),
                ],
                artifact_leaf="applejpeg-safe-selector-probe",
                success_exit_codes=[0, 2],
                timeout_seconds=min(default_timeout, 120),
            )
        safe_probe = tool_root / "v047_jpeg_poc"
        if safe_probe.exists():
            add_job(
                recipe="applejpeg-safe-probe",
                title="Safe gated-path probe",
                rationale="Run the documented safe AppleJPEGDriver probe path to validate the vulnerable selector preconditions without re-triggering the kernel panic.",
                command=[str(safe_probe), "--probe"],
                artifact_leaf="applejpeg-safe-probe",
                success_exit_codes=[0],
                timeout_seconds=min(default_timeout, 120),
            )
        return jobs

    discovery_fuzzer = tool_root / "iokit_discovery_fuzz"
    if discovery_fuzzer.exists():
        selector_window = selector_window_for_bug_class(analysis.bug_class)
        add_job(
            recipe="iokit-targeted-discovery-fuzz",
            title="Targeted IOKit rediscovery fuzz",
            rationale=f"Re-run the targeted IOKit discovery fuzzer against {service_name} using the crash-informed selector window `{selector_window}`.",
            command=[
                str(discovery_fuzzer),
                "--target",
                service_name,
                "--timeout",
                str(min(max(default_timeout, 120), 600)),
                "--selectors",
                selector_window,
                "--output",
                str(output_root / "iokit-targeted-discovery-fuzz" / "results.json"),
            ],
            artifact_leaf="iokit-targeted-discovery-fuzz",
            success_exit_codes=[0, 2],
            timeout_seconds=min(max(default_timeout, 120), 600),
        )
    return jobs


def build_campaign_seed(
    campaign: str,
    repo_root: pathlib.Path,
    default_timeout: int,
) -> tuple[AnalysisResult, list[FollowupJob]] | None:
    if campaign != USB_UVDM_UARP_CAMPAIGN:
        return None

    signature = campaign_signature(campaign)
    event_time = datetime.now(timezone.utc).isoformat()
    crash = CrashRecord(
        source_path=f"campaign://{campaign}",
        report_type="campaign",
        process_name="proactive campaign",
        event_time=event_time,
        exception_type="target profile",
        exception_codes=None,
        signal=None,
        fault_address=None,
        faulting_module="AppleUVDM / UARP USB-C PD",
        faulting_binary=None,
        module_load_address=None,
        module_end_address=None,
        module_kind="campaign",
        signature=signature,
        backtrace=[],
        raw_excerpt="",
        binary_candidates=[],
        metadata={"campaign": campaign},
    )
    analysis = AnalysisResult(
        crash=crash,
        ghidra_status="campaign",
        ghidra_function=None,
        ghidra_entry=None,
        ghidra_decompilation=None,
        ghidra_instruction_window=[],
        bug_class="campaign",
        severity="high",
        root_cause=(
            "This campaign focuses on the USB-C PD/UARP/UVDM stack instead of generic USB host parsing. "
            "The always-on surface on this host is the UARP updater cluster, which exposes multiple reachable "
            "mach services under report-only sandboxes while mediating firmware-update and PD-controller flows. "
            "The kernel-side UVDM branch is treated as attach-dependent: prior platform enumeration showed "
            "AppleUVDM/DataEP nodes on Port 1, but the live sweep may report zero matches when that transport "
            "is not currently active. The goal is to turn either branch into a concrete crash that the main "
            "pipeline can attribute and, for drivers, decompile automatically."
        ),
        test_inputs=[
            "Probe reachable UARP and MobileAccessoryUpdater mach services with empty dictionaries, command keys, and short-lived async connections.",
            "Sweep the live registry names `AppleUVDM`, `DataEP1`, `DataEP2`, and `AppleUVDMAceInterface` when present to identify selectors that accept malformed struct input.",
            "Treat zero-match UVDM sweeps as a host-state signal rather than a tool failure, and pivot effort toward the always-on UARP updater services until the transport becomes active.",
            "Avoid direct `AppleHPMUserClient` fuzzing until a mediated path or entitlement bypass exists, because raw HPM opens are already known to be gated on this host.",
        ],
        analysis_time=event_time,
        notes=[
            "Direct `AppleHPMUserClient` opens are already known to be permission-gated on this host, so the campaign starts with UARP and conditionally active UVDM nodes rather than the raw HPM userclient.",
            "Campaign jobs are safe probes or narrow selector sweeps; they do not intentionally invoke bless, mount, NVRAM writes, or broad all-services fuzzing.",
        ],
        finding_status="campaign",
        analysis_target="USB-C PD/UVDM + UARP updater cluster",
        provenance=[],
    )
    jobs = build_usb_uvdm_uarp_campaign_jobs(signature, repo_root, default_timeout)
    return analysis, jobs


def build_usb_uvdm_uarp_campaign_jobs(
    signature: str,
    repo_root: pathlib.Path,
    default_timeout: int,
) -> list[FollowupJob]:
    git_root = find_git_root(repo_root) or repo_root
    output_root = repo_root / DEFAULT_FOLLOWUP_OUTPUT_ROOT / sanitize_project_name(signature)
    uarp_root = git_root / "tools" / "custom" / "uarp-probe"
    name_fuzz_runner = repo_root / "tools" / "run_usb_name_fuzz.sh"
    jobs: list[FollowupJob] = []

    def add_job(
        recipe: str,
        title: str,
        rationale: str,
        command: list[str],
        artifact_leaf: str,
        service_name: str,
        success_exit_codes: list[int] | None = None,
        timeout_seconds: int | None = None,
    ) -> None:
        jobs.append(
            FollowupJob(
                job_id=stable_followup_job_id(signature, recipe, service_name),
                signature=signature,
                title=title,
                rationale=rationale,
                recipe=recipe,
                command=command,
                cwd=str(git_root),
                timeout_seconds=timeout_seconds or default_timeout,
                artifact_dir=str(output_root / artifact_leaf),
                service_name=service_name,
                success_exit_codes=success_exit_codes or [0],
            )
        )

    uarp_xpc_probe = uarp_root / "uarp_xpc_probe2"
    if uarp_xpc_probe.exists():
        add_job(
            recipe="usb-uarp-xpc-probe",
            title="UARP XPC surface probe",
            rationale="Map which UARP and MobileAccessoryUpdater mach services stay alive or reject malformed empty-dictionary traffic from an unprivileged client.",
            command=[str(uarp_xpc_probe)],
            artifact_leaf="usb-uarp-xpc-probe",
            service_name="UARPUpdaterServiceUSBPD",
            timeout_seconds=min(default_timeout, 120),
        )

    uarp_bless_probe = uarp_root / "uarp_bless_probe_v2"
    if uarp_bless_probe.exists():
        add_job(
            recipe="usb-uarp-bless-probe",
            title="Accessory updater XPC probe",
            rationale="Exercise the accessible accessory updater endpoints without invoking bless, mount, or NVRAM mutation.",
            command=[str(uarp_bless_probe)],
            artifact_leaf="usb-uarp-bless-probe",
            service_name="USBCAccessoryUpdaterService",
            timeout_seconds=min(default_timeout, 120),
        )

    if name_fuzz_runner.exists():
        for target_name, recipe, title in [
            ("AppleUVDM", "usb-uvdm-transport-name-fuzz", "UVDM transport name sweep"),
            ("DataEP1", "usb-uvdm-endpoint1-name-fuzz", "UVDM DataEP1 name sweep"),
            ("DataEP2", "usb-uvdm-endpoint2-name-fuzz", "UVDM DataEP2 name sweep"),
            ("AppleUVDMAceInterface", "usb-uvdm-ace-name-fuzz", "UVDM ACE interface name sweep"),
        ]:
            add_job(
                recipe=recipe,
                title=title,
                rationale=f"Run narrow selector fuzzing against the live registry name `{target_name}` instead of relying on class-based matching for the UVDM stack.",
                command=[
                    "zsh",
                    str(name_fuzz_runner),
                    "--name",
                    target_name,
                    "--selectors",
                    "0-24",
                    "--output",
                    str(output_root / recipe / "results.json"),
                ],
                artifact_leaf=recipe,
                service_name="AppleUVDM",
                success_exit_codes=[0, 2],
                timeout_seconds=min(max(default_timeout, 120), 180),
            )

    return jobs


def selector_window_for_bug_class(bug_class: str) -> str:
    if bug_class == "null dereference":
        return "0-16"
    if bug_class == "out-of-bounds access":
        return "0-32"
    if bug_class == "use-after-free":
        return "0-24"
    return "0-20"


def format_followup_jobs_markdown(jobs: list[FollowupJob]) -> str:
    if not jobs:
        return "- No runnable follow-up jobs were derived from this crash yet."
    lines = []
    for job in jobs:
        detail = f"`{job.status}` `{job.title}`"
        if job.summary:
            detail += f" — {job.summary}"
        else:
            detail += f" — {job.rationale}"
        detail += f" Artifacts: `{job.artifact_dir}`."
        detail += f" Command: `{shlex.join(job.command)}`."
        lines.append(f"- {detail}")
    return "\n".join(lines)


def format_crash_provenance_markdown(provenance: list[CrashProvenance]) -> str:
    if not provenance:
        return "- No active or recently completed follow-up job was matched to this crash at observation time."
    lines = []
    for item in provenance:
        reason = ", ".join(item.matched_by)
        lines.append(
            "- "
            f"`{item.confidence}` confidence via `{item.job_id}` (`{item.recipe}`) "
            f"while job status was `{item.status_at_observation}`. "
            f"Matched by `{reason}`. Command: `{shlex.join(item.command)}`."
        )
    return "\n".join(lines)


def summarize_followup_job_output(
    job: FollowupJob,
    exit_code: int,
    artifact_dir: pathlib.Path,
    stdout: str,
    stderr: str,
) -> str:
    block_reason = followup_permission_block_reason(stdout, stderr)
    if block_reason:
        return block_reason
    probe_summary = summarize_probe_output(job, stdout, stderr)
    if probe_summary:
        return probe_summary
    summary = summarize_followup_artifacts(job, artifact_dir)
    if summary:
        return summary
    tail = summarize_command_output(stdout, stderr)
    if tail:
        return f"Exit {exit_code}. {tail}"
    return f"Exit {exit_code}. No summarized findings extracted."


def classify_followup_job_status(job: FollowupJob, exit_code: int, stdout: str, stderr: str) -> str:
    if followup_permission_block_reason(stdout, stderr):
        return "blocked"
    if exit_code in job.success_exit_codes:
        return "succeeded"
    return "failed"


def followup_permission_block_reason(stdout: str, stderr: str) -> str | None:
    combined = f"{stderr}\n{stdout}".lower()
    if "0xe00002e2" in combined or "not permitted" in combined or "ioserviceopen failed" in combined:
        return "Blocked by IOServiceOpen permission checks on this host."
    return None


def summarize_followup_artifacts(job: FollowupJob, artifact_dir: pathlib.Path) -> str | None:
    if job.recipe == "applejpeg-safe-selector-probe":
        payload = read_json_if_exists(artifact_dir / "selector_probe.json")
        if not payload:
            return None
        summary = payload.get("summary", {})
        interesting_count = summary.get("interesting_count", 0)
        selectors = summary.get("interesting_selectors", [])
        return f"Found {interesting_count} interesting selectors: {selectors[:12]}."
    if job.recipe == "iokit-targeted-discovery-fuzz" or (
        job.recipe.startswith("usb-uvdm-")
        and (job.recipe.endswith("discovery-fuzz") or job.recipe.endswith("name-fuzz"))
    ):
        payload = read_json_if_exists(artifact_dir / "results.json")
        if not payload:
            return None
        stats = payload.get("stats", {})
        if "services_matched" in stats:
            return (
                f"Services matched={stats.get('services_matched', 0)}, "
                f"opened={stats.get('services_opened', 0)}, "
                f"selectors probed={stats.get('selectors_probed', 0)}, "
                f"findings={stats.get('total_findings', 0)}, "
                f"interesting={stats.get('interesting', 0)}."
            )
        return (
            f"Services tested={stats.get('services_tested', 0)}, "
            f"selectors probed={stats.get('selectors_probed', 0)}, "
            f"findings={stats.get('total_findings', 0)}, interesting={stats.get('interesting', 0)}."
        )
    return None


def summarize_probe_output(job: FollowupJob, stdout: str, stderr: str) -> str | None:
    combined = f"{stdout}\n{stderr}"
    if job.recipe == "usb-uarp-xpc-probe":
        accepted = len(re.findall(r"ACCEPTED - got dictionary reply", combined))
        timed_out = len(re.findall(r"TIMEOUT \(3s\)", combined))
        rejected = len(re.findall(r"REJECTED \(connection invalid\)", combined))
        interrupted = len(re.findall(r"INTERRUPTED \(service crashed/rejected\)", combined))
        return (
            f"UARP endpoints accepted={accepted}, timed_out={timed_out}, "
            f"rejected={rejected}, interrupted={interrupted}."
        )
    if job.recipe == "usb-uarp-bless-probe":
        match = re.search(r"Accessible:\s*(\d+)\s*\|\s*Rejected:\s*(\d+)\s*\|\s*Other:\s*(\d+)", combined)
        if match:
            return (
                f"Accessible endpoints={match.group(1)}, rejected={match.group(2)}, "
                f"other_results={match.group(3)}."
            )
    return None


def read_json_if_exists(path: pathlib.Path) -> dict[str, object] | None:
    if not path.exists():
        return None
    try:
        payload = json.loads(path.read_text())
    except json.JSONDecodeError:
        return None
    if isinstance(payload, dict):
        return payload
    return None


def summarize_command_output(stdout: str, stderr: str, max_lines: int = 3) -> str | None:
    lines = []
    for line in f"{stderr}\n{stdout}".splitlines():
        stripped = line.strip()
        if not stripped:
            continue
        lines.append(stripped)
    if not lines:
        return None
    return " ".join(lines[:max_lines])


def decode_escaped_panic_string(value: str | None) -> str | None:
    if not value:
        return None
    try:
        return json.loads(f'"{value}"')
    except json.JSONDecodeError:
        return value.replace("\\/", "/")


def translate_kernelcache_address(
    binary: pathlib.Path,
    crash_address: str | None,
    module_load_address: str | None,
) -> str | None:
    crash = parse_hex(crash_address)
    module_base = parse_hex(module_load_address)
    text_exec_base = get_text_exec_vmaddr(binary)
    if crash is None or module_base is None or text_exec_base is None:
        return None
    translated = crash - module_base + text_exec_base
    return hex(translated)


def get_text_exec_vmaddr(binary: pathlib.Path) -> int | None:
    proc = subprocess.run(
        ["otool", "-l", str(binary)],
        text=True,
        capture_output=True,
        check=False,
    )
    if proc.returncode != 0:
        return None

    lines = proc.stdout.splitlines()
    for idx, line in enumerate(lines):
        if line.strip() == "segname __TEXT_EXEC":
            for follow in lines[idx + 1 : idx + 8]:
                stripped = follow.strip()
                if stripped.startswith("vmaddr "):
                    return parse_hex(stripped.split()[-1])
    return None


def bundle_executable_path(path: pathlib.Path) -> str:
    if path.is_file():
        return str(path)
    if path.suffix in {".kext", ".dext", ".bundle", ".plugin"}:
        info_candidates = [
            path / "Contents" / "Info.plist",
            path / "Info.plist",
        ]
        for info_path in info_candidates:
            if not info_path.exists():
                continue
            try:
                with info_path.open("rb") as handle:
                    info = plistlib.load(handle)
            except Exception:
                continue
            executable = info.get("CFBundleExecutable")
            if executable:
                executable_candidates = [
                    info_path.parent / "MacOS" / executable,
                    path / executable,
                ]
                for executable_path in executable_candidates:
                    if executable_path.exists():
                        return str(executable_path)
    return str(path)


def resolve_bundle_id_under_root(root: pathlib.Path, bundle_id: str) -> pathlib.Path | None:
    for info_path in root.rglob("Info.plist"):
        try:
            with info_path.open("rb") as handle:
                info = plistlib.load(handle)
        except Exception:
            continue
        if info.get("CFBundleIdentifier") != bundle_id:
            continue
        return pathlib.Path(bundle_executable_path(info_path.parent.parent if info_path.parent.name == "Contents" else info_path.parent))
    return None


def summarize_exception_codes(value: str | None, limit: int = 180) -> str:
    if not value:
        return "unknown"
    first_line = value.strip().splitlines()[0]
    if len(first_line) <= limit:
        return first_line
    return first_line[: limit - 3].rstrip() + "..."


def finding_status_for(ghidra_status: str, ghidra_payload: dict[str, object]) -> str:
    if ghidra_status == "ok" and string_or_none(ghidra_payload.get("decompiled_code")):
        return "probable"
    return "candidate"


def string_or_none(value: object) -> str | None:
    if value is None:
        return None
    text = str(value).strip()
    return text or None


def list_of_strings(value: object) -> list[str]:
    if not isinstance(value, list):
        return []
    return [str(item) for item in value]


def classify_bug(crash: CrashRecord, ghidra_payload: dict[str, object]) -> str:
    decomp = (string_or_none(ghidra_payload.get("decompiled_code")) or "").lower()
    instructions = "\n".join(list_of_strings(ghidra_payload.get("instructions"))).lower()
    combined = "\n".join([decomp, instructions, (crash.exception_codes or "").lower()])
    address_value = parse_hex(crash.fault_address)

    if address_value is not None and address_value < 0x1000:
        return "null dereference"
    if any(token in combined for token in ["kern_invalid_address at 0x0", "far: 0x0000000000000000", "x0:  0x0000000000000000"]):
        return "null dereference"
    if "null" in combined and "deref" in combined:
        return "null dereference"
    if any(token in combined for token in ["release(", "free(", "osobject::release", "retaincount", "dealloc", "delete "]):
        if any(token in combined for token in ["->", "*", "[", "load", "ldr", "str "]):
            return "use-after-free"
    if any(token in combined for token in ["memcpy", "memmove", "copyin", "copyout", "bcopy", "strncpy", "snprintf", "index", "length", "size"]):
        return "out-of-bounds access"
    if "array" in combined or "bounds" in combined or "offset" in combined:
        return "out-of-bounds access"
    return "unknown memory-safety issue"


def rate_severity(crash: CrashRecord, bug_class: str) -> str:
    kind = crash.module_kind or "unknown"
    if kind == "kext":
        if bug_class in {"use-after-free", "out-of-bounds access"}:
            return "critical"
        return "high"
    if kind == "dext":
        if bug_class == "use-after-free":
            return "high"
        return "medium"
    return "medium"


def summarize_root_cause(crash: CrashRecord, ghidra_payload: dict[str, object], bug_class: str) -> str:
    function_name = string_or_none(ghidra_payload.get("function_name")) or "unknown_function"
    entry = string_or_none(ghidra_payload.get("function_entry")) or "unknown-entry"
    decomp = string_or_none(ghidra_payload.get("decompiled_code")) or ""
    instructions = list_of_strings(ghidra_payload.get("instructions"))
    clues: list[str] = []

    if bug_class == "null dereference":
        clues.append("The fault address is near zero, which is consistent with a missing pointer validation before dereference.")
    elif bug_class == "out-of-bounds access":
        clues.append("The decompiled path references length/index-sensitive operations, which is a common indicator of unchecked bounds.")
    elif bug_class == "use-after-free":
        clues.append("The function contains lifetime-management cues such as free/release/dealloc patterns before later memory access.")
    else:
        clues.append("The crash is driver-originated, but the available static cues are insufficient to pin the issue to one memory-safety subtype.")

    if decomp:
        interesting = extract_interesting_snippet(decomp)
        if interesting:
            clues.append(f"Ghidra recovered `{interesting}` from `{function_name}` at `{entry}`, which anchors the likely failing code path.")
        if "vector" in decomp.lower() and "resize" in function_name.lower():
            clues.append(
                "The translated crash PC lands inside a vector resize path that allocates or extends backing storage and then zero-fills new elements."
            )
        crash_instruction = instruction_for_address(
            instructions,
            string_or_none(ghidra_payload.get("target_address")) or crash.fault_address,
        )
        if crash_instruction and "str " in crash_instruction.lower():
            clues.append(f"The crash-site instruction was `{crash_instruction}`, so the fault occurred on a store into the computed destination buffer.")
    else:
        clues.append("Static confirmation is still pending because Ghidra did not return a decompiled function for this crash yet.")
    if crash.exception_codes:
        clues.append(f"Crash metadata reports `{summarize_exception_codes(crash.exception_codes)}`, which is folded into the triage decision.")

    return " ".join(clues)


def suggest_test_inputs(crash: CrashRecord, ghidra_payload: dict[str, object], bug_class: str) -> list[str]:
    decomp = (string_or_none(ghidra_payload.get("decompiled_code")) or "").lower()
    function_name = (string_or_none(ghidra_payload.get("function_name")) or "").lower()
    suggestions: list[str] = []

    if "externalmethod" in decomp or "ioexternalmethoddispatch" in decomp:
        suggestions.append("Fuzz IOUserClient selectors with undersized scalar and structure inputs to stress `externalMethod` dispatch.")
    if "copyin" in decomp or "copyout" in decomp:
        suggestions.append("Exercise user-client entry points with boundary-crossing buffer sizes and unmapped user pointers.")
    if any(token in decomp for token in ["memcpy", "memmove", "bcopy", "strncpy"]):
        suggestions.append("Vary source and destination lengths around exact structure boundaries, including zero, one, and max-sized lengths.")
    if "setproperty" in decomp or "getproperty" in decomp:
        suggestions.append("Mutate serialized properties and dictionary keys to include oversized blobs, missing keys, and nested collections.")
    if "ioread" in decomp or "iowrite" in decomp or "dma" in decomp:
        suggestions.append("Stress DMA or register access paths with rapid open/close cycles and concurrent calls across multiple clients.")
    if "deserialize" in decomp or "xml" in decomp or "osunserialize" in decomp:
        suggestions.append("Feed malformed serialized payloads with deep nesting, duplicate keys, and truncated length fields.")
    if "resize" in function_name or "std::vector" in decomp or "vector<" in decomp:
        suggestions.append("Sweep element-count and size arguments across 0, 1, current length, growth-threshold, and near-overflow values to stress reallocation and zero-fill loops.")
        suggestions.append("Mutate requests that grow containers from empty or partially initialized state, especially after allocation failure or interrupted setup paths.")
    if bug_class == "null dereference":
        suggestions.append("Probe initialization and teardown paths with partially constructed objects and invalid handle lifetimes.")
    if bug_class == "use-after-free":
        suggestions.append("Race close, terminate, and asynchronous callback paths to force object reuse after release.")
    if bug_class == "out-of-bounds access":
        suggestions.append("Sweep index and length parameters just below and above known structure or array boundaries.")
    if not suggestions:
        suggestions.append("Capture adjacent code paths in the same dispatch table and fuzz neighboring selectors with structured mutations.")
    return unique_list(suggestions)


def extract_interesting_snippet(decompilation: str) -> str | None:
    for line in decompilation.splitlines():
        stripped = line.strip()
        if any(
            token in stripped.lower()
            for token in ["memcpy", "memmove", "copyin", "copyout", "release", "free", "externalmethod", "resize", "vector"]
        ):
            return stripped[:180]
    return None


def instruction_for_address(instructions: list[str], address: str | None) -> str | None:
    if not address:
        return None
    raw = address.lower().removeprefix("0x")
    for instruction in instructions:
        if instruction.lower().startswith(raw):
            return instruction
    return None


def summarize_ghidra_process_output(stdout: str, stderr: str) -> str:
    lines = []
    for line in f"{stdout}\n{stderr}".splitlines():
        stripped = line.strip()
        if not stripped:
            continue
        if stripped.startswith("Picked up JAVA_TOOL_OPTIONS:"):
            continue
        if stripped.startswith("openjdk version"):
            continue
        if stripped.startswith("OpenJDK Runtime Environment"):
            continue
        if stripped.startswith("OpenJDK 64-Bit Server VM"):
            continue
        lines.append(stripped)
    if not lines:
        return "Ghidra returned a non-zero exit status."
    return "\n".join(lines[:80])


def parse_hex(value: str | None) -> int | None:
    if not value:
        return None
    try:
        return int(value, 16)
    except ValueError:
        return None


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Autonomous Apple Silicon crash triage and Ghidra analysis loop.")
    parser.add_argument("--report", type=pathlib.Path, default=DEFAULT_REPORT_PATH)
    parser.add_argument("--state", type=pathlib.Path, default=DEFAULT_STATE_PATH)
    parser.add_argument("--report-mirror", type=pathlib.Path, default=DEFAULT_REPORT_MIRROR_PATH)
    parser.add_argument("--poll-interval", type=int, default=30)
    parser.add_argument("--workers", type=int, default=2)
    parser.add_argument("--followup-workers", type=int, default=1)
    parser.add_argument("--followup-timeout", type=int, default=180)
    parser.add_argument("--git-sync-interval", type=int, default=60)
    parser.add_argument("--status-interval", type=int, default=300)
    parser.add_argument(
        "--campaign",
        action="append",
        default=[],
        choices=list(SUPPORTED_CAMPAIGNS),
        help="Seed proactive target campaigns in addition to crash-triggered follow-up jobs.",
    )
    parser.add_argument("--no-git-push", action="store_true", help="Commit managed artifacts locally without pushing.")
    parser.add_argument("--once", action="store_true", help="Scan once and exit.")
    parser.add_argument(
        "--verbose",
        action="store_true",
        help="Enable debug logging.",
    )
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    logging.basicConfig(
        level=logging.DEBUG if args.verbose else logging.INFO,
        format="%(asctime)s %(levelname)s %(message)s",
    )
    loop = CrashResearchLoop(
        report_path=args.report,
        report_mirror_path=args.report_mirror,
        state_path=args.state,
        poll_interval=args.poll_interval,
        workers=args.workers,
        followup_workers=args.followup_workers,
        followup_timeout=args.followup_timeout,
        campaigns=args.campaign,
        diagnostic_dirs=DEFAULT_DIAGNOSTIC_DIRS,
        panic_dirs=DEFAULT_PANIC_DIRS,
        git_push=not args.no_git_push,
        git_sync_interval=args.git_sync_interval,
        status_interval=args.status_interval,
    )
    if args.once:
        loop.scan_once()
        loop.wait_for_pending()
        return 0
    loop.run_forever()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
