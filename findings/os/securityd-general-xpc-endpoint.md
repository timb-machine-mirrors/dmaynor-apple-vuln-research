# V-NEW: com.apple.securityd.general -- New XPC Endpoint in macOS 26.4.1

**Date:** 2026-04-15
**Target:** MacBook Neo (A18 Pro, t8140), macOS 26.4.1 (25E253)
**Severity:** Under Investigation
**Status:** Initial probe complete, connection rejected

## Summary

A Mach service `com.apple.securityd.general` is registered by `/usr/libexec/secd` (per-user LaunchAgent `com.apple.secd`). While reachable via `bootstrap_look_up` from unprivileged processes, the service uses NSXPC with server-side client validation that **rejects non-platform binaries**.

The service endpoint was already present in the `com.apple.secd.plist` LaunchAgent at baseline (hash unchanged), but **new sandbox profile rules granting access to it appeared in macOS 26.4.1**. Multiple Apple system daemon sandbox profiles now include `(global-name "com.apple.securityd.general")` in their mach-lookup allow rules.

## Key Findings

### 1. Service Hosting

- **Binary:** `/usr/libexec/secd` (LaunchAgent, per-user GUI domain)
- **Plist:** `/System/Library/LaunchAgents/com.apple.secd.plist`
- **Domain:** GUI (user session), NOT system domain
- **Plist hash:** `db5bf25b...` -- identical between baseline and 25E253 (plist itself unchanged)

### 2. All secd Mach Endpoints Reachable from UID 501

```
com.apple.securityd.general              REACHABLE (port=0x1013)
com.apple.securityd.xpc                  REACHABLE (port=0x1023)
com.apple.securityd.sos                  REACHABLE (port=0x1033)
com.apple.securityd.aps                  REACHABLE (port=0x1043)
com.apple.securityd.ckks                 REACHABLE (port=0x1053)
com.apple.SecurityServer                 REACHABLE (port=0x1063)
```

### 3. Protocol Architecture

secd uses **two distinct XPC mechanisms** for different endpoints:

| Endpoint | Protocol Type | Unprivileged Result |
|---|---|---|
| `securityd.general` | **NSXPC** (NSXPCListener + SecuritydXPCProtocol) | Connection **REJECTED** (4097) |
| `securityd.xpc` | **Raw C XPC** (xpc_connection) | Connection **ACCEPTED**, returns error -50 |
| `securityd.sos` | NSXPC | Not tested |
| `securityd.aps` | NSXPC | Not tested |
| `securityd.ckks` | NSXPC | Not tested |

The `.general` endpoint uses `SecuritydXPCServerListener` (NSXPCListenerDelegate) which validates connecting clients in `listener:shouldAcceptNewConnection:`. The server checks:
- `client is not a platform binary` -- rejects non-Apple-signed binaries
- `client %@ is not eligible` -- additional eligibility checks
- `Client task is null, cannot verify platformness` -- task validation

### 4. SecuritydXPCProtocol Methods (23 total on SecuritydXPCServer)

From ObjC metadata in `/usr/libexec/secd`:

**Keychain item operations:**
- `SecItemAddAndNotifyOnSync:syncCallback:complete:` -- add item + sync
- `secItemDigest:accessGroup:complete:` -- item digest query
- `secItemDeleteForAppClipApplicationIdentifier:completion:` -- App Clip cleanup
- `secItemPromoteItemsForAppClip:toParentApp:completion:` -- App Clip promotion
- `findItemPersistentRefByUUID:extraLoggingString:client:complete:` -- UUID lookup

**Cross-device sync operations:**
- `secItemSetCurrentItemAcrossAllDevices:newCurrentItemHash:accessGroup:identifier:viewHint:oldCurrentItemReference:oldCurrentItemHash:complete:`
- `secItemUnsetCurrentItemsAcrossAllDevices:identifiers:viewHint:complete:`
- `secItemFetchCurrentItemAcrossAllDevices:identifier:viewHint:fetchCloudValue:complete:`
- `secItemFetchCurrentItemOutOfBand:forceFetch:complete:`
- `secItemFetchPCSIdentityByKeyOutOfBand:forceFetch:complete:`

**Keychain database operations:**
- `secKeychainDeleteMultiuser:complete:` -- multi-user keychain delete
- `secKeychainCopyDatabasePath:` -- database path query
- `secKeychainForceUpgradeIfNeeded:` -- force keychain upgrade
- `secItemPersistKeychainWritesAtHighPerformanceCost:` -- flush writes to disk

**Indirect unlock key operations:**
- `secLookupIndirectUnlockKey:completion:` -- look up unlock key
- `secAssociateIndirectUnlockKey:handle:completion:` -- associate unlock key

### 5. Sandbox Profile Changes (New in 26.4.1)

These sandbox profiles now explicitly allow `mach-lookup` to `com.apple.securityd.general`:

1. `/System/Library/Sandbox/Profiles/com.apple.CryptoTokenKit.ctkahp.sb`
2. `/System/Library/Sandbox/Profiles/com.apple.transparencyd.sb`
3. `/System/Library/Sandbox/Profiles/com.apple.swtransparencyd.sb`
4. `/System/Library/Sandbox/Profiles/com.apple.protectedcloudstorage.protectedcloudkeysyncing.sb`
5. `/System/Library/Sandbox/Profiles/com.apple.AppSSOAgent.login.sb`
6. `/System/Library/Sandbox/Profiles/com.apple.AppSSOAgent.sb`

**NOT in:** `application.sb` (sandboxed apps), `system.sb` (base system profile)

The `application.sb` profile only allows `securityd.xpc`, not `securityd.general`.

### 6. Binary Changes

Both `securityd` and `securityd_system` binaries changed between baseline and 25E253:
- `/usr/sbin/securityd`: `0f104890...` -> `e679f413...`
- `/usr/libexec/securityd_system`: `f33566c3...` -> `bdca00f5...`

### 7. configureSecuritydXPCProtocol:

The protocol is configured via `configureSecuritydXPCProtocol:` which sets up:
- Exported interface with `SecuritydXPCProtocol`
- Callback interface with `SecuritydXPCCallbackProtocol`
- Method signature: `-(void)method:(NSDictionary*)dict callback:(id<SecuritydXPCCallbackProtocol>)cb complete:(^)(NSDictionary*,NSArray*,NSError*)block`

## Security Assessment

**Current risk: LOW-MEDIUM (for unprivileged attackers)**

1. **Bootstrap reachability**: The endpoint IS reachable via `bootstrap_look_up` from any process -- the Mach port can be obtained.

2. **Connection validation**: The `SecuritydXPCServerListener` rejects non-platform binaries. Our ad-hoc-signed probe received `NSCocoaErrorDomain 4097` (connection interrupted/rejected) on every method call. This is the correct security behavior.

3. **The `.xpc` endpoint is more permissive**: Raw C XPC connections to `securityd.xpc` ARE accepted and return proper error responses (-50 = paramErr). This is the traditional keychain XPC path used by the Security framework's C API.

4. **Attack surface for platform binaries**: Any Apple-signed binary (or binary with a valid platform signature) could potentially connect to `.general` and invoke the 23 methods. The interesting ones are:
   - `secKeychainDeleteMultiuser:` -- delete keychain data
   - `secKeychainForceUpgradeIfNeeded:` -- trigger DB upgrade
   - `secItemPersistKeychainWritesAtHighPerformanceCost:` -- force disk flush
   - `secAssociateIndirectUnlockKey:` -- associate unlock keys

5. **Why this matters**: The `.general` endpoint appears to be a newer NSXPC interface that provides higher-level keychain operations compared to the legacy C XPC `.xpc` endpoint. The sandbox profile additions suggest Apple is migrating system daemons to use this endpoint for keychain operations involving trust evaluation, certificate transparency, and SSO.

## Next Steps

- [ ] Test with a platform binary (e.g., python3 from Xcode, or an entitled binary) to verify connection acceptance
- [ ] Compare `.general` protocol methods to `.xpc` operations to identify what's new/different
- [ ] Check if the per-method entitlement checks in `SecuritydXPCServer` are sufficient
- [ ] Investigate whether `secItemPersistKeychainWritesAtHighPerformanceCost:` could be a DoS vector from platform binaries
- [ ] Check if `secKeychainForceUpgradeIfNeeded:` can trigger database corruption/migration issues
- [ ] Examine what `secAssociateIndirectUnlockKey:` does and whether it could be abused for unlock bypass

## Tools

- Probe: `/Users/dmaynor/code/apple-vuln-research/tools/custom/securityd-general-probe/securityd_general_probe.m`
- Build: `clang -framework Foundation -o securityd_general_probe securityd_general_probe.m`
