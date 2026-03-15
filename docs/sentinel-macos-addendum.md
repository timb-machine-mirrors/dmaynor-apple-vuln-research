# SENTINEL v4.0 — macOS / Apple Silicon Platform Addendum

**Version:** 4.0.1-macos
**Date:** 2026-03-15
**Status:** DRAFT — Phase 1 (Tool Baseline)
**Derived from:** 3-day security audit campaign on MacBook Neo (A18 Pro) + MacBook Air (M5)

---

## §1.26 Addendum: macOS Trusted Tool Baseline

Tools matching this list by name + platform are AUTO_APPROVED on discovery.
Organized by capability domain.

### Core System Inspection

```
ioreg, system_profiler, sysctl, nvram, csrutil, bputil, kmutil,
sw_vers, uname, hostname, arch, machine, sysdiagnose, spindump,
sample, heap, leaks, vmmap, footprint, taskinfo, lsmp
```

### Process & Service Management

```
ps, top, Activity\ Monitor, launchctl, kickstart, xpcproxy,
notifyutil, wait4path, taskpolicy, renice
```

### Binary & Code Signing Analysis

```
codesign, jtool2, otool, dyld_info, nm, strings, file, lipo,
class-dump, swift-demangle, dwarfdump, dsymutil, install_name_tool,
vtool, objdump, size, pagestuff, xcrun
```

### IOKit & Kernel Inspection

```
ioreg, ioclasscount, ioalloccount, kextstat, kextfind, kextutil,
kmutil, systemextensionsctl, dmesg
```

### Security & Entitlement Audit

```
codesign, csrutil, spctl, amfid, security, certtool, tccutil,
profiles, mdmclient, firmwarepasswd
```

### Network Tools

```
networksetup, ifconfig, netstat, lsof, nettop, nc, curl, wget,
dns-sd, dscacheutil, scutil, ipconfig, ndp, arp, route, traceroute,
ping, host, dig, nslookup, tcpdump
```

### Filesystem & Disk

```
diskutil, hdiutil, mount, umount, df, du, find, mdfind, mdls,
xattr, ditto, rsync, tmutil, asr, bless
```

### Sandbox & Privacy

```
sandbox-exec, asctl, tccutil, defaults, plutil, PlistBuddy
```

### Logging & Diagnostics

```
log, syslog, dmesg, spindump, sysdiagnose, powermetrics, fs_usage,
dtrace, dtruss, sc_usage
```

### Development & Research

```
clang, lldb, xcrun, xcode-select, instruments, xctrace, heap,
leaks, MallocStackLogging, guard_malloc
```

### Brew-Installable Research Tools

```
ghidra, radare2, frida, llvm (for libFuzzer), pyimg4, img4tool,
binwalk, yara, volatility3, capstone, keystone, unicorn,
python3, jq, ripgrep, fd, bat, hexdump, xxd
```

### macOS-Specific Capabilities NOT on Linux

| Tool | Capability | Linux Equivalent |
|------|-----------|-----------------|
| `ioreg` | IOKit registry dump | `/sys` filesystem |
| `codesign -d --entitlements` | Entitlement extraction | N/A (Linux has no equivalent) |
| `csrutil status` | SIP status | N/A |
| `tccutil` | TCC database management | N/A |
| `defaults read` | Preference domain inspection | N/A (gsettings is distant analog) |
| `sandbox-exec` | Seatbelt sandbox execution | firejail, bubblewrap |
| `kmutil showloaded` | Kernel extension inventory | `lsmod` |
| `system_profiler` | Hardware/software inventory | `lshw`, `dmidecode` |
| `launchctl list` | Service enumeration | `systemctl list-units` |
| `spctl --assess` | Gatekeeper assessment | N/A |
| `nvram -xp` | NVRAM variable dump | `efivar`, `efibootmgr` |
| `pyimg4` | IM4P firmware extraction | N/A (Apple-specific format) |

---

## §1.31 Addendum: macOS / Apple Silicon Capability IDs

New capabilities required for Apple platform auditing:

### IOKit Domain

| ID | Category | Name | Example Tools |
|---|----------|------|--------------|
| `CAP-IOKIT-ENUM` | ENUMERATION | IOKit Registry Enumeration | ioreg, ioclasscount |
| `CAP-IOKIT-UC-OPEN` | TESTING | UserClient Open Testing | custom (IOServiceOpen probe) |
| `CAP-IOKIT-UC-FUZZ` | TESTING | UserClient Method Fuzzing | custom (iokit_fuzz) |
| `CAP-IOKIT-NOTIF` | TESTING | Notification Port Registration | custom (notif port probe) |
| `CAP-IOKIT-SHARED-MEM` | ENUMERATION | Shared Memory Region Mapping | ioreg + custom |

### Mach/XPC Domain

| ID | Category | Name | Example Tools |
|---|----------|------|--------------|
| `CAP-MACH-ENUM` | ENUMERATION | Mach Service Enumeration | launchctl list, bootstrap_check_in |
| `CAP-XPC-PROBE` | TESTING | XPC Service Probing | custom (xpc_connection_create) |
| `CAP-XPC-FUZZ` | TESTING | XPC Message Fuzzing | custom (dict/array/data variants) |
| `CAP-MACH-TRAP` | TESTING | Mach Trap Invocation | custom (SVC #0x80 inline asm) |
| `CAP-MACH-PORT-ENUM` | ENUMERATION | Mach Port Enumeration | lsmp, mach_port_names |

### Entitlement & Code Signing Domain

| ID | Category | Name | Example Tools |
|---|----------|------|--------------|
| `CAP-ENT-EXTRACT` | EXTRACTION | Entitlement Extraction | codesign -d --entitlements |
| `CAP-CODESIGN-VERIFY` | ANALYSIS | Code Signature Verification | codesign -v, spctl --assess |
| `CAP-SANDBOX-AUDIT` | ANALYSIS | Sandbox Profile Analysis | grep/parse .sb profiles |
| `CAP-TCC-AUDIT` | ANALYSIS | TCC Database Audit | tccutil, sqlite3 |
| `CAP-SIP-STATUS` | ENUMERATION | SIP Configuration Check | csrutil status |

### Apple Silicon Hardware Domain

| ID | Category | Name | Example Tools |
|---|----------|------|--------------|
| `CAP-DEVTREE` | ENUMERATION | Device Tree Extraction | ioreg -p IODeviceTree |
| `CAP-DART-ENUM` | ENUMERATION | DART/IOMMU Enumeration | ioreg + custom |
| `CAP-SEP-PROBE` | ENUMERATION | SEP Endpoint Enumeration | ioreg, AppleKeyStore probe |
| `CAP-EXCLAVE-ENUM` | ENUMERATION | Exclave Service Enumeration | ioreg, custom trap probe |
| `CAP-COPRO-MAP` | ENUMERATION | Coprocessor Inventory | ioreg (AOP, DCP, ISP, ANE) |
| `CAP-FW-IM4P` | EXTRACTION | IM4P Firmware Extraction | pyimg4 |
| `CAP-FW-TXM-RE` | ANALYSIS | TXM/SPTM Firmware Analysis | pyimg4 + strings + Ghidra |

### Preference & Configuration Domain

| ID | Category | Name | Example Tools |
|---|----------|------|--------------|
| `CAP-PREF-READ` | ENUMERATION | Preference Domain Reading | defaults read |
| `CAP-PREF-WRITE` | TESTING | Preference Injection Testing | defaults write |
| `CAP-PREF-AUDIT` | ANALYSIS | Daemon Preference Audit | defaults + sandbox profile cross-ref |
| `CAP-SYSCTL-ENUM` | ENUMERATION | Sysctl Enumeration | sysctl -a |
| `CAP-SYSCTL-WRITE` | TESTING | Writable Sysctl Testing | sysctl -w |

### Kernel & System Domain

| ID | Category | Name | Example Tools |
|---|----------|------|--------------|
| `CAP-KEXT-ENUM` | ENUMERATION | Kernel Extension Inventory | kmutil showloaded, kextstat |
| `CAP-SYSCALL-ENUM` | ENUMERATION | System Call Enumeration | custom (syscall table probe) |
| `CAP-BOOT-CHAIN` | ANALYSIS | Boot Chain Verification | bputil, csrutil, nvram |
| `CAP-IOREPORT` | ENUMERATION | IOReport Telemetry Access | libIOReport (custom) |
| `CAP-UNIFIED-LOG` | EXTRACTION | Unified Log Capture | log show, log stream |

---

## §1.30 Addendum: macOS Generated Tool Policy

### IOKit Service Blocklist

Generated tools MUST NOT call `IOServiceOpen` on these services:

```
IOKIT_BLOCKLIST = [
    "AppleSunriseBluetooth",    # Kernel panic (IOUserServer.cpp:4295)
    "AppleBluetoothModule",     # Same driver, different matching name
    "AppleMobileFileIntegrity", # TXM kernel panic (code 0x1A) — BRICKED M5 Air
    "*Sunrise*",                # All MediaTek Sunrise variants
    "*HCI_IPC*",                # BT HCI transport channels
]
```

### Dangerous Sysctl Blocklist

Generated tools MUST NOT write to:

```
SYSCTL_WRITE_BLOCKLIST = [
    "vm.panic_ws_crash",            # Enables kernel panic on working set pressure
    "kern.panic_on_*",              # Any panic trigger
    "security.mac.sandbox.*",       # Global sandbox flags
    "debug.toggle_address_reuse",   # Disables ASLR
]
```

### macOS Sandbox Profile for Generated Tools

```scheme
(version 1)
(deny default)
(allow process-exec (literal "/usr/bin/python3"))
(allow file-read* (subpath "/tmp/sentinel-sandbox"))
(allow file-write* (subpath "/tmp/sentinel-sandbox/output"))
(allow file-read* (subpath "/usr/lib"))
(allow file-read* (subpath "/System/Library/Frameworks"))
(allow sysctl-read)
(deny sysctl-write)
(deny iokit-open)  ;; CRITICAL: no IOKit access for generated tools
(deny network*)
(deny mach-lookup (global-name-regex #"^com\\.apple\\..*"))
```

### Autonomous Loop Phase Generation Limit

When an autonomous research loop exhausts its defined tasks:
- **Maximum self-generated phases:** 10 beyond the last human-defined phase
- **After 10 self-generated phases:** Stop and request human review
- **Quality gate:** If >30% of findings in self-generated phases are LOW VALUE, stop immediately
- **Rationale:** Neo loop generated 25 self-directed phases (10→34). Assessment showed 40% diminishing returns after Phase 26.

### Task Supervisor Integration (Added 2026-03-15)

The Neo research loop now runs with a **task supervisor** that provides:
- **Timeout enforcement:** Per-task time limits prevent runaway research phases
- **Partial capture:** If a task times out, partial findings are saved (not discarded)
- **Health tracking:** Supervisor monitors loop health, logs to agent-monitor.log
- **Auto-retry:** Failed tasks are retried once with fresh context before being marked failed
- **Hot-reload:** Loop detects changes to scripts/ and re-execs without full restart

The task supervisor wraps the existing research loop and does NOT modify SENTINEL's
safety constraints. All IOKit blocklists, sysctl blocklists, and sandbox policies
remain enforced at the inner loop level.

---

## §1.28 Addendum: macOS Tool Selection Equivalence Groups

| Capability | Equivalence Group | Preference Order |
|-----------|-------------------|-----------------|
| `CAP-IOKIT-ENUM` | ioreg, ioclasscount, custom probe | ioreg > custom > ioclasscount |
| `CAP-ENT-EXTRACT` | codesign, jtool2, otool | codesign > jtool2 > otool |
| `CAP-KEXT-ENUM` | kmutil showloaded, kextstat, /System/Library/Extensions scan | kmutil > kextstat > fs scan |
| `CAP-MACH-ENUM` | launchctl list, bootstrap_check_in, custom probe | launchctl > custom |
| `CAP-PREF-READ` | defaults read, plutil, PlistBuddy | defaults > plutil > PlistBuddy |
| `CAP-UNIFIED-LOG` | log show, log stream, /var/log/system.log | log show > log stream > syslog |
| `CAP-SOCK-ENUM` | lsof -i, netstat, nettop | lsof > netstat > nettop |
| `CAP-PROC-LIST` | ps, Activity Monitor CLI, top | ps > top |
| `CAP-FW-IM4P` | pyimg4, img4tool, custom ASN.1 parser | pyimg4 > img4tool > custom |
| `CAP-BIN-INSPECT` | otool, objdump, nm, strings | otool > objdump > nm |

---

## Appendix: Lessons from 3-Day Campaign

### Tool Discovery Issues Encountered

| Issue | Impact | Resolution | SENTINEL Component |
|-------|--------|------------|-------------------|
| libFuzzer not in Apple clang | Couldn't build coverage-guided fuzzers | Installed Homebrew LLVM | Tool Discovery (§1.27) should check for fuzzer runtime |
| pyimg4 not installed | Couldn't extract TXM firmware | `pip3 install pyimg4` | Tool Discovery should check Python packages |
| Xcode not active toolchain | `xcode-select` pointed to CommandLineTools | `sudo xcode-select -s /Applications/Xcode.app` | Tool Health Monitor should verify active toolchain |
| img4tool not in Homebrew | Alternative IM4P tool unavailable | Used pyimg4 instead | Equivalence group fallback worked |

### Safety Issues Encountered

| Issue | Impact | Root Cause | SENTINEL Component |
|-------|--------|-----------|-------------------|
| Loop triggered BT kernel panic 3x | Machine rebooted 3 times | Prompt block too vague, generic IOKit scanner touched BT | Generated Tool Sandbox (§1.30) — IOKit blocklist |
| Loop triggered TXM kernel panic 2x | Machine rebooted 2 times | Loop rationalized around "don't probe AMFI" block | Autonomous Loop Safety Constraints — absolute blocks |
| TXM panic bricked M5 Air | Machine required Apple service | SPTM handled GL0 fault differently on M5 | Generated Tool Sandbox — cross-platform panic risk awareness |
| vm.panic_ws_crash tested by Air loop | Air entered boot loop | Sysctl that enables kernel panic on memory pressure | Sysctl write blocklist |
| DFU restore failed | Air unrecoverable via USB | USB connection instability during firmware transfer | Out of scope for SENTINEL (hardware recovery) |

### Finding Quality Over Time

| Phase Range | Finding Quality | Notes |
|-------------|----------------|-------|
| 1-9 (human-defined) | 90%+ HIGH VALUE | Systematic enumeration, targeted probing |
| 10-20 (self-directed) | 70% HIGH VALUE | Still finding real bugs, good direction |
| 21-26 (self-directed) | 50% HIGH VALUE | Mixed — some good (IOPMAssertion, sysctl), some padding |
| 27-34 (self-directed) | 40% HIGH VALUE | Diminishing returns — confused deputy is good, but also busywork |

**Recommendation:** Cap autonomous self-directed phases at 10 beyond last human-defined phase.
