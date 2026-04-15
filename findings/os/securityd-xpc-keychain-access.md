# securityd / secd XPC Keychain Access Analysis

**Date:** 2026-04-15
**Target:** MacBook Neo (A18 Pro), macOS 26.4.1 (25E253)
**Task:** VS66.4 — securityd.xpc raw XPC deep probe

## Architecture

macOS keychain uses a split architecture:

| Daemon | Protocol | Port | Role |
|--------|----------|------|------|
| `securityd` (PID 583) | MachPlusPlus (old Mach IPC) | `com.apple.SecurityServer` | CSSM/CDSA operations, legacy keychain, crypto |
| `secd` (PID 914) | Raw C XPC | `com.apple.secd` | Modern keychain (Data Protection), CloudKeychain, SOS circle |

### securityd Operations (72 request entries)

Extracted from `/usr/sbin/securityd` (1.3MB binary). Uses MachPlusPlus (not modern XPC):

**Crypto ops:** encrypt, decrypt, generateKey, generateKeyPair, generateSignature, verifySignature, generateMac, verifyMac, deriveKey, wrapKey, unwrapKey, recodeKey, decodeKey, encodeKey, cspPassThrough, dlPassThrough
**DB ops:** createDb, openToken, releaseDb, lockAll, unlockDb, unlockDbWithHandle, unlockDbWithPassphrase, stashDb, stashDbCheck, setDbName, getDbName, setDbParameters, getDbParameters, changePassphrase, changeDbPassphraseWithHandle, decodeDb, encodeDb, cloneDb, releaseHandle
**Record ops:** insertRecord, modifyRecord, deleteRecord, findFirst, findNext, findRecordHandle, releaseRecord, releaseSearch
**ACL ops:** getAcl, setOwner, getOwner, changeAcl
**Sync ops:** authenticateDb, authenticateDbsForSync, commitDbForSync, recodeDbForSync, recodeDbToVersion
**Auth ops:** login, logout, verifyKeyStorePassphrase, changeKeybagPassphrase, unlockKeybagWithPassphrase, extractMasterKey, pushForLaterUnlock
**Bootstrap:** setupWithBootstrap, setupThreadWithBootstrap, queryServerVersion, verifyPrivileged, verifyPrivileged2
**Other:** isLocked, getTime, getStatistics, getCounter, getOutputSize, getKeyDigest, getDerivedEntropy, generateDerivedEntropy, queryKeySizeInBits, selfVerify, postNotification, keychainPromptAttempts

### secd XPC Operations (via raw C XPC)

secd (8.8MB binary) handles modern Data Protection keychain. Connection to `com.apple.secd` **REJECTED** from unprivileged ad-hoc signed code. Operations 0-20 all return XPC error (connection invalid).

**String-based operations found in binary:**
- backup_copy_names, backup_handoff_fd, backup_key, backup_keyarchive, backup_keybag, backup_register_view, backup_restore, backup_set_confirmed_manifest
- item_backup, item_reencryption_needed
- trust_evaluate, trust_settings_copy_data, trust_settings_set_data, trust_store_contains, trust_store_copy_all, trust_store_copy_usage_constraints, trust_store_remove_certificate, trust_store_set_trust_settings
- keychain_backup, keychain_handle, keychain_restore, keychain_sync_update_message
- sec_trust_reset_settings, sec_trust_store_migrate_plist, sec_truststore_remove_all

## Keychain Access from Unprivileged (via Security.framework)

Security.framework routes through secd internally but the public API succeeds from UID 501:

| Class | Count | Notes |
|-------|-------|-------|
| GenericPassword | 82 | System services, Siri UUID, ProtectedCloudStorage |
| InternetPassword | 2 | github.com (dmaynor), proxy.attacker.com (stale test artifact) |
| Certificate | 2 | |
| Key | 6 | |
| Trust (System) | 159 | Root CA certificates |

### Cross-Access-Group Test (SIGNIFICANT)

Requesting specific access groups returns the SAME 82 generic password items regardless of group:

| Access Group Requested | Items Returned | Status |
|------------------------|----------------|--------|
| (default — no group) | 82 | errSecSuccess (0) |
| com.apple.safari.credit-cards | 82 | errSecSuccess (0) |
| com.apple.apsd | 82 | errSecSuccess (0) |

**Analysis:** On macOS, the access group filter appears to be IGNORED for ad-hoc signed unsigned code. The same 82 items are returned regardless of which access group is specified. This is consistent with macOS's less restrictive keychain model compared to iOS, but means:

1. Access groups provide NO isolation on macOS for unsigned processes
2. Any keychain item attributes (but not values) are enumerable
3. Combined with V-034, this confirms the full metadata exposure path

**Note:** The `proxy.attacker.com` internet password entry is a stale test artifact from prior Phase 36 research (network proxy testing). Should be cleaned up.

### secd Connection Rejection

Direct XPC to `com.apple.secd` fails with "Connection invalid" — secd validates the connecting process. secd has extensive entitlements including `allow-obliterate-device`, `com.apple.accounts.appleaccount.fullaccess`, `com.apple.keystore.access-keychain-keys`, etc.

## Security Assessment

- **securityd (MachPlusPlus):** Old protocol, 72 operations. Connection likely requires code signing validation (not tested due to MachPlusPlus complexity).
- **secd (XPC):** Connection rejected from unprivileged. Raw XPC probing blocked at connection level.
- **Security.framework (public API):** Full keychain metadata access from unprivileged. Access group filter ineffective on macOS.
- **Trust store:** 159 system root CAs enumerable. User/Admin domains empty (no custom trust settings).

## Test Evidence

- Keychain access test: `artifacts/securityd-xpc/keychain_access_test_20260415.txt`
- securityd operations list: extracted from `/usr/sbin/securityd` binary strings
