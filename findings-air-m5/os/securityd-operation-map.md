# Air M5: securityd XPC Operation Map — Unprivileged Enumeration

**Date:** 2026-03-13
**Severity:** MEDIUM — Information disclosure of internal API, 13 operations succeed without auth
**Target:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Tools:** `securityd_query_probe`, `securityd_op_sweep`

## Summary

`com.apple.securityd.xpc` dispatches based on an "operation" uint64 key in XPC messages. An unprivileged process can enumerate all operations (0-50+) and receive detailed error messages that reveal:
1. Internal function names (e.g., `keychain_backup`, `ProcessSyncWithAllPeers`)
2. Required entitlement names (e.g., `restore-keychain`, `keychain-sync-updates`, `keychain-cloud-circle`)
3. Connection state (PID, connection number, request number, login factor)

Additionally, **13 operations succeed silently** from an unprivileged process with no input — these reach securityd code paths without any authentication.

## Operation Dispatch Table

### Operations That Succeed Without Auth (EMPTY_SUCCESS)

| Op | Status | Notes |
|----|--------|-------|
| 4 | EMPTY_SUCCESS | Unknown — no error, no data returned |
| 5 | EMPTY_SUCCESS | Unknown |
| 6 | EMPTY_SUCCESS | Unknown |
| 8 | EMPTY_SUCCESS | Unknown |
| 19 | EMPTY_SUCCESS | Unknown |
| 20 | EMPTY_SUCCESS | Unknown |
| 21 | EMPTY_SUCCESS | Unknown |
| 23 | EMPTY_SUCCESS | Unknown |
| 24 | EMPTY_SUCCESS | Unknown |
| 25 | EMPTY_SUCCESS | Unknown |
| 26 | EMPTY_SUCCESS | Unknown |
| 27 | EMPTY_SUCCESS | Unknown |
| 38 | EMPTY_SUCCESS | Unknown |

These 13 operations dispatch to securityd handlers that execute and return without error. While they may be benign (no-ops without required keys), they represent code paths reachable from unprivileged without any entitlement check.

### Operations That Return Status Data

| Op | Response | Notes |
|----|----------|-------|
| 7 | `status: false` | Some boolean status query |
| 18 | `status: <data: 2 bytes> 0x3000` | Binary status (ASCII "0\0") |
| 22 | `status: false` | Another boolean status |
| 29 | `status: false` | Another boolean status |
| 31 | `status: <data: 2 bytes> 0x3000` | Same binary pattern as op 18 |

### Operations That Return Error + Status

| Op | Response | Notes |
|----|----------|-------|
| 32 | `error: -50 + status: true` | Error but also returns true! |
| 33 | `error: -50 + status: true` | Same pattern |

### Operations Requiring "query" Key (SecItem CRUD)

| Op | Function | Error |
|----|----------|-------|
| 0 | SecItemCopyMatching | -50 "no object for key query" |
| 1 | SecItemAdd | -50 "no object for key query" |
| 2 | SecItemUpdate | -50 "no object for key query" |
| 3 | SecItemDelete | -50 "no object for key query" |
| 30 | Unknown query op | -50 "no object for key query" |

### Operations Requiring `restore-keychain` Entitlement

| Op | Internal Function Name |
|----|----------------------|
| 9 | `keychain_backup` |
| 10 | `keychain_restore` |
| 11 | `keychain_backup_syncable` |
| 12 | `keychain_restore_syncable` |
| 13 | `backup_copy_names` |
| 14 | `backup_register_view` |
| 15 | `backup_handoff_fd` |
| 16 | `backup_set_confirmed_manifest` |
| 17 | `backup_restore` |

### Operations Requiring `keychain-sync-updates` Entitlement

| Op | Internal Function Name |
|----|----------------------|
| 28 | `ProcessSyncWithAllPeers` |
| 34 | `EnsurePeerRegistration` |

### Operations Requiring `keychain-cloud-circle` Entitlement

| Op | Internal Function Name |
|----|----------------------|
| 44 | `TryUserCredentials` |
| 45 | `SetUserCredentials` |
| 46 | `SetUserCredentialsAndDSID` |
| 47 | `CanAuthenticate` |
| 48 | `PurgeUserCredentials` |
| 49 | `DeviceInCircle` |
| 50 | `RequestToJoin` |

### Operations Returning Simple Error Codes

| Op | Error | Notes |
|----|-------|-------|
| 35-37, 39-43 | -909 | errSecNotAvailable — operation not supported |

## Info Leak Details

Each error response includes an NSCoding-encoded `userinfo` data blob containing:
```
<function_name>: securityd_<tool_name>[<PID>]/<connection#>#<request#> LF=<login_factor> lacks entitlement <entitlement_name>
```

Example for op 9:
```
keychain_backup: securityd_query_[18231]/1#-1 LF=0 lacks entitlement restore-keychain
```

This reveals:
- **Internal function name**: `keychain_backup`
- **Our PID**: 18231 (reflected back — can be used for PID verification)
- **Connection number**: 1 (first connection from this process)
- **Request number**: -1 (first request)
- **Login factor**: 0 (no authentication)
- **Required entitlement**: `restore-keychain`

## Security Implications

### 1. Complete API Enumeration
An attacker can enumerate every securityd operation ID and learn:
- What operations exist
- Which require entitlements
- What those entitlements are named
- Which operations succeed without auth

This is a blueprint for targeting specific operations.

### 2. 13 Unauthenticated Operations
Operations 4-8, 19-27, 38 succeed without error from unprivileged. These need deeper investigation:
- What do they actually do?
- Are they idempotent or do they modify state?
- Can input keys trigger useful behavior?

### 3. Entitlement Name Disclosure
Three private entitlement names confirmed:
- `restore-keychain` — gates backup/restore operations
- `keychain-sync-updates` — gates sync operations
- `keychain-cloud-circle` — gates iCloud Keychain circle operations

### 4. Connection State Tracking
securityd tracks per-connection state (connection#, request#, login factor) — this could be used for:
- Fingerprinting securityd's internal state
- Determining how many connections/requests have been made
- Side-channel timing based on connection numbering

## securityd.systemkeychain vs securityd.xpc

| Aspect | securityd.xpc | systemkeychain |
|--------|--------------|----------------|
| Ops 0-3 | -50 (need query) | -50 (need query) |
| Ops 4-8 | EMPTY_SUCCESS | -909 (not available) |
| Ops 9-10 | -34018 (need entitlement, leaks info) | -909 |
| Op 7 | `status: false` | `status: false` |

systemkeychain is stricter — most operations return -909 (not available) rather than dispatching.

## Comparison with Neo

This is securityd — identical binary on both platforms. Same behavior expected on Neo (A18 Pro) and iPhone.

## Next Steps

1. **Probe the 13 unauthenticated ops with various input keys** — determine what they do
2. **Map operations 51-100** — likely more cloud/sync operations
3. **RE securityd binary** to match operation IDs to source functions
4. **Test if any unauthenticated ops can modify keychain state**
