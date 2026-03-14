# WiFi Aware (NAN) XPC Attack Surface via wifip2pd

## Summary
WiFi Aware / Neighbor Awareness Networking (NAN) functionality on macOS 26 is managed by `wifip2pd` daemon. All 12 XPC endpoints accept connections from unprivileged processes. WiFiAwarePublisher and WiFiAwareSubscriber can be configured and started without entitlements, but the daemon properly enforces entitlement checks during XPC connection setup and rejects operations from unauthorized clients.

## Key Findings

### XPC Service Accessibility
All 12 wifip2pd XPC endpoints accept connections from UID 501:
- `com.apple.wifip2pd` (main)
- `com.apple.wifip2pd.nan_transaction`
- `com.apple.wifip2pd.nan_bonjour`
- `com.apple.wifip2pd.awdl_transaction`
- `com.apple.wifip2pd.CoreWiFi`
- `com.apple.wifip2pd.endpoint_listener`
- `com.apple.wifip2pd.UserNotification`
- `com.apple.nan`
- `com.apple.awdl`
- `com.apple.wifip2p`
- `com.apple.wifip2p.wifiAwarePairingService`
- `com.apple.wifip2p.wifiAwarePairedDevicesStore.cleanup`

### Entitlement Gate
**Required entitlements (OR):**
- `com.apple.wifip2pd` (system daemon entitlement)
- `com.apple.developer.wifi-aware` (developer entitlement)

Error message from daemon: "Process <name> is missing entitlement required for peer to peer Wi-Fi access: <key>com.apple.wifip2pd</key><true/> OR <key>com.apple.developer.wifi-aware</key><true/>"

### Operational Flow
1. `WiFiAwarePublisher/Subscriber` classes instantiate from unprivileged (no entitlement check)
2. Configuration objects (WiFiAwarePublishConfiguration, WiFiAwareSubscribeConfiguration) create successfully with arbitrary service names
3. `start()` method returns without exception
4. Internally, `WiFiP2PXPCConnection.attemptConnection` connects to wifip2pd
5. wifip2pd checks entitlements of connecting process
6. On failure: calls `handleError:` on the connection object
7. Publisher/Subscriber calls delegate method `publisher:failedToStartWithError:` with error pointer 0x1 (sentinel value, not NSError)

### Error Handling Issue
The error value passed to delegate methods is `0x1` — a raw sentinel value, not an NSError object. This means:
- Client apps cannot programmatically determine the failure reason
- Only the daemon's os_log output reveals the missing entitlement
- This is a minor API design issue (should be proper NSError with domain/code)

### API Surface (Accessible Without Entitlements)
Even without operational access, the following instantiate from unprivileged:

**WiFiAwarePublishConfiguration (44 methods):**
- Service name, SSI, authentication type, datapath config
- Internet sharing config, multicast, fast discovery
- Channel info, country code, timeout, allowed device IDs, pairing metadata

**WiFiAwareSubscribeConfiguration (36 methods):**
- Service name, discovery mode (active/passive), timeout
- Fast discovery, multicast, channel info, allowed device IDs

**WiFiAwareDeviceCapabilities (17 methods):**
- Instantiates but all fields zeroed (no data without daemon)
- Fields: supportedFeatures, operatingChannel, supportedBands, supportedCipherSuites
- Max peers/publishers/subscribers/datapaths all 0

**WiFiAwareDataSession (59 methods):**
- Full datapath lifecycle: start/stop, connection modes
- Pairing: method, caching, PIN, metadata
- Internet sharing configuration
- Statistics report generation
- RSSI updates

**WiFiAwareDataSessionStatisticsReport (80+ methods):**
- Instantiates with all-nil fields
- Histograms: TX CCA, RX RSSI, TX consecutive errors, RX firmware delay
- Counters: TX error/expired/dropped/no-ACK, infra assoc/disassoc/scan

**WiFiAwareInternetSharingConfiguration:**
- Instantiates as `<requester>` (default role)
- Interface name, provider/automatic/bridging settings

### Architecture
- **WiFiAware.framework** is a public stub (no binary)
- **WiFiPeerToPeer.framework** (private) contains the implementation
- **wifip2pd** at `/usr/libexec/wifip2pd` is the operational daemon
- No separate `wifid` — WiFi management is via `airportd`
- WiFiAware uses DriverKit/IOUserNetworkWLAN path (not legacy Apple80211)

### Classes NOT Found (Not loaded without daemon interaction)
- WiFiAwarePairedDevicesStore — not loaded
- WiFiAwareMonitorClient — not loaded
- WiFiAwareDatapathXPC — not loaded
- WiFiAwarePairingClient — not loaded
- NAN* low-level classes — none loaded

## Security Assessment

**PROPERLY GATED:** WiFiAware operations require `com.apple.developer.wifi-aware` entitlement. The daemon validates entitlements at XPC connection time, not at the client API level. This is the correct pattern — even if client-side checks were bypassed, the daemon would still reject.

**Minor issues:**
1. Error value 0x1 instead of proper NSError — crashes delegate if app tries to access error properties without checking
2. All 12 XPC endpoints accept initial connection (accept-then-validate pattern) — connection establishment itself is free
3. Service names, configurations, and class metadata are not protected — an attacker can learn the full API surface

**NOT exploitable without entitlement:**
- No publish/subscribe/discover operations
- No NAN frame transmission
- No datapath creation
- No pairing operations
- No internet sharing setup

## Tools Built
- `wifip2pd_xpc_probe.m` — XPC endpoint scanner, class/method enumeration
- `wifip2pd_deep_probe.m` — Configured publisher/subscriber with delegate callbacks

## Comparison
| Aspect | WiFi (IOUserNetworkWLAN) | WiFiAware (wifip2pd) | BT (IOUserService) |
|--------|--------------------------|----------------------|---------------------|
| Connection | Kernel gated | XPC accepted | IOKit opens |
| Auth check | At IOServiceOpen | At XPC handler | NONE |
| Error model | kIOReturnError | Sentinel 0x1 | Crash/assert |
| Risk | LOW | LOW | HIGH (kernel panic) |
