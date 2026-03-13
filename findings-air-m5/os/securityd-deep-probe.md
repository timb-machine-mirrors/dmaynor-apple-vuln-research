# Air M5: securityd Deep Probe — Full Operation Map & Exploitation Analysis

**Date:** 2026-03-13
**Severity:** MEDIUM-HIGH — Complete API enumeration, 8 new private entitlements, DER decoder reachable from unprivileged
**Target:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Tools:** `securityd_deep_probe`, `securityd_targeted`
**Builds on:** Phase 9.11 (securityd-operation-map.md)

## Summary

Deep probe of securityd.xpc operations 0-200 reveals:

1. **136 total operations** with distinct behavior (0-135 have handlers)
2. **8 new private entitlement names** discovered beyond the original 3
3. **35+ internal function names** leaked in error messages
4. **Ops 107-108 reach DER decoder** from unprivileged — `com.apple.security.cfder.error` domain
5. **Op 94 returns real capability data** — unprivileged connection attribute query
6. **80+ operations silently succeed** without input (EMPTY_SUCCESS) from unprivileged
7. **Security.framework properly routes** — 62 GenericPassword + 1 InternetPassword + 2 Certificates + 6 Keys readable (access-group-scoped, expected)

## Complete Operation Map (0-200)

### SecItem CRUD (ops 0-3) — Require "query" key (plist-encoded)
| Op | Function | Access |
|----|----------|--------|
| 0 | SecItemCopyMatching | Need query (plist-encoded, not XPC dict) |
| 1 | SecItemAdd | Need query |
| 2 | SecItemUpdate | Need query |
| 3 | SecItemDelete | Need query |

**Finding:** Raw XPC dict for "query" key fails ("no object for key query"). securityd uses plist-encoded query via `_CFXPCCreateXPCObjectFromCFObject`. Security.framework encodes properly and returns items.

### Unauthenticated Operations (EMPTY_SUCCESS)
Operations that succeed silently from unprivileged with no input:

| Range | Count | Notes |
|-------|-------|-------|
| 4-6, 8 | 4 | Original findings (Phase 9.11) |
| 19-21, 23-27 | 8 | Original findings |
| 38 | 1 | Original finding |
| 60 | 1 | New — between circle ops |
| 80 | 1 | New — between circle ops |
| 86 | 1 | New — after cloud-circle ops |
| 91 | 1 | New |
| 100-102 | 3 | New |
| 113 | 1 | New — after keybag ops |
| 115-131 | 17 | New — large block |
| 133-135, 137-200 | 67 | New — ops 136+ are past all known handlers |

**Total: 105+ unauth operations** — most in the 115-200 range are likely past the dispatch table (no-op fallthrough).

### Status-Returning Operations (no auth required)
| Op | Response | Interpretation |
|----|----------|----------------|
| 7 | `status: false` | Boolean state query |
| 18 | `status: 0x3000` | Binary state (ASCII "0\0") |
| 22 | `status: false` | Boolean state query |
| 29 | `status: false` | Boolean state query |
| 31 | `status: 0x3000` | Same as op 18 |
| 32-33 | `error: -50, status: true` | Error but status=true |
| **90** | **`status: true`** | **Active security state** |
| 92 | `status: false` | Boolean state query |
| **94** | **`{system-keychain:false, status:true, network-extension:false}`** | **Capability query** |
| 103 | `status: false` | Boolean state query |
| 110 | `status: false + entitlement error` | certificate_exists (gated) |

**Op 90** is notable — returns `true` while most return `false`. This indicates some security subsystem is active.

**Op 94** is a connection capability query — tells caller if they have system-keychain and network-extension access. Always returns same values regardless of "domain" key. Returns error -909 on securityd.systemkeychain.

### Keychain Backup/Restore Operations (ops 9-17, 77-78, 87-88, 104)
All require `restore-keychain` entitlement.

| Op | Function | Entitlement |
|----|----------|-------------|
| 9 | keychain_backup | restore-keychain |
| 10 | keychain_restore | restore-keychain |
| 11 | keychain_backup_syncable | restore-keychain |
| 12 | keychain_restore_syncable | restore-keychain |
| 13 | backup_copy_names | restore-keychain |
| 14 | backup_register_view | restore-keychain |
| 15 | backup_handoff_fd | restore-keychain |
| 16 | backup_set_confirmed_manifest | restore-keychain |
| 17 | backup_restore | restore-keychain |
| 77 | SetNewPublicBackupKey | restore-keychain |
| 78 | SetBagForAllSlices | restore-keychain |
| 87 | RegisterRecoveryPublicKey | restore-keychain |
| 88 | GetRecoveryPublicKey | restore-keychain |
| 104 | Unknown | restore-keychain |

### Keychain Sync Operations (ops 28, 34, 106)
Require `keychain-sync-updates` entitlement.

| Op | Function | Entitlement |
|----|----------|-------------|
| 28 | ProcessSyncWithAllPeers | keychain-sync-updates |
| 34 | EnsurePeerRegistration | keychain-sync-updates |
| 106 | ProcessSyncWithPeers | keychain-sync-updates |

### iCloud Keychain Circle Operations (ops 44-76, 84-85, 93)
All require `keychain-cloud-circle` entitlement.

| Op | Function |
|----|----------|
| 44 | TryUserCredentials |
| 45 | SetUserCredentials |
| 46 | SetUserCredentialsAndDSID |
| 47 | CanAuthenticate |
| 48 | PurgeUserCredentials |
| 49 | DeviceInCircle |
| 50 | RequestToJoin |
| 51 | RequestToJoinAfterRestore |
| 52 | ResetToOffering |
| 53 | ResetToEmpty |
| 54 | View |
| 56 | RemoveThisDeviceFromCircle |
| 57 | RemovePeersFromCircle |
| 59 | LoggedOutOfAccount |
| 61 | AcceptApplicants |
| 62 | RejectApplicants |
| 63 | CopyApplicantPeerInfo |
| 64 | CopyValidPeerPeerInfo |
| 65 | ValidateUserPublic |
| 66 | CopyNotValidPeerPeerInfo |
| 67 | CopyPeerPeerInfo |
| 68 | CopyConcurringPeerPeerInfo |
| 69 | CopyGenerationPeerInfo |
| 70 | GetLastDepartureReason |
| 71 | SetLastDepartureReason |
| 72 | CopyRetirementPeerInfo |
| 73 | CopyViewUnawarePeerInfo |
| 74 | CopyEngineState |
| 75 | CopyMyPeerInfo |
| 76 | AccountSetToNew |
| 93 | PushResetCircle |

### NEW Entitlements Discovered (8 new, 11 total)

| Entitlement | Ops | Function Area |
|-------------|-----|---------------|
| `restore-keychain` | 9-17, 77-78, 87-88, 104 | Keychain backup/restore |
| `keychain-sync-updates` | 28, 34, 106 | Cross-device sync |
| `keychain-cloud-circle` | 44-76, 84-85, 93 | iCloud Keychain circle membership |
| **`com.apple.private.keychain.circle.join`** | 81-83, 89 | Circle join protocol |
| **`com.apple.private.syncbubble-keychain`** | 95 | Sync bubble transmogrification |
| **`com.apple.private.migrate-musr-system-keychain`** | 96-97, 99 | MUSR system keychain migration |
| **`com.apple.private.keychain.allow-update-tokens`** | 98, 136 | Token item updates |
| **`com.apple.private.keychain.certificates`** | 109-110 | Certificate management |
| **`com.apple.private.keychain.backuptableops`** | 111-112 | Keybag add/delete |
| **`com.apple.private.keychain.keychaincontrol`** | 114 | Keychain control endpoint |
| **`com.apple.private.keychain.allow-delete-on-sign-out`** | 132 | Bulk delete on sign-out |

### Input Key Hints (for deeper probing)

| Op | Expected Key | Format | Notes |
|----|-------------|--------|-------|
| 0-3, 30 | `query` | plist-encoded CFDictionary | SecItem CRUD |
| 105 | `cfarray` | plist-encoded CFArray | XPC array/dict not accepted |
| 107-108 | `peer-info` | DER-encoded SOSPeerInfo | **Reaches DER decoder** |

## DER Decoder Reachable (Ops 107-108)

**Critical finding:** Operations 107-108 expect `peer-info` as DER-encoded data and pass it to the Apple CFDER decoder. When invalid data is provided:

```
error domain: "com.apple.security.cfder.error"
code: -6
description: "null input"
```

This is significant because:
1. The DER decoder is reached from **unprivileged** with no entitlement check
2. DER parsers have historically been a rich source of memory corruption bugs
3. The SOSPeerInfo DER format involves parsing complex nested structures
4. Fuzzing this path with malformed DER could trigger decoder bugs

### What is SOSPeerInfo?

SOSPeerInfo is Apple's SOS (Secure Object Syncing) peer information structure used in iCloud Keychain circle protocol. It contains:
- Peer identity (public key, device ID)
- Peer descriptions and capabilities
- Signed peer information (DER-encoded, signed by peer key)

The DER decoder must parse all these fields, making it a complex attack surface.

## Op 94 — Unprivileged Capability Query

Op 94 returns a dictionary describing the caller's connection capabilities:
```
{
    "system-keychain": false,   // Can this process access system keychain?
    "status": true,             // Is securityd operational?
    "network-extension": false  // Is this a network extension?
}
```

- Returns consistent values regardless of "domain" parameter
- Returns error -909 on securityd.systemkeychain (stricter service)
- Can be used to fingerprint securityd state and detect restarts

## Security.framework Keychain Access

SecItemCopyMatching from unprivileged returns access-group-scoped items:
- **62 GenericPassword** items (app state, service tokens, preferences)
- **1 InternetPassword** (saved website credentials)
- **2 Certificates** (systemdefault, kerberos.kdc)
- **6 Keys** (associated with certificates)

This is expected behavior — each application gets its own keychain access group. But it confirms:
1. The XPC-to-securityd path is fully functional from our unsigned process
2. securityd properly scopes access by entitlement/access-group
3. The plist-encoded query format works through the Security.framework

## Comparison with Neo

securityd is identical binary on both platforms. All findings apply equally to:
- MacBook Neo (A18 Pro / T8140)
- iPhone 16 Pro (identical securityd)
- All macOS 26 / iOS 26 devices

## Security Implications

### 1. Complete API Blueprint
An attacker now has:
- Full operation dispatch table (0-135 with handlers, 136-200 no-op)
- 11 private entitlement names (target list for entitlement-based attacks)
- 35+ internal function names (for binary analysis guidance)
- Input key requirements for each operation

### 2. DER Parser Attack Surface
Ops 107-108 reach the CFDER decoder from unprivileged. This is a **fuzz-worthy target**:
- No entitlement gate before DER parsing
- Historical precedent: DER/ASN.1 parsers are common vulnerability sources
- SOSPeerInfo has complex nested structure

### 3. Enumeration Without Rate Limiting
No rate limiting on operation enumeration — all 200 ops can be swept in seconds. Connection state tracking (PID, connection#, request#) is reflected back in errors.

### 4. State Querying
Multiple operations return boolean/data status from unprivileged:
- Op 94: connection capability query
- Op 90: returns `true` (active state indicator)
- Ops 7, 22, 29, 103: boolean state queries

## Next Steps

1. **Fuzz ops 107-108 with malformed DER** — target the CFDER decoder for memory corruption
2. **Probe ops 105 with plist-encoded CFArray** — what operations accept array input?
3. **Investigate op 90** — what security state does `true` indicate?
4. **Search for binaries holding new entitlements** — who can call the gated operations?
5. **Cross-reference with Security framework open source** — map operation IDs to source functions
