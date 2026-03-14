# LAContext Policy 4 (WatchOnly) — canEvaluatePolicy Returns YES Without Watch

## Summary
`LAContext.canEvaluatePolicy:4` (DeviceOwnerAuthenticationWithWatch) incorrectly returns YES on a MacBook Neo with no paired Apple Watch. This is a logic bug in the policy availability check — Policy 3 (BiometricOrWatch) correctly returns NO with "No companion device discovered", but Policy 4 (WatchOnly) skips this check. The bug is not directly exploitable because `evaluatePolicy:4` still requires actual Watch interaction.

## Findings

### Policy Availability Matrix (No Watch Paired)

| Policy | Name | canEvaluatePolicy | Expected |
|--------|------|-------------------|----------|
| 1 | BiometricOnly | YES | YES (TouchID enrolled) |
| 2 | BiometricOrPasscode | YES | YES |
| 3 | BiometricOrWatch | NO (err -11) | NO (correct) |
| 4 | WatchOnly | **YES** | **NO (bug)** |
| 5+ | Unknown | EXCEPTION | N/A |

### Policy 4 evaluatePolicy Results

- With `interactionNotAllowed=YES`: returns error -1004 "User interaction required"
- Without interactionNotAllowed: TIMEOUT (attempts to show Watch confirmation UI that can never complete)

### Companion State
```
LADomainStateCompanion:
  availableCompanions: {()}     ← empty set
  stateHash: (null)             ← no companion data
  companionType 0-5 hash: nil   ← no Watch of any type
```

### Credential Injection
- `setCredential:type:0` (undocumented type) accepts arbitrary data from unprivileged
- Credential types 1-3 throw "Unknown credential type" exception
- Credential injection does NOT influence canEvaluatePolicy results for any policy
- Type 0 credential is context-local only (no persistent effect)

### Security Impact
**LOW**: The `canEvaluatePolicy` bug could mislead apps into offering Watch-only auth as an option when no Watch exists, but:
1. `evaluatePolicy:4` never returns success without actual Watch interaction
2. No bypass of actual authentication
3. No privilege escalation

Apps that use `canEvaluatePolicy:4` to decide whether to show Watch auth UI would incorrectly show it, leading to a broken UX (user sees Watch auth option but it can never succeed).

### Root Cause Analysis
Policy 3 (BiometricOrWatch) calls into companion device discovery and correctly returns error code -11 (LAErrorWatchNotAvailable) when no Watch is paired. Policy 4 (WatchOnly) appears to skip this companion availability check in `canEvaluatePolicy`, only checking if the device supports Watch-based auth in general (which MacBooks with Secure Enclave do).

The fix would be to add the same companion availability check in Policy 4's `canEvaluatePolicy` path that Policy 3 already has.

### Biometric Hash Side-Channel (Confirmed from Phase 17.1)
- `domainState.biometry.stateHash`: 32-byte SHA-256 of enrolled fingerprint template
- Hash: `6550b76ccf198a846f85928f63b83d1acc251e7369cea8db8228304b02a18486`
- Stable identifier across all apps, no TCC required
- Changes only on fingerprint add/remove

## Tools
- `lacontext_policy4_probe.m` — comprehensive policy, credential, and companion state analysis
