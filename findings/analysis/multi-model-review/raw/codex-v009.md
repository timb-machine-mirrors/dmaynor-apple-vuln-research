OpenAI Codex v0.114.0 (research preview)
--------
workdir: /Users/dmaynor/code/apple-vuln-research
model: gpt-5.4
provider: openai
approval: never
sandbox: read-only
reasoning effort: none
reasoning summaries: none
session id: 019cf2a4-9f4b-7710-9a5b-fb4595cb2699
--------
user
You are reviewing an Apple Silicon vulnerability finding for a security research campaign. For this finding, answer:
1. Is the severity rating correct? If not, what should it be and why?
2. Is the PoC sufficient for a vendor (Apple) report? What's missing?
3. What is missing from the analysis?
4. Would you report this to Apple? Why or why not?
Be specific and actionable. Keep response under 500 words.

FINDING:
# IOSurface Jetsam Bypass DoS — Security Daemon Kill via Memory Pressure

**Date:** 2026-03-13
**Target:** macOS 26 Tahoe (25D2140) on MacBook Neo (A18 Pro / t8140, 8GB)
**Phase:** 7.4 — Second-Order Attack Surface Probing
**Severity:** MEDIUM-HIGH — unprivileged DoS kills security-critical daemons

---

## Executive Summary

IOSurface-backed memory allocations filled with incompressible random data can kill security-critical daemons via Jetsam memory idle exit. Two security daemons were killed across tests:

1. **cryptexd** (trust cache/cryptex management) — killed at 4GB allocation, did NOT auto-restart
2. **secinitd** (sandbox/security initialization for new processes) — killed during 30-second sustained pressure, DID auto-restart with new PID

Five security daemons are vulnerable because they all have `jetsam_priority = 40` and `supports pressured exit`:
- **trustd** (certificate trust), **secinitd** (sandbox init), **sandboxd** (sandbox compilation), **cryptexd** (trust caches), **seld** (secure element)

---

## Attack Mechanism

### Why IOSurface Bypasses Normal Jetsam

1. **Virtual allocation is free** — IOSurface creates virtual mappings without physical backing. The kernel allocates enormous VM space without triggering pressure signals.

2. **Deferred physical allocation** — Pages are only faulted when `IOSurfaceLock()` + memory access occurs. This allows an attacker to create many surfaces first, then fault them simultaneously.

3. **Incompressible data defeats compressor** — The macOS memory compressor (WKdm) achieves significant compression on typical data. By filling IOSurfaces with `arc4random_buf()` (cryptographically random), the compressor cannot reduce footprint, forcing actual physical page consumption.

4. **IOSurface memory not tracked by process footprint** — IOSurface pages are tracked in a separate kernel accounting bucket. Jetsam's process-based monitoring may undercount the true physical pressure caused by IOSurface allocations.

### Attack Flow

```
Unprivileged app
  ↓ IOSurfaceCreate() × N (virtual only, no pressure)
  ↓ IOSurfaceLock() + arc4random_buf() (physical fault, incompressible)
  ↓ System memory drops to ~19MB free
  ↓ Compressor saturates at 4-5GB
  ↓ Jetsam issues MEMORY_IDLE_EXIT to low-priority daemons
  ↓ Security daemons die (priority 40 + "supports pressured exit")
  ↓ Services unavailable until on-demand trigger or manual restart
```

---

## Test Results

### Test 1: Compressible Data — No Impact
- 4GB gradual + 6GB burst of single-byte-per-page writes
- System compressed effectively (998MB → 1291MB → 3426MB)
- No daemon deaths
- **Conclusion:** Compressor easily handles patterns of mostly-zero pages

### Test 2: Incompressible Data — cryptexd Killed
- 6GB of arc4random data, 4.37 seconds
- **cryptexd killed at 4096MB mark** via `JETSAM_REASON_MEMORY_IDLE_EXIT`
- cryptexd did NOT auto-restart (on-demand only, no KeepAlive)
- System survived at 19MB free with 4187MB compressed

### Test 3: 7GB Incompressible — No Deaths
- System had more baseline free memory (4192MB vs 1547MB)
- 5.04 seconds, down to 19MB free
- No daemon deaths
- **Conclusion:** Initial memory state affects vulnerability window

### Test 4: Sustained 6.5GB for 30 Seconds — Two Daemons Killed
- **secinitd killed** during hold period via `JETSAM_REASON_MEMORY_IDLE_EXIT`
- secinitd restarted with new PID 606 (on-demand trigger fired)
- **cryptexd killed** (still had JETSAM exit reason from Test 2, restarted for this test)
- Both recovered but with a gap in service availability

---

## Vulnerable Security Daemons

All 5 share: `jetsam_priority = 40`, `supports pressured exit`, on-demand activation (no KeepAlive)

| Daemon | Role | Jetsam Limit | Impact if Killed |
|--------|------|-------------|------------------|
| **cryptexd** | Trust cache management, cryptex mount | unlimited | New code signing trust caches can't be loaded; cryptex images can't be mounted |
| **secinitd** | Sandbox/security context for new processes | 70MB soft | New processes may launch without sandbox initialization during restart window |
| **trustd** | Certificate trust evaluation | 50MB soft | TLS cert validation fails; apps can't verify certificate chains |
| **sandboxd** | Sandbox profile compilation | 150MB soft | New sandbox profiles can't be compiled |
| **seld** | Secure Element operations | unlimited | Apple Pay, Secure Enclave operations may fail |

---

## Security Implications

### 1. secinitd Kill — Sandbox Bypass Window

secinitd initializes security contexts (sandbox profiles, entitlements) for new processes. When killed:
- There is a window between death and on-demand restart where new processes could launch without security initialization
- The daemon applies sandbox profiles via `sandbox_init()` — its absence means `/System/Library/Sandbox/Profiles/%s.sb` profiles may not be applied
- If an attacker times a new process launch during the restart window, the process may run unsandboxed

### 2. cryptexd Kill — Trust Cache Gap

cryptexd manages trust caches (the kernel's list of trusted code hashes). When killed:
- `_amfi_load_trust_cache` / `_amfi_unload_trust_cache` operations fail
- New cryptex installations/mounts blocked
- Existing trust caches remain in kernel memory (no immediate impact on running code)
- Software updates that require cryptex operations would fail

### 3. trustd Kill — Certificate Validation Failure

trustd evaluates certificate chains. When killed:
- TLS connections may fail to validate server certificates
- Code signing verification that requires trust evaluation blocked
- Could cause apps to accept/reject connections incorrectly depending on fallback behavior

### 4. Persistent Pressure Strategy

An attacker could maintain IOSurface pressure indefinitely:
- The allocating process itself won't be killed (it appears to have low physical footprint since IOSurface pages aren't attributed to it)
- Security daemons restart on-demand but enter idle state again under continued pressure
- Cycle: daemon restarts → idle timeout → Jetsam kills again → repeat

---

## Jetsam Priority Analysis

Daemons at priority 40 (lowest observed for system daemons) with `supports pressured exit` are first to be killed. Higher-priority daemons survived all tests:

| Priority | Daemons | Killed? |
|----------|---------|---------|
| 40 | trustd, secinitd, sandboxd, cryptexd, seld | **YES** (2 confirmed) |
| (higher) | amfid, securityd, tccd, keybagd, endpointsecurityd | No |
| (unlimited) | WindowServer, loginwindow | No |

---

## Limitations

1. **Not tested:** trustd, sandboxd, seld were not killed in our tests but share the same Jetsam characteristics
2. **Restart timing:** The exact window between secinitd death and restart was not measured
3. **Sandbox bypass confirmation:** Did not confirm whether a process launched during secinitd downtime actually runs without sandbox
4. **Process attribution:** Did not confirm whether IOSurface pages are fully unattributed to our process

---

## Tools Developed

| Tool | Location | Purpose |
|------|----------|---------|
| `iosurface_jetsam` | `tools/custom/iosurface-jetsam/` | Gradual/burst allocation with daemon monitoring |
| `iosurface_jetsam_v2` | `tools/custom/iosurface-jetsam/` | Incompressible (random) data allocation |

---

## Recommendations for Further Research

1. **Measure secinitd restart window** — time from Jetsam kill to on-demand restart, attempt process launch during gap
2. **Test sandbox-less process launch** — launch sandboxed app during secinitd downtime, verify if sandbox is applied
3. **Test trustd kill + TLS** — kill trustd, attempt TLS connections, observe fallback behavior
4. **IOSurface page attribution** — use `vmmap` and `footprint` to confirm IOSurface pages aren't counted against allocating process
5. **Persistent pressure loop** — maintain pressure for minutes, count how many times security daemons cycle
mcp startup: no servers
codex
1. **Severity is overstated.** Based on the evidence shown, this is **Low to Medium DoS**, not Medium-High. You have demonstrated memory-pressure-induced termination of low-priority daemons, but not a security boundary bypass or durable security degradation. The strongest claims, especially “sandbox bypass window” and “trust gap,” are still hypothetical. Apple will likely classify this as reliability/resource-exhaustion unless you prove:
- attacker-controlled impact beyond generic local DoS,
- a reproducible security policy failure during daemon downtime,
- persistence or repeated kill without the attacker being the obvious memory hog.

2. **The PoC is not yet sufficient for an Apple report.** What is missing:
- A minimal, deterministic reproducer with exact parameters: surface count, dimensions, pixel format, allocation rate, baseline free memory, and success rate across reboots.
- Unified logs / crash or termination evidence showing the kill reason, exact timestamp, and daemon PID transitions.
- A clear “attacker action -> daemon death -> user/security impact” timeline.
- Proof that the allocating process survives because IOSurface accounting evades normal per-process enforcement, not just because the system chose to kill pressured-exit daemons first.
- For each claimed impact, one concrete validation test. Right now only daemon death is proven.

3. **Missing analysis:**
- **Exploitability boundary:** Is this meaningfully different from any unprivileged memory exhaustion DoS?
- **Privilege model:** Does the attacker need app sandbox exceptions, special entitlements, or unusual APIs?
- **Reliability:** How reproducible is the kill across runs, memory states, and hardware variants?
- **Impact validation:** No proof that secinitd absence permits unsandboxed launch, that trustd failure causes unsafe accept/reject behavior, or that cryptexd downtime blocks security-relevant operations in practice.
- **Attribution/accounting:** The key claim that IOSurface memory is under-attributed is unproven and central to novelty.
- **Recovery characteristics:** How long is the outage, what triggers restart, and can the condition be sustained indefinitely?

4. **I would not report this to Apple yet in its current form.** I would first tighten it into one of two reportable cases:
- **Case A: resource-accounting bypass**: prove IOSurface-backed memory is misaccounted such that an unprivileged process can systematically force pressured-exit kills while avoiding its own termination.
- **Case B: security-impacting daemon outage**: prove a concrete security failure, such as a process launching without its expected sandbox or a trust decision failing in a security-relevant way.

If you cannot prove either, this is likely to be treated as a generic local memory-pressure DoS and may not meet the bar for a strong security report.
tokens used
3,486
1. **Severity is overstated.** Based on the evidence shown, this is **Low to Medium DoS**, not Medium-High. You have demonstrated memory-pressure-induced termination of low-priority daemons, but not a security boundary bypass or durable security degradation. The strongest claims, especially “sandbox bypass window” and “trust gap,” are still hypothetical. Apple will likely classify this as reliability/resource-exhaustion unless you prove:
- attacker-controlled impact beyond generic local DoS,
- a reproducible security policy failure during daemon downtime,
- persistence or repeated kill without the attacker being the obvious memory hog.

2. **The PoC is not yet sufficient for an Apple report.** What is missing:
- A minimal, deterministic reproducer with exact parameters: surface count, dimensions, pixel format, allocation rate, baseline free memory, and success rate across reboots.
- Unified logs / crash or termination evidence showing the kill reason, exact timestamp, and daemon PID transitions.
- A clear “attacker action -> daemon death -> user/security impact” timeline.
- Proof that the allocating process survives because IOSurface accounting evades normal per-process enforcement, not just because the system chose to kill pressured-exit daemons first.
- For each claimed impact, one concrete validation test. Right now only daemon death is proven.

3. **Missing analysis:**
- **Exploitability boundary:** Is this meaningfully different from any unprivileged memory exhaustion DoS?
- **Privilege model:** Does the attacker need app sandbox exceptions, special entitlements, or unusual APIs?
- **Reliability:** How reproducible is the kill across runs, memory states, and hardware variants?
- **Impact validation:** No proof that secinitd absence permits unsandboxed launch, that trustd failure causes unsafe accept/reject behavior, or that cryptexd downtime blocks security-relevant operations in practice.
- **Attribution/accounting:** The key claim that IOSurface memory is under-attributed is unproven and central to novelty.
- **Recovery characteristics:** How long is the outage, what triggers restart, and can the condition be sustained indefinitely?

4. **I would not report this to Apple yet in its current form.** I would first tighten it into one of two reportable cases:
- **Case A: resource-accounting bypass**: prove IOSurface-backed memory is misaccounted such that an unprivileged process can systematically force pressured-exit kills while avoiding its own termination.
- **Case B: security-impacting daemon outage**: prove a concrete security failure, such as a process launching without its expected sandbox or a trust decision failing in a security-relevant way.

If you cannot prove either, this is likely to be treated as a generic local memory-pressure DoS and may not meet the bar for a strong security report.
