# Platform Binary Survey — A18 Pro (macOS 26 Tahoe)

**Date:** 2026-03-12
**Target:** MacBook Neo (Mac17,5), Apple A18 Pro

## Summary

Platform binaries are Apple-signed executables with `Platform identifier=26` in their code signature. They receive special trust from AMFI — bypassing certain code signing and library validation checks that apply to non-platform code. On this system, **all platform binaries carry Platform identifier=26** (macOS 26 Tahoe).

## Platform Binary Counts by Directory

| Directory     | Platform Binaries | Total Files | Non-Platform | Perm Denied |
|---------------|------------------:|------------:|-------------:|------------:|
| /usr/bin      |               654 |         921 |          266 |           1 |
| /usr/sbin     |               198 |         225 |           27 |           2 |
| /usr/libexec  |               371 |         386 |           15 |           1 |
| /sbin         |                73 |          74 |            1 |           0 |
| **Total**     |          **1,296** |    **1,606** |      **309** |       **4** |

Platform binary ratio: **80.7%** of all binaries across these directories.

### Non-Platform Binaries (Security-Relevant Observations)

Non-platform binaries fall into clear categories:

1. **Shell builtins / aliases** (not real executables): `alias`, `bg`, `cd`, `command`, `fc`, `fg`, `getopts`, `hash`, `jobs`, `kill.d`, `read`, `type`, `ulimit`, `umask`, `unalias`, `wait`
2. **Perl scripts / modules** (5.34 series): `binhex.pl`, `cpan`, `corelist`, `dbicadmin`, `enc2xs`, `json_pp`, `perlbug`, `perldoc`, `prove`, `ptar`, etc.
3. **DTrace scripts**: `bitesize.d`, `cpu_profiler.d`, `cpuwalk.d`, `creatbyproc.d`, `dappprof`, `dapptrace`, `errinfo`, `execsnoop`, `iosnoop`, `iotop`, `opensnoop`, etc.
4. **Ruby tools**: `erb`, `gem`, `irb`, `rails`, `rake`, `rdoc`, `ri`
5. **Net-SNMP tools**: `fixproc`, `mib2c`, `snmpconf`, `snmp-bridge-mib`, `traptoemail`, `tkmib`
6. **Xsan/StorNext**: `cvadmin`, `cvdb`, `cvdbset`, `cvfsck`, `cvfsdb`, `cvfsid`, `cvgather`, `cvlabel`, `cvmkfs`, `cvupdatefs`, `cvversions`, `snfsdefrag`, `sndiskmove`, `snquota`, `mount_acfs`
7. **Misc utilities**: `curl-config`, `cups-config`, `pcap-config`, `xml2-config`, `man`, `ssh-copy-id`, `vimtutor`, `update_dyld_shared_cache`, `sudo` (permission denied)

**Key finding:** `/usr/libexec` has the highest platform binary ratio (96.1%), consistent with it hosting critical system daemons. Only 15 binaries there are non-platform.

## AMFI-Related Entitlements

### Trust Cache Entitlements (Highest Privilege)

Binaries that can load or manipulate the system trust cache:

| Entitlement | Binaries |
|---|---|
| `com.apple.private.amfi.can-load-trust-cache` | cryptexd, MobileStorageMounter, NRDUpdated, softwareupdated (daemons); corestoragehelperd, countryd, cryptexd, MobileStorageMounter, nlcd, NRDUpdated (libexec) |
| `com.apple.private.pmap.load-trust-cache` | Same set + update_dyld_shared_cache (usr/bin) |
| `com.apple.private.unload-trust-cache` | amfid only |
| `com.apple.private.amfi.can-check-trust-cache` | amfid only |
| `com.apple.private.img4.nonce.trust-cache` | amfid only |

### amfid Entitlements (Full Set)

`/usr/libexec/amfid` — Apple Mobile File Integrity daemon:
- `com.apple.developer.hardened-process`
- `com.apple.private.amfi.developer-mode-control`
- `com.apple.private.iokit.nvram-read-access`
- `com.apple.private.iokit.nvram-write-access`
- `com.apple.private.security.storage.amfid`
- `com.apple.private.tcc.allow` → `kTCCServiceSystemPolicyAllFiles`
- `com.apple.security.exception.iokit-user-client-class` → `AppleMobileFileIntegrityUserClient`

### AMFI Version Restriction

`com.apple.private.amfi.version-restriction` — Found on 27 binaries across all directories. Controls minimum OS version enforcement.

### Other AMFI Entitlements (amfid exclusive)
- `com.apple.private.amfi.can-set-denylist`
- `com.apple.private.amfi.garbage-collect-profiles`
- `com.apple.private.amfi.developer-mode-control`
- `com.apple.private.amfi.set-permissive` (libexec only)
- `com.apple.private.amfi.can-allow-non-platform` (libexec only)

## platform-application Entitlement

Distinct from Platform identifier (code signature flag), this is a runtime entitlement key. 67 binaries carry it:

- **Daemons (15):** aned, aneuserd, audioclocksyncd, cfprefsd, diagnosticd, diagnosticservicesd, diskimagesiod, IOAccelMemoryInfoCollector, IOMFB_bics_daemon, IOMFB_FDR_Loader, lightsoutmanagementd, powerdatad, tzd, xartstorageremoted, xpcroleaccountd
- **/usr/bin (32):** eslogger, fdesetup, fileproviderctl, fontrestore, footprint, fs_usage, gcore, gktool, hdiutil, heap, hidutil, hpmdiagnose, IOAccelMemory, IOMFB_FDR_Loader, IOSDebug, kextutil, kmutil, ktrace, leaks, log, login, lsappinfo, lsmp, malloc_history, mddiagnose, mdutil, modelcatalogdump, modelmanagerdump, + 4 more
- **/usr/libexec (19):** aned, aneuserd, coreidvd, diskimagesiod, gamesaved, IOAccelMemoryInfoCollector, IOMFB_bics_daemon, lightsoutmanagementd, mediacontinuityd, metrickitd, powerdatad, proactiveeventtrackerd, psfupdater, ptpcamerad, trustdFileHelper, tzd, xartstorageremoted, xpcproxy, xpcroleaccountd
- **/usr/sbin (1):** cfprefsd

## Sandbox Bypass Entitlements

| Entitlement | Binary | Notes |
|---|---|---|
| `com.apple.private.security.no-sandbox` | mpsgraphtool (/usr/bin) | Also has ANE + GPU IOKit access |
| `com.apple.private.security.no-sandbox` | inboxupdaterd (daemons + libexec) | Unsandboxed daemon |
| `com.apple.private.security.no-container` | modelmanagerdump (/usr/bin) | AI model manager tool, also has `app-sandbox=false` |
| `com.apple.security.app-sandbox` = false | modelmanagerdump (/usr/bin) | Explicit sandbox opt-out |

## Security Research Notes

1. **Trust cache loading is the crown jewel.** Binaries with `can-load-trust-cache` can insert new code into the system trust cache, making arbitrary code appear "Apple-signed." Six daemons hold this power: cryptexd, MobileStorageMounter, NRDUpdated, softwareupdated, corestoragehelperd, countryd, nlcd.

2. **amfid is uniquely privileged** — it's the only binary that can unload trust caches, check trust caches, set deny lists, set permissive mode, and allow non-platform code. A compromise of amfid would effectively disable code signing enforcement.

3. **mpsgraphtool has unusual privileges** — no-sandbox + direct ANE/GPU IOKit user client access (H11ANEInDirectPathClient, AGXDeviceUserClient). This is an MPS Graph debugging tool with a very broad attack surface.

4. **modelmanagerdump is overly entitled** — no-container, sandbox=false, plus InstallCoordination, launchservices trust setting, memory status control, RunningBoard process launch/terminate. This Apple Intelligence model manager dump tool has extremely broad system access.

5. **Non-platform binaries in /usr/libexec** warrant investigation — `cryptexd` appears as non-platform but holds trust cache entitlements. This may indicate it uses a different signing mechanism or the codesign check was affected by permissions.
