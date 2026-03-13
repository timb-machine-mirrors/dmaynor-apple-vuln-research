# Air M5: XPC Mass Mach Service Sweep Results

**Date:** 2026-03-13
**Target:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Tools:** `tools/custom/air-m5-fuzzing/xpc_sweep` (fork-isolated)

## Summary

Swept 2,401 unique Mach services (system + GUI domain) by sending an empty XPC dictionary to each from an unprivileged process. Each service probed in a fork-isolated child with 4-second timeout.

| Category | Count | % |
|----------|-------|---|
| CRASHED (CONNECTION_INTERRUPTED) | 1,503 | 63% |
| REPLIED with data | 86 | 3.6% |
| REPLIED empty | 9 | 0.4% |
| TIMEOUT (>4s) | 285 | 12% |
| INVALID (unreachable) | 518 | 21% |

## Analysis

### "CRASHED" Services (1,503)

Most of these are **CONNECTION_INTERRUPTED** which occurs when:
1. **Service not running** — launchd hasn't started it, connection drops immediately
2. **Service actually crashes** — like the 3 Siri services found in Phase 9.1
3. **Service rejects connection** — terminates it before replying

To distinguish real crashes from not-running services, need to check CrashReporter logs and test if the service comes back differently after the message.

### Services That Replied With Data (86) — INFO DISCLOSURE

These 86 services accepted an empty XPC dictionary and returned a non-error XPC dictionary response. This is potentially sensitive — any data returned to an unprivileged process is an info disclosure surface.

**High-priority targets (security-sensitive services that returned data):**
- `com.apple.authd` — authorization daemon
- `com.apple.securityd.systemkeychain` — system keychain access
- `com.apple.security.syspolicy` — system security policy
- `com.apple.security.translocation` — app translocation
- `com.apple.fairplaydeviceidentityd` — FairPlay device identity
- `com.apple.containermanagerd` / `.system` — container management
- `com.apple.logd.admin` — log daemon admin interface
- `com.apple.tailspind` — diagnostic spindump daemon
- `com.apple.diagnosticpipeline.tasking.service` — diagnostic pipeline
- `com.apple.diagnosticservicesd` — diagnostic services
- `com.apple.ecosystem.processreporter` — process information
- `com.apple.ecosystem.rosetta` — Rosetta translation
- `com.apple.mDNSResponder.control` / `.log_utility` — DNS resolver control
- `com.apple.bluetooth.BTPacketLogger` — Bluetooth packet logging
- `com.apple.bluetooth.xpc` — Bluetooth daemon
- `com.apple.cfprefsd.daemon` / `.agent` — preferences daemon
- `com.apple.securityd.xpc` — security daemon
- `com.apple.mobileassetd.v2` — mobile asset management
- `com.apple.modelmanager` — ML model management
- `com.apple.nehelper` — Network Extension helper
- `com.apple.siriactionsd.xpc` — Siri actions
- `com.apple.pcapd-local` — packet capture daemon
- `com.apple.ProactiveSummarization.server` — Apple Intelligence summarization

**Interesting non-security services with data:**
- `com.apple.omniSearch.*` (search, echo, personalSearch, answerSynthesis)
- `com.apple.spotlight.*` (ImportAgent, IndexAgent, SearchAgent)
- `com.apple.coremedia.*` (13 endpoint/routing services)
- `com.apple.backupd*` (4 services: helper, sandbox, status, main)

### Timeout Services (285) — Potential Hang Vectors

Services that didn't respond within 4 seconds. Some are legitimately slow, but others may hang permanently:

**Notable timeout targets:**
- `com.apple.audio.coreaudiod` — core audio daemon (DoS impact: system audio)
- `com.apple.appleh13camerad` — camera daemon (DoS impact: camera)
- `com.apple.timesync.manager` / `.ptp.manager` — time sync (DoS impact: time services)
- `com.apple.thermald` — thermal management (DoS impact: thermal protection!)
- `com.apple.server.bluetooth` — Bluetooth server
- `com.apple.fairplayd` — FairPlay DRM
- `com.apple.lockd` — screen lock daemon
- `com.apple.alwaysonexclaves` — Always-on exclave services
- `com.apple.cameracaptured` — camera capture
- `com.apple.BluetoothUIService` — Bluetooth UI

## NECP (Network Extension Control Policy) — NEW FINDING

Discovered via Skywalk network stack probing that `necp_open()` (syscall 501) succeeds from unprivileged:

- **Unlimited FD creation**: 10,000+ NECP fds from single process, no rate limiting
- **Client creation**: 5,000+ clients added at 56,440/sec (~1.3MB kernel memory in 89ms)
- **Network policy data leaked**: LIST action returns 222 bytes including local IP addresses (192.168.0.1, 10.4.0.0), interface UUIDs, routing decisions
- **PID impersonation**: Can create NECP clients for ANY PID (0=kernel, 1=launchd, arbitrary)
- **All 31 parameter types accepted**: No validation on TLV type field
- **Action 5 (APPLY) blocked**: Permission denied — but the interface reaches the kernel check
- **Action 25**: Returns "Authentication error" — indicates auth-gated functionality
- **DoS vector**: Rapid client creation causes kernel memory allocation with no limits

**Severity:** MEDIUM-HIGH — info disclosure + kernel resource exhaustion + PID impersonation in network policy system

## Comparison with Phase 9.1

Phase 9.1 found 3 Siri XPC crashes in 24 services tested. This sweep tested 2,401 services, finding:
- Previously known crashers (siriinferenced, siri.context.service, siriknowledged) confirmed in CRASHED set
- 86 services return data vs 0 found in Phase 9.1 (didn't test for replies)
- 285 timeouts — potential new DoS vectors beyond the 3 known Siri crashes

## Next Steps

1. **Triage the 86 reply services** — extract and analyze returned data for sensitive information
2. **Distinguish real crashes from not-running** in the 1,503 CRASHED set
3. **Deep probe timeout services** — especially thermald, coreaudiod, cameracaptured for permanent hangs
4. **NECP exploitation** — test if high client counts cause kernel OOM or affect other processes' networking
5. **NSXPC protocol confusion** — send raw XPC to services expecting NSXPCConnection encoding
