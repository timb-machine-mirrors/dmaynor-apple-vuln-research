# coreauthd XPC Interface Enumeration

**Date:** 2026-04-22
**Binary:** `/System/Library/Frameworks/LocalAuthentication.framework/Support/coreauthd`
**PID (Neo):** 341 (root), 453 (dmaynor)
**Sandbox:** NONE -- confirmed no profile in /System/Library/Sandbox/Profiles, no embedded sandbox strings in binary

## Mach Services (8, not 7)

The LaunchDaemon plist registers **8** Mach services, not 7 as originally counted:

### Daemon (root, PID 341) -- com.apple.CoreAuthentication.daemon.plist

| # | Mach Service Name | Purpose (from strings) |
|---|---|---|
| 1 | `com.apple.CoreAuthentication.daemon` | Main daemon endpoint -- MainServiceListener |
| 2 | `com.apple.CoreAuthentication.daemon.EndpointProvider` | NSXPCListenerEndpoint vending for cross-process context transfer |
| 3 | `com.apple.CoreAuthentication.daemon.libxpc` | Low-level libxpc (C-API) interface |
| 4 | `com.apple.LocalAuthentication.apctk` | APTokenModuleListener -- CryptoTokenKit smart card auth |
| 5 | `com.apple.LocalAuthentication.apd` | APDaemonServiceListener -- daemon service bootstrap |
| 6 | `com.apple.LocalAuthentication.appassword` | APPasswordModuleListener -- password credential handling |
| 7 | `com.apple.LocalAuthentication.aptouchid` | APTouchIdModuleListener -- TouchID/biometric matching |
| 8 | `com.apple.LocalAuthentication.AuthenticationHintsProvider` | AuthenticationHintsProviderListener -- UI hint data |

### Agent (per-user, PID 453) -- com.apple.CoreAuthentication.agent.plist

Same binary runs as LaunchAgent with 3 additional services:

| # | Mach Service Name | Purpose |
|---|---|---|
| 1 | `com.apple.CoreAuthentication.agent` | Per-user agent endpoint |
| 2 | `com.apple.CoreAuthentication.agent.libxpc` | Per-user libxpc interface |
| 3 | `com.apple.LocalAuthentication.ap2` | AP2 module (password + token init) |

**Total: 11 Mach services across daemon + agent.**

## Entitlement Gating on Listeners

Strings confirm **all module listeners check entitlements** before accepting connections:

- `APDaemonServiceListener rejected a new connection due to missing entitlement: %{public}@`
- `APPasswordModuleListener rejected a new connection due to missing entitlement: %{public}@`
- `APTokenModuleListener rejected a new connection due to missing entitlement: %{public}@`
- `APTouchIdModuleListener rejected a new connection due to missing entitlement: %{public}@`
- `Client rejected due to missing entitlement: %{public}@`
- `Caller is missing '%@' entitlement.`

**However:** `MainServiceListener has accepted a new connection: %{public}@ hash:%x` -- the main listener (service #1) does NOT show an entitlement rejection string. This suggests `com.apple.CoreAuthentication.daemon` may accept connections from any process, with policy checks happening at the method level instead.

## Entitlements Held by coreauthd

### Keystore / SEP / WVEK (critical)

| Entitlement | Significance |
|---|---|
| `com.apple.apfs.wvek` | **WVEK access** -- Volume Encryption Key operations |
| `com.apple.keystore.access-keychain-keys` | Direct keychain key access via AppleKeyStore |
| `com.apple.keystore.device` | Device keystore operations |
| `com.apple.keystore.device.verify` | SEP device verification |
| `com.apple.keystore.filevault` | FileVault keystore operations |
| `com.apple.private.applekeystored` | Private keystored client |

### IOKit User Clients

| Entitlement | Significance |
|---|---|
| `com.apple.security.iokit-user-client-class: AppleCredentialManagerUserClient` | Direct ACM kernel interface |
| `com.apple.security.iokit-user-client-class: AppleKeyStoreUserClient` | Direct AKS kernel interface |

### Biometric / Auth

| Entitlement | Significance |
|---|---|
| `com.apple.private.biometrickit.allow-match` | Biometric match operations |
| `com.apple.private.CoreAuthentication.SPI` | Core auth SPI access |
| `com.apple.private.LocalAuthentication.EndpointProvider` | Endpoint vending |
| `com.apple.private.LocalAuthentication.UI` | Auth UI presentation |
| `com.apple.private.LocalAuthentication.StatusDump` | Status dump (debug?) |

### Credential Manager (SecureStore / PSSO)

| Entitlement | Significance |
|---|---|
| `com.apple.private.applecredentialmanager.allow` | Base ACM access |
| `com.apple.private.applecredentialmanager.nonautodisposablecontext.allow` | Persistent credential contexts |
| `com.apple.private.applecredentialmanager.oti.config.allow` | OTI config |
| `com.apple.private.applecredentialmanager.securestore.allow` | SecureStore access |
| `com.apple.private.applecredentialmanager.securestore.PSSO.allow` | Platform SSO secure store |
| `com.apple.private.applecredentialmanager.securestore.macbuddy.allow` | MacBuddy secure store |
| `com.apple.private.applecredentialmanager.securestore.upp.config.allow` | UPP config |

### Other Notable

| Entitlement | Significance |
|---|---|
| `com.apple.private.intelligenceplatform.client-identifier` | Apple Intelligence integration |
| `com.apple.private.trac.bridge.allow` | TRAC bridge (trust?) |
| `com.apple.private.network.intcoproc.restricted` | Internal coprocessor network |
| `com.apple.sharing.DeviceDiscovery` | Device discovery for unlock |
| `com.apple.private.sharing.unlock-manager` | Continuity Unlock management |
| `com.apple.private.lasecureio.remote` | Secure IO for Touch Bar |
| `com.apple.ahp` | Authentication Hints Provider |
| `com.apple.private.hid.client.event-monitor` | HID event monitoring |
| `com.apple.security.exception.mach-lookup.global-name` | Can talk to `com.apple.backlightd`, `com.apple.biome.access.user` |

## XPC Protocol Methods (from strings)

### Context Management
- `connectFromCaller:token:senderAuditTokenData:reply:`
- `connectToContextWithUUID:callback:clientId:token:senderAuditTokenData:reply:`
- `cancelServicesForContextID:`
- `tokenForTransferFromCaller:reply:`
- `allowTransferFromCaller:receiverAuditTokenData:reply:`
- `allowTransferToProcess:receiverAuditTokenData:reply:`

### Policy Evaluation
- `evaluatePolicy:options:uiDelegate:reply:`
- `evaluateACL:operation:options:uiDelegate:reply:`
- `evaluateRequest:uiDelegate:reply:`
- `evaluateAccessControl:aksOperation:options:error:`

### Credential Operations
- `setCredential:type:options:reply:`
- `setCredential:forProcessedEvent:credentialType:reply:`
- `credentialOfType:reply:`
- `credentialOfType:originator:reply:`
- `isCredentialSet:reply:`
- `credentialEncodingSeedWithReply:`
- `credentialsUUIDWithReply:`
- `checkCredentialSatisfied:policy:reply:`

### User/Password Management
- `authenticateUser:domain:targetDisk:contextRef:reply:`
- `authenticateUser:targetDisk:reply:`
- `changePasswordForUser:to:reply:`
- `resetPasswordForUser:authorizer:targetDisk:reply:`
- `resetPasswordForUser:recoveryCredential:reply:`
- `resetAllPasswords:targetDisk:reply:`
- `resetPasswordWithHashForUser:reply:`
- `verifyPassword:error:`
- `verifyPasscode:`
- `generatePassword:`
- `deletePasswordHintForUserWithUUID:reply:`
- `fetchPasswordHintForUserWithUUID:reply:`
- `storePasswordHintForUserWithUUID:passwordHint:reply:`

### SEP Bootstrap
- `bootstrapSEP:reply:`
- `bootstrapSEPWhenPossible:reply:`
- `bootstrapSEPWithUID:reply:`
- `verifySEP:reply:`
- `verifySEPWithReply:`

### FileVault
- `verifyFileVaultUser:volumeUuid:options:reply:`
- `registerUserForKeybag:authorization:reply:`

### TouchID
- `takeTouchIdAssertionWithReason:reply:`
- `dropTouchIdAssertionWithReason:reply:`
- `prearmTouchIdWithReply:`

### Recovery Key
- `addRecoveryKey:authorizer:reply:`
- `createUser:authorizer:reply:`
- `createUser:recoveryCredential:reply:`

### Service Internal
- `bootstrapServiceWithType:clientConnection:completionHandler:`
- `bootstrapSessionServiceType:clientID:clientConnection:completionHandler:`
- `registerService:identifier:`

## Linked Frameworks (attack surface)

- `LocalAuthenticationCore.framework` (private)
- `LocalAuthenticationCredentialServices.framework` (private)
- `MobileKeyBag.framework` (private -- keybag operations)
- `IOKit.framework` (AppleKeyStore/ACM user clients)
- `Security.framework`
- `DaemonUtils.framework` / `SharedUtils.framework` / `MechanismBase.framework` / `ModuleBase.framework` (LA internal)
- Soft-links: `CryptoTokenKit.framework`

## Mechanism/Module Plugins (loaded at runtime)

- `MechPasscode.bundle` -- passcode authentication
- `MechPushButton.bundle` -- push button (Watch unlock?)
- `MechTouchId.bundle` -- TouchID biometric
- `MechWatch.bundle` -- Apple Watch proximity unlock
- `ModuleACM.bundle` -- Apple Credential Manager kernel interface

## lsof Observations

Two instances running:
- **PID 341** (root) -- daemon instance, loaded ModuleACM
- **PID 453** (dmaynor) -- agent instance, loaded ModuleACM + MechPasscode + MechWatch

No open network sockets. No open files beyond standard (null stdio, dyld cache, ICU data, logging plist cache).

## Air Comparison (M5, 10.10.10.11)

**Identical configuration.** Same binary path, same 8 daemon Mach services, same entitlements (truncated at 50 lines but matching). Same plist structure. No platform-specific divergence detected.

## Key Findings

### 1. NOT 7 services -- it's 11 total (8 daemon + 3 agent)
The original audit counted 7. The daemon actually registers **8** Mach services, and the same binary also runs as an agent with **3 more**.

### 2. NO SANDBOX -- confirmed
No sandbox profile exists anywhere. No embedded sandbox strings. This is a root daemon with direct AppleKeyStore and AppleCredentialManager kernel user client access, WVEK entitlement, and NO confinement.

### 3. Main service likely accepts unprivileged connections
The `MainServiceListener` does not show entitlement checking in its acceptance path (no "rejected" string). The module-specific listeners (apd, appassword, aptouchid, apctk) all check entitlements. This means `com.apple.CoreAuthentication.daemon` is likely the entry point that any app using LAContext reaches -- policy evaluation happens at the method/credential level, not at connection time.

### 4. Attack surface through LAContext (public API)
Any app can call `LAContext.evaluatePolicy()` which connects to `com.apple.CoreAuthentication.daemon`. The daemon then:
- Talks to AppleKeyStore via IOKit user client
- Talks to AppleCredentialManager via IOKit user client
- Can bootstrap SEP
- Can access WVEK
- Can manage FileVault credentials
- Can manage user passwords

### 5. Context transfer mechanism is interesting
The `tokenForTransferFromCaller:`, `allowTransferToProcess:`, `connectToContextWithUUID:` methods suggest authentication contexts can be transferred between processes. The audit token validation (`isReceiver:allowedToConnectWithServerToken:senderAuditTokenData:`) is the gate. A confused deputy here could allow context hijacking.

### 6. Password reset without old password?
`resetPasswordWithHashForUser:reply:` and `resetAllPasswords:targetDisk:reply:` are exposed methods. These likely require specific entitlements or authorization, but their existence on an unsandboxed root daemon is notable.

### 7. Intelligence Platform integration
`com.apple.private.intelligenceplatform.client-identifier: com.apple.coreauthd` with read-write access to `LocalAuthentication.UI.Dialogs` analytics stream. This is a data flow from the auth system into Apple Intelligence infrastructure.
