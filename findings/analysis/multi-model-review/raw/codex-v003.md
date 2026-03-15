OpenAI Codex v0.114.0 (research preview)
--------
workdir: /Users/dmaynor/code/apple-vuln-research
model: gpt-5.4
provider: openai
approval: never
sandbox: read-only
reasoning effort: none
reasoning summaries: none
session id: 019cf2a3-060e-7dc1-915e-e8b8900d4868
--------
user
You are reviewing an Apple Silicon vulnerability finding for a security research campaign. For this finding, answer:
1. Is the severity rating correct? If not, what should it be and why?
2. Is the PoC sufficient for a vendor (Apple) report? What's missing?
3. What is missing from the analysis?
4. Would you report this to Apple? Why or why not?
Be specific and actionable. Keep response under 500 words.

FINDING:
# IOAESAccelerator Kernel DoS — A18 Pro (Neo) Confirmation

## Summary

AppleS8000AESAccelerator selector 2, when called from an unprivileged process,
enters an **uninterruptible kernel state ('U')** that cannot be killed with SIGKILL.
The process becomes a permanent zombie until reboot.

**Originally discovered on Air M5 (T8142), now CONFIRMED on A18 Pro (T8140).**

## Vulnerability Details

| Field | Value |
|-------|-------|
| Service | AppleS8000AESAccelerator |
| UserClient | IOAESAcceleratorUserClient |
| Selector | 2 |
| Trigger | `IOConnectCallScalarMethod(conn, 2, NULL, 0, NULL, NULL)` |
| Impact | Unkillable zombie process, AES hardware locked |
| Privilege Required | None (UID 501, no entitlements) |
| Reproducibility | 100% |
| Recovery | Reboot required |

## Reproduction

1. Open `AppleS8000AESAccelerator` via `IOServiceOpen()` — succeeds from unprivileged
2. Call `IOConnectCallScalarMethod(conn, 2, NULL, 0, NULL, NULL)`
3. Process enters uninterruptible kernel state immediately
4. `kill -9` fails — process is in kernel code path that cannot be interrupted
5. `ps aux` shows state 'U' (Uninterruptible wait)

## Evidence on A18 Pro

```
dmaynor  82675  1.9  0.1  ...  U  5:18PM  0:01.62  tools/custom/aes-probe/aes_deep_probe --no-fork
dmaynor  82616  1.8  0.1  ...  U  5:18PM  0:06.30  tools/custom/aes-probe/aes_deep_probe --no-fork
```

After `kill -9`, both processes remain in 'U' state — confirmed unkillable.

## Root Cause (from Air M5 analysis)

Selector 2 dispatches a hardware AES acceleration command. The command queue
handler waits for hardware completion in an uninterruptible code path. Without
proper input parameters (key material, IV, data buffer), the hardware never
completes, leaving the process stuck in the kernel AES command queue forever.

On Air M5, the measured completion time for a **valid** AES operation was ~34 seconds.
Invalid operations never complete.

## Cross-Platform Impact

| Device | Chip | Status |
|--------|------|--------|
| MacBook Neo | A18 Pro (T8140) | **CONFIRMED** |
| MacBook Air M5 | M5 (T8142) | **CONFIRMED** (original discovery) |
| All Apple Silicon | Various | LIKELY (same kext: com.apple.driver.AppleS8000AES) |
| iPhone 16 Pro | A18 Pro (T8140) | LIKELY (same silicon, app sandbox may restrict IOServiceOpen) |

## IOKit Service Details

- **Compatible**: `aes,s8000`
- **Kext**: `com.apple.driver.AppleS8000AES`
- **AES version**: 5
- **MMIO**: mapped at device tree node `aes@7500C000`
- **IOReportLegend**: Interrupt statistics available (FLIH/SLIH counts and timing)

## Selector Map

| Selector | Result | Notes |
|----------|--------|-------|
| 0 | Error (0xe00002c2) | Init-related, fails without setup |
| 1 | Error (0xe00002c2) | Same |
| 2 | **HANGS** (uninterruptible) | Hardware AES dispatch — NEVER returns without valid params |
| 3-127 | NotPrivileged (0xe0000001) | Privilege-gated |

## Security Impact

- **DoS**: Any unprivileged process can create unkillable zombies
- **Resource exhaustion**: AES hardware interface locks up after zombie creation
- **System crypto impact**: CommonCrypto/CryptoKit use corecrypto kext directly, NOT
  IOAESAccelerator, so system crypto operations are NOT affected
- **Recovery**: Full reboot required — no graceful recovery possible

## Limitations

- No code execution
- No privilege escalation
- No memory corruption (clean kernel hang, not crash)
- System crypto unaffected (different code path)

## Files

- Probe tool: `tools/custom/aes-probe/aes_deep_probe.c`
- Air M5 PoC: `tools/custom/air-m5-userclient-sweep/aes_dos_poc.c`
- Air M5 analysis: `tools/custom/air-m5-fuzzing/aes_probe.c`
mcp startup: no servers
codex
I’m reviewing the finding against the local PoC artifacts first so I can judge severity, reportability, and what Apple would still need to reproduce and triage it.
exec
/bin/zsh -lc "sed -n '1,220p' tools/custom/aes-probe/aes_deep_probe.c" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
/*
 * aes_deep_probe.c — IOAESAccelerator Deep Probe for A18 Pro
 *
 * Probes AppleS8000AESAccelerator (IOAESAcceleratorUserClient) to:
 * 1. Characterize selector 2 (the only succeeding selector)
 * 2. Test for the fork-based kernel DoS found on Air M5
 * 3. Probe output data from sel 2
 * 4. Test timing and resource behavior
 *
 * WARNING: The fork test (Phase 4) may create unkillable zombie processes.
 * It uses alarm() timeout to prevent the parent from hanging.
 *
 * Build: clang -o aes_deep_probe aes_deep_probe.c -framework IOKit -framework CoreFoundation
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
exec
/bin/zsh -lc "sed -n '1,220p' tools/custom/air-m5-userclient-sweep/aes_dos_poc.c" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
/*
 * aes_dos_poc.c — AES Accelerator kernel DoS PoC
 *
 * Demonstrates that calling IOConnectCallScalarMethod(sel=2) on
 * AppleS8000AESAccelerator from a forked child process creates an
 * unkillable process stuck in kernel space.
 *
 * Usage: ./aes_dos_poc [--count N] [--check-only]
 *   --count N:    Fork N child processes (default: 3)
 *   --check-only: Only check if the service opens, don't trigger hang
 *
 * Build: clang -o aes_dos_poc aes_dos_poc.c -framework IOKit -framework CoreFoundation
 */

#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
exec
/bin/zsh -lc "sed -n '1,260p' tools/custom/air-m5-fuzzing/aes_probe.c" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
/*
 * aes_probe.c -- IOAESAccelerator targeted probe
 * Tests what sel 2 actually does and whether input affects the operation
 * Authorized security research tool.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/time.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>

static uint64_t now_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

int main(void) {
    printf("=== IOAESAccelerator Targeted Probe ===\n\n");
codex
1. The severity is overstated as written. Based on the evidence here, this is `Low` at most, not a high-severity security bug. Reason: the demonstrated impact is a local availability issue against a user-accessible IOKit client, with no privilege escalation, memory corruption, sandbox escape, data exposure, or system-wide crypto break. If you can prove the hardware channel becomes globally wedged for other clients or causes broader system instability across boots/users, it could move to `Medium`. Right now that proof is missing.

2. The PoC is not yet sufficient for an Apple report. The biggest issue is internal inconsistency:
- The finding says selector 2 itself hangs immediately from an unprivileged process.
- [`aes_dos_poc.c`](/Users/dmaynor/code/apple-vuln-research/tools/custom/air-m5-userclient-sweep/aes_dos_poc.c) shows the parent can call selector 2 successfully; the hang appears only in a forked child.
- [`aes_deep_probe.c`](/Users/dmaynor/code/apple-vuln-research/tools/custom/aes-probe/aes_deep_probe.c) uses an inherited connection in the child, which is a different condition again.

What Apple would need:
- Exact device model, OS version, build number, and whether SIP/Developer Mode was enabled.
- One minimal PoC with one trigger path only.
- Deterministic repro steps and expected timing.
- Proof of persistence after `SIGKILL` using `sample`, `spindump`, `stackshot`, or `sysdiagnose`.
- Kernel/user stack evidence showing where the thread is blocked.
- Evidence that reboot is truly required, not just process exit / service close / watchdog timeout.
- Clear statement whether the bug requires `fork()`, inherited Mach ports, or an invalid input contract.

3. Missing analysis:
- Root cause is speculative. “Missing key/IV/data buffer” is not demonstrated from code or traces.
- No distinction between service-level bug vs. unsafe post-`fork()` use of an IOKit connection.
- No confirmation whether the stuck thread holds a global hardware lock or only its own client state.
- No test matrix across fresh process, post-`fork()`, post-`exec()`, multiple connections, and sandboxed app context.
- “Unkillable zombie” is inaccurate terminology; `U` means uninterruptible sleep, not zombie.
- “Likely on all Apple Silicon / iPhone” is too broad without validation.

4. I would not report this yet in its current form. I would first tighten it into a reproducible, falsifiable claim: “post-`fork()` use of `AppleS8000AESAccelerator` selector 2 can wedge the calling thread in uninterruptible sleep on build X.” If that holds with traces and a minimal repro, then yes, I would report it, because unprivileged reboot-required local DoS in a kernel-exposed user client is still worth Apple triaging.
tokens used
9,035
1. The severity is overstated as written. Based on the evidence here, this is `Low` at most, not a high-severity security bug. Reason: the demonstrated impact is a local availability issue against a user-accessible IOKit client, with no privilege escalation, memory corruption, sandbox escape, data exposure, or system-wide crypto break. If you can prove the hardware channel becomes globally wedged for other clients or causes broader system instability across boots/users, it could move to `Medium`. Right now that proof is missing.

2. The PoC is not yet sufficient for an Apple report. The biggest issue is internal inconsistency:
- The finding says selector 2 itself hangs immediately from an unprivileged process.
- [`aes_dos_poc.c`](/Users/dmaynor/code/apple-vuln-research/tools/custom/air-m5-userclient-sweep/aes_dos_poc.c) shows the parent can call selector 2 successfully; the hang appears only in a forked child.
- [`aes_deep_probe.c`](/Users/dmaynor/code/apple-vuln-research/tools/custom/aes-probe/aes_deep_probe.c) uses an inherited connection in the child, which is a different condition again.

What Apple would need:
- Exact device model, OS version, build number, and whether SIP/Developer Mode was enabled.
- One minimal PoC with one trigger path only.
- Deterministic repro steps and expected timing.
- Proof of persistence after `SIGKILL` using `sample`, `spindump`, `stackshot`, or `sysdiagnose`.
- Kernel/user stack evidence showing where the thread is blocked.
- Evidence that reboot is truly required, not just process exit / service close / watchdog timeout.
- Clear statement whether the bug requires `fork()`, inherited Mach ports, or an invalid input contract.

3. Missing analysis:
- Root cause is speculative. “Missing key/IV/data buffer” is not demonstrated from code or traces.
- No distinction between service-level bug vs. unsafe post-`fork()` use of an IOKit connection.
- No confirmation whether the stuck thread holds a global hardware lock or only its own client state.
- No test matrix across fresh process, post-`fork()`, post-`exec()`, multiple connections, and sandboxed app context.
- “Unkillable zombie” is inaccurate terminology; `U` means uninterruptible sleep, not zombie.
- “Likely on all Apple Silicon / iPhone” is too broad without validation.

4. I would not report this yet in its current form. I would first tighten it into a reproducible, falsifiable claim: “post-`fork()` use of `AppleS8000AESAccelerator` selector 2 can wedge the calling thread in uninterruptible sleep on build X.” If that holds with traces and a minimal repro, then yes, I would report it, because unprivileged reboot-required local DoS in a kernel-exposed user client is still worth Apple triaging.
