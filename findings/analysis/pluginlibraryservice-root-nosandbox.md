# PlugInLibraryService: Root Daemon, No Entitlements, No Sandbox

**Date:** 2026-04-22
**Target:** Neo2 (A18 Pro, macOS 26.4.1) vs M5 Air (macOS 26.4.1)
**Binary:** `/System/Library/Frameworks/NetFS.framework/Versions/A/XPCServices/PlugInLibraryService.xpc/Contents/MacOS/PlugInLibraryService`
**Bundle ID:** `com.apple.filesystems.netfs.PlugInLibraryService`

## Summary

PlugInLibraryService is a NetFS plugin host XPC service that runs as **root** with **zero entitlements** and **no dedicated sandbox profile**. It dynamically loads network filesystem plugin bundles from two search paths, one of which (`/Library/Filesystems/NetFSPlugins`) is outside the SSV. Multiple instances run simultaneously — one as root and several as unprivileged users.

## Binary Details

- **Type:** XPC Service (ServiceType: Application)
- **Arch:** Universal (x86_64 + arm64e)
- **Size:** 302,768 bytes
- **Signed by:** Apple Software Signing (platform binary)
- **Entitlements:** NONE (codesign returns only the executable path)
- **Sandbox profile:** NONE (no matching profile in `/System/Library/Sandbox/Profiles/`)
- **Code signing flags:** 0x0 (none) — no hardened runtime, no library validation

## Linked Frameworks

| Framework | Significance |
|-----------|-------------|
| NetAuth | Network authentication |
| DiskArbitration | Disk mount/unmount operations |
| Foundation / CoreFoundation | Standard |
| Security | Code signing validation of plugins |
| SystemConfiguration | Network configuration |

## Plugin Loading Architecture

### Search Paths (confirmed via strings)

1. **`/Library/Filesystems/NetFSPlugins`** — OUTSIDE Signed System Volume
2. **`/System/Library/Filesystems/NetFSPlugins`** — Inside SSV (read-only)

### Currently Installed Plugins (SSV path)

| Plugin | Protocol |
|--------|----------|
| smb.bundle | SMB/CIFS |
| afp.bundle | AFP (AppleShare) |
| nfs.bundle | NFS |
| ftp.bundle | FTP |
| http.bundle | HTTP/WebDAV |
| xpc.bundle | XPC transport |

### Plugin Validation (from strings analysis)

The loader performs these checks on plugin contents:
1. `lstat` each item in the plugin bundle
2. Reject symlinks pointing outside the plugin
3. **Ownership check:** Must be owned by root:wheel
4. **Writability check:** Must not be writable by non-root
5. `SecStaticCodeCreateWithPath` — creates a code signing reference
6. `SecStaticCodeCheckValidityWithErrors` — validates code signature

**Key function:** `LoadPlugin()` in `URLMount.c`
**Scan function:** `ScanAllPluginsInLibrary()` / `ScanAllPluginsInLibraryOverXPC()`

## Runtime State (Neo2 lsof)

| PID | User | Notes |
|-----|------|-------|
| 268 | **root** | Root instance — the critical one |
| 578 | dmaynor | User instance |
| 663 | dmaynor | User instance |
| 1574 | dmaynor | User instance |
| 1908 | dmaynor | User instance |

All instances have stdin/stdout/stderr connected to `/dev/null`. No open network sockets, no open files beyond the binary and logging cache.

## Neo2 vs M5 Air Comparison

| Property | Neo2 (A18 Pro) | M5 Air |
|----------|---------------|--------|
| Runs as root | **YES** (PID 268) | **YES** (sudo lsof confirms root instance) |
| User instances | 4 (dmaynor) | 3 (dmaynor) |
| Binary path | Identical | Identical |
| Behavior | Same — runs unsandboxed as root on both |

**Finding:** Both devices run PlugInLibraryService as root with no sandbox. This is not A18-specific — it is a systemic macOS design pattern.

## /Library/Filesystems/NetFSPlugins Analysis

```
drwxr-xr-x  2 root  wheel  sunlnk 64 Apr  6 04:10 NetFSPlugins
```

- **Permissions:** 755 (root:wheel) — requires root to write
- **sunlnk flag:** Present — this is a SIP "sunlink" restriction, preventing deletion of the directory
- **Current contents:** EMPTY (no third-party plugins installed)
- **Write test:** `touch` returns "Permission denied" for non-root user

### Attack Path Assessment

To place a malicious plugin in `/Library/Filesystems/NetFSPlugins`, an attacker would need:

1. **Root access** (directory is 755 root:wheel)
2. **NOT SIP-protected for writes** — the `sunlnk` flag only prevents unlinking the directory itself, NOT writing files into it
3. The plugin must pass: root:wheel ownership, no world-writable bits, valid code signature (`SecStaticCodeCheckValidityWithErrors`)

### Key Question: What Does SecStaticCodeCheckValidityWithErrors Actually Enforce?

The strings show `SecStaticCodeCreateWithPath` and `SecStaticCodeCheckValidityWithErrors` are called, but the critical question is **what requirement is passed**. Options range from:
- `kSecCSCheckAllArchitectures` only (any valid signature accepted) — **WEAK**
- Specific Apple signing requirement — **STRONG**
- Hardcoded CDHash list — **STRONGEST**

Without disassembly, we cannot confirm which validation level is used. If it only checks for "any valid signature," an attacker with root + a developer certificate could load arbitrary code.

## Security Assessment

### What Makes This Notable

1. **No entitlements** — unusual for a root-running service on modern macOS
2. **No sandbox** — runs with full root filesystem access
3. **Dynamically loads code** — plugin architecture inherently expands attack surface
4. **Two search paths** — one outside the SSV, writable by root
5. **XPC ServiceType: Application** — not a privileged helper, launched on-demand by XPC

### Mitigating Factors

1. Plugin directory requires root to write to
2. Plugin validation checks ownership (root:wheel) and writability
3. Code signature validation is performed (exact strictness TBD)
4. Directory has sunlnk SIP flag (can't delete the directory)
5. SIP would need to be disabled OR the attacker already has root

### Attack Scenario: Post-Root Persistence

If an attacker achieves root (e.g., via kernel exploit or another vulnerability):
1. Create a malicious NetFS plugin bundle in `/Library/Filesystems/NetFSPlugins/`
2. Set ownership to root:wheel, permissions to 755/644
3. Sign with a valid Apple Developer certificate (if signature check only requires "valid")
4. Plugin gets loaded by PlugInLibraryService on next network filesystem operation
5. Code executes as root, unsandboxed, in a legitimate Apple process

This would be a **persistence mechanism** rather than a privilege escalation — the attacker already needs root, but gains:
- Code execution inside an Apple-signed process (AV evasion)
- Persistence across reboots (plugin remains in /Library)
- Triggered by normal user activity (Finder browsing network shares)
- No sandbox restrictions on the loaded code

### Severity Rating

**Medium** as a standalone finding. Escalates to **High** if:
- The code signature validation only checks for "any valid signature" (not Apple-only)
- There exists a separate vulnerability that allows writing to `/Library/Filesystems/NetFSPlugins/` without root (e.g., a TCC bypass or confused deputy)

## Recommended Next Steps

1. **Disassemble `LoadPlugin()` in URLMount.c** — determine exact `SecStaticCodeCheckValidityWithErrors` requirements
2. **Test plugin loading** — create a minimal NetFS plugin signed with a developer cert, place in `/Library/Filesystems/NetFSPlugins/`, trigger network mount
3. **Check if NetFS API calls from unprivileged processes trigger root instance** — can a user-space process cause PID 268 (root) to load a new plugin?
4. **Monitor with Endpoint Security** — watch for `ES_EVENT_TYPE_NOTIFY_EXEC` or `dlopen` events from PID 268
5. **Check if `kSecCSCheckAllArchitectures` is the only flag** vs `kSecCSStrictValidate` or an explicit Apple anchor requirement
