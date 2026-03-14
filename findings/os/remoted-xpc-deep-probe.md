# remoted XPC Deep Probe — Unprivileged Information Disclosure & Identity Manipulation

**Date:** 2026-03-14
**Target:** com.apple.remoted (PID 338, root, unsandboxed)
**System:** macOS 26 Tahoe (25D2140), Apple A18 Pro (t8140)
**Caller:** UID 501, no entitlements, no sandbox

## Summary

The `remoted` daemon (RemoteServiceDiscovery) exposes 5 commands accessible from unprivileged processes via XPC on the `com.apple.remoted` Mach service. The XPC protocol uses the key `cmd` (not `command`) for command dispatch. Successful commands include device description (leaks serial number, UDID, hardware identifiers), device TLS identity (private key + X.509 certificate), device browsing, and **identity creation/deletion** — allowing unprivileged processes to create or destroy the device's RemoteServiceDiscovery TLS identity.

## Key Finding: XPC Command Key is "cmd"

All prior testing used `command` as the XPC dictionary key, which caused the daemon to log "Peer message missing command" and return `{"result": "ERROR"}` for every request. The correct key is **`cmd`** — discovered by systematic key enumeration.

## Finding 1: Device Description Disclosure (44 properties)

### Command: `cmd=get_local_device_description`

Returns complete device description with 44 properties from MobileGestalt:

| Property | Value | Sensitivity |
|----------|-------|-------------|
| **SerialNumber** | HYW7T4VR7Y | HIGH — uniquely identifies device |
| **UniqueDeviceID** | 00008140-001A350A220B001C | HIGH — UDID |
| **UniqueChipID** | 7376667031568412 | HIGH — ECID (hardware unique) |
| **UUID** | BC7C5709-9B92-4FDC-AFFC-2E2228EDBABD | MEDIUM — device UUID |
| **BootSessionUUID** | 6C2FF5BD-E3A0-4321-A259-97D4572F33A4 | MEDIUM — changes per boot |
| **HWModel** | J700AP | LOW — board model |
| **HardwarePlatform** | t8140 | LOW — chip |
| **ChipID** | 33088 (0x8140) | LOW |
| **BoardId** | 100 | LOW |
| **ModelNumber** | MHFG4 | MEDIUM — Apple SKU |
| **RegionCode/RegionInfo** | LL / LL/A | LOW |
| **ProductType** | Mac17,5 | LOW |
| **BuildVersion** | 25D2140 | LOW |
| **OSVersion** | 26.3.2 | LOW |
| **BridgeVersion** | 23.16.13120.0.0,0 | MEDIUM — T-chip firmware version |
| **SecurityDomain** | 1 | LOW |
| **SensitivePropertiesVisible** | true | META — indicates no filtering |
| **EffectiveProductionStatus{Ap,SEP}** | true | MEDIUM — production vs dev fuse |
| **EffectiveSecurityMode{Ap,SEP}** | true | MEDIUM — security mode fuse |
| **CertificateProductionStatus** | true | MEDIUM |
| **CertificateSecurityMode** | true | MEDIUM |
| **SigningFuse** | true | LOW |
| **Image4CryptoHashMethod** | sha2-384 | LOW |
| **RemoteXPCVersionFlags** | 72057594037927942 | LOW |
| **device_messaging_protocol_version** | 7 | LOW |

### Security Impact
- **SerialNumber + UDID + ECID** together constitute a full device fingerprint
- Apple deprecated UDID access for apps in iOS 7 / macOS Ventura, but remoted still exposes it
- ECID (UniqueChipID) is permanently burned into silicon — cannot be changed
- SensitivePropertiesVisible=true suggests the daemon doesn't filter properties based on caller privilege
- BridgeVersion reveals T-chip firmware version (useful for targeted exploits)

## Finding 2: Device TLS Identity Disclosure

### Command: `cmd=get_local_device_identity`

Returns the device's RemoteServiceDiscovery TLS identity:
- **identity_key**: 311 bytes — RSA/EC private key material
- **identity_cert**: 3686 bytes — X.509 certificate

### Security Impact
- The identity is used for CoreDevice/Xcode device connections
- Possession of the private key allows impersonation of this device to any connecting peer
- Combined with `browse` command, attacker can register for device discovery AND impersonate the device
- Cross-platform: same identity used for iOS device connections via USB/network

## Finding 3: Identity Creation/Deletion (No Entitlement Check)

### Commands: `cmd=create_local_device_identity`, `cmd=delete_local_device_identity`

Both succeed from unprivileged with `result=OK`.

### Security Impact
- **delete_local_device_identity**: Destroys the device's TLS identity, disrupting:
  - Xcode device connections (CoreDevice)
  - Remote debugging sessions
  - Wireless debugging pairing
  - Any service relying on RemoteServiceDiscovery identity
- **create_local_device_identity**: Creates a new identity, replacing the existing one
  - Identity stored in keychain (com.apple.remoted keychain group)
  - New identity has different fingerprint — breaks existing pairings
  - Repeated create/delete cycles could cause identity churn and connection failures

### Attack Scenario: DoS via Identity Churn
```
while true; do
    // Delete device identity
    send_xpc("com.apple.remoted", {"cmd": "delete_local_device_identity"})
    // Create new identity (different fingerprint)
    send_xpc("com.apple.remoted", {"cmd": "create_local_device_identity"})
    sleep(1)
done
```
Result: Any Xcode/CoreDevice connection will continuously fail as the identity changes under it.

## Finding 4: Device Browsing Registration

### Command: `cmd=browse` (with optional `type=usb|bonjour`)

Registers the calling process for device discovery events. Returns `{"cmd": "browse", "result": "OK"}`.

### Security Impact
- Low direct impact, but combined with identity theft (Finding 2), allows:
  1. Browse for connecting devices
  2. Extract local device identity
  3. Impersonate this device to connecting peers

## Endpoint Access Summary

| Endpoint | Behavior | Access |
|----------|----------|--------|
| `com.apple.remoted` | Accepts all connections, processes `cmd` key | **5 commands succeed unprivileged** |
| `com.apple.remoted.control` | Returns ERROR for all | Requires initialization |
| `com.apple.remoted.coredevice` | CONNECTION_INTERRUPTED | Requires `com.apple.private.remoted.coredevice` |
| `com.apple.remoted.compute-platform` | CONNECTION_INTERRUPTED | Requires `com.apple.private.RemoteServiceDiscovery.compute-platform` |
| `com.apple.remoted.virtualization` | TIMEOUT (silent accept) | Accepts but never responds |

## Failed Commands (ERROR)

All other commands return `{"result": "ERROR"}`. These likely require either:
- An active device connection context (device_get, device_reset, etc.)
- Specific entitlements (device-admin, etc.)
- Connected peer state (heartbeat, timesync, etc.)

## Tools Built
- `remoted_probe.m` — Initial raw XPC probe (confirmed reply behavior)
- `remoted_rsd_probe.m` — Framework API probe (found function signatures)
- `remoted_key_probe.m` — Key name enumeration (**found `cmd` key**)
- `remoted_deep_probe.m` — Parameter combination testing
- `remoted_full_probe.m` — Complete command enumeration with correct key

## Cross-Platform Impact

remoted is present on macOS and has equivalent functionality on iOS (lockdownd/remoted). The information disclosure findings may apply to:
- iOS devices connected via USB (same RemoteServiceDiscovery protocol)
- macOS VMs (virtualization endpoint accepts connections silently)
- Compute platform nodes (separate entitlement gating)

## Daemon Context

remoted runs as root without a sandbox, with these capabilities:
- Keychain access (keystore, filevault, SIK)
- Hardware attestation (SecKeyCreateAttestation)
- VSOCK (VM communication)
- Internal coprocessor network
- Device admin operations
- Mobile activation (DCRT issuance)

If compromised, remoted provides access to keychain, SEP attestation, and coprocessor communication channels.
