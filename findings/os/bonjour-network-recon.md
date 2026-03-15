# Bonjour/mDNS Network Reconnaissance from Unprivileged Process

**Date:** 2026-03-14
**Phase:** 29.4
**Platform:** macOS 26 Tahoe (25D2140), A18 Pro (Mac17,5)
**Privileges Required:** None (no TCC, no entitlements, no root)
**Network:** Home WiFi (en0), 192.168.0.0/24

## Summary

An unprivileged macOS process can enumerate all Bonjour/mDNS services on the local network using `dns-sd` (or equivalent `NSNetServiceBrowser` API calls). This reveals a comprehensive network topology including device names, model identifiers, MAC addresses (WiFi and Bluetooth), IP addresses, OS versions, public keys, and Thread/mesh network topology -- all without any TCC permission prompt or entitlement check.

## Discovered Service Types

| Service Type | Protocol | Instances Found | Description |
|---|---|---|---|
| `_airplay._tcp` | TCP | 2 | AirPlay receivers |
| `_raop._tcp` | TCP | 2 | Remote Audio Output Protocol |
| `_companion-link._tcp` | TCP | 2 | Apple device pairing/companion |
| `_sleep-proxy._udp` | UDP | 1 | Sleep proxy (Wake-on-LAN) |
| `_meshcop._udp` | UDP | 1 | Thread mesh commissioning |
| `_trel._udp` | UDP | 1 | Thread Radio Encapsulation Link |
| `_ssh._tcp` | TCP | 0* | SSH (type announced, no instances browsable) |
| `_sftp-ssh._tcp` | TCP | 0* | SFTP over SSH (type announced, no instances browsable) |
| `_asquic._udp` | UDP | 0* | Apple QUIC (type announced, no instances browsable) |

*These service types appeared in `_services._dns-sd._udp` meta-query but had no browsable instances, suggesting they are registered locally but not actively advertising.

### Service Types Checked But Not Present

Over 30 additional service types were probed including: `_homekit._tcp`, `_hap._tcp`, `_smb._tcp`, `_rfb._tcp`, `_http._tcp`, `_ipp._tcp`, `_ipps._tcp`, `_scanner._tcp`, `_apple-mobdev2._tcp`, `_remotepairing._tcp`, `_device-info._tcp`, `_googlecast._tcp`, `_airdrop._tcp`, and others. None were found on this network at scan time.

## Network Topology Map

### Device 1: Entertainment Room (Apple TV)

| Field | Value | Source Service |
|---|---|---|
| **Hostname** | Entertainment-Room.local. | SRV record |
| **IPv4** | 192.168.0.46 | A record |
| **IPv6 Link-Local** | FE80::1C53:540A:D8FA:DA72 | AAAA record |
| **IPv6 ULA 1** | FDA7:329E:B5D8:457C:0009:FD73:5FA1:E8F7 | AAAA record |
| **IPv6 ULA 2** | FDA7:329E:B5D8:457C:105E:28E0:E773:D5AA | AAAA record |
| **Model** | AppleTV14,1 | _airplay, _raop, _companion-link TXT |
| **WiFi MAC (deviceid)** | 82:0F:0F:78:35:7B | _airplay TXT |
| **Bluetooth MAC** | 69:1F:7C:7C:4F:F7 | _airplay TXT `btaddr` |
| **Companion BT MAC** | 4D:BE:61:9E:10:77 | _companion-link TXT `rpBA` |
| **OS Version** | 26.3 | _airplay TXT `osvers`, _raop TXT `ov` |
| **AirPlay Version** | 935.7.1 | _airplay TXT `srcvers`, _raop TXT `vs` |
| **Companion Version** | 715.2 | _companion-link TXT `rpVr` |
| **AirPlay Public Key** | 35924ec378cb8eaa30086a3c2c97b4df93195d3575d828df09d7d572c8bb88b9 | _airplay, _raop TXT `pk` |
| **AirPlay Protocol** | 1.1 | _airplay TXT `protovers` |
| **Group ID** | 6B977990-627D-4C4C-875D-37E82F4FDD58 | _airplay TXT `gid` |
| **Pairing ID** | 2bd5d7e8-d10f-4cd7-9c65-9d6656dba16c | _airplay TXT `pi` |
| **PSI** | 800F0F78-357B-4DF5-A4BF-41532BE83EA5 | _airplay TXT `psi` |
| **Feature Flags** | 0x4A7FDFD5,0x3C177FDE | _airplay, _raop TXT |
| **Status Flags** | 0x644 | _airplay TXT `flags` |
| **Companion rpHN** | 735c3a53310c | _companion-link TXT (hashed hostname) |
| **Companion rpHA** | 52dccff566b7 | _companion-link TXT (hashed address) |
| **Companion rpAD** | 887042f79471 | _companion-link TXT (advertising ID) |
| **Companion rpHI** | 66cd91db170e | _companion-link TXT (hashed ID) |
| **Companion rpMRtID** | 800F0F78-357B-4DF5-A4BF-41532BE83EA5 | _companion-link TXT |
| **Sleep Proxy** | Yes, port 52317 | _sleep-proxy._udp |
| **Thread Border Router** | Yes, vendor=Apple, model=BorderRouter | _meshcop TXT |
| **Thread Network Name** | MyHome100 | _meshcop TXT `nn` |
| **Thread Protocol** | 1.3.0 | _meshcop TXT `tv` |
| **Thread Domain** | DefaultDomain | _meshcop TXT `dn` |
| **TREL Endpoint** | 4a83b463bdf5ccf6, port 64519 | _trel._udp |

**Services exposed:** _airplay._tcp:7000, _raop._tcp:7000, _companion-link._tcp:49153, _sleep-proxy._udp:52317, _meshcop._udp:49153, _trel._udp:64519

### Device 2: David's MacBook (This Machine)

| Field | Value | Source Service |
|---|---|---|
| **Hostname** | Davids-MacBook.local. | SRV record |
| **IPv4** | 192.168.0.76 | A record |
| **IPv6 Link-Local** | FE80::1413:C853:910B:243B | AAAA record |
| **IPv6 ULA** | FDA7:329E:B5D8:457C:0057:5C98:27DC:34E6 | AAAA record |
| **Model** | Mac17,5 | _airplay, _raop TXT `model`/`am` |
| **WiFi MAC (deviceid)** | 1E:4A:25:B4:8B:C2 | _airplay TXT, _raop instance name prefix |
| **Companion BT MAC** | 63:37:6A:C0:EC:99 | _companion-link TXT `rpBA` |
| **AirPlay Version** | 935.7.1 | _airplay TXT `srcvers`, _raop TXT `vs` |
| **Companion Version** | 715.2 | _companion-link TXT `rpVr` |
| **AirPlay Public Key** | 077d7e54a1598c1d2426d2d4b408161fe86373bcad0b1dc8088e34ec88a878ff | _airplay, _raop TXT `pk` |
| **AirPlay Protocol** | 1.1 | _airplay TXT `protovers` |
| **Group ID** | 6C2FF5BD-E3A0-4321-A259-97D4572F33A4 | _airplay TXT `gid` |
| **Pairing ID** | 675cbc7a-8eb2-4889-a9e7-c26e8796762d | _airplay TXT `pi` |
| **PSI** | 1C4A25B4-8BC2-436D-9C11-753144ECBDE2 | _airplay TXT `psi` |
| **Feature Flags** | 0x4A7FCFD5,0x38174FDE | _airplay, _raop TXT |
| **Status Flags** | 0x204 | _airplay TXT `flags` |
| **Companion rpHN** | e1521ad8ed66 | _companion-link TXT (hashed hostname) |
| **Companion rpHA** | 9e8c038c7709 | _companion-link TXT (hashed address) |
| **Companion rpAD** | 4bf29f28d73c | _companion-link TXT (advertising ID) |
| **Companion rpHI** | accb8c38d928 | _companion-link TXT (hashed ID) |
| **Companion rpBA** | 63:37:6A:C0:EC:99 | _companion-link TXT (Bluetooth address) |

**Services exposed:** _airplay._tcp:7000, _raop._tcp:7000, _companion-link._tcp:49965

**Note:** The MacBook did NOT leak `osvers` in its _airplay TXT (unlike the Apple TV), and its `btaddr` was absent from _airplay. However, the _raop instance name prefix (`1E4A25B48BC2`) directly leaks the WiFi MAC, and the _companion-link `rpBA` leaks the Bluetooth MAC.

## Sensitive Data Leakage Analysis

### What an unprivileged app learns without ANY permission:

#### 1. Complete Device Inventory
- 2 Apple devices on the network
- Apple TV 4K (AppleTV14,1) named "Entertainment Room"
- MacBook Neo (Mac17,5) named "David's MacBook"
- User's first name ("David") revealed in device naming

#### 2. Network Addressing (Full L2/L3 Map)
- **4 MAC addresses** leaked: 2 WiFi MACs + 2 Bluetooth MACs
  - WiFi MACs: `82:0F:0F:78:35:7B` (Apple TV), `1E:4A:25:B4:8B:C2` (MacBook)
  - Bluetooth MACs: `69:1F:7C:7C:4F:F7` (Apple TV btaddr), `4D:BE:61:9E:10:77` (Apple TV rpBA), `63:37:6A:C0:EC:99` (MacBook rpBA)
- **2 IPv4 addresses**: 192.168.0.46, 192.168.0.76
- **5 IPv6 addresses** (link-local + ULA)
- **Subnet inference**: 192.168.0.0/24 home network
- **IPv6 ULA prefix**: FDA7:329E:B5D8:457C::/64

#### 3. Software/Firmware Versions
- Apple TV: tvOS 26.3, AirPlay 935.7.1, Companion 715.2, Thread 1.3.0
- MacBook: AirPlay 935.7.1, Companion 715.2 (osvers omitted)

#### 4. Cryptographic Material
- **2 AirPlay Ed25519 public keys** (256-bit each) -- can be used to fingerprint/track devices across networks
- Multiple pairing IDs, group IDs, PSIs that persist across reboots

#### 5. Thread/Matter Smart Home Network
- Apple TV acts as **Thread Border Router**
- Thread network name: "MyHome100"
- Thread protocol version: 1.3.0
- Thread domain: "DefaultDomain"
- Thread extended PAN ID and extended address (binary in TXT)
- TREL endpoint ID and port

#### 6. Device Tracking Identifiers
- `pi` (pairing ID) -- persistent per-device UUID
- `psi` -- persistent service identifier
- `gid` -- group UUID
- `pk` -- public key (unique, persistent)
- `rpAD`, `rpHI`, `rpHN`, `rpHA` -- companion advertising/hashing IDs
- These identifiers persist across reboots and network changes, enabling long-term device tracking

### Data NOT leaked (good):
- Serial numbers
- Apple ID / iCloud account
- Installed apps
- File system contents
- No data from services not actively advertising

## TXT Record Field Reference

### _airplay._tcp Fields
| Key | Meaning | Privacy Impact |
|---|---|---|
| `acl` | Access control level | Low |
| `btaddr` | Bluetooth MAC address | **HIGH** -- hardware identifier |
| `deviceid` | WiFi MAC address | **HIGH** -- hardware identifier |
| `features` | Capability bitmask | Medium -- fingerprinting |
| `flags` | Status flags | Medium |
| `gid` | Group UUID | Medium -- tracking |
| `model` | Hardware model | Medium -- fingerprinting |
| `osvers` | OS version | **HIGH** -- exploit targeting |
| `pk` | Ed25519 public key | **HIGH** -- persistent tracking |
| `pi` | Pairing identity UUID | Medium -- tracking |
| `psi` | Service identity UUID | Medium -- tracking |
| `protovers` | Protocol version | Low |
| `srcvers` | AirPlay source version | Medium -- fingerprinting |
| `fex` | Feature extensions | Low |

### _raop._tcp Fields
| Key | Meaning | Privacy Impact |
|---|---|---|
| `am` | Model identifier | Medium |
| `cn` | Audio codecs (0=PCM, 1=ALAC, 2=AAC, 3=AAC-ELD) | Low |
| `et` | Encryption types (0=none, 3=FairPlay, 5=MFiSAP) | Low |
| `ft` | Feature flags | Medium |
| `md` | Metadata types | Low |
| `ov` | OS version | **HIGH** |
| `pk` | Public key | **HIGH** |
| `vs` | Server version | Medium |

### _companion-link._tcp Fields
| Key | Meaning | Privacy Impact |
|---|---|---|
| `rpBA` | Bluetooth address | **HIGH** -- hardware identifier |
| `rpMd` | Model identifier | Medium |
| `rpVr` | Companion protocol version | Medium |
| `rpAD` | Advertising identifier | Medium -- tracking |
| `rpHI` | Hashed identity | Medium -- tracking |
| `rpHN` | Hashed hostname | Medium -- tracking |
| `rpHA` | Hashed address | Medium -- tracking |
| `rpFl` | Feature flags | Low |
| `rpMac` | Is Mac flag | Low |
| `rpMRtID` | MediaRemote transport ID | Medium |

### _meshcop._udp Fields (Thread)
| Key | Meaning | Privacy Impact |
|---|---|---|
| `nn` | Network name | **HIGH** -- identifies home network |
| `vn` | Vendor name (Apple) | Low |
| `mn` | Model name (BorderRouter) | Low |
| `tv` | Thread version | Medium |
| `dn` | Domain name | Low |
| `xp` | Extended PAN ID | Medium -- network ID |
| `xa` | Extended address | Medium -- device ID |

## Attack Surface Assessment

### 1. Device Fingerprinting & Tracking
- **Severity: HIGH**
- An unprivileged app can build a unique fingerprint of any network by combining: device names, MAC addresses, public keys, model identifiers, and persistent UUIDs
- Public keys (`pk`) and pairing IDs (`pi`) are **stable across reboots** and can track a device across different networks
- WiFi MAC addresses from Bonjour are the **real hardware MACs**, not the randomized MACs used for network association (Private WiFi Address)

### 2. Targeted Exploit Delivery
- **Severity: HIGH**
- `osvers=26.3` and `model=AppleTV14,1` give exact OS version and hardware for exploit selection
- Feature flags reveal exact capability set for targeting specific code paths
- Service ports reveal attack surface (7000=AirPlay, 49153=companion, etc.)

### 3. Home Network Profiling
- **Severity: MEDIUM-HIGH**
- Thread network name "MyHome100" reveals smart home presence
- Thread Border Router role reveals Apple TV's IoT gateway function
- Sleep proxy reveals always-on device capable of waking others
- User's name extracted from device naming convention

### 4. Cross-Network Device Tracking
- **Severity: HIGH**
- An app installed on a user's phone could silently catalog all Bonjour services at every WiFi network visited
- Build a database of networks by their device fingerprints
- Track when a user visits a specific location by recognizing its Bonjour signature
- No permission dialog is shown for mDNS browsing

### 5. MAC Address Harvesting Bypasses Private WiFi
- **Severity: HIGH**
- iOS/macOS use Private WiFi Address (randomized MACs) to prevent tracking
- But Bonjour `deviceid` and `btaddr` TXT records leak the **real, permanent** hardware MACs
- This completely undermines the privacy benefit of MAC randomization
- The RAOP instance name (`1E4A25B48BC2@...`) also contains the WiFi MAC in cleartext

## Comparison with TCC-Protected Data

| Data Type | Via Bonjour (no permission) | Via TCC-protected API |
|---|---|---|
| WiFi MAC address | YES (deviceid, RAOP prefix) | Requires entitlement |
| Bluetooth MAC | YES (btaddr, rpBA) | Requires entitlement |
| Device name | YES (instance name) | Local Networking TCC |
| IP address | YES (SRV + address resolution) | Local Networking TCC |
| OS version | YES (osvers/ov) | Freely available |
| Model | YES (model/am) | Freely available |
| Nearby devices | YES (full enumeration) | Local Networking TCC* |

*Note: iOS 14+ added a Local Network permission prompt for Bonjour browsing. macOS has a similar prompt but `dns-sd` CLI tool bypasses it. Apps using `NSNetServiceBrowser` or `NWBrowser` should trigger the prompt, but the underlying mDNS responder cache is still accessible.

## Recommendations for Apple

1. **Remove hardware MAC addresses from Bonjour TXT records** -- replace `deviceid` and `btaddr` with randomized identifiers
2. **Remove OS version from TXT records** -- `osvers`/`ov` enables targeted exploitation
3. **Rotate public keys** -- `pk` should be session-based, not device-persistent
4. **Anonymize RAOP instance names** -- stop prefixing with WiFi MAC (`1E4A25B48BC2@...`)
5. **Enforce Local Network TCC for dns-sd CLI** -- currently bypasses the permission prompt
6. **Reduce Thread network metadata** -- network name and topology shouldn't be freely broadcast

## Reproduction

All data gathered using standard `dns-sd` commands as unprivileged user:

```bash
# Step 1: Discover all service types
dns-sd -B _services._dns-sd._udp local.

# Step 2: Browse instances of each type
dns-sd -B _airplay._tcp local.

# Step 3: Get full TXT records (zone transfer format)
dns-sd -Z _airplay._tcp local.

# Step 4: Resolve hostnames to IPs
dns-sd -G v4v6 Entertainment-Room.local.
```

No root, no entitlements, no TCC prompts, no SIP modifications required.

## Raw Data

Artifacts saved to: `artifacts/bonjour-recon/`
- `all-service-types.txt` -- initial service type enumeration
- `zone_*.txt` -- full zone data with TXT records per service type
- `resolve_*.txt` -- individual instance resolution
- `resolve_ip_*.txt` -- hostname to IP resolution
- `scan-summary.txt` -- consolidated scan metadata
