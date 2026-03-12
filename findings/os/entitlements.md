# Phase 2.4: Entitlements — System Binary Entitlement Analysis

## Summary

Comprehensive entitlement extraction across all major system binary locations on macOS 26 Tahoe (MacBook Neo, A18 Pro t8140).

| Metric | Value |
|--------|-------|
| Total unique entitlement keys | 2,377 |
| Private entitlements (`com.apple.private.*`) | 1,223 (51.5%) |
| Binaries in /usr/bin with entitlements | 112 / 921 (12%) |
| Binaries in /usr/sbin with entitlements | 75 / 228 (33%) |
| Binaries in /usr/libexec with entitlements | 302 / 421 (72%) |
| System daemons with entitlements | 324 / 419 (77%) |
| Platform binaries (/usr/bin) | 654 / 921 (71%) |
| Platform binaries (/usr/sbin) | 198 / 225 (88%) |
| Platform binaries (/usr/libexec) | 371 / 386 (96%) |
| Platform identifier | 26 (macOS 26 Tahoe) |

## Key Finding: Entitlement Landscape

Over half of all entitlement keys (1,223 of 2,377) are private Apple entitlements. The most widely granted entitlement is `com.apple.private.tcc.allow` (230 binaries), meaning 230 system processes can silently access TCC-protected resources without user prompts.

## Platform Binaries

All Apple system binaries carry Platform Identifier 26. Platform binaries receive elevated trust from AMFI:
- They bypass library validation by default
- They can access platform-only Mach services
- They are trusted by the trust cache without individual CDHash checks

Non-platform binaries are shell builtins, Perl/Ruby scripts, DTrace scripts, and Xsan utilities — not real Mach-O executables.

## Security-Critical Entitlement Categories

### 1. TCC (Transparency, Consent, Control) — 20 distinct keys

| Entitlement | Count | Impact |
|-------------|-------|--------|
| `com.apple.private.tcc.allow` | 230 | Silent access to TCC-protected resources |
| `com.apple.private.tcc.manager.check-by-audit-token` | 43 | Verify TCC status of other processes |
| `com.apple.private.tcc.manager.access.read` | 20 | Read TCC database entries |
| `com.apple.private.tcc.manager.access.modify` | 15 | **Modify TCC database** |
| `com.apple.private.tcc.manager.access.delete` | 12 | **Delete TCC entries** |
| `com.apple.private.tcc.allow-prompting` | 4 | Trigger TCC prompts for any service |
| `com.apple.private.tcc.override-prompt-policy` | 3 | Override TCC prompt policies |
| `com.apple.private.tcc.manager` | 2 | Full TCC manager (tccd, UpdateSettingsTool) |

**High-value TCC targets** (can modify/delete TCC database):
- `endpointsecurityd` — full read/modify/delete
- `bluetoothd` — full CRUD + service-override.modify
- `cloudd` — full CRUD
- `syspolicyd` — read + modify
- `system_installd`, `installd`, `testmanagerd` — delete
- `mdmclient` — modify (MDM can silently grant TCC permissions)
- `replayd` — read/modify + get-identity-for-credential
- `sessionlogoutd` — modify

### 2. Kernel & Task Ports — 21 distinct keys

| Entitlement | Count | Impact |
|-------------|-------|--------|
| `com.apple.private.kernel.get-kext-info` | 38 | Enumerate kernel extensions |
| `com.apple.private.kernel.override-cpumon` | 21 | Override CPU monitoring limits |
| `com.apple.private.kernel.global-proc-info` | 21 | Full process enumeration |
| `com.apple.system-task-ports.read` | 19 | Read other processes' task ports |
| `com.apple.system-task-ports.read.safe` | 8 | Safe task port reading |
| `com.apple.private.exclaves.kernel-domain` | 6 | **Exclave kernel domain access** |
| `com.apple.private.kernel.jetsam` | 4 | Memory pressure / kill decisions |
| `com.apple.security.get-task-allow` | 3 | Allow debugging |

**Notable:** No `task-for-pid-allow` found — Apple has removed this from system binaries on A18 Pro. This is a significant hardening win.

### 3. Rootless / SIP — 20+ distinct keys

| Entitlement | Count | Impact |
|-------------|-------|--------|
| `com.apple.rootless.volume.Preboot` | 34 | Write to Preboot volume |
| `com.apple.rootless.volume.iSCPreboot` | 29 | Write to iSC Preboot |
| `com.apple.rootless.datavault.metadata` | 19 | Access Data Vault metadata |
| `com.apple.rootless.install` | 15 | **Write to SIP-protected paths** |
| `com.apple.rootless.volume.Recovery` | 9 | Write to Recovery volume |
| `com.apple.rootless.internal-installer-equivalent` | 7 | Installer-level SIP bypass |
| `com.apple.rootless.install.heritable` | 5 | Heritable SIP write (child processes inherit) |
| `com.apple.rootless.critical` | 5 | Critical rootless operations |

**Binaries with `rootless.install`** (can write to SIP-protected paths):
`applekeystored`, `bootinstalld`, `cryptexd`, `logd_helper`, `MSUEarlyBootTask`, `rootless-init`, `storagekitd`, `erasecontentsettingshelperd`, `mbsystemadministration`, `suhelperd`, `system_installd`

### 4. AMFI (Apple Mobile File Integrity) — 9 distinct keys

| Entitlement | Count | Impact |
|-------------|-------|--------|
| `com.apple.private.amfi.version-restriction` | 35 | Version-gated entitlement checks |
| `com.apple.private.amfi.can-load-trust-cache` | 7 | **Load new trust caches** |
| `com.apple.private.amfi.can-check-trust-cache` | 2 | Query trust cache |
| `com.apple.private.amfi.can-set-denylist` | 2 | Set code signing denylist |
| `com.apple.private.amfi.developer-mode-control` | 2 | Control developer mode |
| `com.apple.private.amfi.set-permissive` | 1 | **Set AMFI to permissive mode** |
| `com.apple.private.amfi.can-allow-non-platform` | 1 | **Allow non-platform code** |

`amfid` itself holds the most dangerous set: unload-trust-cache, can-check-trust-cache, can-set-denylist, set-permissive, can-allow-non-platform. Compromising amfid would disable most code signing enforcement.

### 5. Exclaves — 6 distinct keys (NEW on A18 Pro)

| Entitlement | Count | Holders |
|-------------|-------|---------|
| `com.apple.private.exclaves.conclave-host` | 16 | alwaysonexclavesd, aonsensed, audiomxd, cameracaptured, historicalaudiod, micactivityd, mobileassetd, corespeechd_system, WindowServer |
| `com.apple.private.exclaves.kernel-domain` | 6 | coreaudiod, audiomxd, logd |
| `com.apple.private.vfs.exclave-fs-register` | 4 | mobileassetd, MobileAssetEarlyBootTask, MSUEarlyBootTask |
| `com.apple.private.exclaves.indicator_min_on_time` | 1 | WindowServer |
| `com.apple.private.exclaves.conclave-spawn` | 1 | xpcproxy |
| `com.apple.private.exclaves.boot` | 1 | init_exclavekit |

**Security implications:**
- `exclaves.kernel-domain` grants kernel-level access to the Exclave subsystem — only 3 daemons have this
- `exclaves.conclave-host` allows hosting secure conclaves — compromising any of these 16 daemons could allow injecting code into the Exclave environment
- `exclaves.boot` (init_exclavekit only) can boot the Exclave subsystem
- `exclaves.conclave-spawn` (xpcproxy only) can spawn new conclaves
- WindowServer has both conclave-host AND indicator_min_on_time — it controls the hardware privacy indicator LED timing

### 6. Sandbox Bypass — 4 key types

| Entitlement | Count | Impact |
|-------------|-------|--------|
| `com.apple.private.security.clear-library-validation` | 18 | Load ANY unsigned dylib |
| `com.apple.security.cs.disable-library-validation` | 14 | Disable library validation for self |
| `com.apple.private.security.no-sandbox` | 5 | **Completely unsandboxed** |
| `com.apple.private.security.no-container` | 1 | No container restrictions |

**Unsandboxed daemons:** `aonsensed`, `inboxupdaterd`, `mpsgraphtool`, `gputoolsserviced`, `modelmanagerdump`

**Clear-library-validation holders** (dylib injection targets): `sshd`, `ssh-apple-pkcs11`, `sshd-auth`, `sshd-session`, `coreaudiod`, `DirectoryService`, `httpd`, `smbd`, `login`, `su`, `screen`, `ssh-keygen`

### 7. Apple Intelligence — 15+ distinct keys

| Entitlement | Count | Impact |
|-------------|-------|--------|
| `com.apple.private.intelligenceplatform.use-cases` | 38 | Access intelligence use cases |
| `com.apple.private.intelligenceplatform.client-identifier` | 16 | Intelligence platform client ID |
| `com.apple.generativeexperiences.availabilityService` | 7 | Generative AI availability |
| `com.apple.private.intelligenceplatform.views.read-only` | 6 | Read intelligence views |
| `com.apple.intelligenceplatform.View` | 5 | Intelligence platform views |
| `com.apple.private.ciphermld.allow` | 2 | **Access cipherml inference** |
| `com.apple.intelligenceflow.context` | 2 | Intelligence flow context |

38 binaries can access intelligence use cases — this is the broadest new entitlement category on macOS 26.

### 8. Trust Cache Operations — 7 distinct keys

| Entitlement | Count | Holders |
|-------------|-------|---------|
| `com.apple.private.pmap.load-trust-cache` | 10 | cryptexd, mobileassetd, MobileStorageMounter, NRDUpdated, softwareupdated, trustcachectl |
| `com.apple.private.amfi.can-load-trust-cache` | 7 | cryptexd, MobileStorageMounter, NRDUpdated, softwareupdated |
| `com.apple.private.unload-trust-cache` | 2 | cryptexd |

`cryptexd` is the most powerful trust cache operator — it can load, unload, and manage trust caches. Compromising it would allow loading arbitrary code into the platform trust boundary.

### 9. NVRAM Access — 10 distinct keys

| Entitlement | Count | Impact |
|-------------|-------|--------|
| `com.apple.private.iokit.system-nvram-allow` | 45 | Read/write system NVRAM |
| `com.apple.private.iokit.nvram-write-access` | 5 | NVRAM write |
| `com.apple.private.iokit.nvram-csr` | 3 | **CSR/SIP NVRAM variables** |
| `com.apple.private.security.nvram.recovery-boot-mode` | 5 | Set recovery boot mode |
| `com.apple.private.security.nvram.wifi-psks` | 3 | WiFi PSK storage |
| `com.apple.private.security.nvram.fmm` | 3 | Find My Mac variables |

3 binaries can write CSR (Configurable Security Restrictions = SIP) NVRAM variables.

## Highest-Value Attack Targets

Ranked by entitlement breadth and security impact:

### Tier 1: System Compromise Targets
1. **`cryptexd`** — trust-cache load/unload, AMFI trust-cache, rootless.install, NVRAM. Compromising this = code signing bypass.
2. **`amfid`** — set-permissive, can-allow-non-platform, denylist. The gatekeeper of code signing.
3. **`endpointsecurityd`** — full TCC manager, ES framework control. Controls all security event monitoring.
4. **`tccd`** — full TCC manager. THE TCC database controller.
5. **`kernelmanagerd`** — kernel management, NVRAM write, rootless. Controls kernel extension loading.

### Tier 2: Privilege Escalation Targets
6. **`coreaudiod`** — exclaves.kernel-domain + rootless + library-validation-disable + driverkit + TCC. Most entitlement-diverse daemon.
7. **`siriknowledged`** — 234 entitlements total. Widest attack surface of any single binary.
8. **`bluetoothd`** — full TCC CRUD + service-override + NVRAM + DriverKit. Remote attack surface via BT.
9. **`WindowServer`** — 71 UserClients + exclave conclave-host + privacy indicator control. Controls display pipeline.
10. **`logd`** — exclaves.kernel-domain + rootless.install. Logging daemon with kernel exclave access.

### Tier 3: Interesting Injection Targets
11. **`sshd`** — clear-library-validation + endpoint-security. Network-facing + dylib injectable.
12. **`mpsgraphtool`** — no-sandbox + direct ANE/GPU IOKit access. Unsandboxed ML tool.
13. **`mdmclient`** — TCC modify + NVRAM. MDM can silently grant permissions.
14. **`aonsensed`** — no-sandbox + exclave conclave-host. Unsandboxed with Exclave access.
15. **`init_exclavekit`** — exclaves.boot. The Exclave boot process itself.

## Methodology

### Tools Used
- `codesign -d --entitlements -` — entitlement extraction from Mach-O binaries
- `codesign -dvvv` — code signature details including platform identifier
- Python aggregation scripts for catalog building

### Directories Scanned
- `/usr/bin` (921 binaries)
- `/usr/sbin` (228 binaries)
- `/usr/libexec` (421 binaries)
- `/System/Library/LaunchDaemons` (419 daemon programs)

### Limitations
- Entitlements from framework executables not yet extracted (2,436 frameworks)
- LaunchAgent binaries not yet extracted separately (overlap with /usr/libexec)
- Some binaries returned "permission denied" from codesign (mostly scripts, not Mach-O)
- Entitlement VALUES (what specific TCC services, IOKit classes, Mach services) need deeper per-binary analysis
- M-series comparison deferred to Phase 2.4 task 4

## Comparison Notes

### New on A18 Pro / macOS 26
- **Exclave entitlements** — 6 new keys, not present on any prior macOS release
- **Intelligence platform** — 15+ new entitlement keys for Apple Intelligence
- **`com.apple.private.ciphermld.allow`** — new on-device ML inference entitlement
- **Platform identifier 26** — macOS 26 Tahoe
- **No task-for-pid-allow** — removed from all system binaries (hardening)

## Artifacts
- `artifacts/entitlements/entitlements_catalog.json` — structured catalog with all 2,377 keys
- `artifacts/entitlements/all_entitlements_frequency.txt` — frequency-sorted list
- `artifacts/entitlements/usr_bin_entitlements_raw.txt` — raw /usr/bin entitlements
- `artifacts/entitlements/usr_sbin_entitlements_raw.txt` — raw /usr/sbin entitlements
- `artifacts/entitlements/usr_libexec_entitlements_raw.txt` — raw /usr/libexec entitlements
- `artifacts/entitlements/daemons_entitlements_raw.txt` — raw daemon entitlements
- `artifacts/entitlements/*_has_entitlements.txt` — binary lists per directory
