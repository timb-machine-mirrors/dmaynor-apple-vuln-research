# Report-Only / Effectively Unsandboxed Root Daemons — Deep Analysis

**Date:** 2026-04-22
**Host:** testmule (macOS 15.x, Apple Silicon)
**Method:** Read-only enumeration of sandbox profiles, entitlements, LaunchDaemon plists, lsof

## Executive Summary

Five high-value root daemons were flagged from the sandbox audit as having "report-only" or effectively absent sandbox enforcement. Upon deeper analysis, the situation is nuanced:

- **logind** — NO sandbox profile at all. Completely unsandboxed.
- **coreservicesd** — Has sandbox with `(deny default)` but grants `(allow file-read*)` globally. Network access NOT granted (significant restriction).
- **mds/mds_stores** — Has sandbox with `(deny default)` + `(debug deny)` (logs all denials). `mds` has `(allow file-read*)` globally. mds_stores is more restricted.
- **apsd** — Has sandbox with `(deny default)`. Grants `(system-network)` + outbound TCP. Profile is moderately restrictive but allows broad network egress.
- **cloudd** — Has sandbox with `(deny default)` + `(debug deny)`. Grants `(allow file-read*)` globally + `(system-network)` + full `(allow network-inbound)` + `(allow network-outbound)`. Effectively minimal restriction.

**The "report-only" classification is most accurate for logind (no sandbox) and cloudd (sandbox is nearly permissive). coreservicesd and mds have real restrictions on network and write access. apsd has a functional sandbox but with broad Mach service reach.**

---

## 1. mds (Spotlight) — HIGHEST PRIORITY

### Sandbox Status
- **Profile:** `/usr/share/sandbox/mds.sb`
- **Mode:** `(deny default)` with `(debug deny)` — denials ARE enforced but also logged
- **Key grants:** `(allow file-read*)` globally, extensive file-write to Spotlight indices
- **Network:** Only unix sockets to syslog/asl — NO TCP/UDP network access
- **Classification:** Sandbox present but file-read is unrestricted

### Binary & Process
- **Path:** `/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/Metadata.framework/Versions/A/Support/mds`
- **PID:** 123, runs as **root**
- **FDs:** 46 open file descriptors

### Entitlements (CRITICAL)
| Entitlement | Impact |
|---|---|
| `com.apple.private.tcc.allow: kTCCServiceSystemPolicyAllFiles` | **FULL DISK ACCESS** — bypasses TCC for ALL files |
| `com.apple.private.vfs.fsevents-watcher` | Receives real-time filesystem event notifications |
| `com.apple.private.corespotlight.internal` | Internal Spotlight APIs |
| `com.apple.private.photos.library.deleted` | Can read deleted photos |
| `com.apple.private.security.storage.spotlight` | Keychain/security storage for Spotlight data |
| `com.apple.private.launchservices.cansetapplicationstrusted` | Can mark applications as trusted |
| `com.apple.private.backgroundtaskmanagement.manage` | Can manage background task scheduling |

### Mach Services
- `com.apple.metadata.mds`
- `com.apple.metadata.mds.legacy`
- `com.apple.metadata.mds.xpcs`
- `com.apple.metadata.mds.cachedelete`

### lsof Highlights
- Spotlight index stores on all mounted volumes (Data, Preboot, X9_Pro external)
- `/System/Volumes/Data/.Spotlight-V100/` — main index
- `/private/var/db/Spotlight-V100/` — boot volume index
- `/Volumes/X9_Pro/.Spotlight-V100/` — external volume index
- FSEvents watcher fd open
- User Spotlight library at `/Users/dmaynor/Library/Spotlight`

### Attack Value Assessment
- **If compromised:** Full read access to every file on every mounted volume. Can read deleted photos. Has kTCCServiceSystemPolicyAllFiles which bypasses ALL TCC prompts. Could index and exfiltrate any user data. Could mark malicious apps as trusted via LaunchServices entitlement.
- **Reachability:** Yes — any app can query Spotlight via NSMetadataQuery / MDQuery framework. The `com.apple.metadata.mds` Mach service is reachable from user processes. Crafted Spotlight importers (mdimporter bundles) are loaded by mdworker processes that mds orchestrates.
- **Data access:** Literally everything — all files on all volumes, deleted photos, filesystem events in real-time.

### mds_stores (companion)
- **Profile:** `/usr/share/sandbox/mds_stores.sb` — more restricted than mds
- **Does NOT have** `(allow file-read*)` globally — uses parameterized path restriction
- **Has:** `com.apple.private.corespotlight.internal`, `com.apple.private.security.storage.spotlight`
- **Not running** at time of enumeration (on-demand via mds)

---

## 2. apsd (Apple Push Notification Service) — HIGH PRIORITY

### Sandbox Status
- **Profile:** `/System/Library/Sandbox/Profiles/apsd.sb`
- **Mode:** `(deny default)` — standard deny, no debug flag
- **Key grants:** `(system-network)`, `(allow network-outbound ... (remote tcp))` — full outbound TCP
- **File access:** Read-write to TMPDIR, APS data dir, keychain files. Not global file-read.
- **Classification:** Functional sandbox but with broad network egress and massive Mach service reach

### Binary & Process
- **Path:** `/System/Library/PrivateFrameworks/ApplePushService.framework/apsd`
- **PID:** 136, runs as **root**
- **FDs:** 24 open

### Entitlements (CRITICAL)
| Entitlement | Impact |
|---|---|
| `com.apple.private.system-keychain` | Access to System keychain |
| `com.apple.keystore.access-keychain-keys` | Direct keystore key access |
| `com.apple.keystore.sik.access` | System Identity Key access |
| `com.apple.security.attestation.access` | Device attestation |
| `com.apple.mobileactivationd.device-identifiers` | Device serial/UDID access |
| `com.apple.private.network.socket-delegate` | Can create sockets on behalf of other processes |
| `com.apple.private.dark-wake-network-reachability` | Network during sleep |
| `com.apple.private.iokit.interactive-push` | IOKit push notifications |
| `com.apple.private.necp.match` | Network Extension Control Policy matching |

### Mach Services
- `com.apple.apsd` (own service)
- **Routes to 50+ client services** including: identityservicesd, backupd, findmydeviced, mdmclient, gamed, photos, Safari sync, iMessage, FaceTime, homed, seld, podcasts, StatusKit, and more

### lsof Highlights
- `/private/var/root/Library/Group Containers/group.com.apple.apsd/ApplePushService/aps.db` — push notification database (SQLite)
- CHAN fd with flowswitch — kernel networking channel
- netsrc control socket — network source tracking
- `/Library/Keychains/` access
- No active TCP connections visible (may use kernel channels instead of userspace sockets)

### Attack Value Assessment
- **If compromised:** Persistent encrypted channel to Apple's push infrastructure (17.0.0.0/8). Can impersonate any push notification to any app on the device. Has socket-delegate entitlement to create network connections as other processes. System keychain access. Could be used for C2 channel that looks like legitimate Apple push traffic. MDM push relay capability.
- **Reachability:** Partially — apps register for push notifications through frameworks that communicate with apsd. The `com.apple.apsd` Mach service is the entry point. Push topic registration is the primary attack surface from unprivileged code.
- **Data access:** Push notification content for all apps, device identity (UDID, serial), system keychain, APS tokens/keys.

---

## 3. coreservicesd — MEDIUM-HIGH PRIORITY

### Sandbox Status
- **Profile:** `/System/Library/Sandbox/Profiles/com.apple.coreservicesd.sb`
- **Mode:** `(deny default)` — standard enforcement
- **Key grants:** `(allow file-read*)` globally, FSEvents watcher, limited file-write (temp/cache dirs + System caches)
- **Network:** NOT granted — no network access at all
- **Mach lookup:** Only diskarbitrationd — very restricted IPC
- **Classification:** Sandbox present with broad file-read but strong network and IPC restrictions

### Binary & Process
- **Path:** `/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/CarbonCore.framework/Versions/A/Support/coreservicesd`
- **PID:** 172, runs as **root**
- **FDs:** 9 (very low — lean process)

### Entitlements
| Entitlement | Impact |
|---|---|
| `com.apple.private.vfs.fsevents-watcher` | Real-time filesystem event monitoring |
| `com.apple.system-task-ports.token.control` | **Task port token control** — can potentially inspect/control other processes |

### Mach Services
- `com.apple.CoreServices.coreservicesd` (ResetAtClose: true)

### lsof Highlights
- Minimal open files — just binary, dyld, logging plist
- FSEVENT fd — actively watching filesystem events
- No network connections
- No database files open

### Attack Value Assessment
- **If compromised:** FSEvents gives real-time visibility into all file operations. `system-task-ports.token.control` is a powerful entitlement for process inspection. coreservicesd handles LaunchServices database (UTI type mapping, default app handling, file type associations). Could redirect file opens to malicious apps by corrupting type mappings. Can write to System Library caches.
- **Reachability:** Yes — heavily used. Every `NSWorkspace.open()`, Launch Services query, UTI resolution goes through coreservicesd. The Mach service `com.apple.CoreServices.coreservicesd` is queried constantly by all GUI apps.
- **Data access:** All filesystem events (who opened what, when), LaunchServices database, file type associations. Can read any file on disk.

---

## 4. logind — MEDIUM PRIORITY

### Sandbox Status
- **Profile:** NONE — no sandbox profile exists anywhere
- **Mode:** **Completely unsandboxed**
- **Classification:** True unsandboxed

### Binary & Process
- **Path:** `/System/Library/CoreServices/logind`
- **PID:** 153, runs as **root**
- **FDs:** 8 (minimal)

### Entitlements
| Entitlement | Impact |
|---|---|
| `com.apple.private.sessionmanager` | Session management — login/logout control |
| `com.apple.SystemConfiguration.SCDynamicStore-write-access` | Can write `State:/Users/ConsoleUser` to dynamic store |
| `com.apple.private.tcc.allow: kTCCServiceSystemPolicySysAdminFiles` | SysAdmin file access |

### Mach Services
- `com.apple.logind`

### lsof Highlights
- Absolutely minimal — just the binary and dyld loaded
- No network, no databases, no interesting file handles
- Lightweight daemon, likely just handles login session events

### Attack Value Assessment
- **If compromised:** Controls user login sessions. SCDynamicStore write access to ConsoleUser means it can change which user the system thinks is logged in. SessionManager entitlement controls session creation/destruction. SysAdmin file TCC access. However, the attack surface to reach it is small.
- **Reachability:** Limited — `com.apple.logind` Mach service exists but likely only accepts connections from loginwindow and other privileged session management processes. Not easily reachable from unprivileged apps.
- **Data access:** Login session state, console user identity. Limited data footprint but high-privilege operations.

---

## 5. cloudd (CloudKit Daemon) — HIGH PRIORITY

### Sandbox Status
- **Profile:** `/usr/share/sandbox/com.apple.cloudd.sb`
- **Mode:** `(deny default)` + `(debug deny)` — denials enforced AND logged
- **Key grants:** `(allow file-read*)` globally, `(system-network)`, `(allow network-outbound)`, `(allow network-inbound)` — nearly full network access
- **Comment in profile:** `"Remove horrible read-everything workaround in sandbox"` (rdar://problem/16923313) — Apple acknowledges this is a workaround they intend to fix
- **Classification:** Effectively minimal sandbox — broad file-read + full network + full IPC

### Binary & Process
- **Path:** `/System/Library/PrivateFrameworks/CloudKitDaemon.framework/Support/cloudd`
- **PID:** 428, runs as **dmaynor** (user context, system instance also exists)
- **FDs:** 53 open

### Entitlements (EXTENSIVE — most entitled daemon in this set)
| Entitlement | Impact |
|---|---|
| `com.apple.accounts.appleaccount.fullaccess` | **Full Apple ID account access** |
| `com.apple.private.accounts.allaccounts` | Access all accounts on device |
| `com.apple.private.accounts.bundleidspoofing` | Can spoof bundle IDs for account access |
| `com.apple.private.tcc.allow: kTCCServiceAddressBook, kTCCServiceLiverpool` | Contacts + location access |
| `com.apple.private.tcc.manager.access.read: kTCCServiceAll` | **Can READ TCC decisions for ALL services** |
| `com.apple.private.tcc.manager.access.modify: kTCCServiceLiverpool` | Can modify location TCC |
| `com.apple.private.tcc.manager.access.delete: kTCCServiceLiverpool` | Can delete location TCC |
| `com.apple.authkit.client.private` | Private AuthKit (Apple ID auth) |
| `com.apple.cdp.utility` + `com.apple.cdp.walrus` | Cloud Data Protection |
| `com.apple.private.aps-connection-initiate` | Can initiate push connections |
| `com.apple.private.ckks.plaintextfields` | Can access CKKS plaintext fields (CloudKit Key-Value sync) |
| `com.apple.private.ckks.currentitempointers_read` | Read CKKS current item pointers |
| `keychain-cloud-circle` | CloudKit keychain sync circle |
| `com.apple.private.keychain.sysbound` | System-bound keychain items |
| `com.apple.private.dark-wake-push` | Network during sleep (push) |
| `com.apple.private.associated-domains` | Associated domain handling |
| `com.apple.security.personal-information.addressbook` | Contact data |
| `com.apple.securebackupd.access` | Secure backup access |
| `com.apple.private.vfs.open-by-id` | Open files by inode ID |
| `com.apple.networkd.configure_connection_pool` | Configure network connection pools |

### Mach Services
- `com.apple.cloudd.system`
- `com.apple.cloudd.system.cache-delete`
- `com.apple.cloudasset.cloudd.system`

### lsof Highlights
- CloudKit databases: `CloudKitMetadata`, `CloudKitOperationInfo`, `cloudd_db/db` (all SQLite)
- Network: CHAN flowswitch (kernel network channel) + netsrc control
- LaunchServices csstore open
- User-space databases in `~/Library/Caches/CloudKit/`

### Attack Value Assessment
- **If compromised:** The most dangerous daemon in this set. Full Apple ID account access + bundle ID spoofing = can authenticate as any app. TCC manager read for ALL services = can enumerate every privacy permission. Full network (inbound + outbound) = can establish C2. Keychain cloud circle access = potentially access synced secrets. Can read all files. Contact and location data. Secure backup access.
- **Reachability:** Yes — CloudKit framework (CKContainer, CKDatabase) is used by most iCloud-enabled apps and talks to cloudd. The system instance runs as root, user instance as the logged-in user.
- **Data access:** All CloudKit databases (photos, contacts, documents, health if synced), all files on disk, Apple ID credentials, TCC database (read), keychain sync data, push notification channels.

---

## Priority Ranking for Exploitation Research

| Rank | Daemon | Why |
|---|---|---|
| 1 | **cloudd** | Broadest entitlements, weakest sandbox (Apple admits it), full network, Apple ID access, TCC manager read. Reachable via CloudKit framework. |
| 2 | **mds** | kTCCServiceSystemPolicyAllFiles = full disk access. Indexes everything. Reachable via Spotlight queries. No network (limits exfil but not local damage). |
| 3 | **apsd** | Persistent Apple network channel, socket-delegate, system keychain. Perfect C2 channel disguised as push traffic. Moderate reachability. |
| 4 | **coreservicesd** | task-port-token control + FSEvents + LaunchServices manipulation. Very reachable but no network. |
| 5 | **logind** | Completely unsandboxed but minimal attack surface and low reachability. Session hijack potential. |

## Key Research Vectors

1. **cloudd bundle ID spoofing** — `com.apple.private.accounts.bundleidspoofing` + `com.apple.private.accounts.allaccounts` combined with CloudKit framework reachability. Can an unprivileged app trigger cloudd to authenticate as a different app?

2. **mds importer injection** — Spotlight importers (mdimporter bundles) are loaded to parse file types. A malicious file could trigger a vulnerable importer, and mds orchestrates this with root + full disk access.

3. **apsd as C2 channel** — After initial compromise, using apsd's persistent TCP connection to Apple (courier.push.apple.com:5223) as a covert channel. The socket-delegate entitlement is particularly interesting.

4. **coreservicesd UTI confusion** — Manipulate file type associations to redirect file opens. Write access to System Library caches + task-port-token control.

5. **cloudd's "horrible workaround"** — The comment `rdar://problem/16923313` explicitly states the `(allow file-read*)` is a workaround. This has persisted since at least 2014 (rdar://16907117 referenced). Apple has not fixed it in 12+ years.

## Raw Data Paths
- Sandbox profiles: `/System/Library/Sandbox/Profiles/`, `/usr/share/sandbox/`
- LaunchDaemon plists: `/System/Library/LaunchDaemons/com.apple.{apsd,cloudd,coreservicesd,logind,metadata.mds}.plist`
- Binaries enumerated via codesign at paths listed above
