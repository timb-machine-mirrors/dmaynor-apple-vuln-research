# MobileKeyBag Unprivileged Information Disclosure

## Summary
The MobileKeyBag.framework exposes multiple C API functions that return security-sensitive device configuration, keybag state, and user identity information **without requiring any entitlements**. An unprivileged process (UID 501) can query lock state, passcode policy, unlock attempt limits, UUIDs, and keybag state.

## Environment
- **Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26.3.2 Tahoe (25D2140)
- **Framework:** `/System/Library/PrivateFrameworks/MobileKeyBag.framework`
- **Daemon:** keybagd (com.apple.mobile.keybagd)

## Finding 1: Passcode Policy Disclosure

### `MKBGetDeviceConfigurations(emptyDict)` — accessible without entitlements
Returns full passcode policy:
```
{
    BackOffDelay = 5;           // seconds between unlock attempts
    ConfigFlags = 1;
    EscrowPasscodePeriod = 604800;  // 7 days (escrow passcode validity)
    EscrowTokenPeriod = 172800;     // 2 days (escrow token validity)
    GracePeriod = 300;              // 5 minutes (auto-lock grace period)
    GroupUUID = {16 bytes};         // group identity UUID
    InactivityRebootEnabled = 0;   // inactivity auto-reboot status
    MaxUnlockAttempts = 10;        // max passcode attempts before lockout/wipe
    OnenessAutomaticMode = 0;
    PasscodeGeneration = 0;
    UserUUID = {16 bytes};         // user identity UUID
}
```

### Security Impact
- **MaxUnlockAttempts** reveals wipe threshold (attacker knows they have 10 tries)
- **GracePeriod** reveals auto-lock timing (5 min window after unlock)
- **BackOffDelay** reveals backoff policy (5 seconds — no exponential backoff)
- **UUIDs** leak user and group identities
- **EscrowPasscodePeriod/TokenPeriod** reveals escrow policy timing
- **InactivityRebootEnabled** reveals if inactivity auto-reboot is configured

## Finding 2: Lock State & Failed Attempt Counter

### `MKBGetDeviceLockStateInfo(emptyDict)` — accessible without entitlements
```
{
    boff = 0;              // current backoff counter
    fa = 0;                // failed unlock attempts counter
    ls = 0;                // lock state (0=unlocked, 1=locked)
    state = 100663316;     // keybag state (0x6000014)
}
```

### Security Impact
- **fa** (failed attempts) tells attacker how many tries remain before lockout
- **ls** (lock state) confirms device lock/unlock status
- **boff** (backoff) reveals if backoff timer is active
- **state** reveals internal keybag FSM state

## Finding 3: Additional Info Queries

All accessible from unprivileged (return int32_t):
| Function | Value | Meaning |
|----------|-------|---------|
| `MKBGetDeviceLockState` | 0 | Device is unlocked |
| `MKBDeviceFormattedForContentProtection` | 1 | Content protection enabled |
| `MKBDeviceSupportsContentProtection` | 1 | Hardware supports CP |
| `MKBDeviceUnlockedSinceBoot` | 1 | Has been unlocked post-boot |
| `MKBScreenLockEnabled` | 1 | Screen lock configured |
| `MKBUserUnlockedSinceBoot` | 0 | User-level keybag not unlocked |
| `MKBKeyBagKeyStashSupport` | 0 | Key stash not supported |
| `MKBKeyBagMementoIsSupported` | 0 | Memento not supported |

## Finding 4: Darwin Notification Tokens

Usable with `notify_register_dispatch()` to monitor lock state changes in real-time:
| Token | Purpose |
|-------|---------|
| `com.apple.mobile.keybagd.lock_status` | Lock/unlock events |
| `com.apple.mobile.keybagd.passcode_threshold` | Passcode attempt threshold reached |
| `com.apple.mobile.keybagd.user_changed` | User session changed |
| `com.apple.mobile.keybagd.user_started` | User session started |

## Finding 5: Access-Controlled Functions

`MKBGetPolicyStatus` returns -17 (not permitted) — some functions ARE properly gated.

## API Calling Convention
All MKB query functions take `CFDictionaryRef options` as first parameter (empty dict works):
```c
int32_t MKBGetDeviceLockState(CFDictionaryRef options);
CFDictionaryRef MKBGetDeviceConfigurations(CFDictionaryRef options);
CFDictionaryRef MKBGetDeviceLockStateInfo(CFDictionaryRef options);
```

## AppleKeyStoreUserClient IOKit Context
From Phase 5.7, AppleKeyStoreUserClient has:
- 424 reachable selectors (sel 0-200 active range)
- Only sel 0, 1, 16, 19 have non-standard behavior
- 102 selectors return BadArgument (need kernel-private struct formats)
- 78 selectors return NotPermitted (entitlement-gated)
- 3 selectors succeed from unprivileged (sel 0, 1, 16)

The MKB framework provides a HIGHER-LEVEL path to the same underlying keybag operations, with different (weaker) access control for info queries.

## Tools Built
- `mkb_test4.c` / `mkb_test5.c` — MKB function probes
- `mkb_xpc_probe.m` — XPC service connection tests (crashes due to ABI issues)
- `mkb_minimal_probe.m` — Initial probe (discovered param requirement)

## Cross-Platform Impact
MobileKeyBag.framework is shared between macOS and iOS. On iOS:
- Same functions likely accessible from within app sandbox
- Could reveal passcode policy to any installed app
- Failed attempt counter would tell malware how many guesses remain
- Lock state monitoring enables timing-based attacks

## Recommendations for Further Research
1. Test `MKBEventsRegister` — can we register callbacks for lock/unlock events?
2. Test `MKBVerifyPasswordWithContext` — does it accept password attempts?
3. Investigate `MKBKeyBagCreateWithData` — can we create custom keybags?
4. Test `MKBDeviceSetGracePeriod` — can we modify the grace period?
5. Monitor `com.apple.mobile.keybagd.lock_status` token for real-time lock tracking
