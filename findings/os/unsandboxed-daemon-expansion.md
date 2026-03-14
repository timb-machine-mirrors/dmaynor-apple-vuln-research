# Unsandboxed Daemon XPC Expansion — Deep Probe Results

**Date:** 2026-03-14
**System:** macOS 26 Tahoe (25D2140), Apple A18 Pro (t8140)
**Phase:** 15.4 — Unsandboxed Daemon XPC Expansion
**Method:** Raw XPC messaging, framework API probing, SCDynamicStore, IOPMLib, LAContext, DiskArbitration, IOKit

## Summary

Deep probed the top 10 most privileged unsandboxed root daemons (beyond remoted and aned, already analyzed in prior phases). Found several significant information disclosure and DoS primitives accessible from unprivileged (UID 501).

## Key Findings

### FINDING 1: AppleSMC UserClient Opens from Unprivileged (MEDIUM)

**What:** `IOServiceOpen()` on `AppleSMC` succeeds from unprivileged user (returns KERN_SUCCESS).

**Impact:** SMC UserClient is open but selector-level gating blocks `readKey` (sel 5 returns 0xe00002c7 = not ready/not permitted). However, the connection itself is established. If any selector allows unprivileged access or if a selector boundary confusion exists, full SMC read/write would be available.

**Security implication:** SMC controls fans, thermal limits, battery charging, LEDs, and lid state. Historical CVEs in SMC include thermal DoS and battery manipulation. The fact that the service OPENS is the first step — selector enumeration needed.

### FINDING 2: Unprivileged Power Assertion Creation (LOW — known behavior)

**What:** `IOPMAssertionCreate` succeeds for `NoDisplaySleep` and `NoIdleSleep` from unprivileged.

**Impact:** Any process can prevent the display from sleeping and prevent idle sleep, which is a DoS vector (keeps screen on, prevents sleep-based security measures). This is by design for media playback apps but could be weaponized to keep a device awake indefinitely.

### FINDING 3: Full Power Assertion Enumeration (LOW — info disclosure)

**What:** `IOPMCopyAssertionsByProcess()` returns every process's power assertions with:
- PID, process name, bundle path
- Assertion type and human-readable reason
- Exact timestamps (start, timeout)
- GlobalUniqueID and assertion IDs

**Impact:** Reveals all active processes and their behavior patterns. Includes PID→process name mapping that bypasses ps/activity monitor restrictions.

### FINDING 4: Battery Serial Number Disclosure (LOW — info disclosure)

**What:** `IOPSCopyPowerSourcesInfo()` returns `Hardware Serial Number: FQ1HNS010MX0000XBG` and detailed battery state (capacity, charging, time remaining, health).

**Impact:** Hardware identifier leakage. Battery serial unique to device.

### FINDING 5: configd SCDynamicStore Full Network State (LOW — info disclosure)

**What:** 75 keys fully readable from unprivileged via SCDynamicStore:
- **48 State keys**: IP addresses (192.168.0.93), subnet masks, gateway (192.168.0.1), DNS servers
- **15 Setup keys**: Network service UUIDs, proxy config, WiFi service profiles
- **WiFi BSSID**: 6-byte MAC of connected AP (en0 AirPort state)
- **CachedScanRecord**: 6049 bytes of WiFi scan data (nearby APs)
- **SSID and ProfileID**: Current network name and profile hash
- **Interface link state**: Active status for en0, ap1, awdl0

**Impact:** Complete network fingerprinting from unprivileged. Includes router IP, DNS, subnet, connected WiFi AP's BSSID, and cached scan of nearby networks.

**Write access:** All write tests FAILED (expected). State: and Setup: namespaces properly protected.

**Notification monitoring:** SUCCESS — can register for network change notifications (real-time monitoring of network events).

### FINDING 6: syspolicyd Returns Structured Error (MEDIUM — interesting)

**What:** `com.apple.security.syspolicy` returns a structured XPC dictionary reply with error code `-67048` (0xFFFEF5C8) to unprivileged callers. All other endpoints reject silently.

**Impact:** syspolicyd is the MOST privileged daemon analyzed (39 entitlements, TCC AllFiles, kTCCServiceAll read). The fact that it returns structured replies means it's parsing our messages. Error -67048 = errSecCSBadDiskImageFormat (Security framework). This suggests the base endpoint expects code-signing-related requests. Deeper protocol analysis needed.

### FINDING 7: WirelessRadioManager Connection Holding (LOW — DoS vector)

**What:** `com.apple.WirelessRadioManager` holds ALL XPC connections open indefinitely (3s timeout on every message, no rejection). Every message format tested produces the same behavior.

**Impact:** Connection state held in daemon memory. Potential resource exhaustion DoS by opening thousands of connections. Daemon is unsandboxed root with WiFi/BT driverkit access, bluetooth.system entitlement, and IO80211APIUserClient access.

### FINDING 8: deviceinterfaced Partial Connection Hold (LOW)

**What:** `com.apple.deviceinterfaced.tadfu-transport-server` holds the first "list" command for ~2s before timing out. Subsequent commands return immediately.

**Impact:** Daemon processes the first message differently — suggests it's parsing message content. Has USB host client, DFU transport, and RSMChannel access.

### FINDING 9: LAContext 251 Methods Including Credential APIs (INFORMATIONAL)

**What:** `LAContext` has 251 instance methods, including private credential management:
- `setCredential:type:error:`, `setCredential:type:options:error:`
- `credentialOfType:reply:`, `credentialOfType:error:`
- `credentialsUUIDWithReply:`, `setCredentialsUUID:reply:`
- `_setCredential:type:options:log:cid:error:` (underscore-prefixed private)
- `setCredential:forProcessedEvent:credentialType:reply:`

**Impact:** Private credential management APIs exist. coreauthd (unsandboxed root) services these. If credential type confusion or replay attacks work through these APIs, authentication bypass may be possible.

### FINDING 10: OSEligibility Domain Answer and Reset Functions (INFORMATIONAL)

**What:** `OSEligibility.framework` exports:
- `os_eligibility_get_domain_answer` — query eligibility state
- `os_eligibility_reset_domain` — reset eligibility domain state

**Impact:** If `os_eligibility_reset_domain` works from unprivileged, could reset Apple Intelligence eligibility or other feature gates. Calling convention needs reverse-engineering.

### FINDING 11: DiskArbitration Full Disk Metadata (LOW — info disclosure)

**What:** `DADiskCopyDescription()` returns complete disk metadata from unprivileged:
- Device model: "APPLE SSD AP0512Z"
- Firmware revision: "2914.80."
- Protocol: "Apple Fabric"
- Full IOService path through ARM IO tree
- Disk UUIDs, partition types, encryption status
- Total storage size (500277792768 = ~466GB)

**Impact:** Complete storage hardware fingerprinting.

## Daemon Response Pattern Summary

| Daemon | Service | Response | Security-Relevant |
|--------|---------|----------|-------------------|
| **syspolicyd** | com.apple.security.syspolicy | **Dict reply** (error -67048) | YES — structured processing |
| **WirelessRadioManager** | com.apple.WirelessRadioManager | **TIMEOUT** (connection held) | YES — DoS vector |
| **powerd** | com.apple.powerd.lowpowermode | **TIMEOUT** (connection held) | LOW — DoS vector |
| **deviceinterfaced** | tadfu-transport-server | **Partial timeout** (2s on "list") | MEDIUM — selective processing |
| configd | configd | INTERRUPTED (raw XPC rejected) | NO — use framework API |
| storagekitd | storagekitd/storagekitd.dm | INTERRUPTED | NO |
| coreauthd | All 9 endpoints | INTERRUPTED | NO — use framework API |
| sysmond | com.apple.sysmond | INTERRUPTED | NO |
| eligibilityd | com.apple.eligibilityd | INTERRUPTED | NO — use framework API |
| backupd | com.apple.backupd | INTERRUPTED | NO |
| installd | com.apple.installd | INTERRUPTED | NO |
| diskarbitrationd | DiskArbitration | INTERRUPTED (raw XPC) | NO — use framework API |

## Entitlement Analysis (Top 10 by Privilege)

| Daemon | Entitlements | Key Capabilities | Sandbox |
|--------|-------------|------------------|---------|
| **syspolicyd** | 39 | TCC AllFiles + kTCCServiceAll read, CloudKit masquerade, endpoint-security submit, NVRAM write, 4 rootless volumes | NONE |
| **coreauthd** | 35 | SEP/keystore/WVEK, biometric match, AppleKeyStoreUserClient, credential manager | NONE |
| **storagekitd** | 29 | APFS unlock, effaceable access, FileVault keystore, NVRAM, rootless.install (heritable) | NONE |
| **powerd** | 20 | SMC access, IOKit rootdomain, system NVRAM, boot policy | NONE |
| **WirelessRadioManagerd** | 18 | WiFi driverkit, IO80211APIUserClient, bluetooth.system, keychain | NONE |
| **configd** | 18 | WiFi driverkit, network stack, NECP, corewifi, TCC SysAdmin | NONE |
| **diskarbitrationd** | 10 | raw disk access, FSKit, APFS user client | NONE |
| **launchservicesd** | 7 | TCC AllFiles, job manager, process roles | YES |
| **deviceinterfaced** | 3 | USB host, DFU transport, RSMChannel | NONE |
| **sysmond** | 1 | system-task-ports.read (ANY process task port) | NONE |

## Path Traversal / Symlink Following Tests

**storagekitd:** Path parameters in XPC messages produce no response (INTERRUPTED before processing).

**installd:** Path traversal attempt (`../../../etc/passwd`) produces no response (INTERRUPTED).

**configd:** SCDynamicStore key namespace prevents arbitrary path injection (key names are predefined patterns).

**VERDICT:** Raw XPC path traversal not viable — all tested daemons reject messages before path processing. Framework API paths (e.g., LAContext, DiskArbitration) operate on typed objects, not raw file paths.

## Recommendations for Further Research

1. **syspolicyd protocol RE** (HIGH): Only daemon that returns structured replies. Has TCC AllFiles + kTCCServiceAll. Binary RE to discover valid message format could unlock significant access.

2. **AppleSMC selector enumeration** (MEDIUM): UserClient opens. Need to scan all selectors for unprivileged access. Historical SMC bugs (CVE-2019-8781 etc.) suggest this is worth investigating.

3. **LAContext credential API probing** (MEDIUM): 14 credential-related methods. Test if `setCredential:type:error:` accepts crafted credentials from unprivileged.

4. **os_eligibility_reset_domain** (MEDIUM): If callable from unprivileged, could reset Apple Intelligence/feature eligibility states.

5. **WirelessRadioManager connection exhaustion** (LOW): Test if thousands of held connections cause memory pressure or affect radio management.

## Tools Built

- `tools/custom/xpc-probe/daemon_deep_probe.m` — Raw XPC probe for 12 daemons, 20+ endpoints
- `tools/custom/xpc-probe/configd_deep_probe.m` — SCDynamicStore full enumeration, write tests, notification registration
- `tools/custom/xpc-probe/framework_api_probe.m` — Framework-level API probing (IOPMLib, IOKit, LAContext, OSEligibility, DiskArbitration)

## Artifacts

- `artifacts/daemon-xpc-expansion/deep-probe-results.txt` — Full raw XPC probe output
- `artifacts/daemon-xpc-expansion/configd-deep-results.txt` — configd SCDynamicStore enumeration
- `artifacts/daemon-xpc-expansion/framework-api-results.txt` — Framework API probe results
