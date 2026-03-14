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
