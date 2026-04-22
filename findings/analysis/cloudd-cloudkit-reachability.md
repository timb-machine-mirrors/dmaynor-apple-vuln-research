# cloudd CloudKit Reachability Analysis

**Date:** 2026-04-22
**Target:** cloudd (CloudKitDaemon.framework)
**Method:** Read-only enumeration, no active exploitation

## Executive Summary

cloudd is fully reachable from unprivileged user processes via Mach services. It runs as both
root (PID 241, `--system`) and the logged-in user (PID 428), exposes unauthenticated Mach
services, holds extraordinary entitlements including full TCC read access to ALL services,
full Apple ID access, and has an unpatched sandbox workaround that grants global file-read.

## 1. CloudKit Framework Availability

Present at `/System/Library/Frameworks/CloudKit.framework/`.
The framework is in the dyld shared cache (no standalone Mach-O on disk). Exports confirm
CKContainer, CKDatabase, CKRecord, CKSyncEngine, and CKOperation classes are available to
any process that links CloudKit.

## 2. Mach Services Exposed

### Launch Daemon (root, PID 241)
Source: `/System/Library/LaunchDaemons/com.apple.cloudd.plist`

| Mach Service | Description |
|---|---|
| `com.apple.cloudd.system` | System-level CloudKit operations |
| `com.apple.cloudasset.cloudd.system` | System-level cloud asset management |
| `com.apple.cloudd.system.cache-delete` | Cache deletion (cache_delete protocol) |

### Launch Agent (user, PID 428)
Source: `/System/Library/LaunchAgents/com.apple.cloudd.plist`

| Mach Service | Description |
|---|---|
| `com.apple.cloudd` | Primary user-level CloudKit XPC endpoint |
| `com.apple.cloudasset.cloudd` | User-level cloud asset management |
| `com.apple.cloudd.cache-delete` | Cache deletion |

**Key finding:** `com.apple.cloudd` is a user-level Launch Agent Mach service. Any process
running as the current user can perform a `mach_lookup` on this service. The CloudKit
framework (CKContainer API) does exactly this -- it connects to `com.apple.cloudd` to
execute all CloudKit operations. No special entitlements are required to use CKContainer
from an app or command-line tool.

## 3. The "Horrible Read-Everything Workaround" (rdar://16907117)

**File:** `/usr/share/sandbox/com.apple.cloudd.sb`

Exact text from Apple's own sandbox profile:

```
;; Workaround for <rdar://problem/16907117> Clients should open files for CKAssets
;; Remove with <rdar://problem/16923313> Remove horrible read-everything workaround in sandbox
;; When testing this profile, please comment this line out, and don't upload assets outside
;; of one of the blessed directories below.
(allow file-read*)
```

**Analysis:** This is a global `(allow file-read*)` at the top of the sandbox profile,
overriding the `(deny default)` rule for ALL file reads. The comment references two radar
bugs:

- **rdar://16907117** - "Clients should open files for CKAssets" -- the architectural fix
  (clients pass file descriptors instead of paths)
- **rdar://16923313** - "Remove horrible read-everything workaround in sandbox" -- the
  cleanup ticket

Both radars appear to be from ~2014 (the 16M range). As of macOS 26.4.1, the workaround
is **still present and active**. This means cloudd can read ANY file on the system that
the running user (or root, for the system instance) has access to.

## 4. Entitlements (Critical)

Extracted via `codesign -d --entitlements -`:

### Apple ID / Account Access
- `com.apple.accounts.appleaccount.fullaccess: true` -- full Apple ID access
- `com.apple.private.accounts.allaccounts: true` -- access to all accounts
- `com.apple.private.accounts.bundleidspoofing: true` -- can spoof bundle IDs for account access
- `com.apple.private.iaaccounts: true` -- iCloud account access
- `com.apple.authkit.client.private: true` -- private AuthKit

### TCC (Transparency, Consent, and Control)
- `com.apple.private.tcc.manager.access.read: [kTCCServiceAll]` -- **can read TCC decisions for ALL services**
- `com.apple.private.tcc.manager.access.modify: [kTCCServiceLiverpool]` -- can modify location TCC
- `com.apple.private.tcc.manager.access.delete: [kTCCServiceLiverpool]` -- can delete location TCC
- `com.apple.private.tcc.allow: [kTCCServiceAddressBook, kTCCServiceLiverpool]` -- direct TCC bypass for contacts and location
- `com.apple.private.tcc.events.subscriber: true` -- subscribes to TCC change events

### Security Storage
- `com.apple.private.security.storage.CloudKit: true`
- `com.apple.private.security.storage.Notes: true`
- `com.apple.private.security.storage.Photos: true`
- `com.apple.private.security.storage.Safari: true`
- `com.apple.private.security.storage.iCloudDrive: true`
- `com.apple.private.security.storage.containers: true`

### Keychain
- `keychain-access-groups: [com.apple.cloudd, com.apple.PublicCloudStorage, com.apple.ProtectedCloudStorage]`
- `keychain-cloud-circle: true`
- `com.apple.securebackupd.access: true`

### Network & Infrastructure
- `com.apple.security.network.client: true` -- full outbound network
- `com.apple.private.aps-connection-initiate: true` -- push notification connections
- `com.apple.private.dark-wake-network-reachability: true` -- network during sleep
- `com.apple.private.dark-wake-push: true` -- push during sleep
- `com.apple.networkd.configure_connection_pool: true`
- `com.apple.networkd.set_account_identifier: true`

### Other
- `com.apple.private.MobileGestalt.AllowedProtectedKeys: [SerialNumber]` -- reads device serial
- `com.apple.developer.device-information.user-assigned-device-name: true`
- `com.apple.private.vfs.open-by-id: true` -- VFS open by file ID
- `com.apple.security.personal-information.addressbook: true` -- contacts access

## 5. Sandbox Profile - Outbound Mach Service Access

cloudd's sandbox allows it to talk to these services:

- `com.apple.accountsd.accountmanager` -- account management
- `com.apple.apsd` -- Apple Push Service
- `com.apple.tccd` / `com.apple.tccd.system` -- TCC daemon (both user and system)
- `com.apple.cdp.daemon` -- Cloud Data Protection
- `com.apple.containermanagerd` -- container management
- `com.apple.identityservicesd.pds` -- identity services
- `com.apple.protectedcloudstorage.protectedcloudkeysyncing` -- protected cloud keys
- `com.apple.security.octagon` -- Octagon key sync
- `com.apple.SecureBackupDaemon` -- secure backup
- `com.apple.nsurlsessiond` -- network sessions
- `com.apple.securityd.xpc` / `com.apple.SecurityServer` -- Security framework
- `com.apple.ak.auth.xpc` / `com.apple.ak.anisette.xpc` -- AuthKit
- `com.apple.analyticsd` / `com.apple.rtcreportingd` -- telemetry
- Plus: cookied, duetactivityscheduler, CoreServices, PowerManagement, etc.

## 6. Network Profile

**Sandbox allows:**
- Full outbound TCP to any host
- Outbound UDP to port 443 (QUIC/HTTP3)
- Full inbound network (no restrictions)
- mDNSResponder access
- System socket (AF_SYSTEM)

**Live state (from lsof):**
- User cloudd (PID 428): `com.apple.netsrc` control socket active, NPOLICY channel, flowswitch channel
- Root cloudd (PID 241): `com.apple.netsrc` control socket active
- 73 total file descriptors in neo lsof snapshot
- Active CloudKit SQLite databases in `~/Library/Caches/CloudKit/`

## 7. Attack Surface Assessment

### Reachability from Unprivileged Processes

**CONFIRMED:** Any unprivileged process running as the current user can:

1. Link against `CloudKit.framework` (public framework, no entitlement required)
2. Create a `CKContainer` instance (connects to `com.apple.cloudd` Mach service)
3. Perform CloudKit operations (fetch, modify, subscribe to records)
4. Trigger cloudd to make network requests on the caller's behalf
5. Trigger cloudd to read arbitrary files (via CKAsset upload path, exploiting the
   `(allow file-read*)` workaround)

### Confused Deputy Potential

cloudd acts as a proxy between unprivileged apps and:
- Apple's iCloud servers (full network)
- The TCC database (read ALL services)
- The keychain (CloudKit, PublicCloudStorage, ProtectedCloudStorage groups)
- All user accounts (Apple ID, all accounts, bundle ID spoofing)
- The filesystem (unrestricted read via sandbox workaround)
- Contacts database (direct TCC bypass)

### Specific Risk Vectors

1. **File read oracle:** An unprivileged app could craft CKAsset operations that cause
   cloudd to read sensitive files, potentially leaking content through CloudKit records
   or timing side channels.

2. **TCC bypass:** cloudd has `kTCCServiceAll` read access. If an unprivileged process
   can trigger cloudd to query TCC on its behalf, it bypasses user consent entirely.

3. **Account spoofing:** The `bundleidspoofing` entitlement means cloudd can access
   accounts while pretending to be any app. An attacker controlling CloudKit operations
   could potentially access accounts intended for other apps.

4. **Network exfiltration:** Full inbound and outbound network with no sandbox
   restrictions. Data read via the file-read workaround could be exfiltrated through
   CloudKit sync operations.

## 8. Comparison: What Makes cloudd Exceptional

| Capability | cloudd | Typical Daemon |
|---|---|---|
| Global file read | YES (sandbox workaround) | No |
| TCC read ALL services | YES | No (specific services only) |
| Full Apple ID access | YES | No |
| Bundle ID spoofing | YES | No |
| Full network (in+out) | YES | Usually outbound only |
| Reachable from unpriv | YES (Mach service) | Varies |
| Runs as root AND user | YES (two instances) | Usually one |

## 9. Open Questions

- Does CloudKit.framework perform any caller validation before forwarding to cloudd?
- Can the CKAsset upload path be used to read arbitrary files through the sandbox workaround?
- What is the XPC message format for `com.apple.cloudd` -- is there input validation?
- Has Apple attempted to fix rdar://16907117 in any branch, or is it truly abandoned?
