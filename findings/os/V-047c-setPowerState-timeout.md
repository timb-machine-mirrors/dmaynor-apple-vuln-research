# V-047c: AppleJPEGDriver setPowerState Timeout Panic

**Severity:** HIGH
**Category:** Kernel Panic / Power Management Deadlock
**Attack Vector:** Local, unprivileged
**Discovered:** 2026-04-19 during dimension mismatch testing

## Summary

Repeated JPEG decode calls with mismatched dimensions (large decode from small
IOSurface) leave the JPEG hardware in an unrecoverable state. When IOKit power
management attempts to idle the hardware, `setPowerState(1 → 0)` times out
after 10 seconds → kernel panic.

## Panic Details

```
panic: AppleJPEGDriver::setPowerState(0xfffffe240e043200 : 0xfffffe0051101160, 1 -> 0)
       timed out after 10303 ms @IOServicePM.cpp:5669
Panicked task: kernel_task (pid 0)
```

## Trigger

```c
// Create small source, large dest IOSurface
// Decode with large dimensions from small source
// Repeat — leaves hardware stuck
IOConnectCallStructMethod(conn, 4, input, 4096, output, &outsz);
// Returns kr=0 (success) but hardware is left in bad state
// Panic occurs ~10s later when power management runs
```

## V-047 Complete Bug Inventory

| ID | Class | Trigger | Impact |
|----|-------|---------|--------|
| V-047a | NULL deref + OOB heap write | memset(0xFF) + sel 5 | Instant panic + heap corruption |
| V-047b | Dimension mismatch (DMA read OOB) | Valid IDs + large dims from small source | Accepted, hardware reads past source |
| V-047c | setPowerState timeout | Repeated mismatched decodes | Delayed panic (~10s), kernel_task |
