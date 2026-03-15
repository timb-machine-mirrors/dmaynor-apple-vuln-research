# Combined Device Fingerprint — No Permissions Required

## Date: 2026-03-15
## Phase: 36.3
## Severity: HIGH (privacy bypass — globally unique device tracking)
## Sources: Phases 16.3, 19.1, 20.3, 21.1, 26.2, 29.3, 30.1, 34.1, 35.1-35.4

---

## Summary

A single unprivileged process (UID 501) can collect 22+ data points across 6 independent sources to generate a **globally unique device fingerprint** with ~1168 bits of entropy. No TCC prompts, no entitlements, no elevated privileges required. The fingerprint survives app reinstalls, browser resets, and MAC randomization.

## Data Points Collected

### Stable Identifiers (persist across reboots, unique per device)

| Source | Data | Example | Entropy |
|--------|------|---------|---------|
| IOKit | Serial Number | HYW7T4VR7Y | ~40 bits |
| IOKit | Hardware UUID | C3F96F7D-068E-5278-8FC2-017FEEF14979 | 128 bits |
| IOKit | Model | Mac17,5 | ~8 bits |
| IOKit | Board ID | (extracted) | ~16 bits |
| IORegistry | Provisioning UDID | 00008140-001A350A220B001C | ~64 bits |
| sysctl | hw.model | Mac17,5 | ~8 bits |
| sysctl | memsize | 8589934592 (8GB) | ~4 bits |
| sysctl | ncpu | 6 | ~3 bits |
| SCDynamicStore | Computer name | David's MacBook | ~30 bits |

### Behavioral Identifiers (reveal user activity/location patterns)

| Source | Data | Example | Entropy |
|--------|------|---------|---------|
| Keychain | WiFi SSID history | 12 networks (BigRed, gulacreek32, BigLiz, etc.) | ~240 bits |
| Keychain | BT device entries | 23 entries with MAC addresses | ~460 bits |
| Keychain | Generic passwords | 72 items (count is fingerprint) | ~7 bits |
| Spotlight | Installed apps | 320 apps | ~20 bits |
| SCDynamicStore | Local IP | 192.168.0.93 | ~16 bits |
| SCDynamicStore | DNS servers | 192.168.0.1 | ~8 bits |

### Volatile Identifiers (change between runs, useful for session tracking)

| Source | Data | Example | Notes |
|--------|------|---------|-------|
| sysctl | Process count | 589 | Fluctuates ±10 |
| sysctl | Root daemon count | 138 | Stable within session |
| sysctl | usrstack64 | 0x16d964000 | ASLR, changes per process |
| sysctl | os_build | 25D2140 | Changes on update |

## Fingerprint Stability

- **Stable hash** (excluding volatile fields): deterministic across runs, survives reboots
- **Full hash** (including volatile fields): changes between runs due to process_count and usrstack64
- **Recommendation**: Use only stable identifiers for persistent tracking

The serial number or hardware UUID alone is sufficient for unique device identification. The WiFi SSID history adds location/travel tracking. The BT device list reveals social/device proximity patterns.

## Entropy Analysis

| Category | Bits | Uniqueness |
|----------|------|------------|
| Hardware IDs alone | ~260 | Globally unique |
| + WiFi history | ~500 | + Location history |
| + BT devices | ~960 | + Social graph |
| + All sources | ~1168 | Comprehensive profile |

Even a subset (serial + UUID) provides globally unique identification. The WiFi SSID list of 12 networks is a powerful location fingerprint — the combination of "BigRed", "gulacreek32", "BigLiz" likely identifies a single household.

## Privacy Implications

1. **Device tracking across apps**: Any unprivileged app can compute the same fingerprint, enabling cross-app tracking without IDFA
2. **Location history**: WiFi SSID list reveals travel patterns (home, work, hotels, airports)
3. **Social graph**: BT device MACs reveal nearby/paired devices (AirPods, Apple Watch, etc.)
4. **Software profiling**: 320 installed apps reveal interests, profession, demographics
5. **MAC randomization bypass**: Hardware UUID, serial, UDID bypass all network-level privacy measures
6. **Survives privacy resets**: Not affected by "Reset Advertising Identifier", browser cookie clears, or network resets

## Comparison with iOS

On iOS, most of these data points are TCC-gated or sandboxed:
- Serial number: not accessible to apps
- Hardware UUID: not exposed
- Keychain: sandboxed per-app
- Spotlight: sandboxed
- Process list: not available

macOS provides significantly weaker app-level privacy isolation than iOS, even in macOS 26.

## Cross-Platform Applicability

- **macOS**: YES, all versions. All APIs used are standard macOS frameworks.
- **iOS**: NO, most sources are sandboxed or TCC-gated.

## Artifacts

- Fingerprint tool: `tools/custom/fingerprint-probe/device_fingerprint.m`
- Full output: `artifacts/fingerprint-probe/device-fingerprint.txt`
- Raw JSON: `artifacts/fingerprint-probe/fingerprint-data.json`
