# configd SCDynamicStore WiFi Information Leak — Phase 16.3

## Summary

SCDynamicStore accessible from unprivileged process leaks WiFi BSSID and SSID of the connected access point through `CachedScanRecord`, bypassing the CoreWLAN privacy redaction that hides this data from `cachedScanResults`. Additionally, 85 nearby WiFi networks' channel and RSSI values are readable, enabling WiFi-based location fingerprinting without Location Services permission.

## Target

- **Machine:** MacBook Neo (Mac17,5), Apple A18 Pro (t8140)
- **OS:** macOS 26 Tahoe (25D2140)
- **Test context:** Unprivileged user (UID 501), no entitlements, no TCC grants

## Key Findings

### 1. Connected AP BSSID Leak via CachedScanRecord

**CoreWLAN API** (properly redacted):
- `CWInterface.ssid` → `(null)` ✓
- `CWInterface.bssid` → `(null)` ✓

**SCDynamicStore CachedScanRecord** (LEAKS data):
- `State:/Network/Interface/en0/AirPort → CachedScanRecord` → NSKeyedArchiver bplist
- Decoded contents include: **BSSID = 0:5f:67:6f:1b:1d** and **SSID_STR = "BigRed"**
- Also leaks: router model ("Archer AX10000"), manufacturer ("TP-Link"), WPS details, RSN/HT/VHT/HE capabilities

**Privacy bypass:** The CachedScanRecord embeds the real BSSID inside archived data, bypassing the zeroing applied to the top-level `BSSID` key (which shows `020000000000`).

### 2. WiFi Scan Fingerprint (85 Networks)

Via `CWWiFiClient.interface.cachedScanResults`:
- **85 nearby networks** with channel, RSSI, and noise values
- SSIDs and BSSIDs are properly redacted (all null)
- Channel + RSSI pattern is a **stable location fingerprint**
- Combined with any WiFi geolocation database = **location tracking without TCC**

### 3. Network Configuration Leak (75 Keys)

| Data | Value | Impact |
|------|-------|--------|
| Local IP | 192.168.0.93 | Network reconnaissance |
| Router IP | 192.168.0.1 | Network topology |
| Router MAC | 00:5f:67:6f:1b:1f | Device fingerprint |
| IPv6 address | fda7:329e:b5d8:457c:10fa:3535:331d:7ac0 | Network reconnaissance |
| IPv6 link-local (AWDL) | fe80::68fc:28ff:fea7:df52 | Device fingerprint |
| Network signature | SHA1: f35a5e0908bb2be7f0338f15437145160d236784 | Persistent network ID |
| Subnet | 255.255.255.0 | Network size |
| WiFi channel | 149 (5GHz) | Geolocation aid |
| Router model | Archer AX10000 by TP-Link | Physical security |
| Connected BSSID | 0:5f:67:6f:1b:1d (via CachedScanRecord) | Location tracking |
| Connected SSID | "BigRed" (via CachedScanRecord) | Location tracking |
| Proxy config | FTP passive, *.local + 169.254/16 exceptions | Network policy |

### 4. Write Access — All Denied

| Operation | Result |
|-----------|--------|
| Set test key (`State:/Network/TestInjection`) | FAILED |
| Modify DNS (`State:/Network/Global/DNS`) | DENIED |
| Modify proxy (`State:/Network/Global/Proxies`) | DENIED |

SCDynamicStore write requires root or the specific SCHelper entitlement. No DNS/proxy hijack possible from unprivileged.

## Security Assessment

### BSSID Leak Severity: MEDIUM
- **What:** Connected AP's real BSSID and SSID leaked through CachedScanRecord
- **Impact:** Location tracking via WiFi geolocation APIs (Google, Apple, etc.)
- **Bypass:** CachedScanRecord uses NSKeyedArchiver which embeds the raw BSSID; the privacy redaction only applies to the top-level AirPort state dictionary, not the archived inner data
- **Mitigation gap:** CoreWLAN correctly redacts BSSID from `cachedScanResults` API, but SCDynamicStore exposes the same data through a different path

### WiFi Fingerprint Severity: LOW-MEDIUM
- **What:** 85 nearby APs' channel + RSSI pairs = location fingerprint
- **Impact:** With RSSI and channel for 85 APs, WiFi fingerprint databases can estimate location
- **Limitation:** Without BSSIDs, the fingerprint is less precise than traditional WiFi geolocation

### Network Topology Leak Severity: LOW
- **What:** IPs, MACs, interfaces, subnet, router model
- **Impact:** Local network reconnaissance, no remote attack value

## Tools

- `tools/custom/configd-probe/configd_deep.m` — Full SCDynamicStore key enumeration and write testing
- `tools/custom/configd-probe/configd_extract_scan.m` — CachedScanRecord NSKeyedArchiver decoder
- `tools/custom/configd-probe/configd_scan_list.m` — CoreWLAN cached scan results extraction

## Comparison

| Data Point | CoreWLAN API | SCDynamicStore AirPort State | SCDynamicStore CachedScanRecord |
|-----------|-------------|---------------------------|-------------------------------|
| Connected SSID | (null) ✓ | "" (empty) ✓ | "BigRed" ✗ LEAKED |
| Connected BSSID | (null) ✓ | 020000000000 ✓ | 0:5f:67:6f:1b:1d ✗ LEAKED |
| Nearby SSIDs | "(hidden)" ✓ | N/A | Only connected AP |
| Nearby BSSIDs | (null) ✓ | N/A | Only connected AP |
| Nearby channels | Visible | N/A | N/A |
| Nearby RSSI | Visible | N/A | N/A |
