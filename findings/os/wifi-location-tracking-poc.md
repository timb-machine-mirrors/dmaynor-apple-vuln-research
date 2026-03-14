# WiFi Location Tracking PoC — SCDynamicStore BSSID Leak (Phase 19.1)

## Summary

An unprivileged application can track a user's physical location via WiFi access point data without requiring Location Services or any TCC permission. The connected AP's real BSSID and SSID are leaked through the SCDynamicStore `CachedScanRecord`, bypassing CoreWLAN's privacy redaction. Combined with 82 nearby AP channel+RSSI data (also available without TCC), this enables WiFi-based geolocation with ~10-50 meter precision.

## Target

- **Machine:** MacBook Neo (Mac17,5), Apple A18 Pro (t8140)
- **OS:** macOS 26 Tahoe (25D2140)
- **Test context:** Unprivileged user (UID 501), no entitlements, no TCC grants

## Privacy Gap Demonstrated

### CoreWLAN API (Properly Redacted)
```
ssid()     = (null)          ← TCC blocks this
bssid()    = (null)          ← TCC blocks this
cachedScan = 82 networks     ← SSIDs/BSSIDs all redacted
channel    = 149
rssi       = -28
```

### SCDynamicStore API (LEAKS Data — No TCC)
```
bssid_top  = 020000000000    ← top-level key IS redacted
bssid_real = 0:5f:67:6f:1b:1d  ← LEAKED via CachedScanRecord
ssid_real  = BigRed             ← LEAKED via CachedScanRecord
channel    = 149
rssi       = -32
WPS_DEV    = "Archer AX10000" by "TP-Link"  ← LEAKED
```

### Root Cause
The CachedScanRecord is an `NSKeyedArchiver`-encoded blob stored in the AirPort state dictionary. The privacy redaction layer zeroes the top-level `BSSID` key (to `020000000000`) but does not sanitize the archived inner data, which contains the original BSSID, SSID, and full AP metadata.

## Data Leaked (38 Keys in CachedScanRecord)

### Location-Critical Data
| Field | Value | Location Impact |
|-------|-------|-----------------|
| BSSID | `0:5f:67:6f:1b:1d` | Direct AP geolocation via Google/Apple/WiGLE DB |
| SSID_STR | `BigRed` | Network name correlation |
| CHANNEL | 149 (5GHz) | RF environment fingerprint |
| RSSI | -32 dBm | Distance estimation from AP |
| Country Code | `US` | Regulatory domain |

### AP Identification Data (Router Fingerprinting)
| Field | Value | Impact |
|-------|-------|--------|
| WPS_DEV_NAME | `Archer AX10000` | Router model identification |
| WPS_MANUFACTURER | `TP-Link` | Manufacturer |
| WPS_MODEL_NUM | `123456` | Model number |
| WPS_SERIAL_NUM | `57005` | Unique serial — persistent AP identifier |
| WPS_UUID_E | `68a419f6-5e49-b2d7-b683-8dac90bb7765` | Persistent unique AP UUID |

### Network Intelligence Data
| Field | Value | Impact |
|-------|-------|--------|
| QBSS_STA_COUNT | 4 | Number of connected devices |
| QBSS_CHAN_UTIL | 72 | Channel utilization (28%) |
| BEACON_INT | 100 | Beacon interval |
| HE capabilities | Full WiFi 6 cap data | Technology fingerprint |
| COLOCATED_SCOPE_ID | UUID | Identifies co-located APs (mesh) |

## Nearby AP Fingerprint (82 Networks)

CoreWLAN `cachedScanResults` returns 82 nearby access points with:
- **Channel number** (2.4GHz: 1,2,6,10,11; 5GHz: 36-157)
- **RSSI** (-28 to -94 dBm)
- **Noise** (-12 to -98 dBm)

SSIDs and BSSIDs are properly redacted. However, the channel+RSSI pattern alone creates a **location fingerprint** — the set of visible APs and their signal strengths is relatively unique to a physical location.

## Location Tracking Attack

### Single-Point Geolocation
1. Read `State:/Network/Interface/en0/AirPort → CachedScanRecord`
2. Decode NSKeyedArchiver → extract BSSID
3. Query WiFi geolocation database (WiGLE, Google, Apple) with BSSID
4. Receive GPS coordinates (~10-50m precision)
5. **No TCC permission required at any step**

### Movement Tracking
1. Register for SCDynamicStore change notifications on AirPort state
2. On each AP transition, extract new BSSID from CachedScanRecord
3. Log transition: `AP1 (BSSID_A) → AP2 (BSSID_B)` with timestamp
4. Map BSSID sequence to GPS coordinates = movement path
5. Works across WiFi networks, building floors, city blocks

### Enhanced Fingerprinting
1. Connected AP BSSID (precise anchor) + 82 nearby AP channel+RSSI
2. WPS UUID provides persistent AP identifier even if BSSID changes
3. Station count reveals occupancy patterns
4. Channel utilization reveals activity patterns

## Comparison with TCC-Gated Paths

| Data | CoreLocation (TCC) | CoreWLAN (TCC) | SCDynamicStore (NO TCC) |
|------|-------------------|----------------|------------------------|
| GPS coordinates | Yes | No | No |
| Connected BSSID | Yes | No | **YES** |
| Connected SSID | Yes | No | **YES** |
| Nearby BSSIDs | Yes | No | No |
| Nearby channels | Yes | Yes | No |
| Nearby RSSI | Yes | Yes | No |
| AP metadata (WPS) | No | No | **YES** |
| Real-time changes | Yes | No | **YES** (notifications) |

## Update Frequency

- **SCDynamicStore polling**: Data stable between AP transitions (no jitter)
- **Change notification**: Real-time via `SCDynamicStoreSetNotificationKeys` — callback fires on AP transition
- **CachedScanRecord AGE field**: Indicates seconds since last scan (~586s observed = ~10 min)
- **CoreWLAN cachedScanResults**: Updates on background scans (~every few minutes)

## Security Assessment

**Severity: MEDIUM-HIGH**

- **Privacy bypass**: Circumvents macOS Location Services TCC model for WiFi-based geolocation
- **Stealth**: No TCC prompt, no Location Services indicator, no user notification
- **Persistence**: Can poll continuously without detection
- **Precision**: BSSID geolocation is typically 10-50m accurate (depends on database coverage)
- **Additional risk**: WPS UUID/serial leaks enable persistent AP tracking even across BSSID rotations

**Affected component**: `configd` / `SystemConfiguration.framework` — `SCDynamicStoreCopyValue` for `State:/Network/Interface/en0/AirPort` key, specifically the `CachedScanRecord` blob which is not sanitized.

**Mitigation**: Apply the same BSSID/SSID redaction to the `CachedScanRecord` NSKeyedArchiver blob as is applied to the top-level AirPort state dictionary keys.

## Tools

| Tool | Path | Purpose |
|------|------|---------|
| wifi_location_track | tools/custom/configd-probe/wifi_location_track.m | Full PoC with privacy comparison, fingerprinting, and real-time monitoring |
| wifi_scan_detail | tools/custom/configd-probe/wifi_scan_detail.m | Deep CachedScanRecord field extraction |
| configd_extract_scan | tools/custom/configd-probe/configd_extract_scan.m | Original scan record decoder |
| configd_scan_list | tools/custom/configd-probe/configd_scan_list.m | CoreWLAN cached scan viewer |

## Artifacts

- `artifacts/wifi-location-tracking/scan-data-summary.json` — Full structured data extraction

## Related Findings

- Phase 16.3: configd-wifi-info-leak.md (initial BSSID leak discovery)
- Phase 17.2: ISP camera serial leak (another hardware identifier leak without TCC)
- Phase 17.1: LAContext biometric hash leak (fingerprint tracking without TCC)
