# Air M5: securityd SecItem Cross-Access-Group Probing

**Date:** 2026-03-13
**Severity:** MEDIUM — keychain metadata freely readable, data requires user prompt
**Target:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Tools:** secitem_probe.c, secitem_data.c
**Builds on:** Phase 10.1 (securityd-deep-probe.md)

## Summary

Comprehensive probing of macOS keychain access model from an unsigned, unsandboxed binary:

1. **62 GenericPassword + 1 InternetPassword + 2 Certificates + 6 Keys** — all metadata (labels, accounts, services, creation dates) readable without any entitlement
2. **Access groups have NO enforcement on macOS** — querying any group (com.apple.security, apple, com.apple.bluetooth, "", "*") returns the same 62 items
3. **Writing to privileged groups succeeds** — can add items to "com.apple.security", "apple", "com.apple.keychain" (only "com.apple.token" blocked with errSecMissingEntitlement)
4. **Reading actual data (passwords/tokens) triggers user prompt** — hangs on dialog, expected defense
5. **Cross-platform implication: iOS enforces access groups** — the same vulnerability would not exist on iOS due to app sandbox

## Detailed Findings

### Part 1: Item Enumeration

All items accessible from our unsigned binary belong to the user's login keychain:

| Class | Count | Notable Items |
|-------|-------|---------------|
| GenericPassword | 62 | iCloud token, Siri identifiers, app state encryption keys, browser state |
| InternetPassword | 1 | github.com credential (username visible in metadata) |
| Certificate | 2 | com.apple.systemdefault, com.apple.kerberos.kdc |
| Key | 6 | Associated with certificates above |
| Identity | 0 | — |

### Part 2: Access Group Non-Enforcement

| Access Group Queried | Items Returned | Expected? |
|---------------------|----------------|-----------|
| com.apple.security | 62 | macOS: yes |
| apple | 62 | macOS: yes |
| com.apple.keychain | 62 | macOS: yes |
| com.apple.token | 0 | Blocked (entitlement required) |
| com.apple.cfnetwork | 62 | macOS: yes |
| com.apple.bluetooth | 62 | macOS: yes |
| com.apple.wifi | 62 | macOS: yes |
| com.apple.security.sos | 62 | macOS: yes |
| "*" (wildcard) | 62 | macOS: yes |
| "" (empty) | 62 | macOS: yes |

**Why this happens:** On macOS, the keychain access model is **user-based, not app-based**. Any process running as the same UID can enumerate keychain items. The `keychain-access-groups` entitlement only matters on iOS/iPadOS where app sandbox enforces isolation.

### Part 3: Cross-Group Writes

| Target Group | Result |
|-------------|--------|
| com.apple.security | **SUCCESS** (added + deleted) |
| apple | **SUCCESS** |
| com.apple.keychain | **SUCCESS** |
| com.apple.token | MISSING ENTITLEMENT |

An unsigned binary can write items to most Apple system access groups. This is concerning because:
- A malicious app could inject items into system access groups
- Items in `com.apple.security` are trusted by system components
- Could be used for keychain poisoning attacks

### Part 4: Data Access

Reading actual credential data (passwords, tokens, keys) via `kSecReturnData` triggers the macOS Keychain Access security dialog, requiring user authorization. This is the correct defense — metadata is freely enumerable but actual secrets require user interaction.

**Important:** In a headless/automated attack scenario, the security dialog would block. But in a social engineering context, a user might click "Allow" without understanding the implications.

## Metadata Leak Details

The following metadata is readable without user interaction for ALL 62+ items:

| Attribute | Type | Leaked |
|-----------|------|--------|
| kSecAttrLabel | String | Item description (e.g., "dmaynor@gmail.com") |
| kSecAttrAccount | String | Account name (e.g., "59372892") |
| kSecAttrService | String | Service identifier (e.g., "iCloud") |
| kSecAttrCreationDate | Date | Precise creation timestamp |
| kSecAttrModificationDate | Date | Last modification timestamp |
| kSecAttrAccessGroup | String | Access group |
| kSecAttrSynchronizable | Bool | iCloud sync status |
| kSecAttrServer | String | Server hostname (for internet passwords) |

### Sensitive Items Exposed

1. **iCloud token identifier** — "dmaynor@gmail.com" + account "59372892" + service "iCloud"
2. **GitHub credential** — server "github.com", account "dmaynor" (metadata only, password requires prompt)
3. **Siri global identifiers** — unique device/user identifiers
4. **Apple Persistent State Encryption** keys — labels and accounts for persistent state encryption
5. **scopedbookmarksagent** — encryption key metadata

## Security Implications

### On macOS (as tested)
- **Expected behavior** — macOS keychain is user-scoped, not app-scoped
- **Risk:** Any malicious process or shell script can enumerate what services/accounts the user has
- **Risk:** Keychain metadata enables targeted social engineering (knowing which services to impersonate)
- **Risk:** Write access to system groups could enable keychain poisoning

### On iOS (theoretical)
- Access group enforcement is **strict** — apps can only read their own access group
- The same unsigned binary approach would not work due to code signing enforcement
- Apps must be signed with the specific `keychain-access-groups` entitlement

### Comparison with Neo
Identical behavior — same securityd, same keychain model. All findings apply to:
- MacBook Neo (A18 Pro / T8140)
- All macOS 26 devices
- NOT applicable to iOS (different access model)

## Tools
- `secitem_probe.c` — full access group enumeration and write testing
- `secitem_data.c` — data read test (triggers user prompt)
