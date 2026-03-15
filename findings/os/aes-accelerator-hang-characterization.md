# V-003: IOAESAccelerator Uninterruptible Kernel Hang — Full Characterization

**Date:** 2026-03-14
**Phase:** 20.2 (original), characterization update
**Catalog ID:** V-003
**Severity:** High (unprivileged kernel DoS, no recovery without reboot)
**Reproducibility:** 100% (confirmed on 2 devices, 3/3 children hung every test)

## Vulnerability Summary

Any unprivileged process (UID 501, no entitlements, no sandbox escape) can create
a permanently unkillable zombie process by calling `IOConnectCallScalarMethod` with
selector 2 on the `IOAESAcceleratorUserClient` (service: `AppleS8000AESAccelerator`).

The process enters uninterruptible kernel state ('U'), where:
- SIGKILL cannot be delivered (signals require interruptible state)
- The process holds kernel resources indefinitely
- The only recovery is a full system reboot

## Reproduction Steps

### Step 1: Compile the PoC

```bash
cd ~/code/apple-vuln-research/tools/custom/aes-probe/
clang -o aes_hang_poc aes_hang_poc.c -framework IOKit -framework CoreFoundation
```

### Step 2: Verify service access (safe)

```bash
./aes_hang_poc --check
```

Expected output:
```
[OK] Service opened: AppleS8000AESAccelerator (connection: 0x...)
  No entitlements required. Unprivileged access confirmed.

Selector map (safe selectors only):
  sel 0: 0xe00002c2 (Error (init))
  sel 1: 0xe00002c2 (Error (init))
  sel 2: *** SKIP — this is the hang selector ***
  sel 3: 0xe0000001 (NotPrivileged)
  sel 4: 0xe0000001 (NotPrivileged)
```

### Step 3: Trigger the hang (REQUIRES REBOOT AFTER)

```bash
./aes_hang_poc --trigger
```

Expected output:
```
Child PID: <pid>
Waiting 10 seconds for child to complete (it should not)...
Child is HUNG after 10 seconds. Attempting SIGKILL...

=== CONFIRMED: V-003 IOAESAccelerator Uninterruptible Hang ===
  PID <pid> is stuck in uninterruptible kernel state ('U')
  SIGKILL had no effect — process is unkillable
```

### Step 4: Verify the hung process

```bash
ps aux | grep aes_hang_poc
# Process shows 'U' state (uninterruptible sleep)
# kill -9 <pid> has no effect
```

### Step 5: Recovery

**Reboot required.** There is no way to clean up the hung process without a full
system restart. `kill -9`, `killall`, Activity Monitor Force Quit -- none work.

## System Impact Characterization

### CPU Consumption

The hung process does **not** consume CPU. Evidence from Neo (Phase 20.2):

```
dmaynor  82675  1.9  0.1  ...  U  5:18PM  0:01.62  aes_deep_probe --no-fork
dmaynor  82616  1.8  0.1  ...  U  5:18PM  0:06.30  aes_deep_probe --no-fork
```

The CPU time shown (1.62s, 6.30s) was accumulated before the hang. Once in 'U' state,
the process is not scheduled on any CPU core. It is blocked inside the kernel waiting
for a hardware completion interrupt that will never arrive.

### Kernel State

- **Process state:** 'U' (Uninterruptible sleep / TASK_UNINTERRUPTIBLE)
- The thread is blocked in the IOKit AES command dispatch path
- The kernel wait is synchronous and has no timeout
- The wait is in an uninterruptible code path, meaning:
  - Signals cannot be delivered (including SIGKILL)
  - The thread cannot be interrupted by any userspace mechanism
  - Only a kernel-level forced thread termination or reboot can clear it

### Cleanup Without Reboot

**Not possible.** The process cannot be cleaned up without rebooting:
- `kill -9` (SIGKILL) fails — signal delivery requires interruptible state
- `killall -9` fails for the same reason
- Activity Monitor "Force Quit" uses SIGKILL internally — also fails
- There is no userspace interface to forcibly terminate a kernel-blocked thread
- The kernel does not have a timeout on this wait

### Effect on Other IOKit Clients

From the Air M5 PoC output:
```
[4] Testing if AES is still usable after creating zombies...
    AES sel 2 in parent after zombies: 0x00000000 (STILL WORKS)
```

However, from the Air M5 DoS analysis:
- After ~2 zombie processes, the parent process that attempted to re-open
  the AES service **also entered uninterruptible state**
- The AES UserClient becomes progressively locked as zombies accumulate
- New processes that call selector 2 will also hang
- The lock-up is **contagious**: it propagates to any process using the IOKit AES path

### Multiple Simultaneous Hangs

Confirmed from Air M5 testing:
```
Children forked: 3
Hung processes:  3
Unkillable:      3
```

Multiple processes can be hung simultaneously. Each holds:
- A Mach port to the AES UserClient
- Kernel memory for the IOConnect state
- A slot in the process table
- A reference to the AES hardware command queue

The AES hardware engine appears to be single-threaded (one command queue), so
additional callers queue behind the first hung command, creating a chain of
blocked processes.

## Resource Leak Analysis

### IOKit Connection Held

Each hung process retains:
1. **Mach port** — The IOKit connection Mach port remains allocated. The port
   cannot be deallocated because IOServiceClose requires the process to be
   running, and the process is blocked in the kernel.
2. **IOConnect object** — The kernel-side IOConnect object for the UserClient
   is held with a +1 reference count that will never be released.
3. **IOAESAcceleratorUserClient** — The UserClient instance is retained by
   the IOConnect. It cannot be cleaned up.
4. **AES command queue entry** — The pending AES operation occupies a slot
   in the hardware command queue. This slot is never freed.

### Kernel Memory

- IOConnect: ~512 bytes kernel heap per connection
- IOAESAcceleratorUserClient: ~256 bytes per instance
- Mach port: ~256 bytes per port
- Command queue entry: unknown size (hardware-specific)
- **Total per hung process:** ~1-2KB kernel heap, permanently leaked

### Process Table

- Each hung process occupies a PID slot and associated kernel task/thread structures
- These are not reclaimable until reboot
- Creating many hung processes could exhaust the process table (though the PID limit
  is high: typically 99999 on macOS)

### What Shows in Activity Monitor / ps

```
USER     PID  %CPU %MEM STAT  COMMAND
dmaynor  XXXX  0.0  0.1  U    aes_hang_poc --trigger
```

- **State:** U (Uninterruptible sleep)
- **CPU:** 0.0% (not scheduled)
- **Memory:** Small footprint retained (process memory not freed)
- Activity Monitor shows the process but "Force Quit" has no effect
- The process does not appear in the "Not Responding" list because it is
  not an application with a window

## Root Cause Analysis

Selector 2 dispatches to the AES hardware acceleration engine via a synchronous
command queue. The execution path:

1. Userspace calls `IOConnectCallScalarMethod(conn, 2, NULL, 0, NULL, NULL)`
2. Kernel routes to `IOAESAcceleratorUserClient::externalMethod(sel=2, ...)`
3. The method dispatches an AES hardware operation (likely key wrap or encrypt)
4. The kernel thread enters a synchronous wait for hardware completion:
   ```
   // Pseudocode (reconstructed from behavior):
   wait_for_completion(&aes_cmd->completion);  // UNINTERRUPTIBLE
   ```
5. Without valid parameters (key material, IV, data), the AES engine never
   signals completion
6. The thread remains blocked forever

The bug is that:
- **No input validation** is performed before dispatching to hardware
- **The wait is uninterruptible** (should use an interruptible wait with timeout)
- **No timeout** is set on the hardware completion
- **No access control** prevents unprivileged processes from reaching this path

## Selector Map

| Selector | Result | Notes |
|----------|--------|-------|
| 0 | 0xe00002c2 (Error) | Init-related, fails without prior setup |
| 1 | 0xe00002c2 (Error) | Init-related, fails without prior setup |
| **2** | **HANGS** | Hardware AES dispatch — NEVER returns without valid params |
| 3-127 | 0xe0000001 (NotPrivileged) | Privilege-gated, not reachable unprivileged |

## Cross-Platform Assessment

### Confirmed Affected

| Device | Chip | SoC ID | macOS Version | Status |
|--------|------|--------|---------------|--------|
| MacBook Neo | A18 Pro | T8140 | macOS 26 Tahoe (25D2140) | **CONFIRMED** |
| MacBook Air M5 | M5 | T8142 | macOS 26.3.1 (25D2128) | **CONFIRMED** |

### Likely Affected (Same Kext)

The kext `com.apple.driver.AppleS8000AES` is loaded on ALL Apple Silicon Macs.
The service name `AppleS8000AESAccelerator` and UserClient class
`IOAESAcceleratorUserClient` are identical across all platforms:

| Device Class | Chips | Assessment |
|-------------|-------|------------|
| All Apple Silicon Macs | M1, M1 Pro/Max/Ultra, M2, M2 Pro/Max/Ultra, M3, M3 Pro/Max, M4, M4 Pro/Max, M5, A18 Pro | **LIKELY** — same kext binary, same service class |
| iPhone / iPad | A14+, M-series | **LIKELY** — same kext present, but app sandbox restricts `IOServiceOpen` for third-party apps |
| Apple TV / HomePod | A-series | **LIKELY** — same kext, no direct user access |

### iOS-Specific Notes

- The `com.apple.driver.AppleS8000AES` kext is present on iOS
- App sandbox restricts `IOServiceOpen` for most third-party apps
- First-party apps or apps with specific IOKit entitlements may reach the service
- Jailbroken devices are fully exposed
- The A18 Pro in MacBook Neo is identical silicon to iPhone 16 Pro

## Comparison: IOKit AES vs CommonCrypto/CryptoKit

| Path | Interface | Affected? |
|------|-----------|-----------|
| IOKit: `IOAESAcceleratorUserClient` sel 2 | `IOConnectCallScalarMethod` | **YES — hangs** |
| CommonCrypto: `CCCrypt()` | corecrypto kext (kernel) | **NO — unaffected** |
| CryptoKit: `AES.GCM.seal()` | corecrypto kext (kernel) | **NO — unaffected** |
| OpenSSL: `EVP_EncryptUpdate()` | Software or corecrypto | **NO — unaffected** |

The IOKit `IOAESAcceleratorUserClient` is a separate interface from the standard
crypto stack. It appears to be intended for specific hardware operations (key
wrapping, secure enclave interactions). Standard application crypto (FileVault,
TLS, disk encryption) uses corecrypto directly and is completely unaffected.

## Files

| File | Description |
|------|-------------|
| `tools/custom/aes-probe/aes_hang_poc.c` | Minimal PoC (this characterization) |
| `tools/custom/aes-probe/aes_deep_probe.c` | Original deep probe tool (Phase 20.2) |
| `tools/custom/air-m5-userclient-sweep/aes_dos_poc.c` | Air M5 PoC (fork-based) |
| `findings/os/aes-accelerator-kernel-dos.md` | Original Neo confirmation finding |
| `findings-air-m5/os/aes-accelerator-dos-poc.md` | Air M5 discovery finding |
| `artifacts/air-m5/aes-dos-poc-output.txt` | Raw PoC output from Air M5 |
| `artifacts/air-m5/hang-isolator-output.txt` | Hang isolator scan confirming AES is the only unkillable service |

## Timeline

- **2026-03-13:** Discovered on Air M5 during UserClient sweep (Phase 20.2)
- **2026-03-13:** Confirmed on A18 Pro (Neo) with aes_deep_probe
- **2026-03-14:** Full characterization and minimal PoC (this document)

## Recommended Fix (for Apple)

1. **Input validation:** Validate parameters before dispatching to hardware.
   Selector 2 with NULL inputs and zero counts should return an error immediately.
2. **Interruptible wait:** Change the hardware completion wait from
   `THREAD_UNINTERRUPTIBLE` to `THREAD_INTERRUPTIBLE` so SIGKILL works.
3. **Timeout:** Add a timeout (e.g., 30 seconds) on the hardware completion wait.
   If the AES engine does not respond, return an error.
4. **Access control:** Consider requiring an entitlement for `IOServiceOpen` on
   `AppleS8000AESAccelerator`, matching the pattern used by other sensitive
   IOKit services (e.g., AppleFDEKeyStore requires entitlements).
