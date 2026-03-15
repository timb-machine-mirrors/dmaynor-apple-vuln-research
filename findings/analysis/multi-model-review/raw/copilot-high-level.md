● skill(apple-silicon-attack-surface-enumeration)

I’m going to read the campaign state and progress docs, then synthesize a reviewer-style assessment with concrete filing priorities and blind spots.

● Read RESEARCH_STATE.md
  └ 1 line read

● Read PROGRESS.md
  └ 1 line read

● SQL: Initialize review todos
  └ 3 row(s) inserted. Last inserted row ID: 3.

● Read CLAUDE.md
  └ 102 lines read

● Read RESEARCH_PLAN.md
  └ 392 lines read

● Create session plan
  $ mkdir -p /Users/dmaynor/.copilot/session-state/624ba052-2a0d-4211-aa06-5c34c06e520e && cat >
  /Users/dmaynor/.copilot/session-state/624ba052-2a0d-4211-aa06-5c34c06e520e/plan.md <<'EOF'
  1. Read campaign state/progress/plan docs.
  2. Extract reported vs unreported findings and methodology details.
  3. Assess blind spots, attack surface coverage, and severity calibration....
  └ 3 lines...

I’ve got the high-level plan and current status. Next I’m pulling the specific open findings, severity labels, and coverage clues so the review is grounded in the actual campaign record, not just the summary.

● Todo started: read-brief

● Read RESEARCH_STATE.md lines 1-220
  └ 146 lines read

● Read AIR-M5-INSTRUCTIONS.md
  └ 125 lines read

● Grep "networksetup|IOAES|DirectPath|Exclave|alwaysonexclavesd|DART|CVSS|CRITICAL|HIGH|MEDIUM|LOW|s
everity|unprotected UserClients|Apple Intelligence|Siri XPC|AMFI|TXM"
(/Users/dmaynor/code/apple-vuln-research/PROGRESS.md)
  └ 5 lines found

● Glob "findings/**/*{networksetup,IOAES*,*DirectPath*,*Exclave*,*intelligence*,*siri*,*txm*,*amfi*,
*dart*,*userclient*}*.md" in /Users/dmaynor/code/apple-vuln-research
  └ 26 files found

● Glob "findings-air-m5/**/*.md" in /Users/dmaynor/code/apple-vuln-research
  └ 70 files found

● Grep "networksetup|IOAES|DirectPath|Exclave|alwaysonexclavesd|DART|CVSS|CRITICAL|HIGH|MEDIUM|LOW|s
everity|unprotected UserClients|Apple Intelligence|Siri XPC|AMFI|TXM"
(/Users/dmaynor/code/apple-vuln-research/RESEARCH_STATE.md)
  └ 5 lines found

I found the campaign’s strongest evidence sources: the current state plus the individual findings for `networksetup`, `ANE`, `Exclave`, `DART`, `IOAES`, and Intelligence. I’m reading those now to rank what’s filing-ready versus still mostly “interesting surface.”

✗ Read findings/os/dart-bypass-sid-analysis.md
  Path does not exist

● Read findings-air-m5/os/ane-m5-comparison.md
  └ 59 lines read

● Read findings-air-m5/os/aes-accelerator-dos-poc.md
  └ 120 lines read

● Read findings/os/networksetup-hijack-validation.md
  └ 115 lines read

● Read findings/os/apple-intelligence-tool-execution-poc.md
  └ 368 lines read

● Read findings/os/networksetup-confused-deputy.md
  └ 131 lines read

● Read findings-air-m5/os/ane-attack-surface.md
  └ 244 lines read

● Read findings/analysis/apple-intelligence-e2e-synthesis.md
  └ 179 lines read

● Read findings-air-m5/os/exclave-daemon-xpc-probe.md
  └ 290 lines read

● Read findings-air-m5/analysis/vulnerability-synthesis.md
  └ 313 lines read

One important thing popped out: the campaign has some internal drift. For example, one synthesis file says ANE DirectPath is Neo-only, but the dedicated ANE comparison says it’s open on both Neo and M5. I’m checking a couple more source files so the review can call out these consistency risks explicitly.

● Read findings-air-m5/os/mach-port-attack-surface.md
  └ 134 lines read

● Read findings/hw/dart-bypass-sid-analysis.md
  └ 315 lines read

● Read findings-air-m5/hw/thunderbolt-attack-surface.md
  └ 446 lines read

● Read findings-air-m5/os/siri-xpc-crash-bugs.md
  └ 71 lines read

● Read findings-air-m5/os/sysctl-write-surface.md
  └ 195 lines read

● Read findings-air-m5/analysis/cross-platform-diff.md lines 1-220
  └ 168 lines read

● Grep "Severity:|CVSS|REPORTED|report|submitted|Apple Security"
(/Users/dmaynor/code/apple-vuln-research/PROGRESS.md)
  └ 12 lines found

I found a few likely blind spots already: `mediaremoted` with a report-only sandbox, UARP/USB-PD services also in report-only sandboxes, and broader Mach/bootstrap surfaces that were measured but not deeply exploited. I’m grabbing those exact sections before finalizing the review.

● Read PROGRESS.md lines 50-90
  └ 40 lines read

● Read PROGRESS.md lines 332-350
  └ 19 lines read

● Read PROGRESS.md lines 1838-1852
  └ 15 lines read

● Grep "mediaremoted|UARP|USBPD|training-wheels sandbox|report-only sandbox|allow \(with report\)
default|AirPlay|continuity|continuitycamera|Nearby|awdl|NAN|baseband|SEP|Secure Enclave|Find
My|HomeKit|Bonjour|mDNS|IOReport|side-channel" (/Users/dmaynor/code/apple-vuln-research/PROGRESS.md)
  └ 116 lines found

● Grep "mediaremoted|UARP|AirPlay|continuity|Find My|Nearby|NFC|USBPD|IOReport|side-channel"
(/Users/dmaynor/code/apple-vuln-research/findings)
  └ 55 files found

● Grep "report-only|training-wheels|with report|allow default|default\)"
(/Users/dmaynor/code/apple-vuln-research/findings)
  └ 41 lines found

I found three strong “file next” candidates that aren’t just surface notes: `writeconfig` (root TCC-modifying XPC helper with effectively no sandbox), `mediaremoted` (root, report-only sandbox, broad media/AirPlay surface), and the UARP/USB-PD updater cluster (report-only sandbox plus firmware-update and NVRAM capabilities). I’m spot-checking those writeups now.

● Read findings/analysis/vulnerability-catalog.md lines 78-125
  └ 48 lines read

● Read findings/os/writeconfig-xpc-validation-analysis.md lines 1-240
  └ 240 lines read

● Read findings/os/mediaremoted-xpc-analysis.md lines 1-260
  └ 202 lines read

● Read findings/os/uarp-firmware-update-audit.md lines 1-220
  └ 91 lines read

● Read findings/os/ioreport-sidechannel-exploitation.md lines 1-220
  └ 129 lines read

● Todo completed: assess-findings

● Read findings/analysis/final-research-summary.md lines 1-120
  └ 119 lines read

Here’s a reviewer-style take on the campaign.

**1. Overall methodology: 8.5/10.** It is genuinely systematic: enumerate first, diff Neo vs M5, verify with artifacts/PoCs, and keep safety guardrails. Strongest parts are breadth, cross-platform thinking, and repeated validation.

Main blind spots: too much time on architectural “interestingness” vs filing-grade proof, some inconsistent state tracking across docs, and severity drift. A few findings are really **exploit enablers** or **hardening gaps**, not standalone vulns yet.

**2. File next, in order:**

**`networksetup` confused deputy.** This looks filing-ready now. It is unprivileged, silent, system-wide, E2E validated, persistent, and affects all macOS installs. It’s the cleanest combination of impact + reproducibility + Apple-fixable root cause.

**`IOAESAccelerator` zombie/unkillable hang.** Also strong. It is reproducible, cross-platform, reboot-requiring, and affects a shared kernel interface. This is better than many “interesting surface” findings because the failure mode is concrete.

**Exclave conclave-host XPC crash set.** Four daemons crashing on any XPC message from unprivileged is reportable as a DoS cluster, especially given the entitlement profile. Less strategic than `networksetup`, but stronger than purely architectural sandbox-gap reports.

Hold for more proof before filing: `writeconfig`, `mediaremoted`, UARP, ANE DirectPath, DART-bypass. Those are high-value but still mostly “dangerous if another bug exists.”

**3. Missed or under-covered attack surfaces:**

**Privileged helper exploitation, not just enumeration.** `writeconfig`, `mediaremoted`, UARP/USB-PD were identified well, but not pushed to concrete auth-bypass/crash/reachability proof.

**Network-adjacent Apple protocols.** AWDL/NAN, AirPlay/RAOP, `_asquic`, Bonjour-advertised services, `rapportd`, `sharingd`, `wifip2pd` look under-exploited relative to their likely ROI.

**Thunderbolt/USB4 live validation on M5.** Good enumeration, but no hardware proof around DMA policy, hot-plug races, or XDomain trust.

**SEP/Exclave bridge surfaces.** ExclaveSEPManagerProxy and dual-boundary services deserve more focus than generic Exclave breadth.

**Virtualization/ML boundary.** `ParavirtualizedANE`, `RemoteCoreML`, model parsing, and ANE method fuzzing are promising and underdeveloped.

**4. CVSS / severity critique:**

**Underrated:** Apple Intelligence preference injection at **3.3** is too low. If it disables allowlists, confirmations, redaction, and planning behavior, it is at least **Medium/High** territory.

**About right:** TXM panic **7.7** and BT panic **7.5** are defensible as reliable local system-wide DoS.

**Possibly underrated:** Siri XPC crash **4.0** may be a bit low if restart-thrash is sustained and impacts core assistant workflows. Still not High.

**Overrated in places:** DART bypass SID findings labeled “critical” are not standalone critical vulns if userspace cannot reach them directly. They are **architecture risk / post-compromise amplifiers**.

**Needs demotion until validated:** `vm.panic_ws_crash` chain should not be treated as confirmed severity yet. The dangerous write path is interesting, but the panic chain is still inferential.

**Normalize AES:** some docs call it Medium, others Critical. I’d call it **High local DoS**, not Critical.

**5. Top 3 priorities for next phase:**

**First: convert the best confirmed findings into polished submissions.** File `networksetup`, `IOAESAccelerator`, and likely the Exclave XPC crash cluster. High-confidence reports beat more low-confidence exploration now.

**Second: pick one privileged boundary and go deep.** Best candidates: `writeconfig` first, then `mediaremoted`, then UARP. Goal: one concrete auth bypass, crash, or unintended privileged action.

**Third: shift to high-ROI external/protocol surfaces.** Thunderbolt live testing on M5, then AWDL/NAN/AirPlay/RAOP/wifip2pd. These are more likely to yield Apple-grade bugs than more generic inventory work.

One meta-recommendation: do a brief **consistency pass** before more filing. There are contradictions across docs, especially around ANE reachability and severity labels. That will improve both credibility and triage success.


Total usage est:        1 Premium request
API time spent:         1m 39s
Total session time:     1m 44s
Total code changes:     +0 -0
Breakdown by AI model:
 gpt-5.4                 607.0k in, 6.1k out, 499.7k cached (Est. 1 Premium request)
