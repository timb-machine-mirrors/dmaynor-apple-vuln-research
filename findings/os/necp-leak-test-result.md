# NECP Memory Lifecycle Verification

**Date:** 2026-03-13
**Result:** NO LEAK — kernel properly reclaims NECP memory on process exit

## Test

5 child processes each opened 200 NECP fds with 100 clients each (100,000 total clients).
Peak wired memory delta: +44 MB. After all children exited and 30s elapsed: delta returned to 0.

## Impact on NECP Finding

The NECP "225 MB/sec kernel memory exhaustion" finding is **downgraded**:

| Property | Before | After Verification |
|----------|--------|-------------------|
| Severity | HIGH | MEDIUM |
| Leak type | Assumed persistent | Temporary (same-process) |
| OOM panic risk | Yes (repeated alloc) | No (reclaimed on exit) |
| DoS duration | Until reboot | While attacker process runs |
| Multi-process amplification | Assumed cumulative | Each process independent |

The NECP resource exhaustion is still a valid DoS (can starve system of wired memory while
running) but cannot cause a persistent OOM or kernel panic through repeated short-lived
processes. The kernel's lazy GC (up to 30s delay) means rapid process cycling could
maintain pressure, but not accumulate unboundedly.
