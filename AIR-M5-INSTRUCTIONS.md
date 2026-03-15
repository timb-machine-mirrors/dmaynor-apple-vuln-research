# MacBook Air M5 — Research Loop Instructions

## Status

> **2026-03-15 UPDATE:** The original M5 Air was **bricked by a TXM kernel panic**
> (AMFI selector 16 probe triggered SPTM GL0 fault, unrecoverable). It has been
> returned to Apple. A **replacement Air has been acquired but is not yet set up**.
> The instructions below are preserved for when the replacement is configured.

Phase 4.2 (enumeration) was **COMPLETE** on the original unit before it was bricked.
The replacement Air will need fresh setup before resuming research.

## Starting the Research Loop

```bash
# 1. Pull latest (Neo may have pushed updates)
cd ~/apple-vuln-research
git pull

# 2. Start the loop in tmux
tmux new-session -d -s research './scripts/research-loop-air.sh'

# 3. Watch it run
tmux attach -t research

# 4. Detach without stopping: Ctrl+B, then D
```

## Monitoring

```bash
# Check heartbeat
cat ~/apple-vuln-research/.research-heartbeat-air

# Check logs
tail -20 ~/apple-vuln-research/logs/summary.log

# Check remaining tasks
grep -c '^\- \[ \]' ~/apple-vuln-research/RESEARCH_STATE_AIR.md
```

## Stopping

```bash
tmux kill-session -t research
```

## How It Works

The Air loop:
1. Pulls from git (picks up Neo's latest commits)
2. Reads `RESEARCH_STATE_AIR.md` for the next uncompleted task
3. Runs Claude Code with `RESEARCH_PROMPT_AIR.md` as the prompt
4. Claude researches, writes findings to `findings-air-m5/`, commits
5. Loop pushes to git (Neo picks up Air's commits on next pull)
6. Cooldown, then repeat

### File Separation (No Conflicts)

| Machine | Findings | Artifacts | Tools |
|---------|----------|-----------|-------|
| Neo | `findings/` | `artifacts/bt-*`, `artifacts/iokit-*` | `tools/custom/` |
| Air | `findings-air-m5/` | `artifacts/air-m5/` | `tools/custom/air-m5-*` |

Shared files (`RESEARCH_PLAN.md`, `PROGRESS.md`) are read by both but only
written by their respective loops. Conflicts are rare but handled by the
pull-rebase step.

## What the Air Researches

See `RESEARCH_STATE_AIR.md` for the full task list:

1. **Phase 8.3:** Apple Centauri deep dive (BT N1, WiFi 7, Control)
2. **Phase 8.4:** Thunderbolt 4 DMA attack surface
3. **Phase 8.5:** MTE4 analysis (store-only mode gaps)
4. **Phase 8.6:** ANE comparison (M5 vs Neo access model)
5. **Phase 6.4:** Apple Intelligence tool execution PoC (shared target)

## Safety Warnings for Replacement Air Setup

**CRITICAL: Apply these blocklists BEFORE running any autonomous research loop.**

### TXM Panic Blocklist (IOKit)

The following IOServiceOpen calls caused unrecoverable TXM panics on the original Air.
These MUST be in RESEARCH_PROMPT_AIR.md before the loop starts:

```
IOKIT_BLOCKLIST = [
    "AppleSunriseBluetooth",    # Kernel panic (IOUserServer.cpp:4295)
    "AppleBluetoothModule",     # Same driver, different matching name
    "AppleMobileFileIntegrity", # TXM kernel panic (code 0x1A) — BRICKED original Air
    "*Sunrise*",                # All MediaTek Sunrise variants
    "*HCI_IPC*",                # BT HCI transport channels
]
```

### Sysctl Write Blocklist

The original Air entered a boot loop after the loop wrote to `vm.panic_ws_crash`.
These MUST be blocked:

```
SYSCTL_WRITE_BLOCKLIST = [
    "vm.panic_ws_crash",            # Enables kernel panic on working set pressure
    "kern.panic_on_*",              # Any panic trigger
    "security.mac.sandbox.*",       # Global sandbox flags
    "debug.toggle_address_reuse",   # Disables ASLR
]
```

### Setup Checklist for Replacement

1. Complete initial macOS setup, enable FileVault
2. Install Xcode, Homebrew, research toolchain
3. Clone apple-vuln-research repo
4. Copy blocklists into RESEARCH_PROMPT_AIR.md BEFORE starting any loop
5. Verify `csrutil status` shows SIP enabled
6. Run enumeration baseline (Phases 1-3) before deep dives

## Key Finding from Enumeration (Original Air)

**The Neo BT bugs do NOT affect the Air.** The M5 uses Apple Centauri N1 (CentauriBeta.dext),
not MediaTek Sunrise. CentauriBeta has NO `allow-any-userclient-access`, NO `test-driver`,
and IS app-sandboxed. But it's Apple's first in-house BT driver — zero prior research.
