# Phase 35: Privacy Boundary Testing — Keychain, Pasteboard, Spotlight & Process Sniffing

**Date:** 2026-03-15
**Target:** MacBook Neo (A18 Pro, t8140), macOS 26 Tahoe
**Test UID:** 501 (dmaynor), non-sandboxed command-line tools, no TCC permissions granted

## Summary

Systematic audit of macOS privacy APIs from unprivileged processes. Key findings:

1. **Keychain: 72 generic passwords + 2 internet passwords enumerable by label** — WiFi SSIDs, Bluetooth pairing keys, GitHub credentials, Siri identifiers, iCloud account, Handoff keys, app-specific tokens. Password **data** is ACL-protected (error -50), but **metadata** (labels, account names, service names) is fully readable.

2. **Pasteboard: Full clipboard readable without TCC** — general pasteboard content (text, RTF), drag pasteboard data, Find pasteboard all accessible. No permission prompt. Polling-based monitoring works.

3. **Spotlight: kMDItemTextContent searchable for all indexed files** — 395 documents containing "password" found. File paths, sizes, creation dates, and **text content previews** returned for all user-accessible files. Scope limited to user-readable paths (no /Library, /private/var).

4. **Process info: 579 processes visible, 145 root daemons with full paths** — 38 unique UIDs enumerable. Task info (memory, CPU, syscall counts, thread counts) and file descriptors readable for same-UID processes. Cross-UID process details (FDs, args, regions) properly blocked.

## 35.1 Keychain Unprivileged Data Access

### What's Accessible

**72 generic password items** (attributes only, no data):

| Category | Count | Sensitive Data Exposed |
|----------|-------|----------------------|
| WiFi SSIDs (AirPort) | 10 | Network names: BigRed, gulacreek32, BigLiz, Childs Wifi, tns_guest, patsynet, iPhone, gulacreek22, Soundwave-Superior-Autobots-Infe, BigRed-Top, gulacreek, LockedAndCocked |
| Bluetooth pairing (BluetoothLE) | 9 | Device MAC addresses in account field (Public XX:XX:XX:XX:XX:XX Random CE:E6:0C:39:1A:D6) |
| BluetoothGlobal keys | 12 | Identity Root, Encryption Root, Cloud Private/Public Key Root, Cloud Nonce/Master Key Root, Non-Connectable identity, CT TKPeriod, CT TEK, Local Device Identifier, Identity Root Key |
| Siri/Assistant | 8 | Host Creation UUID, Server Certificate Data, fixedDeviceId, User Identifier, Logging ID, Speech Identifier, Validation Data, AnalyticsIdentifiers.checkpoint |
| Handoff encryption | 3 | Handoff decryption keys (EAE42AF7, 88D442EA, CFDAAF18), own encryption key |
| App credentials | 4 | GitHub (gh:github.com, account=dmaynor), Claude Code, VS Code Safe Storage |
| iCloud | 1 | dmaynor@gmail.com, account=59372892, service=iCloud |
| Continuity encryption | 1 | handoff-own-encryption-key |
| MobileBluetooth | 2 | MAC addresses: 00:F3:9F:6B:A7:3D, 74:77:86:2F:F4:55 |
| WiFiAnalytics | 4 | airportd token store, persistence data |
| CommCenter | 2 | Thumper device certificates |
| Other | 17 | Apple Persistent State, ProtectedCloudStorage, MetadataKeychain, AirPlay identity, FaceTime caller ID, TelephonyUtilities, IND registration, LaunchServices |

**2 internet password items:**
- `github.com` (account=dmaynor, proto=htps)
- `proxy.attacker.com` (account=user, port=8080, proto=htpx) — from Phase 33 research

**6 cryptographic keys** accessible (attributes only): systemdefault (2), kerberos.kdc (2), generic (2)

**2 certificates:** com.apple.systemdefault, com.apple.kerberos.kdc

**System keychain (/Library/Keychains/System.keychain):** 40 generic passwords accessible — same BluetoothGlobal, WiFiAnalytics, AirPort, BluetoothLE items visible from system keychain too.

### What's Blocked

- **Password data (kSecReturnData):** Error -50 (paramErr) — requires per-item ACL authorization
- **Access group filtering:** `com.apple.identities` returns all 72 items (effectively same as default). Other groups return no items (com.apple.token, com.apple.cfnetwork, com.apple.safari.credit-cards, etc.)
- **Identities (cert+key pairs):** 0 accessible
- **Data extraction:** No password/secret values exposed. Only metadata.

### Security Assessment

**Privacy Impact: MEDIUM-HIGH**
- Complete WiFi history (SSID names reveal location patterns — home/work/visited locations)
- Bluetooth device tracking (MAC addresses of paired/nearby devices)
- Account enumeration (GitHub username, iCloud email, Siri device identifiers)
- Application inventory (Claude Code, VS Code, Safari AutoFill)
- Handoff key metadata (UUIDs of Continuity sessions)
- Combined with system_profiler findings (Phase 34), forms comprehensive device/user fingerprint

**Positive:** Password data is properly ACL-protected. No actual secrets leak.

## 35.2 Pasteboard/Clipboard Monitoring

### What's Accessible

**General pasteboard:** Fully readable without any permission.
- 6 types present: public.rtf (6589 bytes), public.utf8-plain-text (3478 bytes), public.utf16-external-plain-text (6676 bytes), plus NeXT/CorePasteboard equivalents
- Content readable in full

**Named pasteboards:**
- General: 6 types, changeCount=37
- Font, Ruler, Find: exist but empty (changeCount=0)
- Drag: 7 types including file URLs, Finder nodes, filename lists
- Custom pasteboards: can be created and accessed by name

### Monitoring Capability

- `[pb changeCount]` polling works — can detect clipboard changes at 100ms resolution
- No TCC prompt, no notification, no sandbox restriction
- Content readable immediately after change detected
- String, RTF, file URL, and binary data all accessible

### What's NOT Present

- No distributed notifications fired for clipboard changes (macOS 26)
- Custom named pasteboards (com.apple.accessibility.clipboard) are empty
- Pasteboard is user-scoped — other users' clipboards not accessible

### Security Assessment

**Privacy Impact: HIGH**
- Any unprivileged process can continuously monitor clipboard content
- Passwords copied from password managers are readable
- Copied files/URLs trackable
- No visual indicator or TCC gate
- macOS 26 does NOT add any clipboard protection (unlike iOS paste notifications)
- Polling at 100ms catches essentially everything

## 35.3 Spotlight Metadata Extraction

### What's Accessible

**Full text content search (kMDItemTextContent):**
- "password": 395 documents found with paths, sizes, dates
- "secret": 90 documents
- "api_key": 4 documents
- Text content previews returned for indexed documents

**File metadata without file access:**
- File paths, names, sizes, creation/modification dates
- Content types (UTI), owner UID/GID
- Application metadata: bundle IDs, versions, categories, use counts, last used dates
- 43 metadata attributes per Application bundle

**Scope boundaries:**
- `/Users/dmaynor/...`: Full access (2225 folders enumerated)
- `/Library/...`: Empty results (Spotlight doesn't index for unprivileged queries)
- `/System/Library/...`: Empty results
- `/private/var/...`: Empty results
- Cross-user (`/Users/otheruser/`): No results (properly scoped)

**Sensitive file discovery:**
- 16 `.pem` files found (all in /Library/Developer or /private/etc/ssl — system certs)
- 0 SSH keys (not in indexed scope)
- 8 `.db` files: applicationState.db, finance_local.db, finance_cloud.db, avatars.db, TextReplacements.db, pincode_defaults.db, UAFAssetSubscriptions.db
- 14 keychain-related files found

### Security Assessment

**Privacy Impact: MEDIUM**
- Full-text search reveals document contents through Spotlight index
- File paths and metadata enumerable for user-accessible locations
- Application usage patterns trackable (use counts, last used dates)
- Database file locations discoverable
- Properly scoped to user's own files — no cross-user or system file leaks
- kMDItemTextContent returns actual indexed text content — attackers can search for secrets in documents

## 35.4 Process Information Sniffing

### What's Accessible

**Process enumeration (sysctl KERN_PROC_ALL):**
- 579 processes visible from UID 501
- 145 root daemons with full binary paths
- 38 unique UIDs enumerable
- Process hierarchy (ppid, pgid), flags, comm names

**Same-UID process details (UID 501):**
- Full process arguments (KERN_PROCARGS2): loginwindow args="console", tccd args
- File descriptors: loginwindow has 9 FDs (vnodes to Metal cache, RenderBox.metallib)
- **tccd FD leak: fd=3 → /Users/dmaynor/Library/Application Support/com.apple.TCC/TCC.db** — confirms TCC database path
- Task info: virtual/resident memory, CPU time, syscall counts, thread counts, context switches, Mach message counts
- Memory region mappings with full paths (dylibs, data files loaded)

**Cross-UID process details — BLOCKED:**
- KERN_PROCARGS2: "Invalid argument" for root/other-UID processes
- PROC_PIDLISTFDS: "Operation not permitted" for cross-UID
- PROC_PIDTASKINFO: "Operation not permitted" for cross-UID
- PROC_PIDREGIONPATHINFO: No regions accessible for cross-UID

### Security Assessment

**Privacy Impact: MEDIUM**
- Root daemon inventory fully visible (names, paths, PIDs, parent hierarchy)
- Service account UIDs reveal daemon identities (_neuralengine, _audiomxd, _corespeechd, etc.)
- Same-UID process FDs reveal file paths being accessed (TCC.db path confirmed)
- Same-UID task info reveals behavioral patterns (syscall counts, message volumes)
- Cross-UID isolation is properly enforced for detailed info

## Combined Privacy Assessment

| Surface | Data Leaked | TCC Required? | Permission Prompt? |
|---------|------------|---------------|-------------------|
| Keychain attributes | 72 items: WiFi SSIDs, BT MACs, GitHub account, iCloud email, Siri IDs | No | No |
| Clipboard content | Full text, RTF, file URLs, continuous monitoring | No | No |
| Spotlight text search | Document content searchable, file paths/metadata | No | No |
| Process enumeration | 579 processes, 145 root daemons with paths | No | No |
| Same-UID process FDs | Open file paths (TCC.db, Metal caches) | No | No |
| system_profiler (Phase 34) | Serial numbers, MACs, 324 apps, battery serial | No | No |
| IOReport (Phase 21) | GPU/CPU/NVMe activity patterns | No | No |

**Combined fingerprint from unprivileged process:**
- Hardware: Serial, UDID, Hardware UUID, WiFi MAC, BT MAC, SSD serial, Battery serial
- User: iCloud email, GitHub username, Siri device IDs, FaceTime caller ID
- Location history: 10+ WiFi SSID names, BT device MACs with proximity
- Software: 324 installed apps with versions, use counts, last-used dates
- Behavior: CPU/GPU activity, clipboard content, document text search
- Network: 579 processes, daemon inventory, service account UIDs

All accessible from a non-sandboxed, non-entitled command-line tool running as UID 501.

## Tools Built

| Tool | Path | Purpose |
|------|------|---------|
| keychain_probe | tools/custom/keychain-probe/keychain_probe.m | SecItemCopyMatching + legacy keychain API |
| pasteboard_probe | tools/custom/pasteboard-probe/pasteboard_probe.m | NSPasteboard + continuous monitoring |
| spotlight_probe | tools/custom/spotlight-probe/spotlight_probe.m | MDQuery + text content search |
| procinfo_probe | tools/custom/procinfo-probe/procinfo_probe.m | sysctl + libproc cross-UID |

## Artifacts

- `artifacts/keychain-probe/keychain-probe-output.txt` — full keychain enumeration
- `artifacts/pasteboard-probe/pasteboard-probe-output.txt` — pasteboard dump
- `artifacts/spotlight-probe/spotlight-probe-output.txt` — Spotlight query results
- `artifacts/procinfo-probe/procinfo-probe-output.txt` — process info dump
