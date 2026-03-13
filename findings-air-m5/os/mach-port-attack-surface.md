# Mach Port & Bootstrap Service Attack Surface — Air M5 Phase 15.2

## Summary

Systematic enumeration of Mach IPC attack surface from unprivileged userspace. **25/34 tested bootstrap services accessible and accepting messages.** Host special ports, processor sets, and cross-task VM operations properly denied.

## Bootstrap Service Access

### 25 Services Accessible from Unprivileged

All accept `mach_msg` send with SEND right:

| Service | Description | Notes |
|---------|-------------|-------|
| com.apple.system.logger | syslogd | System logger |
| com.apple.system.notification_center | Darwin notifications | IPC hub |
| com.apple.system.DirectoryService.libinfo_v1 | Directory service | User/group lookups |
| com.apple.windowserver.active | WindowServer | Display compositor |
| com.apple.SecurityServer | Security server | Key management |
| com.apple.authd | Auth daemon | Authentication |
| com.apple.iohideventsystem | HID events | Input handling |
| com.apple.distributed_notifications@1v3 | Distributed notifs | Cross-process notifications |
| com.apple.audio.coreaudiod | Core Audio | Audio subsystem |
| com.apple.tccd | TCC (user) | Privacy permission checks |
| com.apple.tccd.system | TCC (system) | System privacy checks |
| com.apple.containermanagerd | Container manager | App container management |
| com.apple.runningboard | Running board | Process lifecycle |
| com.apple.coreservices.quarantine-resolver | Quarantine | File quarantine checks |
| com.apple.logd | Log daemon | Unified logging |
| com.apple.lsd.mapdb | Launch Services DB | App registration |
| com.apple.SystemConfiguration.configd | configd | Network config |
| com.apple.analyticsd | Analytics | Telemetry collection |
| com.apple.spotlight.IndexAgent | Spotlight | Search indexing |
| com.apple.metadata.mds | Metadata server | File metadata |
| com.apple.mediaremoted.xpc | Media remote | Now Playing |
| com.apple.bird.token | CloudDocs (bird) | iCloud Drive |
| com.apple.siriinferenced | Siri inference | **Known crasher** (Phase 9.1) |
| com.apple.siri.context.service | Siri context | **Known crasher** (Phase 9.1) |
| com.apple.siriknowledged | Siri knowledge | **Known crasher** (Phase 9.1) |

### 9 Services NOT Found (not registered or different name)

- com.apple.CoreServices.launchservicesd
- com.apple.powerlog.plxpclogger.sharedInstance
- com.apple.securityd (accessible via different name: securityd.xpc)
- com.apple.touchbar.agent
- com.apple.UserEventAgent-System
- com.apple.coreduet.knowledge.sync
- com.apple.locationd.synchronous
- com.apple.siri.morphun.suggest
- com.apple.intelligenceflow.modelmanager

### Security Implications

1. **3 known crashers accessible via bootstrap**: siriinferenced, siri.context.service, siriknowledged all accessible via `bootstrap_look_up` + `mach_msg` — same as XPC access
2. **WindowServer accessible**: The display compositor accepts Mach messages from unprivileged — combined with DCP notification port finding (Phase 8.10), this is a rich attack surface
3. **TCC daemon accessible**: Both user and system TCC daemons accept messages — gated at protocol level
4. **securityd accessible**: Via different service name (Phase 9.11: 136 operations, 13 succeed without auth)

## Task Port Namespace

### Self-Task Port Analysis

22 ports in namespace:
- **16 send rights** — mostly bootstrap service connections
- **9 receive rights** — notification ports, signal handlers
- 0 send-once, 0 port-set, 0 dead names

### Host/System Ports: PROPERLY DENIED

| Interface | Status |
|-----------|--------|
| host_get_special_port (1-20) | ALL DENIED |
| host_processor_sets | DENIED |
| host_processors | DENIED |
| task_for_pid (0, 1, parent) | ALL DENIED |

## OOL Message Capabilities

| Test | Result |
|------|--------|
| 4KB OOL to self | OK, data integrity verified |
| 1MB OOL | OK |
| 16MB OOL | OK |
| 64MB OOL | OK |
| Port right transfer via message | Send OK, receive format issue |

**Large OOL messages (up to 64MB) succeed** — the Mach message subsystem will copy arbitrary amounts of data into kernel-managed memory on behalf of the sender. This is a known resource exhaustion vector but is by-design for Mach IPC.

## VM Operations

| Operation | Self | Cross-Task |
|-----------|------|-----------|
| mach_vm_allocate | OK | N/A (no task port) |
| mach_vm_read | OK | N/A |
| mach_vm_write | OK | N/A |
| mach_vm_protect | OK | N/A |
| mach_vm_remap | OK (write-through confirmed) | N/A |

VM remap with write-through verified: changes at source address immediately visible at destination address. This is expected behavior but demonstrates that shared memory primitives work correctly.

## Security Assessment

### Attack Surface Breadth: MEDIUM

25+ system services accessible via Mach bootstrap from unprivileged. Each service is a potential target for:
- Mach message format confusion
- OOL descriptor parsing bugs
- Port right handling bugs
- Complex message deserialization issues

### Defense Model

macOS 26 relies on **per-service message validation** rather than bootstrap-level access control:
- Bootstrap lookup is permissive (most services discoverable)
- Send rights are freely available
- Security is at the message handler level (each daemon validates its own protocol)
- This means **one parsing bug in any of 25+ services = compromise of that daemon**

### Properly Secured

- Host special ports: fully locked down
- Processor set/processor ports: denied
- task_for_pid: denied for all targets
- Cross-task VM operations: blocked by lack of task ports

## Artifacts

- Mach port probe: `tools/custom/air-m5-gpu-memory-probe/mach_port_probe.c`

## SIP Blocks

- host_get_special_port denied (SIP restricts host_priv port access)
- task_for_pid denied (requires entitlement or SIP disable)
