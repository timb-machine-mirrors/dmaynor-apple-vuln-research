# userauthd NSXPC Protocol Reverse Engineering

**Date:** 2026-04-15
**Target:** MacBook Neo (A18 Pro), macOS 26.4.1 (25D2140)
**Task:** VS66.1 — Extract and test userauthd XPC protocol from unprivileged

## Architecture Discovery

The LocalAuthentication daemon infrastructure is a **three-tier** system:

### Process Architecture
| Process | Type | Runs As | Service Name | Sandbox |
|---------|------|---------|--------------|---------|
| `userauthd` | LaunchDaemon | root | `com.apple.LocalAuthentication.userauthd` | **NONE** |
| `coreauthd` (daemon) | LaunchDaemon | root | `com.apple.CoreAuthentication.daemon` + 6 sub-services | Unknown |
| `coreauthd` (agent) | LaunchAgent | user (501) | `com.apple.CoreAuthentication.agent` + 2 sub-services | Unknown |
| `coreautha` | LaunchAgent (UI) | user (501) | (via agent) | Unknown |

### Connection Flow
```
App → LAContext → LAClient → NSXPCConnection → coreauthd (agent, pid 1018)
                                                  ↓ (delegates sensitive ops)
                                              coreauthd (daemon, root)
                                                  ↓ (user database ops)
                                              userauthd (root, NO SANDBOX)
```

**Key Finding:** LAContext does NOT connect to `userauthd` directly. It connects to `com.apple.CoreAuthentication.agent` (per-user LaunchAgent running `coreauthd`). The agent uses the `LADaemonXPC` protocol. `userauthd` uses a separate `LACUserAuthDaemonXPC` bootstrap protocol.

## Protocols Extracted (via ObjC Runtime Introspection)

### 1. LACUserAuthDaemonXPC (userauthd bootstrap)
```objc
@protocol LACUserAuthDaemonXPC <NSObject>
- (void)bootstrapSessionServiceType:(id)type completionHandler:(void (^)(id, NSError *))handler;
@end
```
- **Connection:** Succeeds from unprivileged
- **All service types tested return:** `com.apple.LocalAuthentication.UserErrorDomain error 1`
- Service types tested: biometry, companion, passcode, password, empty, default, user, auth, controller, credential, authorization, keybag, keychain, login, watch

### 2. LADaemonXPC (CoreAuthentication.agent main protocol)
```objc
@protocol LADaemonXPC <LACAgentProxyRegistering>
- (void)notifyEvent:(long long)event options:(id)options reply:(void (^)(id, NSError *))reply;
- (void)prearmTouchIdWithReply:(void (^)(NSError *))reply;
- (void)bootstrapSEPWithUID:(unsigned int)uid reply:(void (^)(NSError *))reply;
- (void)bootstrapSessionServiceType:(id)type serviceClientID:(id)clientID completionHandler:(void (^)(id, NSError *))handler;
- (void)connectToContextWithUUID:(id)uuid callback:(id)callback clientId:(unsigned long long)clientId token:(id)token senderAuditTokenData:(id)auditData reply:(void (^)(id, NSError *))reply;
- (void)connectToExistingContext:(id)context callback:(id)callback clientId:(unsigned long long)clientId flags:(long long)flags reply:(void (^)(id, NSError *))reply;
- (void)dumpStatusWithCompletion:(void (^)(id, NSError *))completion;
- (void)verifySEPWithReply:(void (^)(id, NSError *))reply;
@end
```

### 3. LACUserServiceXPC (user management — 38 methods)
```objc
@protocol LACUserServiceXPC
// READ operations
- (void)fetchUsersInTargetDisk:(id)disk reply:(void (^)(id, NSError *))reply;
- (void)fetchUIDForUserWithUUID:(id)uuid reply:(void (^)(id, NSError *))reply;
- (void)fetchPasswordHintForUserWithUUID:(id)uuid reply:(void (^)(id, NSError *))reply;
- (void)fetchRecoveryKeysInTargetDisk:(id)disk reply:(void (^)(id, NSError *))reply;
- (void)checkExistsUserWithUUID:(id)uuid targetDisk:(id)disk reply:(void (^)(id, NSError *))reply;
- (void)checkExistsOTIForUserWithUUID:(id)uuid targetDisk:(id)disk reply:(void (^)(id, NSError *))reply;
- (void)checkOwnershipStatusForTargetDisk:(id)disk reply:(void (^)(id, NSError *))reply;
- (void)lockStateForUserWithUUID:(id)uuid sessionID:(unsigned int)sid reply:(void (^)(id, NSError *))reply;
- (void)lockoutStateForUserWithUUID:(id)uuid reply:(void (^)(id, NSError *))reply;
- (void)lockoutStateForUserWithUUID:(id)uuid domain:(long long)domain reply:(void (^)(id, NSError *))reply;

// WRITE/AUTH operations (HIGH SEVERITY if accessible)
- (void)createUser:(id)user authorizer:(id)auth reply:(void (^)(id, NSError *))reply;
- (void)createUser:(id)user recoveryCredential:(id)cred reply:(void (^)(id, NSError *))reply;
- (void)createUser:(id)user identityCreationPolicy:(long long)policy reply:(void (^)(id, NSError *))reply;
- (void)createUserWithHash:(id)hash identityCreationPolicy:(long long)policy reply:(void (^)(id, NSError *))reply;
- (void)deleteUserWithUUID:(id)uuid reply:(void (^)(id, NSError *))reply;
- (void)changePasswordForUser:(id)user to:(id)newPw reply:(void (^)(id, NSError *))reply;
- (void)resetPasswordForUser:(id)user authorizer:(id)auth targetDisk:(id)disk reply:(void (^)(id, NSError *))reply;
- (void)resetPasswordForUser:(id)user recoveryCredential:(id)cred reply:(void (^)(id, NSError *))reply;
- (void)resetAllPasswords:(id)passwords targetDisk:(id)disk reply:(void (^)(id, NSError *))reply;
- (void)resetPasswordWithHashForUser:(id)user reply:(void (^)(id, NSError *))reply;
- (void)loginUser:(id)user sessionID:(unsigned int)sid targetDisk:(id)disk reply:(void (^)(id, NSError *))reply;
- (void)logoutSessionID:(unsigned int)sid reply:(void (^)(id, NSError *))reply;
- (void)lockSessionID:(unsigned int)sid reply:(void (^)(id, NSError *))reply;
- (void)unlockUser:(id)user sessionID:(unsigned int)sid reply:(void (^)(id, NSError *))reply;
- (void)authenticateUser:(id)user targetDisk:(id)disk reply:(void (^)(id, NSError *))reply;
- (void)authenticateUser:(id)user domain:(long long)domain targetDisk:(id)disk reply:(void (^)(id, NSError *))reply;
- (void)authenticateUser:(id)user targetDisk:(id)disk contextRef:(id)ctx reply:(void (^)(id, NSError *))reply;
- (void)authenticateUser:(id)user domain:(long long)domain targetDisk:(id)disk contextRef:(id)ctx reply:(void (^)(id, NSError *))reply;
- (void)addRecoveryKey:(id)key reply:(void (^)(id, NSError *))reply;
- (void)addRecoveryKey:(id)key authorizer:(id)auth reply:(void (^)(id, NSError *))reply;
- (void)addRecoveryKey:(id)key authorizerKey:(id)authKey reply:(void (^)(id, NSError *))reply;
- (void)removeRecoveryKey:(id)key externalDataUUID:(id)uuid reply:(void (^)(id, NSError *))reply;
- (void)storePasswordHintForUserWithUUID:(id)uuid passwordHint:(id)hint reply:(void (^)(id, NSError *))reply;
- (void)deletePasswordHintForUserWithUUID:(id)uuid reply:(void (^)(id, NSError *))reply;
- (void)transferOwnershipFromUser:(id)from toExistingUser:(id)to targetDisk:(id)disk reply:(void (^)(id, NSError *))reply;
- (void)transferOwnershipFromUser:(id)from toNewRecoveryKey:(id)key targetDisk:(id)disk reply:(void (^)(id, NSError *))reply;
- (void)updateUserRegistryConfig:(id)config reply:(void (^)(id, NSError *))reply;
@end
```

### 4. LAContextXPC (context evaluation — composed of sub-protocols)
```
LAContextXPC
  ├── LACContextExternalizingXPC (authMethodWithReply, externalizedContextWithReply)
  ├── LAContextPropertiesProt (serverPropertyForOption, setServerPropertyForOption)
  ├── LAContextClientEvaluationProt (13 methods — policy evaluation, credentials, ACL)
  ├── LAContextEventFeedbackProt (6 methods — retry, fail, pause, reset, coaching)
  └── LACRemoteContext (evaluatePolicy:options:uiDelegate:reply:)
```

### 5. LAAuthenticationProviderDaemonProtocol (keybag operations)
```objc
@protocol LAAuthenticationProviderDaemonProtocol
- (void)registerUserForKeybag:(unsigned int)uid authorization:(struct{char[32]})auth reply:(void (^)(id, NSError *))reply;
- (void)removeSecrets:(unsigned int)uid reply:(void (^)(id, NSError *))reply;
- (void)unlockKeybagDirect:(unsigned int)uid secret:(id)secret reply:(void (^)(id, NSError *))reply;
- (void)unlockKeybagIndirect:(unsigned int)uid secret:(id)secret reply:(void (^)(id, NSError *))reply;
- (void)updateUserSecret:(unsigned int)uid moduleId:(id)mid secret:(id)secret reply:(void (^)(id, NSError *))reply;
- (void)userSecret:(unsigned int)uid moduleId:(id)mid reply:(void (^)(id, NSError *))reply;
- (void)version:(void (^)(id, NSError *))reply;
@end
```

## Accessibility Test Results

### Via LAContext → CoreAuthentication.agent (user-space daemon)

| Method | Accessible? | Result |
|--------|-------------|--------|
| `canEvaluatePolicy(biometrics)` | **YES** | Returns YES/NO |
| `canEvaluatePolicy(deviceOwner)` | **YES** | Returns YES |
| `getDomainStateWithOptions:` | **YES** | **Returns biometry type + 32-byte fingerprint enrollment hash** |
| `credentialsUUIDWithReply:` | NO | -1007 "Missing required credential entitlements" |
| `isCredentialSet(0/password)` | **PARTIAL** | -1008 "Not found" (vs -1007 entitlement error → different error = info leak) |
| `credentialOfType(0)` | NO | -1001 "Unknown credential type" |
| `dumpStatusWithCompletion:` | NO | -1007 "Missing required com.apple.private.LocalAuthentication.StatusDump entitlement" |
| `verifySEPWithReply:` | NO | 4097 connection drop |
| `prearmTouchIdWithReply:` | NO | 4097 connection drop |
| `serverPropertyForOption(0-20)` | **YES** | Returns null (no properties set) — but no error, connection works |

### Via userauthd direct (LACUserAuthDaemonXPC)

| Method | Accessible? | Result |
|--------|-------------|--------|
| `bootstrapSessionServiceType:` (all types) | **Connection YES, method NO** | `UserErrorDomain error 1` for all service types |

### Via userauthd direct (LADaemonXPC, LACUserServiceXPC)

| Method | Accessible? | Result |
|--------|-------------|--------|
| All methods | NO | 4097 — protocol mismatch (daemon exports LACUserAuthDaemonXPC only) |

## Security-Relevant Findings

### Finding 1: Biometry State Hash Leak (LOW-MEDIUM)
- `getDomainStateWithOptions:` returns `kLACDomainStateResultKeyBiometryStateHashes`
- Contains 32-byte hash: `6550b76c cf198a84 6f85928f 63b83d1a ... 8228304b 02a18486`
- This hash changes when fingerprints are added/removed
- **Impact:** Unprivileged app can detect fingerprint enrollment changes without TCC permission
- **Note:** This is also available via the public `LAContext.evaluatedPolicyDomainState` API, so this may be intentional. However, it reveals TouchID enrollment state without any consent prompt.

### Finding 2: userauthd No Sandbox (CONFIRMED — V-045)
- `userauthd` runs as root with NO sandbox profile
- Has entitlements for: keystore.device, applecredentialmanager, applekeystored
- IOKit access to: AppleCredentialManagerUserClient, AppleKeyStoreUserClient
- **Mitigation:** The bootstrap protocol (`LACUserAuthDaemonXPC`) rejects all service type requests with error 1. The 38 sensitive `LACUserServiceXPC` methods are NOT directly reachable from unprivileged.
- **Risk:** If the bootstrap check is bypassed (via malformed service type or race), the 38 user management methods become reachable on an unsandboxed root daemon.

### Finding 3: Differential Error Codes Enable Enumeration (LOW)
- `isCredentialSet(type=0/password)` returns -1008 "Not found" (password not set for this context)
- `credentialsUUIDWithReply:` returns -1007 "Missing required credential entitlements"
- Different error codes for different failure modes = information leakage
- Attacker can distinguish "entitlement missing" (-1007) from "credential not found" (-1008) from "unknown type" (-1001)

### Finding 4: LACUserServiceXPC Attack Surface (38 Methods — Theoretical)
- The protocol exposes: createUser, deleteUser, resetPassword, resetAllPasswords, authenticateUser, loginUser, lockSession, unlockUser, transferOwnership, addRecoveryKey
- **Currently blocked** by the bootstrap service type check
- If `userauthd` had a sandbox and the bootstrap were bypassed, the sandbox would limit impact
- Since userauthd has NO sandbox, a bypass = full user account control as root

### Finding 5: CoreAuthentication.agent Mach Service Exposure
- `com.apple.CoreAuthentication.agent` exposes 3 Mach services:
  - `com.apple.CoreAuthentication.agent`
  - `com.apple.CoreAuthentication.agent.libxpc` (raw libxpc)
  - `com.apple.LocalAuthentication.ap2`
- The `.libxpc` endpoint is a raw C XPC variant (not NSXPC) — untested

## userauthd Entitlements
```
com.apple.keystore.device = true
com.apple.keystore.device.verify = true
com.apple.private.applecredentialmanager.allow = true
com.apple.private.applecredentialmanager.oti.config.allow = true
com.apple.private.applekeystored = true
com.apple.security.iokit-user-client-class = [
    AppleCredentialManagerUserClient,
    AppleKeyStoreUserClient
]
```

## Tools Built
- `tools/custom/userauthd-probe/userauthd_probe.m` — NSXPC probe for all 8 LADaemonXPC methods
- `/tmp/dump_userauthd_protocol.m` — ObjC runtime protocol dumper
- `/tmp/userauthd_probe{2-8}.m` — Progressive deep probing

## Next Steps
1. Test the `com.apple.CoreAuthentication.agent.libxpc` raw XPC endpoint — may have different access controls than the NSXPC path
2. Test `com.apple.CoreAuthentication.daemon` (root daemon) — may expose different methods
3. Attempt userauthd bootstrap with NSXPCConnection options flags or audit token manipulation
4. Investigate if `evaluatePolicy:` with crafted ACL references can reach sensitive methods without biometric prompt
5. Fuzz the bootstrap service type parameter with long strings, format strings, special characters
