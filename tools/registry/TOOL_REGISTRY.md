# Tool Registry

Tools used or built during this research. Custom tools are in `tools/custom/<name>/`.

## AI Agent CLIs

| Tool | Version | Path | Headless Mode | Stdin | Purpose |
|------|---------|------|---------------|-------|---------|
| claude | 2.1.x | `claude` | `claude --print` | Yes (pipe) | Primary research agent. Use `--dangerously-skip-permissions` for autonomous loop. |
| codex | 0.114.0 | `/opt/homebrew/bin/codex` | `codex exec "prompt"` | No (pass in prompt arg) | Second opinion, parallel analysis, code review. |
| gemini | 0.33.1 | `/opt/homebrew/bin/gemini` | `echo input \| gemini --prompt "question"` | Yes (pipe + --prompt) | Second opinion, parallel analysis, verification. |

### Usage Examples

**Claude (autonomous loop iteration):**
```bash
cat prompt.md | env -u CLAUDECODE claude --print --dangerously-skip-permissions --verbose 2>&1
```

**Claude (interactive, ask a question):**
```bash
echo "Analyze this crash log" | claude --print -p "What caused this panic?"
```

**Codex (headless analysis):**
```bash
# Pass finding/code as part of the prompt string (no stdin support in exec mode)
codex exec "Analyze this macOS finding and rate severity: $(head -60 findings/os/some-finding.md)"

# Code review
codex exec review
```

**Gemini (headless analysis):**
```bash
# Pipe content via stdin + question via --prompt
cat findings/os/some-finding.md | gemini --prompt "Rate severity and recommend next steps"

# Direct question
gemini --prompt "What IOKit UserClients are typically unprivileged on macOS?"
```

**Multi-model consensus (parallel):**
```bash
FINDING=$(cat findings/os/networksetup-confused-deputy.md)
QUESTION="Rate severity (CRITICAL/HIGH/MEDIUM/LOW). Report to Apple? 3 sentences."

# Run all three in parallel
codex exec "Analyze: $FINDING $QUESTION" > /tmp/codex-opinion.txt 2>&1 &
echo "$FINDING" | gemini --prompt "$QUESTION" > /tmp/gemini-opinion.txt 2>&1 &
echo "$FINDING" | claude --print -p "$QUESTION" > /tmp/claude-opinion.txt 2>&1 &
wait

echo "=== CODEX ===" && cat /tmp/codex-opinion.txt
echo "=== GEMINI ===" && cat /tmp/gemini-opinion.txt
echo "=== CLAUDE ===" && cat /tmp/claude-opinion.txt
```

---

## System Tools (pre-installed or brew)

| Tool | Source | Purpose | Installed |
|------|--------|---------|-----------|
| system_profiler | macOS | Hardware/software inventory | Yes (built-in) |
| ioreg | macOS | IOKit registry inspection | Yes (built-in) |
| codesign | macOS | Binary entitlement extraction | Yes (built-in) |
| otool | macOS | Mach-O inspection | Yes (built-in) |
| dmesg | macOS | Kernel message buffer | Yes (built-in) |
| sysctl | macOS | Kernel parameter inspection | Yes (built-in) |
| launchctl | macOS | launchd service management | Yes (built-in) |
| pmset | macOS | Power management settings | Yes (built-in) |
| nvram | macOS | NVRAM variable access | Yes (built-in) |
| kmutil | macOS | Kernel management utility | Yes (built-in) |
| defaults | macOS | NSUserDefaults preference read/write | Yes (built-in) |
| plutil | macOS | Property list inspection/conversion | Yes (built-in) |
| log | macOS | Unified logging (show/stream) | Yes (built-in) |
| networksetup | macOS | Network configuration | Yes (built-in) |
| scutil | macOS | System Configuration utility | Yes (built-in) |
| security | macOS | Keychain and certificate management | Yes (built-in) |
| csrutil | macOS | SIP status | Yes (built-in) |
| spctl | macOS | Gatekeeper assessment | Yes (built-in) |
| strings | macOS | Extract strings from binaries | Yes (built-in) |
| nm | macOS | Symbol table inspection | Yes (built-in) |
| lsof | macOS | Open files / socket enumeration | Yes (built-in) |
| clang | Xcode/CLT | C/ObjC compiler | Yes |

## Brew Tools

| Tool | Purpose | Installed |
|------|---------|-----------|
| gh | GitHub CLI | Yes |
| semgrep | Static analysis (disabled — needs login) | Yes |
| llvm | Homebrew LLVM (provides libFuzzer runtime) | Yes |
| pyimg4 | IM4P firmware extraction (pip3) | Yes |

## Custom Tools (71 — built during campaign)

See `tools/custom/` for full inventory. Key tools:

| Tool | Location | Purpose |
|------|----------|---------|
| uc-scanner | tools/custom/uc-scanner/ | IOKit UserClient scanner with blocklist |
| iokit_fuzz | tools/custom/iokit-fuzz/ | Structure-aware IOKit fuzzer (libFuzzer + manual) |
| necp-exploit | tools/custom/necp-exploit/ | NECP kernel info leak + resource exhaustion |
| amfi-probe | tools/custom/amfi-probe/ | AMFI selector isolation (single-selector test) |
| amfi-flush-race | tools/custom/amfi-flush-race/ | AMFI validation cache race tester |
| necp-leak-test | tools/custom/necp-leak-test/ | NECP memory lifecycle verification |
| siri_xpc_crash | tools/custom/verify/ | Siri XPC crash PoC (3 services) |
| ai_exfil_chain | tools/custom/verify/ | Apple Intelligence preference injection chain |
| ai_pref_injection_e2e | tools/custom/verify/ | End-to-end preference injection demo |
| dcp_windowserver_dos | tools/custom/verify/ | DCP notification port starvation PoC |
