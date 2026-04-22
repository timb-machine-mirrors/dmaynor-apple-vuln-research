# AppleNVMeEAN Unprivileged Access Test

**Date:** 2026-04-22
**Platform:** macOS 26.4.1 (Build 25E253), Apple Silicon
**Test UID:** 501 (standard user, non-root)
**Probe:** `tools/custom/nvme-ean-probe/nvme_ean_check.c`

## Background

Reverse engineering of IOMFB_bics revealed that AppleNVMeEAN IOKit selectors 2-5 provide read/write/erase access to raw NVMe partitions. The user client class is `AppleNVMeEANUC`. No visible entitlement check was observed in the RE output.

This test determines whether the service can be opened from unprivileged userspace.

## IORegistry State

```
+-o NS_04  <class AppleNVMeEAN, id 0x10000066f, registered, matched, active>
  | {
  |   "EmbeddedDeviceTypeEAN" = Yes
  | }
  |
  +-o AppleNVMeEANUC  <class AppleNVMeEANUC, id 0x100000958, !registered, !matched, active>
```

- Parent is NVMe namespace `NS_04`
- `EmbeddedDeviceTypeEAN = Yes` indicates this is the EAN (Embedded Apple NVMe) partition
- User client class `AppleNVMeEANUC` is present and active

## Test Result

```
[+] AppleNVMeEAN found
IOServiceOpen result: 0x0 (SUCCESS — OPENS FROM UNPRIVILEGED)
[!] CRITICAL: AppleNVMeEAN opens from UID 501
[!] NVMe EAN partition read/write potentially accessible
```

**IOServiceOpen returned 0x0 (KERN_SUCCESS) from UID 501 with no entitlement.**

## Impact Assessment

**Severity: CRITICAL**

If selectors 2-5 (read/write/erase) are also reachable without entitlement checks:

1. **Persistence below OS** - Write to NVMe EAN partition survives OS reinstall
2. **Pre-boot implant potential** - EAN stores firmware-adjacent data read before macOS boots
3. **No file-system mediation** - Raw block-level access bypasses APFS, SIP, SSV entirely
4. **Stealth** - Writes to EAN are invisible to Endpoint Security, XProtect, and all userspace security tools

## What This Test Did NOT Do

- Did NOT call any IOKit selectors (no IOConnectCallMethod)
- Did NOT read from or write to any NVMe partition
- Did NOT modify any system state
- Only opened and immediately closed the service connection

## Next Steps

1. **Entitlement audit** - Confirm whether `AppleNVMeEANUC::externalMethod` checks entitlements on selector dispatch (Ghidra RE of the EANUC class)
2. **Selector enumeration** - Document selector table from RE (do NOT call selectors live)
3. **Sandbox check** - Test whether App Sandbox or container restrictions block IOServiceOpen to this class
4. **SIP interaction** - Determine if SIP-enabled state changes the IOServiceOpen result
5. **Report preparation** - If selectors are confirmed accessible, this is reportable to Apple Product Security
