# LAContext Private Credential API — Unprivileged Probe Results

## Summary
Systematic probe of LocalAuthentication framework's 251 methods (30 credential, 21 auth) from an unprivileged process (UID 501). Key findings: biometric hash tracking, undocumented type 0 credential acceptance, extraction entitlement bypass for most types.

## Key Findings

### 1. Biometric Template Hash Disclosure (Privacy Issue)
**Any app can track biometric enrollment changes without TCC permission.**

- `evaluatedPolicyDomainState` returns 32-byte SHA-256 hash of enrolled biometric templates
- Hash: `6550b76ccf198a846f85928f63b83d1acc251e7369cea8db8228304b02a18486`
- Available via both deprecated API (`evaluatedPolicyDomainState`) and new API (`domainState.biometry.stateHash`)
- `biometryType=1` (TouchID) disclosed without TCC prompt
- Hash changes when fingerprints are added/removed — enables tracking biometric enrollment over time
- No entitlement, no TCC, no user prompt required
- **Impact**: App can detect when user adds/removes fingerprints, determine biometric type, and persist hash for tracking

### 2. Undocumented Type 0 Credential
- `setCredential(data, type:0)` succeeds from unprivileged
- Accepts 0-128 bytes (255 bytes fails — size limit)
- `isCredentialSet(0)` returns YES after set
- Context-local only — does NOT persist to other LAContext instances
- NOT same as type -1 (application password) — they are independent
- Cannot be read back via `credentialOfType(0)` (returns nil)
- Does not bypass authentication requirements — `evaluatePolicy` still requires user interaction
- `setCoreCredential(data, type:0)` also succeeds
- **Impact**: Low — context-local storage, no auth bypass

### 3. Extraction Entitlement Check Reveals Type Map
`_checkCredentialRequiresExtractionEntitlements:` exposed:
- Type -5: requires `com.apple.private.LocalAuthentication.ExtractCredential` entitlement
- Types -4 through 10: do NOT require extraction entitlement
- This means if credential extraction worked, most types would be extractable without private entitlements
- **Impact**: Low (extraction itself fails from unprivileged)

### 4. ACM Context Requires Daemon Session
- `ACMContextCreate` fails with -536870206 (`errACM`) from unprivileged
- All ACM functions (`ACMContextAddCredential`, `ACMContextVerifyPolicy`, `ACMContextGetData`) are present in runtime
- ACM requires coreauthd session context — standalone processes can't create one
- `ACMGlobalContextAddCredential` and `ACMGlobalContextVerifyPolicy` also found but inaccessible

### 5. CoreAuthentication XPC Services Properly Gated
All 9 coreauthd Mach services reject raw XPC (INTERRUPTED):
- `com.apple.CoreAuthentication.daemon`
- `com.apple.CoreAuthentication.daemon.libxpc`
- `com.apple.CoreAuthentication.daemon.EndpointProvider`
- `com.apple.LocalAuthentication.appassword`
- `com.apple.LocalAuthentication.aptouchid`
- `com.apple.LocalAuthentication.apd`
- `com.apple.LocalAuthentication.apctk`
- `com.apple.LocalAuthentication.AuthenticationHintsProvider`
- `com.apple.LocalAuthentication.RemoteUIHost`

Must use NSXPCConnection via LAContext framework (handles protocol negotiation).

### 6. LAContext Property Leaks
Without any authentication, LAContext exposes:
- `externalizedContext`: 16-byte context identifier (f3f35a2ab3f75207187a83a6e3d7f25f)
- `instanceId`: 10 (increments per context creation in process lifetime)
- `biometryType`: 1 (TouchID)
- `domainState.biometry.stateHash`: 32-byte biometric hash
- `domainState.companion.availableCompanions`: empty set (no paired Watch)

### 7. Policy Evaluation Map
Valid policies from unprivileged:
| Policy | Name | canEvaluate | Notes |
|--------|------|-------------|-------|
| 1 | BiometricsOnly | YES | TouchID enrolled |
| 2 | DeviceOwner | YES | Always available |
| 3 | BiometricsOrWatch | NO | No companion device |
| 4 | WatchOnly | YES | Interesting — no Watch paired but returns YES |
| 5+ | Unknown | CRASH | Throws NSInvalidArgumentException |

**Policy 4 (WatchOnly) returning YES without a paired Watch is unexpected.** May indicate different semantics on A18 Pro or a macOS 26 behavior change.

## Method Surface
- 251 total LAContext methods
- 30 credential-related
- 21 authentication-related
- 18 properties
- 1 protocol (NSSecureCoding)
- Key private methods: `setCoreCredential:type:error:`, `coreCredentialOfType:error:`, `_checkCredentialRequiresExtractionEntitlements:`, `setCredential:forProcessedEvent:credentialType:reply:`, `_decodeCredential:type:reply:`, `_encodeCredential:type:reply:`

## Security Assessment
- **Biometric hash tracking**: MEDIUM privacy issue — no user consent for fingerprint enrollment monitoring
- **Type 0 credential**: LOW — context-local, no persistence, no auth bypass
- **Extraction entitlement gap**: LOW — extraction itself blocked
- **XPC services**: PROPERLY GATED — raw messages rejected
- **Policy 4 behavior**: ANOMALOUS — needs further investigation

## Tools Built
- `tools/custom/lacontext-probe/lacontext_probe.m` — initial method enumeration and basic testing
- `tools/custom/lacontext-probe/lacontext_deep_probe.m` — deep credential, ACM, fingerprint hash, XPC testing

## Artifacts
- `artifacts/lacontext-probe/deep-probe-results.txt`
