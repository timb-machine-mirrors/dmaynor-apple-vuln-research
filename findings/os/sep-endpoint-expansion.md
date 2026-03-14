# SEP Endpoint Expansion — Beyond AppleKeyStore

## Summary
12 SEP endpoints identified via IORegistry walk. Most are not directly accessible from unprivileged. Key findings: AppleBiometricServices UserClient opens but all selectors gated (0xe00002c7), AppleCredentialManager leaks full TRM (Touch Requirement Manager) authentication state via IORegistry properties, SEP key generation and signing works from unprivileged via Security.framework, DCDevice attestation supported.

## SEP Endpoint Map (12 endpoints)

| Endpoint | Tag | Child Service | Function |
|----------|-----|---------------|----------|
| cntl | Control | - | SEP control plane |
| hibe | Hibernate | HibernationService | Hibernate key management |
| stac | Accessory | AppleTrustedAccessoryManager | MFi accessory authentication |
| xars | XART-S | AppleSEPXARTService | Anti-Replay Token (static) |
| xarm | XART-M | AppleSEPXARTService | Anti-Replay Token (mutable) |
| pnon | Person/None | - | Personal nonce generation |
| hdcp | HDCP | AppleSEPHDCPManager | HDCP key management |
| sbio | Biometric | AppleMesaSEPDriver | Touch ID / biometric processing |
| skdl | KDL | CoreKDLDriver | Key Destruction Log |
| sse | SSE | AppleSSE | Secure Storage Engine |
| scrd | Credential | - | Credential storage |
| sks | SKS | - | Secure Key Store |

## IOKit Service Accessibility

| Service | Opens from Unprivileged | Selectors |
|---------|------------------------|-----------|
| AppleSEPManager | NO (Error) | - |
| AppleFDEKeyStore | YES (type 0) | 2 SUCCESS, 30 other (already documented Phase 15.2) |
| AppleBiometricServices | YES (type 0) | 0 SUCCESS, 63 × 0xe00002c7 (NotOpen/init-gated) |
| AppleSSE | NO (Error) | - |
| AppleCredentialManager | NO (Error, all 8 types) | - |
| ExclaveSEPManagerProxy | NO (0xe00002c7) | - |
| AppleMesaSEPDriver | NO (0xe00002c7) | - |

## Key Findings

### 1. AppleCredentialManager TRM State Leak (IORegistry)
Full Touch Requirement Manager state readable without entitlements:
- `TRM_PolicyTimeout: 604800` (7 days until re-auth required)
- `TRM_GracePeriodTimeout: 259200` (3 days grace period)
- `TRM_GracePeriodReason: 2`
- `TRM_UnlockedPeriodTimeout: 86400` (24h unlocked window)
- `TRM_DeviceLocked: NO` (device lock state)
- `TRM_CacheMissCount: 0` / `TRM_CacheMissThreshold: 5` (failed auth tracking)
- `TRM_ConfigProfile: 2` / `TRM_EffectiveConfigProfile: 2`
- `HIDRM_PolicyEnabled: NO`
- `ACMTRMStore_AnalyticsSave/Load: <400 bytes>` (analytics data blobs)

**Security Impact**: Attackers can determine:
- Whether device is locked
- How long until authentication re-requirement
- Failed authentication attempt count vs threshold
- Whether grace period is active

### 2. AppleBiometricServices — Opens but Gated
- UserClient class: `AppleBiometricServicesUserClient`
- Opens type 0 from unprivileged
- All 64 selectors return 0xe00002c7 (not open/init-gated)
- Sel 0 returns 0xe00002c2 (Error) — likely init method
- Provider: AppleMesaSEPDriver (Touch ID)
- Cannot reach biometric operations from unprivileged

### 3. SEP Key Generation — Works from Unprivileged
- `SecKeyCreateRandomKey(kSecAttrTokenIDSecureEnclave)`: SUCCESS
- Generates P-256 ECDSA keys inside Secure Enclave
- Public key: 65 bytes (uncompressed P-256 point)
- Signing: SUCCESS (71-byte ECDSA signature)
- Keys are ephemeral (not stored in keychain without kSecAttrIsPermanent=true)
- This is by-design — apps use SE for Passkeys, CryptoKit, etc.

### 4. Device Attestation
- `DCDevice.isSupported: YES`
- `DCAppAttestService`: NOT FOUND (needs DeviceCheck entitlement)
- DeviceCheckInternal.framework loads from unprivileged
- Actual attestation requires App Attest entitlement

### 5. SEP Manager Properties
- `sep-booted: YES`
- `HasXART: YES` (Anti-Replay Token support)
- `SEPCameraDisable: NO`
- NVMeSEPNotifier present (SSD key management via SEP)

## SEP Endpoint Children Detail
- **HibernationService**: Manages FileVault keys during hibernate
- **AppleTrustedAccessoryManager**: MFi authentication (already probed via AppleAuthCP)
- **AppleSEPXARTService** (2 instances): Anti-Replay Tokens prevent rollback attacks
- **AppleSEPHDCPManager**: HDCP key hierarchy for external displays
- **CoreKDLDriver**: Key Destruction Log — ensures key deletion is persistent
- **AppleSSE**: Secure Storage Engine — backed by NAND storage in SEP

## Security Assessment
- **TRM state leak**: LOW-MEDIUM — reveals authentication timing policy, useful for social engineering (know when grace period expires) but doesn't bypass authentication
- **BiometricServices**: NOT exploitable from unprivileged (fully gated)
- **SEP key generation**: By design, not a vulnerability
- **Endpoint isolation**: GOOD — all 12 endpoints properly isolated, no direct access from unprivileged beyond AKS/FDEKeyStore

## Tools
- `tools/custom/sep-probe/sep_endpoint_probe.m` — comprehensive SEP probe
- `artifacts/sep-probe/sep-endpoint-probe-results.txt` — full output
