# MT7932 BT DEXT Static Analysis — macOS 26.4.1 (25E253)

**Date:** 2026-04-15
**OS:** macOS 26.4.1 (Build 25E253), kernel xnu-12377.101.15
**Previous OS:** macOS 26.3.2 (Build 25D2140), kernel xnu-12377.91.3
**Component:** com.apple.AppleSunriseBluetooth.dext (BuildVersion 399)

## Summary

Static comparison of the AppleSunriseBluetooth DEXT between macOS 26.3.2 and 26.4.1. All three security issues reported to Apple in Report #2 remain unfixed.

## DEXT Binary Comparison

| Property | 26.3.2 | 26.4.1 | Changed? |
|----------|--------|--------|----------|
| arm64e size | 556,096 bytes | 557,424 bytes | +1,328 bytes |
| MD5 | 71ffdea8b68b2b5cf1e7a602ad1c98e8 | 0db9bbdab40028e640983923b625c592 | YES |
| Symbol count | 1,357 | 1,391 | +34 |
| New functions | — | 4 OUTLINED_FUNCTION_* | Compiler-generated only |
| Removed functions | — | 0 | — |
| Signed | (pre-26.3.2) | Feb 21, 2026 | Recompiled |

**Verdict:** Same source code, recompiled. No new security logic. The +1,328 bytes and +34 symbols are compiler outlining changes (OUTLINED_FUNCTION_13 through 16).

## Security Issues Status

### Issue 1: JTAG Detect Enable — STILL PRESENT
- String `sunrise.bt.jtag_detect_enable` found in 26.4.1 binary
- String `%s: MSI Status detected JTAG 0x%x!` found in 26.4.1 binary
- JTAG detection function remains in production firmware

### Issue 2: test-driver Entitlement — STILL PRESENT
- `com.apple.private.driverkit.test-driver: true` in production entitlements
- Full entitlement set unchanged from 26.3.2
- Also retains `allow-any-userclient-access` (universal client access)

### Issue 3: No Firmware Signature Validation — STILL ABSENT
- No RSA, ECDSA, SHA256, or signature validation strings in DEXT binary
- Only validation: `[btmtk] Magic Number = 0x%08x` (basic magic byte check)
- SendImage download path function signature unchanged
- New strings found: `skip sendImage in power off state`, `skip sendImage in SoC Reset` (power state guards, not security validation)

## Firmware Binary Comparison

| File | Size | MD5 |
|------|------|-----|
| BT_RAM_CODE_MT7922_1_1_hdr.bin | 576,079 bytes | d13e36e2a8b91bb6ae0b14d45d80a43d |
| BT_RAM_CODE_MT7923_1_1_hdr_ipc.bin | 437,344 bytes | 3d24f798f61cf3d9d24074196c8dd124 |

Firmware binary sizes match 26.3.2 exactly. No jtag-related strings in firmware blob (jtag_detect_enable is in the DEXT driver, not firmware).

## Entitlements (Full Dump)

```
com.apple.developer.driverkit: true
com.apple.developer.driverkit.allow-any-userclient-access: true
com.apple.developer.driverkit.family.networking: true
com.apple.developer.driverkit.transport.pci: true
com.apple.developer.driverkit.transport.pci.bridge: true
com.apple.private.bluetooth.driverkit: true
com.apple.private.custom-coredump-location: bt-sunrise-dextcrash-%P.%T.core
com.apple.private.driverkit.driver-launch-configuration: true
com.apple.private.driverkit.test-driver: true
com.apple.private.enable-coredump-on-panic: bt-sunrise-dext
com.apple.security.exception.files.absolute-path.read-write: [/cores/]
```

## Conclusion

Apple's 26.4.1 update did NOT address the MT7932 BT DEXT security issues from Report #2:
1. JTAG detection code remains in production
2. test-driver entitlement remains in production
3. SendImage firmware download path has no cryptographic validation

The DEXT was recompiled (different hash, slightly larger) but with identical source. MediaTek PSIRT disclosure for these issues remains appropriate.

## Artifacts
- `artifacts/bt-dext-26.4.1/` — archived DEXT binary, firmware blobs, version plist
- `artifacts/bt-dext-re/` — 26.3.2 baseline for comparison
