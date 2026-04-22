# pppd Attack Surface Analysis - macOS 26

**Date:** 2026-04-22
**Binary:** /usr/sbin/pppd (746,832 bytes, universal arm64e + x86_64)
**SHA256:** 70b3593ebad71bcf1dfa55ba2ca885401af1eae50d5e725ce2628aba9c61948e
**Air comparison:** IDENTICAL binary (same hash, same entitlements, same libs)

## Execution Context

- Runs as **root**, **unsandboxed**
- Entitlement: `com.apple.private.nesessionmanager.privileged` (only one)
- Launched by nesessionmanager (which itself runs from NetworkExtension framework)
- Linked against: libbsm, SystemConfiguration, CoreFoundation, libSystem, IOKit, Security

## Attack Surface Categories

### 1. Plugin Loading (HIGH VALUE)

pppd has two plugin loading mechanisms via exported symbols:
- `_sys_loadplugin` - general plugin loader
- `_sys_eaploadplugin` - EAP-specific plugin loader
- `_acsp_init_plugins` - ACSP plugin initialization

Hardcoded plugin search path:
```
/System/Library/SystemConfiguration/PPPController.bundle/Contents/PlugIns/
```

**11 plugins ship on disk:**
- DSACL.ppp, DSAuth.ppp (directory service auth)
- EAP-KRB.ppp, EAP-TLS.ppp (EAP authentication)
- L2TP.ppp, L2TP.vpn (tunneling)
- PPPDialogs.ppp (UI)
- PPPoE.ppp, PPPoE.vpn (PPP over Ethernet)
- PPPSerial.ppp (serial)
- Radius.ppp (RADIUS auth)

The `plugin` and `plugin2` command-line options load arbitrary plugin modules.
The `eapplugin` option loads EAP-specific plugins.

**Key question:** Can nesessionmanager be tricked into passing attacker-controlled plugin paths?

### 2. Script Execution (HIGH VALUE)

pppd executes shell scripts via `/bin/sh` at multiple lifecycle points:
- **connect script** - "Invoke shell command to set up the serial line"
- **disconnect script**
- **init script** (Initializer script)
- **welcome script** (Script to welcome client)
- **pty script** (Script to run on pseudo-tty master side)
- **ip-up/ip-down** scripts at `/etc/ppp/ip-up`, `/etc/ppp/ip-down`
- **ipv6-up/ipv6-down** at `/etc/ppp/ipv6-up`, `/etc/ppp/ipv6-down`
- **auth-up/auth-down** at `/etc/ppp/auth-up`, `/etc/ppp/auth-down`

Scripts are executed via `fork()` + `exec("/bin/sh")` as root.

### 3. Configuration File Reads (MEDIUM)

pppd reads from multiple files:
- `/etc/ppp/options` - main options file
- `/etc/ppp/postoptions` - post-processing options
- `/etc/ppp/options.<tty>` - per-tty options
- `/etc/ppp/pap-secrets` - PAP credentials
- `/etc/ppp/chap-secrets` - CHAP credentials
- `/etc/ppp/srp-secrets` - SRP credentials
- `/etc/ppp/peers/` - peer config directory

**Current state:** /etc/ppp/ exists but is EMPTY (no options, no secrets files).
Directory is owned by root:wheel, permissions drwxr-xr-x. NOT SIP-restricted.

### 4. Authentication Protocol Surface (MEDIUM)

Full authentication stack present:
- PAP, CHAP, MS-CHAP, MS-CHAPv2
- EAP (with plugin loading)
- RADIUS (via plugin)
- SRP
- MPPE encryption
- Keychain password retrieval (`keychainpassword`, `userkeychainpassword`)

### 5. Kernel Interaction (LOW-MEDIUM)

- References `/sbin/kextload` and `/System/Library/Extensions/PPP.kext`
- IOKit framework linked (direct kernel communication)
- Lock files in `/var/spool/lock` and `/var/run/`

### 6. CVE-2020-8597 (EAP rhostname buffer overflow) Status

The binary contains EAP code with `rhostname` references (via "remote host" / "remote host %s" strings). The EAP handling code is present and functional. Strings show:
- "EAP peer authentication failed for remote host %s"
- Full EAP request/response handling
- EAP plugin loading

**Assessment:** Cannot confirm patch status from strings alone. Ghidra disassembly of EAP packet parsing needed to verify bounds checking on rhostname copy. Given Apple's history of silent patches, it may be fixed, but the EAP code path is still reachable.

## Exploitation Path from Sandbox Escape Chain

The chain: nesessionmanager (sandbox escape) -> pppd (root, unsandboxed)

**Most promising vectors:**

1. **Plugin injection via command-line args:** If nesessionmanager passes attacker-influenced arguments to pppd, the `plugin`, `plugin2`, or `eapplugin` options allow loading arbitrary dylibs as root.

2. **Script injection via connect/disconnect options:** The connect script argument is passed to `/bin/sh` - command injection if attacker controls the argument.

3. **Config file planting:** /etc/ppp/ is empty and not SIP-protected. If an earlier stage can write to /etc/ppp/options, pppd will parse it on startup, potentially loading plugins or setting scripts.

4. **EAP protocol attack:** If a PPP connection can be established to an attacker-controlled server, malformed EAP packets could exploit parsing bugs (CVE-2020-8597 class).

## Next Steps

- [ ] Ghidra: Reverse `_sys_loadplugin` to understand plugin path validation
- [ ] Ghidra: Reverse EAP packet parsing for rhostname bounds checking
- [ ] Trace how nesessionmanager constructs pppd command line (what args are controllable?)
- [ ] Check if /etc/ppp/ can be written from a sandboxed context via symlink or other bypass
- [ ] Check PPPController.bundle communication protocol (XPC? Mach?)
