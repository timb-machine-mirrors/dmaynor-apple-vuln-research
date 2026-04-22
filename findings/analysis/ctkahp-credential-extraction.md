# ctkahp - CryptoTokenKit Authentication Hints Provider

## Binary
- **Path**: `/System/Library/Frameworks/CryptoTokenKit.framework/ctkahp.bundle/Contents/MacOS/ctkahp`
- **Type**: Mach-O universal (x86_64 + arm64e), bundle
- **Display Name**: "Smartcard Agent"
- **Bundle ID**: `com.apple.ctkahp`

## Runtime State (lsof)
Two instances running:
- **PID 617** as **root** (daemon mode, `-d` flag)
- **PID 631** as **dmaynor** (agent mode, user session)

## Launch Configuration
**Daemon** (`/System/Library/LaunchDaemons/com.apple.CryptoTokenKit.ahp.plist`):
- MachServices: `com.apple.CryptoTokenKit.AuthenticationHintsProvider`, `.daemon.libxpc`, `com.apple.CryptoTokenKit.IntermediateKey`
- Launched with `-d` flag

**Agent** (`/System/Library/LaunchAgents/com.apple.CryptoTokenKit.ahp.agent.plist`):
- MachServices: `com.apple.CryptoTokenKit.AuthenticationHintsProvider`, `.agent.libxpc`
- Session types: Aqua, LoginWindow

## Entitlements (CRITICAL - 20 entitlements)

### Password/Credential Extraction
| Entitlement | Risk |
|---|---|
| `com.apple.authorization.extract-password` | **Direct password extraction from authorization engine** |
| `com.apple.private.LocalAuthentication.ExtractCredential` | **Extract credentials from LA context** |
| `com.apple.private.LocalAuthentication.Storage` | Access LA credential storage |
| `com.apple.private.LocalAuthentication.Storage.PSSO` | Platform SSO credential storage |
| `com.apple.private.LocalAuthentication.User` | Impersonate LA users |

### Keystore/Hardware Access
| Entitlement | Risk |
|---|---|
| `com.apple.keystore.device` | Device keystore access |
| `com.apple.keystore.device.smart-card` | Smart card keystore |
| `com.apple.keystore.device.verify` | Keystore verification |
| `com.apple.keystore.filevault` | **FileVault keystore - disk encryption keys** |

### Credential Manager
| Entitlement | Risk |
|---|---|
| `com.apple.private.applecredentialmanager.allow` | AppleCredentialManager access |
| `com.apple.private.applecredentialmanager.devicerestrictedmode.allow` | Bypass device restricted mode |

### Identity/Directory
| Entitlement | Risk |
|---|---|
| `com.apple.private.opendirectoryd.securetoken` | SecureToken operations via OpenDirectory |
| `com.apple.private.security.storage.OpenDirectory` | OD security storage |
| `com.apple.private.endpoint-security.submit.authentication.token` | Submit auth tokens to ES |

### Rootless/Volume
| Entitlement | Risk |
|---|---|
| `com.apple.rootless.storage.ExtensibleSSO` | Write to SIP-protected ExtensibleSSO |
| `com.apple.rootless.volume.Preboot` | Write to Preboot volume |

## Sandbox Profile Analysis

**File**: `/System/Library/Sandbox/Profiles/com.apple.CryptoTokenKit.ctkahp.sb`

### Critical Sandbox Weaknesses

1. **`(allow mach-priv-host-port)`** - UNRESTRICTED. Final line of the sandbox. Grants access to the privileged host port, enabling:
   - Task-for-pid on arbitrary processes
   - Kernel memory access primitives
   - Host-level Mach operations

2. **`(allow network-outbound (remote ip))`** - Full outbound network to any IP. A credential-handling daemon should NOT need arbitrary network access. Enables exfiltration of extracted passwords.

3. **`(allow network-outbound (subpath "/private/var/run"))`** - Unix domain socket access.

4. **IOKit clients allowed**:
   - `AppleKeyStoreUserClient` - direct hardware keystore access
   - `AppleCredentialManagerUserClient` - credential manager hardware interface
   - `AppleAPFSUserClient` - APFS volume operations

5. **File access**:
   - Read/write `~/Library/Keychains/` - user keychain
   - Read/write `IntermediateKey.dat` on Preboot volume
   - Read `/Library/Keychains/System.keychain`
   - Read/write `/private/var/db/mds/system/` - security database

6. **Mach service access** (26 services) including:
   - `com.apple.SecurityServer` - Security.framework server
   - `com.apple.CoreAuthentication.agent` / `.daemon` - auth engine
   - `com.apple.securityd.xpc` / `.general` - securityd
   - `com.apple.system.opendirectoryd.api` - directory services
   - `com.apple.PlatformSSO.login.service-xpc` - Platform SSO
   - `com.apple.GSSCred` - Kerberos credentials
   - `com.apple.WebKit.PluginAgent` - **why does a credential daemon need WebKit?**
   - `com.apple.diskmanagementd` / `storagekitd.dm` - disk management

7. **Process execution allowed**:
   - `/System/Library/Frameworks/CryptoTokenKit.framework/UserSelector`
   - `(subpath "/Library/CryptoTokenKit")` - third-party CTK plugins
   - `(subpath "/Library/Frameworks/")` - third-party frameworks

## Password Extraction Mechanism

From strings analysis, the credential flow:

1. **authd** (Security.framework's authorization daemon) invokes ctkahp as an Authorization Hints Provider plugin
2. authd checks `com.apple.authorization.extract-password` entitlement: `"server: caller allowed to extract password"`
3. ctkahp receives plaintext passwords through the authorization engine hints mechanism (`_agent_hints`, `_agent_immutable_hints`)
4. It uses passwords for:
   - Unlocking AKS keybags: `aks_smartcard_request_unlock`, `aks_smartcard_unlock`
   - FileVault token operations: `dsAttrTypeNative:FVTokenSecret`
   - SecureToken smart card binding: `SecureTokenAddSmartCardToken`
   - Platform SSO AccessKey tokens: `com.apple.PlatformSSO.AccessKey`

Key strings confirming password handling:
```
UserPassword
Password
Failed to convert password to UTF8
No valid password secret
Context does not contain credential
No credential in the context
Removing all credentials-related hints
```

## XPC Interfaces

- `TKAuthenticationHintsProvider` - main protocol, receives auth hints from authd
- `IntermediateKeyProtocol` - manages IntermediateKey.dat for FDE unlock
- `LAProtocolEndpointProvider` / `LAProtocolEndpointProviderServer` - LocalAuthentication endpoint

The daemon logs caller details: `"ctkahp listener (daemon %d, euid %d, caller euid %d, caller pid %d)"`

## Reachability from Unprivileged

**Indirect reachability confirmed.** The following services can talk to ctkahp's XPC endpoints:
- `authd` - references `.daemon.libxpc` and `.agent.libxpc` endpoints
- `AppSSODaemon` - sandbox allows connecting to all three ctkahp mach services
- `AppSSOAgent` (login session) - same
- `ctkbind` - connects to `.agent.libxpc`

The agent instance runs in the **LoginWindow** session type, meaning it is active at the login screen before any user authenticates.

## Air (M5) Comparison

**Entitlements**: IDENTICAL to Neo (M4 Pro). All 20 entitlements present on both.

**Sandbox**: IDENTICAL. Same `mach-priv-host-port`, same unrestricted network, same profile.

No platform-specific hardening on either device.

## Attack Surface Assessment

### Why This Is Noteworthy

1. **Password in plaintext**: ctkahp receives and processes plaintext user passwords through the authorization hints mechanism. Compromise of this process yields the user's login password.

2. **mach-priv-host-port + credential access**: This is the dangerous combination. A process that handles passwords should have the tightest possible sandbox. Instead it has `mach-priv-host-port` which is one of the most powerful Mach capabilities.

3. **Network + passwords**: Full outbound IP access from a daemon that handles plaintext passwords. This is an exfiltration-ready configuration.

4. **Third-party code execution**: `(allow process-exec (subpath "/Library/CryptoTokenKit"))` and `(subpath "/Library/Frameworks/")` means third-party CryptoTokenKit plugins and frameworks execute within ctkahp's entitlement context.

5. **Runs as root AND user**: The daemon instance (PID 617) runs as root. The agent instance (PID 631) runs as the logged-in user. Both have the same entitlements.

6. **Active at login screen**: The agent loads in the LoginWindow session, before user authentication completes.

### Potential Attack Chains

- **Third-party CTK plugin injection**: A malicious `/Library/CryptoTokenKit/` plugin gets executed with all of ctkahp's entitlements (extract-password, keystore.filevault, mach-priv-host-port). Requires admin to install but is not SIP-protected.
- **XPC to ctkahp from AppSSO**: AppSSODaemon/Agent can connect to ctkahp. If AppSSO has a vulnerability, it chains into credential extraction.
- **Network exfiltration**: If ctkahp is compromised, full outbound network + plaintext password access = immediate credential theft.

### Severity: HIGH
Credential-handling daemon with password extraction entitlements, mach-priv-host-port, unrestricted network, and third-party code execution paths. The sandbox is far too permissive for its role.
