# AMFI Policy Analysis — MacBook Neo (A18 Pro / t8140)

**Date:** 2026-03-12
**Target:** macOS 26.3.2 Tahoe (25D2140), Apple A18 Pro (t8140)
**SIP:** Enabled | **Authenticated Root:** Enabled

---

## 1. AMFI Kext Status

| Property | Value |
|----------|-------|
| Bundle ID | `com.apple.driver.AppleMobileFileIntegrity` |
| Version | 1.0.5 |
| Kext Index | 21 (13 dependencies) |
| Load Address | `0xfffffe00075132c0` |
| Size | 0x1e8ca (~124 KB) |
| UUID | `5A056354-F139-3415-85EA-ECDE7A7E91A2` |
| Matched at Boot | Yes |
| IOUserClient | `AppleMobileFileIntegrityUserClient` |
| Location | `/System/Library/Extensions/AppleMobileFileIntegrity.kext` (in boot KC) |

The AMFI kext is loaded as part of the boot kernel collection and provides the `AppleMobileFileIntegrityUserClient` IOKit user client, which `amfid` connects to via the `com.apple.security.exception.iokit-user-client-class` entitlement.

## 2. AMFI Sysctl Flags — Full Inventory

### Enforcement Flags

| Sysctl | Value | Interpretation |
|--------|-------|----------------|
| `security.mac.amfi.force_policy` | **0** | No forced override policy active |
| `security.mac.amfi.allow_only_platform_code` | **0** | Third-party code execution **allowed** |
| `security.mac.amfi.platform_policy` | **1** | Platform policy **active** — Apple-signed binaries get elevated trust |
| `security.mac.amfi.exec_requires_trustcache` | **0** | Execution NOT restricted to trust-cached binaries (this would be iPhone-like lockdown) |
| `security.mac.amfi.unsigned_code_policy` | **1** | Unsigned code has restricted capabilities (hardened runtime opt-out not automatic) |
| `security.mac.amfi.forced_cs_kill` | **1** | Processes that fail code signature validation **are killed** |
| `security.mac.amfi.hsp_enable` | **1** | Hardware Security Policy **enabled** (Secure Enclave enforced policy) |
| `security.mac.amfi.qa_root_certs_allowed` | **0** | QA/test root certificates **not accepted** — production enforcement |
| `security.mac.amfi.recovery_on_as` | **0** | Not in recovery mode on Apple Silicon |

### Developer Mode

| Sysctl | Value | Interpretation |
|--------|-------|----------------|
| `security.mac.amfi.developer_mode_status` | **1** | Developer mode **enabled** at AMFI level |
| `security.mac.amfi.developer_mode_resolved` | **1** | Developer mode resolution complete |
| `DevToolsSecurity -status` | **disabled** | DevTools security authorization **not granted** |
| `spctl --status` | **assessments enabled** | Gatekeeper **active** |

**Key finding:** Developer mode is enabled at the AMFI sysctl level but DevToolsSecurity is disabled. This means the kernel allows developer-signed code to run, but developer tool authorization (e.g., attaching debuggers without password) is not granted. This is the default macOS state — `developer_mode_status=1` on Mac means "not in lockdown mode" rather than explicitly opted-in like iOS.

### Launch Constraints

| Sysctl | Value | Interpretation |
|--------|-------|----------------|
| `security.mac.amfi.launch_constraints_enforced` | **1** | Launch constraints **actively enforced** |
| `security.mac.amfi.launch_constraints_3rd_party_allowed` | **1** | Third-party launch constraints **allowed** (apps can set their own) |
| `security.mac.amfi.launch_constraints_cc_types_enforced` | **15** | All 4 constraint category types enforced (bitmask 0xF = self, parent, responsible, library) |

### Trust & Logging

| Sysctl | Value | Interpretation |
|--------|-------|----------------|
| `security.mac.amfi.trust_cache_interface` | **4** | Trust cache interface version 4 |
| `security.mac.amfi.platform_ident_for_hardened_proc` | **26** | Platform identifier for hardened processes = 26 (macOS Tahoe) |
| `security.mac.amfi.supplemental_key_reloads` | **0** | No supplemental signing key reloads |
| `security.mac.amfi.launch_env_logging` | **0** | Launch environment logging off |
| `security.mac.amfi.verbose_logging` | **0** | Verbose logging off |

### Legacy CS Sysctls

The traditional `kern.cs_enforcement`, `kern.cs_force_kill`, and `kern.cs_force_hard` sysctls are **gone** on macOS 26. Code signing enforcement is now entirely managed through `security.mac.amfi.*` namespace. This is an A18 Pro / Tahoe change — these existed on earlier macOS versions.

## 3. Boot Arguments

**No boot-args set.** The machine is running with default boot configuration:
- No `amfi_get_out_of_my_way=1` (AMFI bypass)
- No `cs_enforcement_disable=1`
- No `-arm64e_preview_abi` or similar

This confirms stock enforcement with no weakening flags.

## 4. Code Signing Enforcement

**Enforcement level: FULL (production)**

- `forced_cs_kill=1`: Invalid signatures cause process termination
- `platform_policy=1`: Platform binary distinction active
- `unsigned_code_policy=1`: Unsigned code runs but with restricted capabilities
- `allow_only_platform_code=0`: Non-Apple code CAN execute (this is the Mac vs iPhone difference)
- `exec_requires_trustcache=0`: Execution NOT limited to trust cache (iPhone would be 1)
- `hsp_enable=1`: SEP-backed hardware security policy active

**What this means:** Third-party and ad-hoc signed code can execute, but:
- Must pass Gatekeeper (spctl assessments enabled)
- Hardened runtime restrictions apply unless opted out
- Invalid signatures cause SIGKILL
- Platform binaries get additional trust (e.g., task_for_pid, private entitlements)

## 5. Trust Cache Configuration

### Trust Cache Chain

1. **Boot trust cache** — embedded in iBoot/kernel, contains hashes of platform binaries needed for boot
2. **OS Cryptex trust cache** — `/System/Volumes/Preboot/.../cryptex1/current/os.dmg.trustcache` — covers the sealed system volume
3. **App Cryptex trust cache** — `/System/Volumes/Preboot/.../cryptex1/current/app.dmg.trustcache` — covers first-party apps
4. **Restore trust caches** — 3 firmware `.trustcache` files + `Bootability.trustcache` in Preboot
5. **OSLaunchPolicyData** — `/System/Library/Security/OSLaunchPolicyData` (361 KB) — launch constraint policies

### Trust Cache Files Found

| Path | Purpose |
|------|---------|
| `cryptex1/current/os.dmg.trustcache` | System volume binaries |
| `cryptex1/current/app.dmg.trustcache` | First-party app binaries |
| `restore/Firmware/094-33869-054.dmg.aea.trustcache` | Firmware restore image 1 |
| `restore/Firmware/094-33922-054.dmg.aea.trustcache` | Firmware restore image 2 |
| `restore/Firmware/022-21435-054.dmg.aea.trustcache` | Firmware restore image 3 |
| `restore/Bootability/Bootability.trustcache` | Boot validation |

**Trust cache interface version: 4** — this is the latest trust cache format supporting personalized (device-specific) trust entries.

## 6. Hardening Exceptions

`/System/Library/Security/HardeningExceptions.plist` grants exception value `768` (0x300) to scripting engines:

- `com.apple.perl5`, `com.apple.perl`
- `org.python.python`
- `com.apple.expect`
- `com.tcltk.wish`, `com.tcltk.tclsh`
- `com.apple.ruby`
- `com.apple.bash`
- `com.apple.zsh`
- `com.apple.ksh`

Exception value 768 = `CS_ALLOWED_MACHO | CS_ALLOW_INVALID` — these scripting engines are allowed to load third-party code and use JIT. This is a known attack surface: any code execution through these interpreters bypasses hardened runtime restrictions.

## 7. Key Binary Entitlements

### amfid (`/usr/libexec/amfid`)

- Platform identifier: **26** (macOS Tahoe platform binary)
- CodeDirectory flags: `0x0` (none — it's implicitly platform-trusted)
- CDHash: `a29ed358608603fdde46c5ec08afdbd80d66993a`
- TeamIdentifier: not set (Apple platform binary)

Key entitlements:
- `com.apple.developer.hardened-process` — runs hardened
- `com.apple.private.amfi.developer-mode-control` — can toggle developer mode
- `com.apple.private.iokit.nvram-read-access` / `write-access` — can read/write NVRAM
- `com.apple.private.security.storage.amfid` — private keychain access
- `kTCCServiceSystemPolicyAllFiles` — full disk access
- `AppleMobileFileIntegrityUserClient` — connects to AMFI kext

### trustd (`/usr/libexec/trustd`)

- `com.apple.private.amfi.version-restriction` = 1 — version-locked by AMFI
- Manages `PKITrustStore` and `PKITrustSupplementals` mobile assets
- Has network delegation and socket capabilities for OCSP/CRL checking
- Writes to `Device.Networking.TLS` biome stream

## 8. AMFI Mach Services

Services registered in launchd system domain:

| Service | State | Type |
|---------|-------|------|
| `com.apple.amfi.nsxpc` | Active | NSXPCConnection interface |
| `com.apple.amfi.xpc` | Deactivated | Raw XPC interface |
| `com.apple.amfi.lockdown` | Deactivated | Lockdown mode interface |

**Notable:** `com.apple.amfi.xpc` and `com.apple.amfi.lockdown` are registered but **deactivated** (state `D`). The `nsxpc` variant is active (state `A`). The lockdown service being deactivated confirms Lockdown Mode is not enabled.

## 9. Provisioning Profiles

**No provisioning profiles installed** (`/Library/MobileDevice/ProvisioningProfiles/` does not exist).

This means:
- No enterprise distribution profiles
- No developer provisioning profiles for sideloaded apps
- All code must be either Apple-signed, notarized, or ad-hoc signed

## 10. Security Implications for A18 Pro

### What AMFI Blocks

1. **Unsigned library injection** — hardened runtime prevents DYLD_INSERT_LIBRARIES for hardened processes
2. **Code page invalidation** — modified executable pages cause SIGKILL (`forced_cs_kill=1`)
3. **Non-platform entitlement claims** — only trust-cached binaries can claim private (`com.apple.private.*`) entitlements
4. **Launch constraint violations** — all 4 constraint types enforced (self, parent, responsible, library)
5. **QA/test certificates** — rejected (`qa_root_certs_allowed=0`)

### What AMFI Allows

1. **Third-party code execution** — `allow_only_platform_code=0`, `exec_requires_trustcache=0`
2. **Scripting engine exceptions** — 10 interpreters can load arbitrary code and JIT
3. **Ad-hoc signed binaries** — can run (with restrictions) if they pass Gatekeeper
4. **Developer-signed code** — `developer_mode_status=1` permits it
5. **Non-notarized code** — can run after user override of Gatekeeper

### A18 Pro-Specific Observations

1. **Platform identifier 26** — matches macOS Tahoe; same identifier would be used on iPhone 16 Pro (shared silicon)
2. **Trust cache interface v4** — latest format, supports personalized trust entries tied to this specific device's SEP
3. **HSP enabled** — the Secure Enclave enforces hardware security policy; on A18 Pro this includes the same SEP as iPhone 16 Pro
4. **No `kern.cs_*` legacy sysctls** — enforcement is entirely in the `security.mac.amfi` namespace, indicating the kernel has dropped legacy code-signing interfaces
5. **Launch constraints cc_types = 15 (0xF)** — full constraint enforcement including library validation, which is more aggressive than older macOS versions
6. **`exec_requires_trustcache=0`** is the critical Mac vs iPhone difference — flipping this to 1 would create iPhone-like lockdown. On A18 Pro the silicon supports it; only policy prevents it.

### Attack Surface Notes

- The `AppleMobileFileIntegrityUserClient` IOKit interface is accessible to `amfid` — vulnerabilities in amfid or the user client are high-value targets
- amfid's NVRAM write access means compromising it could persist boot-args changes
- The HardeningExceptions list (especially bash/zsh/python) provides a well-known bypass path for hardened runtime — any code execution through these interpreters escapes AMFI hardened runtime enforcement
- Trust cache v4 personalization means trust cache spoofing requires per-device SEP keys
- The deactivated `com.apple.amfi.lockdown` service suggests Lockdown Mode would add additional AMFI restrictions if enabled
