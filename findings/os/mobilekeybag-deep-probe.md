# MobileKeyBag Deep Probe — Extended Function Analysis

**Date:** 2026-03-14
**Target:** MobileKeyBag.framework on macOS 26 Tahoe (25D2140), A18 Pro (t8140)
**Caller:** UID 501, no entitlements

## Summary

Extended probing of MobileKeyBag.framework beyond the Phase 11.3 info queries. Found 9 additional functions via dlsym, including security-critical ones: MKBVerifyPasswordWithContext (password verification), MKBDeviceObliterateClassDKey (key wiping), MKBKeyBagCreateWithData (keybag creation), and MKBKeyBagUnlock (keybag unlock). The password verification function crashes with wrong arguments (not permission-denied), suggesting it may process password attempts from unprivileged if called with correct format.

## Finding 1: MKBDeviceSetGracePeriod Crashes (NULL Deref)

`MKBDeviceSetGracePeriod` exists but crashes with SIGSEGV when called with:
- Empty CFDictionaryRef → SIGSEGV
- Integer argument (300) → SIGSEGV

The function dereferences a pointer without NULL check. This is a crash bug in the framework — any process that calls this function with an empty dict will crash. Not exploitable for code execution (read from NULL address), but indicates lack of input validation.

## Finding 2: MKBVerifyPasswordWithContext — Potential Unprivileged Password Verification

### Function exists and is callable
The function is resolved via dlsym at runtime. Calling convention determined via crash analysis:
- `MKBVerifyPasswordWithContext(CFDictionaryRef context, CFDataRef password)` — context first, password second
- First call goes to `should_use_memento` which checks context dict for memento keys
- Crashes at `should_use_memento+32` when context dict is empty → SIGSEGV (NULL deref in context key lookup)
- **Does NOT return permission denied** — the function begins execution before any entitlement check

### Security Impact
If the correct context dictionary keys are provided:
- The function may verify passwords from unprivileged
- Combined with MKBGetDeviceLockStateInfo (which shows failed attempt counter), this could enable offline passcode brute-forcing
- The `should_use_memento` function suggests memento-based authentication may be supported

### Required Context Keys (unresolved)
The crash in `should_use_memento` suggests the context dict needs at least one key. Candidates from binary strings:
- "MementoEnabled" / "memento"
- "AuthenticationType"
- "PasscodeType"

## Finding 3: Additional Functions Found

| Function | Exists | Safety Assessment |
|----------|--------|-------------------|
| **MKBVerifyPasswordWithContext** | YES | Crashes with wrong args, may verify passwords |
| **MKBKeyBagCreateWithData** | YES | Returns error with invalid data |
| **MKBKeyBagGetAKSHandle** | YES | Returns -1 (denied for handle 0) |
| **MKBDeviceObliterateClassDKey** | YES | **NOT CALLED** — would wipe Class D keys |
| **MKBDeviceLockAssertionConsume** | YES | Needs assertion from Create (which doesn't exist) |
| **MKBEventsRegister** | YES | Event callback registration |
| **MKBEventsUnregister** | YES | Event callback unregistration |
| **MKBDeviceGetGracePeriod** | YES | Returns garbage (wrong calling convention) |
| **MKBKeyBagUnlock** | YES | Returns error with handle 0 |

### Functions NOT found
MKBDeviceHasPasscode, MKBDevicePINLength, MKBDevicePasscodeIsEnabled, MKBKeyBagCopyUUID, MKBKeyBagCopySEPKeyStoreUUID, MKBKeyBagCopyData, MKBDeviceLockAssertionCreate, MKBKeyBagCopyBackupBag, MKBKeyBagCopyData, MKBDeviceGetPasscodeType, MKBDeviceGetPasscodeComplexity

## Finding 4: MKBDeviceObliterateClassDKey — Destructive Function Exists

`MKBDeviceObliterateClassDKey` is present and resolved via dlsym. This function:
- Wipes Class D encryption keys (data accessible "always" while device is unlocked)
- If callable from unprivileged, could destroy encrypted data
- **NOT TESTED** due to destructive nature
- Should be investigated via static analysis (check for entitlement/authorization)

## Finding 5: Darwin Notification State

All notification tokens register successfully from unprivileged:

| Token | State |
|-------|-------|
| com.apple.mobile.keybagd.lock_status | 0 (unlocked) |
| com.apple.mobile.keybagd.passcode_threshold | 0 |
| com.apple.mobile.keybagd.user_changed | 0 |
| com.apple.mobile.keybagd.user_started | 0 |
| com.apple.mobile.keybagd.first_unlock | 0 |

Real-time monitoring via `notify_register_dispatch` works — can track lock/unlock events.

## Confirmed From Phase 11.3 (unchanged)

| Function | Return | Data |
|----------|--------|------|
| MKBGetDeviceLockState | 0 | Unlocked |
| MKBDeviceFormattedForContentProtection | 1 | Content protection active |
| MKBDeviceSupportsContentProtection | 1 | Hardware supports CP |
| MKBScreenLockEnabled | 1 | Screen lock configured |
| MKBDeviceUnlockedSinceBoot | 1 | Unlocked since boot |
| MKBUserUnlockedSinceBoot | 0 | User keybag not unlocked |
| MKBGetPolicyStatus | -17 | Permission denied |
| MKBGetDeviceConfigurations | Dict | MaxUnlockAttempts=10, GracePeriod=300, BackOffDelay=5 |
| MKBGetDeviceLockStateInfo | Dict | fa=0 (failed attempts), ls=0, state=0x6000014 |

## Tools Built
- `mkb_deep_probe.m` — Initial comprehensive probe (crashes at SetGracePeriod)
- `mkb_safe_probe.m/2/3` — Incremental safe probing with crash isolation
- `mkb_verify_probe.m/2/3/4` — Password verification calling convention analysis

## Further Research Directions
1. Determine correct context dict keys for MKBVerifyPasswordWithContext (RE of `should_use_memento`)
2. Static analysis of MKBDeviceObliterateClassDKey entitlement checks
3. Test MKBEventsRegister with callback block for event interception
4. Investigate MKBKeyBagCreateWithData with valid keybag TLV format
