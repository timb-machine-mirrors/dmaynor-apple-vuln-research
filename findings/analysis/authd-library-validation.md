# authd Attack Surface Analysis

**Date:** 2026-04-22
**Binary:** `/System/Library/Frameworks/Security.framework/Versions/A/XPCServices/authd.xpc/Contents/MacOS/authd`
**Version:** Security-61901.101.4
**PID (at audit time):** 224
**Runs as:** root (XPC system service under Security.framework)

## Entitlements

| Entitlement | Impact |
|---|---|
| `com.apple.private.security.clear-library-validation` | **HIGH** - Can load unsigned/third-party code |
| `com.apple.private.LocalAuthentication.ExtractCredential` | **HIGH** - Can extract plaintext credentials |
| `com.apple.private.endpoint-security.submit.authorization` | Submit ES authorization events |
| `com.apple.private.security.storage.StagedPlugins` | Write to StagedPlugins directory |
| `com.apple.private.security.storage.authdb` | Write to auth.db |
| `com.apple.keystore.console` | Access console keystore |
| `com.apple.keystore.filevault` | Access FileVault keystore |
| `com.apple.rootless.storage.ExtensibleSSO` | Write to ExtensibleSSO SIP-protected storage |
| `com.apple.rootless.volume.Preboot` | Write to Preboot volume |
| `com.apple.private.amfi.version-restriction` | AMFI version restriction level 1 |

## Sandbox Profile: com.apple.authd.sb

**Base:** `(import "system.sb")` with `(deny default)`

### Key Sandbox Rules

**mach-priv-host-port:** `(allow mach-priv-host-port)` -- UNRESTRICTED. Grants access to the host special port, enabling task_for_pid-like capabilities and kernel interaction.

**file-read:** `(allow file-read*)` -- UNRESTRICTED global file read. Can read any file on the system.

**file-write (restricted to):**
- `/private/var/db/auth.db*` -- authorization database
- `/Library/Security/SecurityAgentPlugins/StagedPlugins` -- plugin staging area (subpath)
- Preboot volume `.authdbreset` and `.scnotenforced` markers
- `/private/var/db/mds/system/mds.lock`
- TMP_DIR

**mach-lookup services:**
- `com.apple.CoreAuthentication.agent` / `.daemon`
- `com.apple.security.agent` / `.agent.login` / `.authhost`
- `com.apple.security.syspolicy`
- `com.apple.SecurityServer`
- `com.apple.system.opendirectoryd.api`
- `com.apple.tccd` / `.system`
- `com.apple.ocspd`
- `com.apple.DiskArbitration.diskarbitrationd`
- `com.apple.storagekitd.dm` / `com.apple.diskmanagementd`
- `com.apple.SystemConfiguration.configd`
- `com.apple.CoreServices.coreservicesd`
- `com.apple.PowerManagement.control`

**IOKit access:** `AppleAPFSUserClient`, `AppleKeyStoreUserClient`

**Network:** outbound to `/private/var/run/systemkeychaincheck.socket` only

## Plugin Loading Architecture (Primary Attack Vector)

authd implements a **SecurityAgent plugin mechanism** -- this is why `clear-library-validation` exists.

### Plugin Search Paths (from strings)
1. `/System/Library/CoreServices/SecurityAgentPlugins/` -- SIP-protected, system plugins
2. `/Library/Security/SecurityAgentPlugins/` -- **NOT SIP-protected**, writable by root
3. `/Library/Security/SecurityAgentPlugins/StagedPlugins/` -- staging area, writable by authd

### Plugin Staging XPC Endpoint
authd exposes `AUTHORIZATION_STAGE_PLUGIN` as an XPC method. This copies plugin bundles to the StagedPlugins directory. Relevant strings:
- "Going to stage plugin %{public}s"
- "Copying plugin from %{public}@ to %{public}@"
- "Plugin %{public}@ copied to the secure location %{public}@"
- "Failed to copy plugin to secure location: %{public}@"
- "Invalid plugin name: %{public}@"
- "Invalid plugin path provided"

### Plugin Execution via Mechanisms
The auth.db maps rights to mechanisms. Mechanisms reference plugins:
```
mechanism format: <plugin>:<param>[,privileged]
examples from strings:
  builtin:authenticate
  builtin:authenticate,privileged
  builtin:reset-password,privileged
```

The `mechanisms` table schema: `(plugin TEXT, param TEXT, privileged INTEGER)`
Plugins are loaded as bundles: `%s/%s.bundle`

### Installed System Plugins
- CryptoTokenKit.bundle
- DiskUnlock.bundle
- FamilyControls.bundle
- HomeDirMechanism.bundle
- KerberosAgent.bundle
- LocalAuthentication.bundle
- loginKC.bundle
- loginwindow.bundle
- MCXMechanism.bundle
- PKINITMechanism.bundle
- PSSOAuthPlugin.bundle
- RestartAuthorization.bundle

## Credential Extraction Capability

`com.apple.private.LocalAuthentication.ExtractCredential` + `com.apple.authorization.extract-password` right:
- Strings confirm: "server: caller allowed to extract password" / "caller NOT allowed to extract password"
- Combined with `checkpw() succeeded, creating credential for user %{public}s`
- authd can extract plaintext passwords during authentication flows

## Database: /private/var/db/auth.db

**Owner:** root:wheel, mode 0600
**Size:** 155648 bytes
**Schema tables:** rules, mechanisms, mechanisms_map, delegates_map, config, prompts, buttons, rules_history

Key: the `rules` table defines authorization rights, and `mechanisms_map` links rights to plugin mechanisms. An attacker who can write to auth.db can **redirect any authorization right to a malicious plugin**.

## Code Signing Flags

```
CodeDirectory flags=0x0(none)
```
No hardened runtime flag set. Combined with `clear-library-validation`, this means AMFI will allow loading of **any** code into the authd process, including unsigned libraries and bundles.

## Neo vs Air Comparison

**Identical entitlements on both devices.** The M5 Air (10.10.10.11) has the exact same entitlement set including `clear-library-validation`. This is not A18-specific -- it is a systemic design choice across Apple Silicon.

## Attack Scenarios

### Scenario 1: Malicious Plugin Injection (root required)
1. Attacker with root drops a malicious `.bundle` into `/Library/Security/SecurityAgentPlugins/`
2. This path is NOT SIP-protected (no `restricted` flag observed)
3. Modify auth.db to add a mechanism referencing the malicious plugin
4. Any subsequent authorization check for that right loads attacker code into authd (running as root)
5. Attacker inherits: mach-priv-host-port, credential extraction, keystore access, Preboot write

### Scenario 2: Plugin Staging via XPC
1. If `AUTHORIZATION_STAGE_PLUGIN` XPC endpoint lacks proper caller validation
2. A privileged (or entitled) process could stage a malicious plugin via XPC
3. The `com.apple.private.security.storage.StagedPlugins` entitlement may gate this, but the check path needs RE

### Scenario 3: auth.db Poisoning
1. Attacker with root modifies `/private/var/db/auth.db`
2. Redirects `system.privilege.admin` or other high-value rights to a malicious mechanism
3. Next admin authentication triggers malicious plugin load
4. Persistence survives reboots (auth.db is on Data volume, not SSV)

### Scenario 4: Credential Harvesting
1. Compromise authd via plugin injection
2. Use `ExtractCredential` entitlement to harvest plaintext passwords during any authentication event
3. Passwords flow through authd for: sudo, installer auth, keychain unlock, screensaver unlock, privilege escalation prompts

## Risk Assessment

| Factor | Rating |
|---|---|
| clear-library-validation | CRITICAL -- root daemon loading unsigned code |
| mach-priv-host-port | HIGH -- kernel-level port access |
| Credential extraction | HIGH -- plaintext password access |
| Plugin path not SIP-protected | HIGH -- /Library/Security/ is writable by root |
| Sandbox file-read* | MEDIUM -- unrestricted read access |
| auth.db on Data volume | MEDIUM -- modifiable outside SSV |

**Overall:** authd is one of the highest-value targets on macOS. The combination of clear-library-validation + plugin architecture + credential extraction + mach-priv-host-port makes it a **credential theft and persistence powerhouse** if an attacker achieves root. The fact that `/Library/Security/SecurityAgentPlugins/` is outside SIP protection is the critical gap -- it means the plugin injection path does not require SIP bypass.

## Next Steps
- [ ] RE the AUTHORIZATION_STAGE_PLUGIN handler to determine caller validation requirements
- [ ] Confirm SIP status of /Library/Security/SecurityAgentPlugins/ with `csrutil authenticated-root` checks
- [ ] Test whether auth.db modifications survive `authd` restart (does it re-import from authorization.plist?)
- [ ] Identify all rights that use non-builtin mechanisms (potential plugin trigger points)
- [ ] Check if authd validates plugin code signatures before loading despite clear-library-validation
