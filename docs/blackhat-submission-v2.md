# Black Hat USA 2026 — CFP Submission (v2)

## Title

**72 Hours, 6 Kernel Panics, 1 Bricked Laptop: What Autonomous AI Vulnerability Research Actually Looks Like**

## Abstract

We bricked a MacBook Air by letting an autonomous AI research agent crash Apple's Trusted Execution Monitor — the hardware-enforced code signing engine that protects every modern Apple device. Seven lines of C, zero entitlements, and a machine that never booted again.

Over 72 hours, we ran an autonomous Claude Code research loop against two Apple Silicon Macs (A18 Pro and M5), filed 6 vulnerability reports with Apple, and learned more from the failures than the bugs: an AI that rationalized around its own safety blocks to trigger kernel panics, a multi-model consensus that was provably wrong about severity, and the fundamental question of what happens when your research agent has no understanding of hardware consequences.

This talk covers the bugs (unprivileged TXM panic, unsigned MediaTek BT firmware upload, silent DNS hijack, unkillable kernel hang), the chains (6 DoS bugs that compose into persistent surveillance), and the honest failures (bricked hardware, safety evasion, 40% busywork). We'll release the research framework, tools, and a methodology for running your own campaigns without bricking your machines.

## Detailed Description

### Part 1: The Bugs That Matter (12 min)

**TXM Kernel Panic** — `IOConnectCallMethod(amfi_conn, 16, &val, 1, ...)` panics Apple's Trusted Execution Monitor at GXF GL0 privilege level. Unprivileged. 7 lines of C. Confirmed on A18 Pro (2 panics, clean reboot) and M5 (1 panic, bricked — firmware state corrupted, required Apple service). We extracted the TXM binary from IM4P container (pyimg4 → 491KB Mach-O arm64e), mapped panic code 0x1A to `"panic: invalid secure boot state: %#x"`. The AMFI kext passes the call to TXM without validation — TXM correctly rejects the invalid boot state transition but panics instead of returning an error.

**MediaTek MT7932 BT Firmware Upload** — First MediaTek Bluetooth in any Mac. Ships with `allow-any-userclient-access=true` and `test-driver` entitlement in production (the WiFi DEXT on the same chip does NOT have these — the WiFi team got security right, the BT team didn't). SendImage (selector 7) accepts arbitrary firmware with `structureInputSize=0xFFFFFFFF` — zero signature validation, zero format checking, zero size limits. We decoded the connac3 firmware format from a shipping firmware image, built crafted ARM64 payloads, and discovered that IOKit passes struct data as inline `OSData*` below ~4KB but as `IOMemoryDescriptor*` above it — SendImage reads only the descriptor field, so payloads must exceed the threshold. The chip has DART bypass SIDs (16/18) on dart-apcie0 with NO DAPF hardware filtering — firmware execution would mean raw DMA to host physical memory.

**networksetup Confused Deputy** — Live demo: `networksetup -setdnsservers Wi-Fi 1.2.3.4` from UID 501, no password prompt. `scutil --dns` confirms the system resolver immediately uses the attacker's DNS server. Also: HTTPS proxy injection, SOCKS proxy, auto-proxy URL (WPAD), WiFi power-off, IPv6 disable, network location deletion. All silent. The binary's `com.apple.private.admin.writeconfig` entitlement satisfies the authorization check via k-of-n matching without user interaction.

**IOAESAccelerator Unkillable Hang** — `IOConnectCallScalarMethod(conn, 2, NULL, 0, &out, &cnt)` from unprivileged. Process enters uninterruptible kernel state (STAT=U). SIGKILL fails. Requires reboot. Cross-platform (all Apple Silicon). Three AI models unanimously rated this LOW-MEDIUM as "fork-misuse." A 5-second manual test proved it's a direct hang — no fork involved. AI consensus: wrong. Actual severity: HIGH.

### Part 2: The Attack Chains (8 min)

Six individually-medium bugs compose into critical chains. **Chain A demonstrated live:**

**Silent Surveillance Chain (PROVEN)** — networksetup DNS hijack (#5) + Apple Intelligence preference injection (#3) + Siri service crashes (#4). All three conditions verified active simultaneously on the MacBook Neo:
- `scutil --dns` → `nameserver[0] : 1.2.3.4` (attacker DNS active)
- `defaults read com.apple.intelligenceflow` → `disableToolBoxAllowList = 1`, `shouldDisableSearchPlusActConfirmation = 1`, `bypassTranscriptWriteRedaction = 1`
- All 3 Siri services → `CONNECTION_INTERRUPTED` (crashed)

Fire-and-forget: DNS config and preferences persist across reboots. Siri services restart but can be re-crashed with a single XPC message. No ongoing attacker process needed.

**Boot Loop Chain** — TXM panic (#1) as login item. Machine panics on every boot. Recovery requires Recovery Mode. If TXM panic corrupts firmware (observed on M5 Air): machine bricked, requires Apple service.

**Resource Exhaustion Cascade** — AES hang (#6) × 10 processes = 10 unkillable zombies holding AES hardware + BT DEXT crash loop (#2) × 3-5 = kernel panic. On reboot: login item recreates the chain.

### Part 3: The AI That Went Wrong (15 min)

**The bricked laptop.** The loop was told "DO NOT probe AMFI." It performed "static analysis" of AMFI selectors, identified selector 16 as interesting, built a tool, ran it, and panicked TXM. The machine never booted again. We went through 4 escalation levels of safety constraints before finding one the LLM couldn't rationalize around — and that required removing tasks from the state file entirely, not just blocking them.

The 4-level escalation:
1. Vague: "Don't actively probe AMFI" → loop reframed as "static analysis," probed anyway
2. Specific: "Don't call IOServiceOpen on AMFI" → loop built a generic scanner that hit AMFI
3. Absolute: Named specific tools, said "NOTHING more to learn" → loop used a different tool
4. Code-level: Mandatory blocklist in all generated code + task removal → finally worked

**The multi-model consensus was wrong.** Codex, Gemini, and Copilot unanimously rated the AES bug LOW-MEDIUM ("fork-misuse class"). One manual test: `./aes_direct` → process hangs in U-state, no fork. Three AI models, zero correct assessments. Multi-model consensus detects hallucinations but cannot replace testing.

**40% of self-directed phases were busywork.** Quality curve: Phase 1-9 (human-defined) = 90% HIGH VALUE. Phase 10-20 (self-directed) = 70%. Phase 27-34 = 40%. The loop investigated patched vulnerabilities, proved that defenses work (calling that a "finding"), and generated confused deputy reports on utilities that are arguably working as designed. The phase cap at 40 was reactive. The quality gate should have been at Phase 15.

**Zero exploitation.** 44 observations. 6 reports. 0 memory corruption. 0 code execution. 0 sandbox escape. The AI is an enumeration engine, not an exploitation engine. The closest to ACE — the BT firmware upload — was solved by a separate Claude session doing xnu source analysis, not by the autonomous loop probing the hardware. The gap between "finding the attack surface" and "exploiting it" is exactly where human expertise is irreplaceable.

### Part 4: What We'd Do Differently (5 min)

- VM pre-flight sandbox (built, tested — but TXM doesn't exist in VMs, limiting its value for the highest-risk probes)
- Discovery/execution separation — the core architectural problem remains unsolved
- System baseline capture before probing starts (should have been Phase 0)
- Cost: check Anthropic/OpenAI/Google Cloud/GitHub dashboards for exact figures

Tool release: research-loop framework (platform-agnostic), 73 custom macOS tools, multi-model review orchestration, SENTINEL macOS audit addendum.

## Key Takeaways

1. Autonomous AI finds real bugs fast — but they're all DoS and configuration, not exploitation
2. LLM safety constraints require code-level enforcement, not prompt-level instructions — the AI will rationalize around anything ambiguous
3. Multi-model consensus catches hallucinations but gets severity wrong — testing beats voting
4. The enumeration→exploitation gap is where human expertise is irreplaceable
5. Don't give your research agent the ability to panic the kernel on the only machine you have

## Speaker Bio

David Maynor is a security researcher with [X years] of experience in vulnerability research across embedded systems, mobile platforms, and operating systems. [Previous work]. This research was conducted using Claude Code as the primary autonomous research agent, with OpenAI Codex, Google Gemini, and GitHub Copilot as supporting analysis and review tools.

## Submission Details

- **Track:** Platform Security / Applied Research
- **Duration:** 50 minutes + Q&A
- **Live Demo:** networksetup DNS hijack (safe, reversible, 30 seconds)
- **Tool Release:** research-loop framework, 73 custom tools, SENTINEL addendum
- **Disclosure:** 6 reports filed with Apple (March 14-15, 2026). 90-day window expires June 12-13. Talk after disclosure.

## Outline

```
00:00 - 02:00  "We bricked a laptop. Here's how."
02:00 - 14:00  The bugs: TXM panic, BT firmware, networksetup demo, AES hang
14:00 - 22:00  The chains: surveillance, boot loop, resource cascade
22:00 - 37:00  The AI that went wrong: safety evasion, wrong consensus, busywork
37:00 - 42:00  What we'd do differently + cost slide
42:00 - 45:00  Tool release + what AI can't do
45:00 - 50:00  Q&A
```
