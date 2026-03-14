# MKBVerifyPasswordWithContext — Context Key Discovery & Exploitability Analysis

**Date:** 2026-03-14
**Target:** MobileKeyBag.framework on macOS 26 Tahoe (25D2140), A18 Pro (t8140)
**Caller:** UID 501, no entitlements

## Summary

MKBVerifyPasswordWithContext is NOT exploitable from unprivileged processes. The function crashes with SIGSEGV at a constant address (0x120a8) regardless of context dictionary keys or password format. The crash occurs because the function requires a keybagd/AKS session state structure that is only initialized in privileged daemon contexts (loginwindow, securityd, applekeystored).

## Crash Analysis

### Crash Details
- **Signal:** SIGSEGV (signal 11, exit code 139)
- **Fault address:** 0x00000000000120a8 (constant across all tests)
- **Location:** `_MKBVerifyPasswordWithContext + 204` → `CFDataGetBytePtr` → `CF_IS_OBJC`
- **Root cause:** NULL pointer + 0x120a8 offset dereference in global keybag state structure

### Call Chain (from crash report)
```
CF_IS_OBJC + 12                           (CoreFoundation)
CFDataGetBytePtr + 32                     (CoreFoundation)
_MKBVerifyPasswordWithContext + 204       (MobileKeyBag)
main                                      (test tool)
```

### Interpretation
At +60, `_MKBVerifyPasswordWithContext` calls `should_use_memento(context_dict)` which returns 0 (memento not supported). Then at +204, the function attempts to read password bytes via `CFDataGetBytePtr`, but the object it's reading is at address 0x120a8 — which is a field at offset 0x120a8 in a global structure whose base pointer is NULL.

This global structure is the **keybag session state**, initialized only when:
1. A keybagd XPC connection is established
2. The process has appropriate entitlements for keybag operations
3. An AKS (Apple Key Store) keybag handle is acquired

## Testing Methodology

### Context Dictionary Keys Tested (28 variants)
All crash with SIGSEGV at the same address:
- Empty dict, `MementoEnabled`, `useMemento`, `shouldUseMemento`, `kMKBOptionUseMementoBlob`
- `AuthenticationType`, `AuthType`, `authentication_type`
- `PasscodeType`, `passcodeType`, `kPasscodeType`
- `keybag`, `KeyBagHandle`, `handle`, `bag_id`, `aks_handle`
- `uid`, `UserID`, `user_id`, `kMKBOptionUserID`
- Various combinations of the above
- NULL context (same crash)

### Password Formats Tested (15 variants)
All crash identically:
- NULL, empty (0 bytes), 1-8 bytes, 32/64/256 bytes
- ASCII digits, UTF-8 strings, binary zeros, boundary values

### Alternative Function Signatures Tested
- Reversed args (password, context) — crashes with `[NSConstantDictionary bytes]` = wrong type
- 3-arg variant (handle, context, password) — same crash
- Confirmed correct signature: `(CFDictionaryRef context, CFDataRef password)`

### `should_use_memento` Analysis
From crash trace of reversed-args test:
```
[__NSCFData objectForKey:]: unrecognized selector
  at should_use_memento + 32
  at _MKBVerifyPasswordWithContext + 60
```
`should_use_memento` calls `[context objectForKey:@"..."]` at +32. It checks for a memento-related key in the context dictionary. When memento is not supported (macOS), it returns 0, and execution continues to the keybag state access at +204.

## Related Functions — Working from Unprivileged

| Function | Returns | Notes |
|----------|---------|-------|
| MKBGetDeviceConfigurations | Full passcode policy dict | MaxUnlockAttempts=10, GracePeriod=300, BackOffDelay=5 |
| MKBGetDeviceLockStateInfo | Lock state + failed attempts | ls=0, fa=0, state=100663316, boff=0 |
| MKBKeyBagMementoIsSupported | 0 (not supported) | macOS doesn't use memento blobs |
| MKBKeyBagMementoGetBlobState | -2 (error) | No memento on macOS |

## Related Functions — Crash from Unprivileged

| Function | Crash | Root Cause |
|----------|-------|------------|
| MKBVerifyPasswordWithContext | SIGSEGV at 0x120a8 | NULL keybag state |
| MKBVerifyACMPasswordWithContext | SIGSEGV | Same root cause |
| MKBDeviceSetGracePeriod | SIGSEGV | NULL pointer in framework |
| MKBGetPolicyStatus | SIGSEGV | NULL pointer |
| MKBKeyBagGetAKSHandle | SIGSEGV | Needs AKS session |

## Verdict

**NOT EXPLOITABLE.** MKBVerifyPasswordWithContext requires an initialized keybag session state structure that only exists in privileged daemon processes. The function crashes before reaching any password verification logic. No context dictionary keys can bypass this requirement because the crash occurs AFTER the context dict processing (should_use_memento), in the keybag state access code.

The info leak via MKBGetDeviceConfigurations/MKBGetDeviceLockStateInfo remains valid (documented in Phase 11.3).

## Artifacts
- `tools/custom/aks-probe/mkb_context_discovery.m` — Context key enumeration (fork-based)
- `tools/custom/aks-probe/mkb_verify_direct.m` — Direct context key tests (longjmp-based)
- `tools/custom/aks-probe/mkb_verify_pw_formats.m` — Password format boundary tests
- `tools/custom/aks-probe/mkb_verify_single.m` — Single-shot clean test
- `tools/custom/aks-probe/mkb_safe_info.m` — Safe info collection + analysis
