# nesessionmanager Sandbox Escape Analysis

**Date:** 2026-04-22
**Target:** `/usr/libexec/nesessionmanager` (PID 143 on Neo, PID 372 on Air)
**Severity Assessment:** HIGH -- literal sandbox escape primitive in production sandbox profile

## Executive Summary

nesessionmanager runs as root and contains an explicit sandbox escape: its sandbox profile allows `process-exec "/usr/sbin/pppd" (with no-sandbox)`. The spawned pppd process runs as root with NO sandbox. The same configuration exists on M5 Air. pppd itself has extensive script execution capabilities (`ip-up`, `ip-down`, `auth-up`, `auth-down`, connect scripts, plugin loading) that execute unsandboxed as root.

## Binary Details

- **Path:** `/usr/libexec/nesessionmanager`
- **Runs as:** root
- **Binary size:** 2,528,096 bytes
- **Architecture:** arm64e (universal on pppd)
- **LaunchDaemon:** `com.apple.nesessionmanager`

## Sandbox Profile Analysis

**Profile:** `/System/Library/Sandbox/Profiles/com.apple.nesessionmanager.sb`

### Critical Rule -- Sandbox Escape

```scheme
(allow process-fork)
(allow process-exec
    (literal "/usr/sbin/pppd")
    (with no-sandbox))
```

This is a **literal sandbox escape**. When nesessionmanager forks and execs pppd, the child process runs with NO sandbox restrictions as root.

### File Write Rules

| Path | Access | Notes |
|------|--------|-------|
| `/etc/ppp/*` | read-write | PPP config directory -- inherited by pppd |
| `/var/ace/*` | read-write | RSA SecurID -- inherited by pppd |
| `/var/db/RSASecurID_DHParams` | read-write | RSA DH params |
| `/private/var/log/ppp.log` | read-write | PPP log |
| `/Library/Keychains/System.keychain` | read-write | System keychain modification |
| `/Library/Keychains/.*` | read-write | Keychain dotfiles |
| `/Library/Preferences/com.apple.networkextension.*.plist` | read-write | NE config |
| `/Library/Preferences/SystemConfiguration/VPN-*.plist` | read-write | VPN config |
| `/private/var/folders/*` | read-write | Temp directories |
| `/private/var/run/racoon/*` | read-write | IKE daemon runtime |
| `/private/var/db/urlPrefilter/*` | read-write | URL prefilter database |

### Network Rules

```scheme
(allow network*)
```

**Unrestricted network access.** Can bind, connect, listen on any port/protocol.

### Mach Service Lookups (Outbound)

- `com.apple.neagent` / `com.apple.neagent.lsproxy`
- `com.apple.nehelper`
- `com.apple.SystemConfiguration.configd`
- `com.apple.networkd`
- `com.apple.SecurityServer` / `com.apple.securityd.xpc`
- `com.apple.securityd.systemkeychain`
- `com.apple.sysextd`
- `com.apple.pluginkit.pkd`
- `com.apple.private.corewifi-xpc`
- `com.apple.CoreServices.coreservicesd`
- `com.apple.PowerManagement.control`
- `com.apple.ocspd`
- `com.apple.lsd.modifydb` / `com.apple.lsd.mapdb`
- `com.apple.ctkd.token-client`

### Other Notable Rules

- `(allow signal)` -- can send signals to any process
- `(allow system-socket sysctl-read sysctl-write)` -- sysctl write access
- `(allow iokit-open-user-client (iokit-user-client-class "IOUserEthernetResourceUserClient"))` -- direct IOKit access
- `(allow authorization-right-obtain (right-name "system.keychain.modify"))` -- keychain modification rights

## Mach Services Exposed (Inbound Attack Surface)

From LaunchDaemon plist:

| Service | Purpose |
|---------|---------|
| `com.apple.nesessionmanager` | Main service |
| `com.apple.nesessionmanager.content-filter` | Content filter management |
| `com.apple.nesessionmanager.flow-divert-token` | Flow divert tokens |
| `com.apple.nesessionmanager.system-extensions` | System extension management |

## Entitlements

Key entitlements on nesessionmanager:
- `com.apple.private.necp.policies` -- Network Extension Control Policy
- `com.apple.private.necp.match` -- NECP matching
- `com.apple.private.network.socket-delegate` -- Socket delegation
- `com.apple.private.networkextension.configuration` -- NE configuration
- `com.apple.private.system-extensions.extension-point` -- System extension host
- `com.apple.private.system-keychain` -- System keychain access
- `com.apple.private.xpc.protected-services` -- Protected XPC services
- `com.apple.private.corewifi` -- CoreWiFi private access
- `com.apple.wlan.authentication` -- WLAN auth
- `com.apple.private.neagent-client` -- NEAgent client
- `com.apple.runningboard.dontterminate` -- Cannot be terminated by RunningBoard

Key entitlement on **pppd**:
- `com.apple.private.nesessionmanager.privileged` -- Privileged access back to nesessionmanager

## pppd as an Attack Amplifier

pppd (`/usr/sbin/pppd`, 746,832 bytes) runs **unsandboxed as root** when spawned. It has extensive code execution surface:

### Script Execution (all as root, no sandbox)
- `/etc/ppp/ip-up` -- executed when IP link comes up
- `/etc/ppp/ip-down` -- executed when IP link goes down
- `/etc/ppp/ipv6-up` / `/etc/ppp/ipv6-down` -- IPv6 equivalents
- `/etc/ppp/auth-up` / `/etc/ppp/auth-down` -- authentication events
- Connect/disconnect scripts via command-line options

### Plugin Loading
- Loads from `/System/Library/SystemConfiguration/PPPController.bundle/Contents/PlugIns/`
- References `dlopen`-style plugin infrastructure
- ACSP plugin architecture with multiple callbacks

### Configuration Files (read by pppd)
- `/etc/ppp/options` -- global options
- `/etc/ppp/peers/*` -- peer configs
- `/etc/ppp/chap-secrets`, `/etc/ppp/pap-secrets`, `/etc/ppp/srp-secrets` -- auth secrets
- `/etc/ppp/postoptions` -- post-connection options
- `/etc/ppp/connect-errors` -- error log

### Current State of /etc/ppp
Directory exists but is **empty** (only `.` and `..`). Owned by root:wheel, mode 755.

### Kext Loading
pppd strings contain `/sbin/kextload` -- it may attempt to load kernel extensions.

## lsof State (Neo, PID 143)

- Running as root
- NPOLICY file descriptors (fd 3, 6, 7, 8, 9) -- kernel network policy sockets
- netagent control socket (fd 4, 10) -- `[ctl com.apple.net.netagent id 3 unit 9]`
- stdin/stdout/stderr redirected to /dev/null

## Attack Path Analysis

### Path 1: VPN App -> PPP Protocol -> pppd Spawn -> Unsandboxed Root

1. A VPN app with `com.apple.developer.networking.networkextension` entitlement registers a VPN configuration
2. nesessionmanager loads the VPN configuration via PPPController.bundle
3. PPP-type VPN connection triggers nesessionmanager to fork+exec `/usr/sbin/pppd`
4. pppd runs as root with NO sandbox
5. pppd executes scripts from `/etc/ppp/` (ip-up, ip-down, etc.) -- also unsandboxed root

**Feasibility:** MEDIUM-HIGH. Requires:
- App Store or enterprise-signed app with NE entitlement
- Configuration specifying PPP-type VPN protocol
- nesessionmanager must honor the PPP protocol type (strings confirm PPPController.bundle integration exists)

### Path 2: Write to /etc/ppp -> Trigger PPP Connection -> Script Execution

1. Attain write access to `/etc/ppp/` (requires root or SIP bypass)
2. Place malicious `ip-up` script
3. Trigger PPP VPN connection (can be done by any app with NE entitlement)
4. pppd executes `/etc/ppp/ip-up` as root, no sandbox

**Feasibility:** LOW without existing root. But note: nesessionmanager sandbox ALLOWS write to `/etc/ppp/*`. If nesessionmanager itself is compromised, it can plant scripts that pppd will execute unsandboxed.

### Path 3: Content Filter / Flow Divert -> nesessionmanager Compromise -> pppd

1. Malicious content filter or flow divert provider sends crafted data to `com.apple.nesessionmanager.content-filter` or `com.apple.nesessionmanager.flow-divert-token`
2. Exploit vulnerability in nesessionmanager's XPC message handling
3. Gain code execution within nesessionmanager
4. Use existing sandbox allowance to fork+exec pppd with no sandbox

**Feasibility:** Requires a bug in XPC handling, but the Mach services are reachable from apps with NE entitlement.

## XPC Access Control

nesessionmanager validates connecting clients check for `com.apple.developer.networking.networkextension` entitlement. This means:
- **App Store VPN/content-filter apps** can connect (they have this entitlement)
- **MDM-distributed apps** can connect
- Regular unprivileged apps without the entitlement likely cannot

However, `com.apple.developer.networking.networkextension` is a **public entitlement** available to any developer. The barrier is App Review, not a technical restriction for enterprise/developer-signed apps.

## M5 Air Comparison

**IDENTICAL configuration on Air:**
- Same binary at `/usr/libexec/nesessionmanager`
- Same sandbox profile with `(allow process-exec "/usr/sbin/pppd" (with no-sandbox))`
- Same entitlements
- Running as PID 372

This is NOT a platform-specific issue. The sandbox escape primitive exists on both A18 Pro and M5.

## Historical pppd CVE Surface

pppd has a long history of vulnerabilities:
- **CVE-2020-8597**: Buffer overflow in EAP processing (CVSS 9.8) -- remote, pre-auth
- **CVE-2003-0321**: Buffer overflow in CBCP handling
- **CVE-2015-3310**: Buffer overflow in radius plugin
- Multiple authentication bypass and buffer overflow CVEs over its 25+ year lifetime

Apple's pppd is a forked/modified version, but the core protocol parsing code shares the same heritage.

## Key Questions Answered

### Under what conditions does nesessionmanager exec pppd with no-sandbox?
When a PPP-type VPN connection is initiated. The daemon loads PPPController.bundle and uses its functions to manage PPP sessions. The sandbox explicitly allows fork+exec of pppd without sandbox inheritance.

### Can a VPN or content-filter app trigger this code path?
**YES.** Any app with `com.apple.developer.networking.networkextension` entitlement can configure a VPN. If a PPP-type VPN protocol is configured, nesessionmanager will manage the PPP session and potentially spawn pppd. Content filter apps connect to `com.apple.nesessionmanager.content-filter` -- while they don't directly trigger pppd, compromising nesessionmanager through this channel gives access to the pppd escape.

### What input from the network extension reaches the exec path?
VPN configuration parameters (server address, authentication credentials, PPP options) flow from the app through NEAgent to nesessionmanager. These parameters influence how pppd is invoked (command-line arguments, peer configuration).

### Is pppd itself exploitable?
Historically, extremely so. The code has a 25+ year CVE history. Even if Apple has patched known CVEs, the protocol parsing complexity (LCP, PAP, CHAP, EAP, IPCP, CCP, plus plugins) provides substantial attack surface. Running it unsandboxed as root makes any pppd vulnerability a full system compromise.

## Severity Rating

**HIGH** -- This is a designed-in sandbox escape primitive. The `(with no-sandbox)` directive is intentional Apple policy, not a bug. However:
1. It enables privilege escalation from NE-entitled app to unsandboxed root
2. pppd's script execution model amplifies any write primitive to /etc/ppp into code execution
3. The same pattern exists on both test devices
4. PPP is a legacy protocol with massive attack surface still shipped and reachable

## Recommended Next Steps

1. **Verify PPP VPN configuration path**: Create a minimal VPN app that configures a PPP-type VPN and observe if pppd is spawned (use `fs_usage` or `dtrace`)
2. **Fuzz pppd**: The binary runs without sandbox -- any crash is potentially exploitable with full system impact
3. **Audit /etc/ppp write path**: Confirm whether nesessionmanager writes to /etc/ppp before spawning pppd, and what content is attacker-controllable
4. **Check PPPController.bundle**: Reverse-engineer the bundle to understand what parameters from VPN configuration reach pppd command line
5. **Map NE entitlement scope**: Enumerate all installed apps with `com.apple.developer.networking.networkextension` -- each is a potential trigger
