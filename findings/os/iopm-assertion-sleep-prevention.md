# IOPMAssertion Sleep/Lock Prevention from Unprivileged

## Summary
Any unprivileged process (UID 501, no entitlements) can create IOPMAssertions that prevent system idle sleep, display sleep, and indirectly screen lock. 15 of 17 assertion types succeed. Up to ~10,000 assertions per process with no rate limiting.

## Findings

### Assertion Types Accessible (15/17)
| Type | Effect | From Unprivileged |
|------|--------|-------------------|
| PreventUserIdleSystemSleep | Prevents idle system sleep | YES |
| PreventUserIdleDisplaySleep | Prevents idle display sleep | YES |
| PreventSystemSleep | Prevents ALL system sleep | YES |
| NoIdleSleepAssertion | Legacy idle sleep prevention | YES |
| NoDisplaySleepAssertion | Legacy display sleep prevention | YES |
| PreventDiskIdle | Prevents disk spin-down | YES |
| ExternalMedia | External media assertion | YES |
| InternalPreventSleep | Internal sleep prevention | YES |
| InternalPreventDisplaySleep | Internal display sleep prevention | YES |
| BackgroundTask | Background task assertion | YES |
| ApplePushServiceTask | Push service task | YES |
| UserIsActive | Simulate user activity | YES |
| DenySystemSleep | Private: deny system sleep | YES |
| NetworkClientActive | Network client active | YES |
| AwakeOnReservePower | Stay awake on reserve power | YES |
| InteractivePushServiceTask | - | NO (0xe00002c1) |
| PreventAutoPowerOff | - | NO (0xe00002c2) |

### Resource Limits
- **Maximum assertions per process**: ~9,937 (limit at ~10K)
- **No rate limiting**: Assertions created at full speed
- **Properties modifiable**: TimeoutInterval, HumanReadableReason, Level (On/Off toggle)
- **NSProcessInfo.beginActivityWithOptions**: Also works (NSActivityIdleSystemSleepDisabled | NSActivityIdleDisplaySleepDisabled)

### Screen Lock Interaction
- `PreventUserIdleDisplaySleep` keeps display on, which **indirectly prevents idle screen lock**
- Screen lock on macOS requires: idle timeout → display sleep → screensaver → password
- If display never sleeps, the idle-timeout-to-lock chain never fires
- `UserIsActive` and `IOPMAssertionDeclareUserActivity` do NOT reset HIDIdleTime counter
- Lid close sleep (`AppleClamshellCausesSleep=Yes`) is NOT prevented by these assertions
- `PreventSystemSleep` succeeds from unprivileged — normally root-only on some systems

### Security Impact
1. **Sleep prevention DoS**: Any app can prevent the machine from sleeping, draining battery silently
2. **Indirect screen lock bypass**: By preventing display sleep, an app prevents the idle-to-lock timeout from engaging. If a user walks away expecting auto-lock, the screen stays on indefinitely.
3. **Battery drain**: 15 assertion types can be stacked to prevent all power-saving behavior
4. **Stealth**: Assertions are visible in `pmset -g assertions` but not in any user-facing UI alert

### Not Affected
- Manual screen lock (Ctrl+Cmd+Q, menu bar lock) still works
- Lid close still triggers sleep
- Screen saver hot corners still work if configured

## Severity Assessment
**MEDIUM**: Prevents idle-timeout screen lock from engaging. Does not bypass manual lock or lid-close lock. Primary concern is for scenarios where users rely on idle timeout for physical security (e.g., walk away from desk). Battery drain DoS is secondary concern.

## Comparison
This is by-design behavior for `PreventUserIdleDisplaySleep` (used by video players, presentation software). The interesting finding is that `PreventSystemSleep` and `DenySystemSleep` (typically intended for privileged/internal use) also succeed from unprivileged. The lack of any user notification when assertions are held is the gap — macOS doesn't tell users "an app is preventing your screen from locking."

## Commands
```bash
# Compile
clang -framework IOKit -framework Foundation tools/custom/power-probe/iopm_assertion_probe.m -o iopm_assertion_probe

# Enumerate all types
./iopm_assertion_probe --enumerate

# Hold assertions for N seconds
./iopm_assertion_probe --hold 60

# Test limits
./iopm_assertion_probe --limits

# System view
pmset -g assertions
```

## Tools
- `tools/custom/power-probe/iopm_assertion_probe.m` — comprehensive probe tool
