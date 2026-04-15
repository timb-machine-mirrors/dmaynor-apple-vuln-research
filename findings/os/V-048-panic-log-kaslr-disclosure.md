# V-048: Panic Log KASLR Information Disclosure

**Severity:** HIGH (KASLR defeat — prerequisite for kernel exploitation)
**Category:** Information Disclosure / KASLR Bypass
**Attack Vector:** Local, unprivileged
**CVSS 3.1:** 5.5 (Medium) — AV:L/AC:L/PR:L/UI:N/S:U/C:H/I:N/A:N
**Status:** CONFIRMED — macOS 26.4.1 (25E253), A18 Pro (t8140)
**Chains with:** V-047 (AppleJPEGDriver heap write)

## Summary

After a kernel panic (e.g., triggered by V-047), macOS writes a full panic report to `/Library/Logs/DiagnosticReports/` with **world-readable permissions** (`-rw-rw-rw-`). This file contains the complete KASLR slide, kernel base addresses, zone map layout, SPTM/TXM load addresses, and individual kext load addresses — everything needed to defeat KASLR for a follow-up exploit.

## Exploitation Chain

1. Trigger V-047 (AppleJPEGDriver kernel panic) — any unprivileged process
2. Machine reboots automatically
3. After reboot, read `/Library/Logs/DiagnosticReports/panic-full-*.panic`
4. Extract 13+ KASLR-defeating values
5. Use V-047 heap write with TARGETED addresses (no more guessing)

## Disclosed Values

| Value | Example | Use |
|-------|---------|-----|
| KernelCache slide | 0x0000000035b58000 | Compute any kernel address |
| Kernel text base | 0xfffffe003cb64000 | Target kernel code |
| Kernel text exec base | 0xfffffe0040ed8000 | Target executable pages |
| Zone map (full) | 0xfffffe1216000000 - 0xfffffe3816000000 | Target heap objects |
| GEN0 zone | 0xfffffe1a7c000000 - 0xfffffe2048000000 | General allocations |
| DATA zone | 0xfffffe31ac000000 - 0xfffffe3816000000 | Data heap |
| RO zone | 0xfffffe17e2000000 - 0xfffffe1a7c000000 | Read-only zone (credentials!) |
| SPTM load | 0xfffffe001cb5c000 | SPTM address |
| TXM load | 0xfffffe002cb5c000 | TXM address |
| Kext addresses | per-kext | Target specific drivers |
| Thread/task pointers | 0xfffffe1f46c8ee80 etc. | Target specific objects |
| Panicked task pointer | 0xfffffe1a7fb41cb0 | proc/task structure |

## Verification

```bash
# After any kernel panic, read the report:
ls -la /Library/Logs/DiagnosticReports/*.panic
# Output: -rw-rw-rw-  (world-readable!)

# Extract KASLR slide:
grep "KernelCache slide" /Library/Logs/DiagnosticReports/panic-full-*.panic
```

## Impact

This transforms V-047 from a blind heap write to a **targeted** kernel exploit primitive. With known kernel addresses:
- Heap write targets can be calculated precisely
- Zone boundaries are known (no guessing which zone)
- Kext addresses enable targeting specific driver structures
- The RO zone address reveals where credentials are stored

## Root Cause

macOS sets panic report files to world-readable permissions, and includes full kernel memory layout details. This information should either be restricted to root or sanitized to remove KASLR-sensitive values.
