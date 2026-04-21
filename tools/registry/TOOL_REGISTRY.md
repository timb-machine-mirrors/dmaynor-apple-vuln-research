# Tool Registry

Tools used or built during this research. Custom tools are in `tools/custom/<name>/`.

## AI Agent CLIs

| Tool | Version | Path | Headless Mode | Stdin | Purpose |
|------|---------|------|---------------|-------|---------|
| claude | 2.1.x | `claude` | `claude --print` | Yes (pipe) | Primary research agent. Use `--dangerously-skip-permissions` for autonomous loop. |
| codex | 0.114.0 | `/opt/homebrew/bin/codex` | `codex exec "prompt"` | No (pass in prompt arg) | Second opinion, parallel analysis, code review. |
| gemini | 0.33.1 | `/opt/homebrew/bin/gemini` | `echo input \| gemini --prompt "question"` | Yes (pipe + --prompt) | Second opinion, parallel analysis, verification. |
| copilot | 1.0.5 | `/opt/homebrew/bin/copilot` | `copilot -p "prompt" --yolo` | Yes (pipe + -p) | GitHub Copilot CLI. Multi-model (gpt-5.4, claude-sonnet-4, gemini-3-pro). Use `--yolo` for unattended. |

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

**Copilot (headless analysis):**
```bash
# Non-interactive with auto-approve all tool use
copilot -p "Analyze this finding and rate severity" --yolo

# Pipe content via stdin
cat findings/os/some-finding.md | copilot -p "Rate severity" --yolo

# Use specific model
copilot -p "Analyze" --model claude-sonnet-4 --yolo
copilot -p "Analyze" --model gpt-5.4 --yolo
copilot -p "Analyze" --model gemini-3-pro-preview --yolo
```

**Multi-model consensus (parallel — all 4 agents):**
```bash
FINDING=$(cat findings/os/networksetup-confused-deputy.md)
QUESTION="Rate severity (CRITICAL/HIGH/MEDIUM/LOW). Report to Apple? 3 sentences."

# Run all four in parallel
codex exec "Analyze: $FINDING $QUESTION" > /tmp/codex-opinion.txt 2>&1 &
echo "$FINDING" | gemini --prompt "$QUESTION" > /tmp/gemini-opinion.txt 2>&1 &
echo "$FINDING" | claude --print -p "$QUESTION" > /tmp/claude-opinion.txt 2>&1 &
echo "$FINDING" | copilot -p "$QUESTION" --yolo > /tmp/copilot-opinion.txt 2>&1 &
wait

echo "=== CODEX ===" && cat /tmp/codex-opinion.txt
echo "=== GEMINI ===" && cat /tmp/gemini-opinion.txt
echo "=== CLAUDE ===" && cat /tmp/claude-opinion.txt
echo "=== COPILOT ===" && cat /tmp/copilot-opinion.txt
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

## Custom Tools (74 — built during campaign)

### Peer-to-Peer / Network Daemons (Python)

| Tool | Location | Language | Purpose |
|------|----------|----------|---------|
| rapport-probe | tools/custom/rapport-probe/ | Python | CompanionLink TCP 49152 prober: greeting capture, frame-type enum via log-scrape, single-frame send (3-byte header [type u8][length u16 BE][payload]). See findings/os/rapport/ |

### IOKit & Kernel Probes (C)

| Tool | Location | Language | Purpose |
|------|----------|----------|---------|
| uc-scanner | tools/custom/uc-scanner/ | C | IOKit UserClient scanner with service blocklist |
| agx-probe | tools/custom/agx-probe/ | C | AGXDeviceUserClient probe for A18 Pro GPU |
| bt-probe | tools/custom/bt-probe/ | C | MediaTek MT7932 Bluetooth DEXT selector probe |
| centauri-probe | tools/custom/centauri-probe/ | C | AppleCentauriBeta Bluetooth DEXT IOKit probe |
| exclave-probe | tools/custom/exclave-probe/ | C | _exclaves_ctl_trap opcode systematic prober |
| mach-trap-probe | tools/custom/mach-trap-probe/ | C | mach_msg2_trap deep probe for A18 Pro |
| wifi-probe | tools/custom/wifi-probe/ | C | MediaTek MT7932 WiFi IOCTL probe |
| kperf-probe | tools/custom/kperf-probe/ | C | kpc/kperf thread_selfcounts + sysctl testing |
| skywalk-probe | tools/custom/skywalk-probe/ | C | Deep NECP analysis for A18 Pro (Neo) |
| necp-probe | tools/custom/necp-probe/ | C | NECP kernel heap grooming primitive characterization |
| necp-exploit | tools/custom/necp-exploit/ | C | NECP kernel info leak + resource exhaustion |
| necp-leak-test | tools/custom/necp-leak-test/ | C | NECP memory lifecycle verification |
| amfi-probe | tools/custom/amfi-probe/ | C | AMFI UserClient struct-aware probe (BLOCKED — panic risk) |
| amfi-flush-race | tools/custom/amfi-flush-race/ | C | AMFI validation cache race tester |
| aes-probe | tools/custom/aes-probe/ | C | IOAESAccelerator uninterruptible hang PoC (V-003) |
| keystore-neo-probe | tools/custom/keystore-neo-probe/ | C | AppleKeyStore selector gate bypass verification |

### IOKit & Kernel Probes (Air M5 variants)

| Tool | Location | Language | Purpose |
|------|----------|----------|---------|
| air-m5-agx-probe | tools/custom/air-m5-agx-probe/ | C | AGXDeviceUserClient probe (Air M5 baseline) |
| air-m5-apfs-probe | tools/custom/air-m5-apfs-probe/ | C | AppleAPFSContainer UserClient selector probe |
| air-m5-centauri-control-probe | tools/custom/air-m5-centauri-control-probe/ | C | CentauriControl WiFi UserClient probe |
| air-m5-centauri-wifi-probe | tools/custom/air-m5-centauri-wifi-probe/ | C | CentauriAlpha WiFi UserClient probe |
| air-m5-dcp-probe | tools/custom/air-m5-dcp-probe/ | C | DCP Display Coprocessor deep probe |
| air-m5-gpu-memory-probe | tools/custom/air-m5-gpu-memory-probe/ | C | Mach port namespace and bootstrap service probing |
| air-m5-syscall-probe | tools/custom/air-m5-syscall-probe/ | C | Syscall investigation probe |
| air-m5-sysctl-probe | tools/custom/air-m5-sysctl-probe/ | C | Security-relevant sysctl writability testing |
| air-m5-uc-test | tools/custom/air-m5-uc-test/ | C | Extended AppleKeyStore selector enumeration |
| air-m5-userclient-sweep | tools/custom/air-m5-userclient-sweep/ | C | Extended AppleKeyStore selector sweep |
| air-m5-resource-exhaustion | tools/custom/air-m5-resource-exhaustion/ | C | Sysctl writability and panic_ws_crash testing |
| air-m5-fuzzing | tools/custom/air-m5-fuzzing/ | C | DER decoder fuzzer for securityd ops 107-108 |
| air-m5-videotoolbox-probe | tools/custom/air-m5-videotoolbox-probe/ | ObjC | VideoToolbox-mediated AVE2 attack surface |
| air-m5-exclave-probe | tools/custom/air-m5-exclave-probe/ | C/ObjC | Exclave daemon XPC probe, corespeechd fuzzer, crash verifier |

### Framework & Daemon Probes (Objective-C)

| Tool | Location | Language | Purpose |
|------|----------|----------|---------|
| aks-probe | tools/custom/aks-probe/ | ObjC | AppleAuthCP MFi Crypto deep probe |
| ane-probe | tools/custom/ane-probe/ | ObjC | ANE DirectPath IOConnectTrap probe |
| authcp-probe | tools/custom/authcp-probe/ | ObjC | AppleAuthCP authentication crypto probe |
| cmio-probe | tools/custom/cmio-probe/ | ObjC | CF-XPC bridge encoding/decoding debug probe |
| configd-probe | tools/custom/configd-probe/ | ObjC | configd daemon deep probe and framework API |
| ioreport-probe | tools/custom/ioreport-probe/ | ObjC | IOReport framework attack surface enumeration |
| isp-probe | tools/custom/isp-probe/ | ObjC | ISP camera frame capture without TCC |
| xpc-probe | tools/custom/xpc-probe/ | ObjC | Unsandboxed daemon XPC service probing |
| camera-probe | tools/custom/camera-probe/ | ObjC | Virtual camera injection via CMIOExtensionProvider |
| da-probe | tools/custom/da-probe/ | ObjC | DiskArbitration eject/mount probing |
| fingerprint-probe | tools/custom/fingerprint-probe/ | ObjC | Combined device fingerprint from unprivileged sources |
| gpu-carveout-probe | tools/custom/gpu-carveout-probe/ | ObjC | GPU shared memory cross-process data leakage |
| iosurface-property-probe | tools/custom/iosurface-property-probe/ | ObjC | IOSurface property enumeration |
| iosurface-ws-probe | tools/custom/iosurface-ws-probe/ | ObjC | IOSurface WindowServer integration |
| jetsam-probe | tools/custom/jetsam-probe/ | ObjC | Memory jetsam pressure testing |
| jpeg-probe | tools/custom/jpeg-probe/ | ObjC | JPEG codec attack surface |
| keychain-probe | tools/custom/keychain-probe/ | ObjC | Keychain service access testing |
| lacontext-probe | tools/custom/lacontext-probe/ | ObjC | LocalAuthentication context testing |
| mediaremote-probe | tools/custom/mediaremote-probe/ | ObjC | MediaRemote XPC service probe |
| mtp-shmem-probe | tools/custom/mtp-shmem-probe/ | ObjC | MTP shared memory attack surface |
| pasteboard-probe | tools/custom/pasteboard-probe/ | ObjC | Clipboard access from unprivileged process |
| power-probe | tools/custom/power-probe/ | ObjC | IOPMLib power management surface |
| procinfo-probe | tools/custom/procinfo-probe/ | ObjC | Process information enumeration |
| remoted-probe | tools/custom/remoted-probe/ | ObjC | remoted service deep probe |
| sep-probe | tools/custom/sep-probe/ | ObjC | SEP (Secure Enclave) attack surface |
| settings-probe | tools/custom/settings-probe/ | ObjC | Settings daemon probe |
| spotlight-probe | tools/custom/spotlight-probe/ | ObjC | Spotlight search daemon probe |
| sysctl-probe | tools/custom/sysctl-probe/ | ObjC | Sysctl enumeration (Objective-C variant) |
| uarp-probe | tools/custom/uarp-probe/ | ObjC | UARP (User Application Restart Protocol) |
| wifi-advanced-probe | tools/custom/wifi-advanced-probe/ | ObjC | Advanced WiFi IOCTL testing |
| writeconfig-probe | tools/custom/writeconfig-probe/ | ObjC | Write configuration probe |
| avd-probe | tools/custom/avd-probe/ | ObjC | AVD video decoder fuzzing and attack surface |
| xpc-crash-probe | tools/custom/xpc-crash-probe/ | ObjC | Rapid XPC connections and crash amplification |

### Memory & Exploitation Primitives

| Tool | Location | Language | Purpose |
|------|----------|----------|---------|
| kernel-leak-probe | tools/custom/kernel-leak-probe/ | C | Kernel zone info leak analysis |
| mach-spray | tools/custom/mach-spray/ | C | Mach port spray memory primitive |
| voucher-probe | tools/custom/voucher-probe/ | C | Mach voucher exploitation primitive research |
| iosurface-jetsam | tools/custom/iosurface-jetsam/ | C | IOSurface jetsam bypass DoS research |

### Fuzzers

| Tool | Location | Language | Purpose |
|------|----------|----------|---------|
| iokit-fuzz | tools/custom/iokit-fuzz/ | C | Structure-aware IOKit fuzzer (libFuzzer + manual) |
| air-m5-fuzzing | tools/custom/air-m5-fuzzing/ | C | DER decoder fuzzer for securityd |

### Verification PoCs

| Tool | Location | Language | Purpose |
|------|----------|----------|---------|
| verify/ (siri_xpc_crash) | tools/custom/verify/ | C | Siri XPC crash PoC — 3 services (REPORTED) |
| verify/ (ai_exfil_chain) | tools/custom/verify/ | ObjC | Apple Intelligence preference injection chain |
| verify/ (ai_pref_injection_e2e) | tools/custom/verify/ | ObjC | End-to-end preference injection demo |
| verify/ (dcp_windowserver_dos) | tools/custom/verify/ | C | DCP notification port starvation PoC |
| chain7-validator | tools/custom/chain7-validator/ | ObjC | Chain 7 surveillance primitive combination validator (V&S.17) |

### Scripts

| Tool | Location | Language | Purpose |
|------|----------|----------|---------|
| dal-plugin-probe | tools/custom/dal-plugin-probe/ | Shell | DAL plugin enumeration |
| intelligence-probe | tools/custom/intelligence-probe/ | Shell | Apple Intelligence research automation |
| networksetup-probe | tools/custom/networksetup-probe/ | Shell | networksetup testing automation |

### Summary

- **Total:** 73 custom tools
- **C:** 32 (44%) — kernel-level probes, fuzzers, low-level syscall testing
- **Objective-C:** 37 (51%) — framework-level testing, daemon interaction, XPC
- **C/ObjC mixed:** 1 (1%) — multi-component probe
- **Shell:** 3 (4%) — script-based orchestration
- **Air M5 variants:** 14 tools for cross-platform comparison (incl. exclave-probe)
- **Blocklisted services:** AppleSunriseBluetooth, AMFI (panic risk)
