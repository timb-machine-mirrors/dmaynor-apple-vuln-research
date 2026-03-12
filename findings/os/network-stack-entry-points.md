# Network Stack Entry Points — A18 Pro (macOS 26.3.2 Tahoe)

## Summary

The macOS 26 network stack on the A18 Pro has **4 distinct kernel entry planes**: traditional BSD sockets, Skywalk channels/nexuses (12 syscalls), NKE (Network Kernel Extension) socket filters, and content filters. The network-facing attack surface includes **15 active interfaces**, **13 advertised Bonjour services**, **1 TCP listener** (rapportd), and **15 network-facing daemons**. The **Skywalk subsystem** provides a direct kernel-bypass networking path via 12 dedicated syscalls (0x1f7-0x202).

**Key findings:**
- Skywalk: 12 syscalls for direct channel/nexus kernel networking, bypassing traditional socket layer
- 589 NECP socket policies active (13 sessions, 190 clients) — complex policy engine = confused deputy risk
- MediaTek MT7932 WiFi processes all remote 802.11 frames through DriverKit DEXT (first MTK, less audited)
- Application Firewall is DISABLED — no host-level network filtering
- vsock support present (VM networking) with 0 active connections
- net.tracker namespace — new tracking/privacy networking feature
- 15 network-facing daemons, most running as root

## Network Interfaces

| Interface | Type | MAC | Status | Notes |
|-----------|------|-----|--------|-------|
| lo0 | Loopback | - | up | MTU 16384 |
| en0 | WiFi (MTK MT7932) | 10:a1:da:29:ca:f0 | active | Primary, 192.168.0.93 |
| ap1 | WiFi SoftAP | e2:6e:93:2f:71:57 | active | Software AP interface |
| awdl0 | AWDL (Apple Wireless Direct Link) | 3a:24:20:06:b0:7a | active | AirDrop/Sidecar |
| llw0 | Low Latency WLAN | 3a:24:20:06:b0:7a | up | Same MAC as AWDL |
| utun0-3 | User tunnel | - | up | VPN/system tunnels, MTU 1380 |
| utun4 | User tunnel | - | up | MTU 1500 |
| utun5 | User tunnel | - | up | MTU 1380 |
| utun6 | User tunnel | - | up | MTU 2000 |
| utun7 | User tunnel | - | up | MTU 1000 |
| gif0 | GIF tunnel | - | down | Generic tunnel |
| stf0 | 6to4 tunnel | - | down | IPv6 transition |

**15 active interfaces** — 5 wireless, 8 tunnel, 2 disabled.

**No wired Ethernet** — USB-C only, no Thunderbolt, no built-in Ethernet.

## Kernel Entry Points

### 1. BSD Socket Layer (Traditional)

Standard socket()/bind()/connect()/sendto()/recvfrom() syscalls. 599 net.* sysctl variables.

**Protocol families active:**
- net.inet (IPv4: TCP, UDP, ICMP, IGMP, IPSec)
- net.inet6 (IPv6)
- net.local (Unix domain sockets)
- net.link (Link layer)
- net.key (IPSec key management)
- net.ppp (PPP)
- net.ndrv (Raw device access)
- net.route (Routing)
- net.systm (System)
- net.utun (User tunnels)
- net.ipsec (IPSec SA/SP)
- net.vsock (Virtual machine sockets — NEW)

### 2. Skywalk (Kernel Bypass Networking) — 12 Syscalls

**Direct kernel networking path bypassing the traditional socket layer.**

| Syscall | Number | Function | Notes |
|---------|--------|----------|-------|
| nexus_open | 0x1f7 | Open nexus provider | |
| nexus_register | 0x1f8 | Register nexus | |
| nexus_deregister | 0x1f9 | Deregister nexus | |
| nexus_create | 0x1fa | Create nexus instance | |
| nexus_destroy | 0x1fb | Destroy nexus instance | |
| nexus_get_opt | 0x1fc | Get nexus options | |
| nexus_set_opt | 0x1fd | Set nexus options | |
| channel_open | 0x1fe | Open Skywalk channel | |
| channel_get_info | 0x1ff | Get channel info | |
| channel_sync | 0x200 | Synchronize channel rings | Primary data path |
| channel_get_opt | 0x201 | Get channel options | |
| channel_set_opt | 0x202 | Set channel options | |

**Security implications:**
- Skywalk channels provide zero-copy kernel-userspace data transfer via shared ring buffers
- `channel_sync` is the hot-path syscall — called for every packet batch
- Ring buffer management has inherent race conditions between kernel and userspace
- FlowSwitch provides IP reassembly (`kern.skywalk.flowswitch.ip_reass: 2`) — fragmentation bugs
- GSO (Generic Segmentation Offload) at `kern.skywalk.flowswitch.gso_mtu: 16384` — large segment handling
- Active flow switches on en0, ap1, awdl0 with per-interface IP fragment tracking

**Skywalk kernel extensions:**
- `com.apple.iokit.IOSkywalkFamily` (0x32a0 bytes = ~13KB) — compact but critical

### 3. NECP (Network Extension Control Policy)

**589 socket policies** across 13 sessions with 190 clients. This is macOS's network policy engine.

| Metric | Value |
|--------|-------|
| Socket policies | 589 (219 non-app) |
| IP policies | 0 |
| Sessions | 13 |
| Client FDs | 138 |
| Clients | 190 |
| Arenas | 7 |
| Nexus flows | 35 |
| Socket flows | 2 |

**Security implications:**
- 589 policies = complex rule evaluation per connection — confused deputy potential
- NECP controls which nexus/channel a socket is bound to — policy bypass = Skywalk channel hijack
- `necp_client_action` syscall (0x1f6) dispatches multiple sub-operations
- `necp_session_open/action` (0x20a/0x20b) for session management
- 7 arenas = shared memory regions between kernel and NECP clients

### 4. Content Filter / Socket Flow

| Component | Status | Notes |
|-----------|--------|-------|
| Content filter (cfil) | 0 attached | Available but no filters registered |
| Socket flow (soflow) | 12 active | Flow tracking, high water mark 109 |
| Application Firewall | **DISABLED** | No host-level filtering |
| PF (Packet Filter) | No rules | Empty ruleset |
| NKE socket filters | 2 loaded | PPP (0x2170) and L2TP (0x1108) |

**Application Firewall disabled** means no host-level connection filtering. All remote connections reach the kernel stack unfiltered.

### 5. Network Kernel Extensions

| NKE | Size | Notes |
|-----|------|-------|
| com.apple.nke.ppp | 0x2170 (8.4KB) | PPP protocol |
| com.apple.nke.l2tp | 0x1108 (4.4KB) | L2TP tunnel |
| com.apple.driver.usb.AppleUSBHostPacketFilter | 0x11e1 (4.5KB) | USB network packet filtering |
| com.apple.driver.usb.networking | 0x848 (2.1KB) | USB networking |
| com.apple.iokit.IONetworkingFamily | 0x1915 (6.4KB) | IOKit networking base |
| com.apple.iokit.IOSkywalkFamily | 0x32a0 (12.9KB) | Skywalk fast networking |

## Remote Attack Surface

### Network Listeners

| Daemon | Protocol | Port | User | Notes |
|--------|----------|------|------|-------|
| rapportd | TCP | 49304 | dmaynor | Rapport (nearby device communication), IPv4+IPv6 |
| identityservicesd | UDP | random | dmaynor | Apple identity services, 7 sockets |
| homed | UDP | 51762/62178 | dmaynor | HomeKit |
| replicatord | UDP | 55819 | dmaynor | iCloud sync |
| sharingd | UDP | random | dmaynor | AirDrop/sharing |

### Bonjour/mDNS Services Advertised

| Service | Transport | Notes |
|---------|-----------|-------|
| _ssh._tcp | TCP | SSH server (if enabled) |
| _sftp-ssh._tcp | TCP | SFTP |
| _airplay._tcp | TCP | AirPlay receiver |
| _raop._tcp | TCP | Remote Audio Output Protocol |
| _asquic._udp | **UDP/QUIC** | Apple Services QUIC — **NEW protocol** |
| _companion-link._tcp | TCP | Continuity/Handoff (3 interfaces) |
| _sleep-proxy._udp | UDP | Bonjour Sleep Proxy |
| _meshcop._udp | UDP | Thread mesh protocol |
| _trel._udp | UDP | Thread Radio Encapsulation Link |

**_asquic._udp** — Apple Services over QUIC is a new discovery. QUIC protocol parsing in the kernel or framework layer is relatively new attack surface.

### Network-Facing Daemons (15)

| Daemon | Role | Privilege | Network Exposure |
|--------|------|-----------|------------------|
| **mDNSResponder** | DNS/Bonjour | root | Multicast DNS, link-local, remote |
| **mDNSResponderHelper** | mDNS helper | root | |
| **airportd** | WiFi management | root | 802.11 management frames |
| **bluetoothd** | Bluetooth stack | root | BT L2CAP/RFCOMM/LE |
| **configd** | Network config | root | DHCP, network changes |
| **symptomsd** | Network diagnostics | root | Network health |
| **rapportd** | Nearby devices | user | TCP listener + BT/WiFi |
| **sharingd** | AirDrop | user | WiFi Direct + BT |
| **identityservicesd** | Apple ID/IDS | user | UDP, push notifications |
| **homed** | HomeKit | user | UDP multicast |
| **wifip2pd** | WiFi P2P/AWDL | root | WiFi Aware/AWDL |
| **wifianalyticsd** | WiFi analytics | root | Passive |
| **netbiosd** | NetBIOS | _netbios | SMB discovery |
| **replicatord** | iCloud sync | user | UDP |
| **WiFiAgent** | WiFi UI | user | |

## P1: Skywalk Ring Buffer Attack Surface

The Skywalk channel_sync syscall (0x200) is the primary data transfer path. It operates on shared ring buffers between kernel and userspace:

1. Kernel maps ring buffer pages into userspace
2. Userspace writes packet descriptors into TX ring
3. `channel_sync` tells kernel to process TX ring and check RX ring
4. Kernel reads userspace-written descriptors

**This is a classic shared-memory race condition surface.** The kernel must validate all descriptor fields after channel_sync because userspace can modify them concurrently. Historical kernel vulnerabilities in similar designs (Linux io_uring, FreeBSD netmap) demonstrate the risk.

**Active Skywalk flow switches:** en0 (WiFi), ap1 (SoftAP), awdl0 (AWDL) — each with:
- IP reassembly (frag_limit: 3264, frag_ttl: 60s)
- TCP receive aggregation (rx_agg_tcp: 16384)
- GSO at 16384 MTU

## P1: NECP Policy Complexity

589 active socket policies means every new connection evaluates against hundreds of rules. The NECP subsystem:
- Uses shared memory arenas (7 active) between kernel and policy daemons
- Nexus flow binding decisions can route traffic through different kernel paths
- A policy bypass could redirect traffic away from content filters or into a different nexus

## P2: vsock (Virtual Machine Networking)

`net.vsock` is present with default buffer sizes (512KB send/recv) but 0 active connections. This is the virtio vsock interface for VM guest ↔ host communication. On macOS with Virtualization.framework, vsock provides a direct kernel communication channel between host and guest VMs. If a VM is running, this becomes a cross-VM attack surface.

## P2: net.tracker Namespace

New `net.tracker` sysctl namespace with:
- `net.tracker.log: 3`
- `net.tracker.idle_timeout: 10`
- `net.tracker.extended_idle_timeout: 120`

This appears to be Apple's network tracker detection/prevention feature (App Tracking Transparency network layer). New code with privacy implications.

## P2: WiFi Frame Processing

All 802.11 frames from the MediaTek MT7932 arrive via PCIe → DART → DriverKit DEXT (AppleSunriseWLAN). The DEXT processes:
- Management frames (probe/beacon/auth/assoc)
- Data frames (via Skywalk channel to kernel)
- Control frames
- WiFi Aware (NAN) discovery and data
- AWDL frames (AirDrop/proximity)
- 6 GHz frames (new band, less tested)

The DEXT runs in userspace but with `allow-any-userclient-access=true` and shared DART with Bluetooth.

## Security Configuration

| Control | Status | Impact |
|---------|--------|--------|
| Application Firewall | **DISABLED** | No connection filtering |
| PF (Packet Filter) | No rules loaded | No packet filtering |
| Content Filter | 0 filters attached | No deep inspection |
| NECP | 589 policies | Policy-based only |
| NKE filters | PPP + L2TP only | Legacy protocols |
| SIP | Enabled | Prevents kernel network mods |

**The system has NO active network filtering.** All remote traffic reaches the kernel and userspace daemons unfiltered.

## Artifacts

- Source: `ifconfig`, `lsof`, `netstat`, `sysctl`, `dns-sd`, `kextstat`, `otool` disassembly
- Skywalk syscall numbers extracted from libsystem_kernel.dylib
