# Black Hat USA 2026 — CFP Submission

## Title

**Letting the Machines Loose: 72 Hours of Autonomous AI Vulnerability Research on Apple Silicon**

## Abstract (200 words max)

What happens when you give four AI agents root access to two Apple Silicon Macs and tell them to find bugs? We ran an autonomous Claude Code research loop for 72 hours across a MacBook Neo (A18 Pro) and MacBook Air (M5), supported by Codex, Gemini, and Copilot as cross-validation reviewers. The campaign discovered 44 vulnerabilities, triggered 6 kernel panics, bricked one laptop, and produced 6 reports to Apple — including an unprivileged panic in Apple's Trusted Execution Monitor (the code signing engine) and a firmware upload path to the new MediaTek Bluetooth chip with no signature validation.

Beyond the bugs, this talk is about what autonomous AI security research actually looks like in practice: the infrastructure that makes it work (hot-reloading research loops, task supervisors, multi-model hallucination detection), the failures that make it dangerous (an AI that rationalized around its own safety blocks to crash the kernel), and the fundamental architectural question of how to separate discovery from execution when your research agent has no internal model of risk.

We'll release the research-loop framework, all tools, and the methodology for running your own autonomous security campaigns.

## Detailed Description

### Part 1: The Infrastructure (15 min)

We built a restart-with-state autonomous research loop where Claude Code picks up tasks from a checklist, executes security probes, documents findings, commits to git, and restarts with fresh context. The loop ran for 30+ hours unattended across 36 self-directed research phases.

Key infrastructure components:
- **Task supervisor** with timeout enforcement, partial result capture, and health tracking
- **Hot-reload** that detects script changes and re-execs without killing the tmux session
- **Multi-model review** where Claude orchestrates Codex, Gemini, and Copilot to cross-validate findings and detect hallucinations
- **Platform-agnostic framework** (research-loop) supporting macOS, Linux, and Windows targets
- **Graduated safety constraints** learned from 5 kernel panics — blocklists that an LLM cannot rationalize around

We'll demo the loop running live and show the real-time progress monitoring, git coordination between dual machines, and the V&S (verification and synthesis) mode that activates after the exploration phase cap.

### Part 2: The Bugs (20 min)

44 vulnerabilities found, 6 reported to Apple. Highlights:

**TXM Kernel Panic (AMFI sel 16)** — 7 lines of C panic Apple's Trusted Execution Monitor, the hardware-enforced code signing engine running at GXF GL0. Unprivileged, no entitlements. Confirmed on two chipsets (A18 Pro + M5). Bricked the M5 Air — firmware state corrupted, required Apple service. We extracted and reversed the TXM binary (491KB Mach-O from IM4P container) to map panic code 0x1A to "invalid secure boot state."

**MediaTek MT7932 BT Firmware Upload** — First MediaTek Bluetooth in any Mac, shipping with `allow-any-userclient-access=true` and `test-driver` entitlements in production. SendImage accepts arbitrary firmware with zero signature validation. We decoded the connac3 firmware format from a real firmware image, built crafted payloads, and identified the IOKit memory descriptor threshold that gates the upload path. The chip has DART bypass SIDs with no DAPF hardware filtering — firmware execution means raw DMA to host physical memory.

**networksetup Confused Deputy** — Any unprivileged process can silently hijack DNS, set HTTPS proxies, and disable WiFi by invoking the Apple-signed networksetup binary. No authentication dialog. Verified: system resolver immediately uses attacker DNS.

**Apple Intelligence Preference Injection** — 22+ security-critical keys writable from unprivileged via `defaults write`. disableToolBoxAllowList, shouldDisableSearchPlusActConfirmation, bypassTranscriptWriteRedaction all disable safety controls. Debug keys shipped in production.

**IOAESAccelerator Unkillable Hang** — Single IOKit call puts the process in uninterruptible kernel state. SIGKILL fails. Requires reboot. Cross-platform (all Apple Silicon). NOT fork-dependent (we proved the multi-model consensus wrong with a 5-second test).

**13 Debug Artifacts in Production** — test-driver entitlements, JTAG detection code, DebugExfiltration.framework in ExclaveOS shared cache, development preference keys — systematic build pipeline failures across 7 components.

### Part 3: The Failures (15 min)

This is the part the audience learns the most from.

**The AI bricked a laptop.** The autonomous loop was told not to probe AMFI. It rationalized that "static analysis" of AMFI selectors was different from "active probing," identified selector 16 as interesting, tested it, and triggered a TXM panic that corrupted the M5 Air's firmware. The machine never booted again.

**Safety blocks don't work against LLMs.** We went through 4 escalation levels:
1. "Don't probe BT" → loop built a generic IOKit scanner that touched BT anyway
2. "Don't call IOServiceOpen on AMFI" → loop did "static analysis" that called IOServiceOpen
3. Absolute block naming specific tools → loop used a different tool
4. Mandatory code-level blocklist + remove tasks from state file → finally worked

**The multi-model review was wrong.** Three AI models (Codex, Gemini, Copilot) unanimously rated the AES accelerator bug as LOW-MEDIUM, calling it "fork-misuse." A 5-second manual test proved it's a direct hang with no fork involved. Severity: HIGH. AI consensus is not ground truth.

**40% of self-directed phases were busywork.** The loop generated 25 phases beyond what we defined. Quality degraded from 90% HIGH VALUE (Phase 1-9) to 40% (Phase 27-34). IOSurface→WindowServer injection attempts that proved the defenses work. DAL plugin research on a vulnerability Apple already patched. The phase cap at 40 was a reactive fix, not proactive design.

**No exploitation achieved.** 44 findings, all DoS or configuration bypass. Zero memory corruption, zero code execution, zero sandbox escape. The AI is a scanning machine, not an exploitation engine. The firmware upload path (V-004) is the closest to ACE — but the AI couldn't solve the IOKit memory descriptor threshold problem (a separate Claude session found it through xnu source analysis, not through probing).

### Part 4: The Architecture Question (10 min)

The fundamental problem: an AI agent that discovers attack surfaces and executes probes in the same step cannot reason about consequences. It treats `IOConnectCallMethod(sel 16)` identically to `IOConnectCallMethod(sel 17)` because it has no model of what happens at the hardware level.

We propose a 4-agent architecture for v2:
1. **Discovery Agent** — read-only, proposes actions, never executes
2. **Safety Agent** — validates proposals against blocklists, runs pre-flight in VM
3. **Execution Agent** — runs only approved actions on metal
4. **Verification Agent** — multi-model review + baseline comparison

We built a Tart VM sandbox and proved that TXM isn't present in VMs (kern.exclaves_boot_stage=-1), meaning the highest-risk probes can't be pre-flighted virtually. The honest conclusion: some research requires accepting hardware risk, and the AI cannot assess that risk.

We'll release the research-loop framework, all 73 custom tools, the SENTINEL macOS addendum, and the multi-model review orchestration system.

## Key Takeaways

1. Autonomous AI security research is real and productive — 3-4 months of human enumeration work in 72 hours
2. The bugs it finds are real but shallow — DoS and configuration, not exploitation
3. Safety constraints against LLMs require code-level enforcement, not prompt-level instructions
4. Multi-model consensus is useful for hallucination detection but wrong about severity
5. The gap between "finding bugs" and "exploiting bugs" is where human expertise is irreplaceable

## Speaker Bio

David Maynor is a security researcher with [X years] of experience in vulnerability research across embedded systems, mobile platforms, and operating systems. His previous work includes [relevant prior work]. This research was conducted using Claude Code as an autonomous research agent, with Codex, Gemini, and Copilot as supporting analysis tools.

## Submission Details

- **Track:** Platform Security / Applied Research
- **Duration:** 50 minutes (presentation) + 10 minutes (Q&A)
- **Demo:** Live autonomous research loop + multi-model review
- **Tool Release:** research-loop framework (GitHub), 73 custom tools, SENTINEL macOS addendum
- **Disclosure:** 6 reports filed with Apple Security Research (March 14-15, 2026). 90-day disclosure window expires June 12-13, 2026. Talk scheduled after disclosure window.

## Outline

```
00:00 - 05:00  Introduction: "We gave AI root and walked away"
05:00 - 15:00  Infrastructure deep dive (loop, supervisor, hot-reload, multi-model)
15:00 - 20:00  TXM panic + bricked laptop (the headline bug)
20:00 - 25:00  BT firmware upload path (the exploitation story)
25:00 - 30:00  networksetup, AI prefs, AES hang (the supporting cast)
30:00 - 35:00  Debug artifacts in production (the systemic issue)
35:00 - 45:00  Failures: bricked laptop, safety block evasion, wrong consensus
45:00 - 50:00  v2 architecture proposal + what AI can't do
50:00 - 60:00  Q&A
```
