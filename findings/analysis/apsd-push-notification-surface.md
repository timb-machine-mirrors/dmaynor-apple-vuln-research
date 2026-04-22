# apsd (Apple Push Service Daemon) - Attack Surface Analysis

**Binary:** `/System/Library/PrivateFrameworks/ApplePushService.framework/apsd`
**LaunchDaemon:** `com.apple.apsd` (RunAtLoad, EnableTransactions, Interactive spawn type)
**Runs as:** root (PID 136 on Neo2, PID 365 on M5 Air)
**Sandbox:** `/System/Library/Sandbox/Profiles/apsd.sb`

## Entitlements (Security-Relevant)

| Entitlement | Impact |
|---|---|
| `com.apple.private.network.socket-delegate` | Can create sockets on behalf of other processes |
| `com.apple.private.system-keychain` | Read/write access to System.keychain |
| `com.apple.keystore.access-keychain-keys` | Direct keychain key material access |
| `com.apple.keystore.sik.access` | Sealed Integrity Key access (hardware-bound) |
| `com.apple.private.necp.match` | NECP flow matching - can inspect/tag network flows |
| `com.apple.security.attestation.access` | Device attestation capability |
| `com.apple.private.dark-wake-network-reachability` | Network access during dark wake (lid closed) |
| `com.apple.private.iokit.interactive-push` | IOKit push notification control |
| `com.apple.mobileactivationd.device-identifiers` | Access to unique device identifiers |
| `com.apple.mobileactivationd.spi` | Activation SPI access |
| `com.apple.developer.hardened-process` | Hardened runtime |

## Sandbox Analysis

### Network Rules
```scheme
(system-network)
(allow network-outbound
       (literal "/private/var/run/mDNSResponder")
       (literal "/private/var/run/systemkeychaincheck.socket")
       (remote tcp))     ;; UNRESTRICTED outbound TCP
```

**Critical finding:** `(remote tcp)` allows outbound TCP to ANY host/port. No IP or port restrictions. Combined with socket-delegate, this daemon can establish arbitrary outbound connections as root.

### Mach Service Routing (83 targets)
apsd can send Mach messages to 83 distinct services. Key categories:

**MDM (Mobile Device Management):**
- `com.apple.mdmclient.agent.push.{development,production}`
- `com.apple.mdmclient.daemon.push.{development,production}`
- `com.apple.ManagedClient.enroll`

**Identity/Auth:**
- `com.apple.SecurityServer`
- `com.apple.securityd.aps`
- `com.apple.securityd.xpc`
- `com.apple.securityd.systemkeychain`
- `com.apple.CoreAuthentication.daemon`
- `com.apple.ak.aps` (AuthKit)
- `com.apple.identityservicesd.aps`
- `com.apple.mobileactivationd`

**iCloud Services:**
- `com.apple.icloud.findmydeviced.aps-{development,production}`
- `com.apple.icloud.fmfd.aps`
- `com.apple.icloud.searchpartyd.aps`
- `com.apple.cloudphotosd.push`
- `com.apple.bird.push` (CloudDocs)

**Communication:**
- `com.apple.assistantd.aps` (Siri)
- `com.apple.homed.aps` (HomeKit)
- `com.apple.gamed.aps`

**Data Sync:**
- `com.apple.coreduet.knowledge.sync.push`
- `com.apple.syncdefaultsd.push`
- `com.apple.safaridavclient.push`
- `com.apple.SafariBookmarksSyncAgent.Push`
- `com.apple.SafariCloudHistoryPushAgent.Push`

## Database Schema (aps.db)

Located at `/private/var/root/Library/Group Containers/group.com.apple.apsd/ApplePushService/aps.db`

**Outgoing messages table:** `guid, sender, topic, environment, payload, is_sent, message_id, identifier, priority, payload_format, timeout, date`

**Incoming messages table:** `guid, token, topic, environment, correlation_identifier, payload, from_storage, last_from_storage, message_id, priority, date, tracing_enabled, tracing_uuid, push_type, push_flags`

The database stores both queued outbound and received inbound push payloads with full routing metadata.

## Private Entitlements for Client Access

apsd checks these entitlements on connecting XPC clients:
- `com.apple.private.aps-connection-initiate` -- required to establish push connection
- `com.apple.private.aps-client-cert-access` -- access to push client certificates
- `com.apple.private.secure-apsclient` / `secure-apsclientv2` -- secure client channel
- `com.apple.private.dark-wake-push` -- push during dark wake
- `com.apple.private.push-to-wake` -- wake device via push
- `com.apple.private.alloy.pushproxy` -- proxy push messages (IDS relay)

## Courier Protocol

apsd uses "Courier" protocol to Apple's push infrastructure:
- Connects via TCP (port dynamically configured from "configuration bag")
- TLS with client certificate (`com.apple.aps.tls`)
- Maintains persistent connection with keep-alive
- Supports dual-mode (WiFi + cellular)
- Has "piggyback" connection mode
- Implements filter/topic subscription model
- String evidence: `"Connecting courier stream using configuration bag at %@ and port TCP %lu"`

## Observed State (lsof)

**Neo2 (A18 Pro):** No active TCP connections at capture time. Has:
- netsrc control socket (network state tracking)
- aps.db open (3 FDs: main, WAL, SHM)
- Unix domain socket connection
- NPOLICY fd (network policy)
- flowswitch CHAN fd (packet pool)

**M5 Air:** Same pattern -- no active TCP at capture. Identical fd layout.
Both captures suggest apsd was not actively connected to Apple infrastructure at time of lsof.

## Attack Surface Assessment

### C2 Potential (Post-Compromise)

**HIGH SEVERITY -- apsd is an ideal C2 channel:**

1. **Persistent outbound TCP with no destination restriction.** The sandbox allows `(remote tcp)` with zero IP/port filtering. An attacker who compromises apsd (or injects into its process) can connect to any external host.

2. **Socket-delegate entitlement.** `com.apple.private.network.socket-delegate` allows creating sockets attributed to other processes. This means network connections can be disguised as originating from legitimate apps, evading per-process network monitoring.

3. **System keychain + SIK access.** Can read certificates/keys from System.keychain and access hardware-bound Sealed Integrity Keys. Post-compromise, this provides credential access to TLS identities, WiFi passwords, and service tokens.

4. **Always-on, always-root.** RunAtLoad, KeepAlive via PathState, no pressured exit. This daemon survives logout and runs from early boot.

5. **Dark wake network.** `dark-wake-network-reachability` + `interactive-push` IOKit entitlement = can communicate even when the lid is closed and the machine appears off.

6. **Legitimate cover traffic.** Push notification traffic to Apple is expected and constant. Blending C2 into this channel would be extremely difficult to detect.

### Confused Deputy Vectors

**HIGH SEVERITY -- 83 Mach service targets create broad confused deputy surface:**

1. **Topic injection.** apsd routes incoming push payloads to 83+ services based on topic matching. The `_handleIncomingMessage:userInfo:topic:topicHash:topicCausedWake:` handler dispatches to service-specific Mach ports. If an attacker can inject a crafted push notification (via compromised Apple account or MITM of the courier connection), they can trigger actions in any of those 83 services.

2. **MDM push abuse.** apsd routes to `mdmclient.daemon.push.production`. A push notification routed to this endpoint could trigger MDM enrollment actions, profile installations, or device wipes -- all as confused deputy operations where apsd is the trusted intermediary.

3. **Outgoing message queue.** The `outgoing_message` table stores payloads with sender, topic, and priority. If the aps.db can be written to (root access or group.com.apple.apsd container compromise), messages can be injected into the outbound queue.

4. **PushProxy relay.** The `com.apple.private.alloy.pushproxy` entitlement and `PushProxyManagerSend`/`PushProxyManagerReceive` methods indicate apsd can relay push messages between processes. A compromised client with pushproxy entitlement could route messages through apsd to other services.

5. **Find My Device wake.** Push to `findmydeviced.aps-production` combined with `push-to-wake` entitlement means a crafted push could wake and locate a device.

### Key Weaknesses

- **No outbound IP filtering in sandbox** -- the single most impactful gap for C2 defense
- **83 Mach service targets** without apparent per-topic validation in the sandbox (topic-to-service routing is in application logic, not sandbox policy)
- **Root with system keychain** -- compromise gives credential access
- **Database in group container** -- potentially writable by other processes in `group.com.apple.apsd`
- **NECP match entitlement** -- can observe and tag network flows for traffic analysis

### Mitigating Factors

- Hardened process entitlement (ASLR, stack guards, etc.)
- Sandbox denies `dynamic-code-generation` and `file-map-executable` (no dylib injection)
- Client entitlement checks gate which processes can register topics
- TLS client certificate pins the courier connection to Apple infrastructure
- macOS SIP protects the binary itself from modification

## Research Next Steps

1. Examine whether topic-to-service routing validates topic ownership at delivery time (or only at registration)
2. Test if aps.db group container permissions allow write from non-root processes
3. Analyze the courier protocol TLS certificate pinning -- does it use CT/transparency logs?
4. Check if socket-delegate connections inherit the delegate's sandbox or apsd's sandbox
5. Map which of the 83 Mach targets perform their own input validation vs trusting apsd blindly
