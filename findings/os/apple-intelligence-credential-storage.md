# Apple Intelligence External Partner Credential Storage

**Date:** 2026-03-12
**Phase:** 5.2 Apple Intelligence IPC Deep Dive
**Target:** Mac17,5 (J700AP), Apple A18 Pro (t8140), macOS 26 Tahoe

---

## Summary

Apple Intelligence stores external AI partner credentials in the **macOS Data Protection Keychain**, backed by the **Secure Enclave (SEP)** via `AppleKeyStoreUserClient`. Currently, the **only registered partner is OpenAI/ChatGPT** (`com.apple.openai.chatgpt`). Credentials are **not stored on disk** — only in the hardware-backed keychain. Access is restricted to 3 specific Apple binaries.

---

## Architecture

### Storage Backend

- **`KeychainStore`** struct in `GenerativeModelsFoundation.framework` (inside dyld shared cache)
- Three operations: `readData`, `writeData`, `deleteData`
- Each takes an `AccessGroup` enum and string key
- **`AccessGroup` enum** has exactly 2 cases:
  - `.openai` → raw value `com.apple.openai`
  - `.openaiXcode` → raw value `com.apple.openai.xcode`
- **`SecurityLevel` enum** maps to iOS/macOS Data Protection classes:
  - `classAValueAvailableWhenUnlocked` — accessible only when device unlocked
  - `classBValueAvailableAfterFirstUnlock` — accessible after first unlock
  - Both have `ThisDeviceOnly` variants preventing iCloud Keychain sync

### XPC Service

- **Mach service:** `com.apple.generativeexperiences.ExternalPartnerCredentialStorage`
- **Host:** `generativeexperiencesd`
- **XPC class:** `ExternalPartnerCredentialStorageXPCService` (conforms to `ProactiveDaemonSupport.XPCService`)
- **Entitlement check:** enforced via static `entitlementName` property on connecting clients
- **Audit trail:** every XPC call includes optional `auditID: UInt32?` parameter
- **Error type typo:** `ExternalParterCredentialStorageError.incorrectEntitlements` (note: "Parter" not "Partner")

### Access Control

**Only 3 binaries have `com.apple.openai` keychain-access-group:**

| Binary | Role | Additional Groups |
|--------|------|-------------------|
| `generativeexperiencesd` | Service host | `com.apple.openai.xcode`, `com.apple.private.system-keychain` |
| `assistantd` | Siri assistant daemon | — |
| `GenerativeAssistantExtension.appex` | Siri partner LLM extension | — |

### Sandbox Protections

`generativeexperiencesd` sandbox (`com.apple.GenerativeFunctions.generativeexperiencesd.sb`):
- `deny default`, no dynamic code generation
- Explicit Mach lookup allowances for:
  - `com.apple.securityd`
  - `com.apple.securityd.systemkeychain`
- `iokit-open AppleKeyStoreUserClient` — **SEP access** for Data Protection key operations
- `com.apple.accountsd.accountmanager` — Apple Account integration

### Partner Configuration

From `GenerativePartnerService.framework/Resources/ProviderDeclarations.plist`:

| Field | Value |
|-------|-------|
| Provider ID | `com.apple.openai.chatgpt` |
| Sign-in required | **No** (`signInOptional: true`) |
| AMS bag config | `chatgpt-config` (Apple Media Services OAuth) |
| Associated app | `com.openai.chat` |
| Image Playground latency | ~60 seconds |

---

## Security Assessment

### Strengths

1. **SEP-backed credentials**: `AppleKeyStoreUserClient` confirms hardware key hierarchy protection, not just software encryption
2. **No on-disk storage**: `/private/var/db/AppleIntelligencePlatform/` exists but is empty (used for availability, not credentials)
3. **Narrow access group**: Only 3 Apple-signed platform binaries can access `com.apple.openai` keychain
4. **deny-default sandbox**: `generativeexperiencesd` has restrictive sandboxing
5. **Audit trail**: XPC calls include audit ID for tracking

### Weaknesses / Research Notes

1. **signInOptional=true**: OpenAI functionality works without user authentication, meaning the system may issue/store credentials automatically
2. **No token refresh mechanism found**: No refresh/revoke/expire symbols exist in `GenerativeModelsFoundation`. Token lifecycle may be managed by AMS bag configuration or handled within OpenAI SDK at application layer — or tokens may be long-lived
3. **Mutable entitlement check**: The XPC service's `entitlementName` is a mutable static property (has a setter). Code execution within `generativeexperiencesd` could modify the entitlement check — though platform binary signing + sandbox make this impractical without a kernel vuln
4. **Only 1 partner currently**: Architecture supports multiple partners but only OpenAI is registered. As more partners are added, the trust surface expands
5. **AMS bag dependency**: OAuth flow goes through Apple Media Services — AMS compromise would affect credential issuance

### Priority Attack Vectors

| Priority | Vector | Approach |
|----------|--------|----------|
| **P2** | XPC entitlement bypass | Fuzz `ExternalPartnerCredentialStorage` XPC interface from unprivileged process |
| **P2** | AMS OAuth flow interception | Man-in-the-middle the AMS bag configuration flow |
| **P3** | Keychain group expansion | Monitor for new binaries gaining `com.apple.openai` group in future updates |
| **P3** | Token extraction via coredump | If `generativeexperiencesd` can be crashed, check if coredump contains decrypted tokens |

---

## SIP Blocks

None — all analysis performed from userspace.
