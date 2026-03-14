# AppleAuthCP MFi Crypto — Deep Probe Results

## Summary

AppleAuthCP handles MFi (Made for iPhone) component authentication using ECDSA P-256
challenge-response protocol. Two instances found on MacBook Neo: display authentication
and battery authentication. IORegistry leaks full certificate chains, ECDSA challenges,
signatures, and serial numbers from unprivileged. UserClient selectors are heavily gated.

## Instances

| Instance | Parent | DeviceID | IDSN | Component |
|----------|--------|----------|------|-----------|
| 0 | MogulAuthSMCRelayInterface | 1024 | a8eb65f82b90 | Display |
| 1 | AppleBatteryAuth | — | c3d18f0a | Battery |

Both: AuthPassed=Yes, isTrusted=Yes, FdrValidationStatus=Pass, AuthV3.0

## IORegistry Data Leak

All readable from unprivileged via IORegistryEntryCreateCFProperties:

- **AccessoryCertificate**: 1130 bytes, PKCS#7 SignedData containing X.509 cert chain
  - Issuer CN: "Display CA M3" (Component CA, Apple Inc., California)
  - Subject CN: "FP1HNK0071A00013N7-A8EB65F82B90"
  - ECDSA P-256 key, OIDs: 1.2.840.113635.100.6.83/84 (Apple attestation)
- **Challenge**: 32 bytes (SHA-256 nonce)
- **Signature**: 64 bytes (ECDSA P-256 signature over challenge)
- **IDSN**: Component serial number
- **flags**: 196620 (display), 65544 (battery)
- **FirmwareVersion**, **DeviceVersion**, **AuthMajor/MinorVersion**

## Selector Analysis

| Selector | Calling Convention | Result | Notes |
|----------|--------------------|--------|-------|
| 0 | Struct input | BadArg (0xe00002c1) | **Dispatches to handler**, rejects content |
| 1-7 | All | Error (0xe00002c2) | Pre-dispatch rejection |
| 8-23 | No args | Error (0xe00002c2) | Not dispatched |
| 24-31 | No args | ExclusiveAccess (0xe00002c6) | Locked by another client |

### Key Findings

1. **Sel 0 reaches handler**: Returns BadArg (content validation) with struct input, Error
   (wrong format) with scalar. This is the MFi authentication operation — expects specific
   protocol message format.

2. **Sels 24-31 ExclusiveAccess**: Another client (likely display auth daemon) holds
   exclusive access to these selectors. Cannot be used from unprivileged.

3. **All scalar operations fail**: The UserClient expects struct-based protocol messages,
   not scalar arguments.

## Security Assessment

- **IORegistry leak**: MEDIUM — Full certificate chain, serial numbers, and authentication
  state leaked. Certificate analysis could reveal component pairing relationships.
  Challenge/signature pair could be used for offline verification attacks on MFi protocol.
- **UserClient**: LOW — Sel 0 dispatches but all content rejected. No crypto operations
  accessible from unprivileged. No confused deputy pattern (unlike AKS sel 8/32).
- **ExclusiveAccess**: Prevents multi-client access to sels 24-31.

## MFi Auth Protocol Context

MFi Authentication v3.0 uses:
- ECDSA P-256 (not RSA like v1/v2)
- Challenge-response with 32-byte nonces
- X.509 certificate chains signed by Apple Component CA
- FDR (Factory Data Restore) validation for component pairing

The leaked certificate contains Apple-specific OIDs that encode:
- Component type ("Mac Display" via OID 1.2.840.113635.100.6.83)
- Device model ("Mac17,5" via OID 1.2.840.113635.100.6.84)

## Files

- Probe: `tools/custom/authcp-probe/authcp_deep_probe.c`
- IORegistry extractor: `tools/custom/authcp-probe/authcp_ioreg_extract.m`
- Data: `artifacts/authcp-probe/authcp-ioreg-data.txt`
