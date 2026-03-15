# UARP Firmware Update Services — Security Audit Results
**Date:** 2026-03-14
**Target:** MacBook Neo (A18 Pro, macOS 26 Tahoe 25D2140)
**Researcher:** Automated research agent

---

## Executive Summary

The UARP (Universal Accessory Restore Protocol) subsystem manages firmware updates for USB-C PD controllers, Thunderbolt accessories, HID devices, displays, and audio accessories. All 15 sandbox profiles use **report-only mode** (`(allow (with report) default)`), meaning sandbox violations are logged but **never enforced**. Combined with the ability to exec `/usr/sbin/bless` and `/sbin/mount` **without sandbox** (`(allow process-exec* (with no-sandbox))`), and direct IOKit access to hardware controllers, this represents a significant attack surface.

---

## 1. Service Enumeration

### Running Services (System Domain)
| Service | Status | User | Binary |
|---------|--------|------|--------|
| com.apple.uarphidd | Active | _accessoryupdater | /usr/libexec/uarphidd |
| com.apple.uarpd | On-demand (pe) | _accessoryupdater | /usr/libexec/uarpd |
| com.apple.uarpassetmanagerd | On-demand (pe) | _accessoryupdater | /usr/libexec/uarpassetmanagerd |
| com.apple.accessoryupdaterd | On-demand (pe) | _accessoryupdater | MobileAccessoryUpdater.framework/Support/accessoryupdaterd |
| com.apple.DumpPanic.Accessory | Active | - | - |

### Running Services (GUI Domain)
| Service | Status |
|---------|--------|
| com.apple.uarppersonalizationd | Active |
| com.apple.accessorysensormgrd | Active |
| com.apple.MobileAccessoryUpdater.fudHelperAgent | On-demand (pe) |

### Mach Services Registered (18 endpoints)
```
com.apple.accessoryupdater.uarp
com.apple.accessoryupdater.observer
com.apple.accessoryupdater.uarp.standaloneCommandListener
com.apple.accessoryupdater.launchauhelper
com.apple.uarpassetmanager.uarp
com.apple.uarpassetmanager.settings
com.apple.uarppersonalization
com.apple.uarp.endpoint.control
com.apple.uarp.endpoint.transport
com.apple.uarp.asset.personalization.complete
com.apple.MobileAccessoryUpdater
com.apple.MobileAccessoryUpdater.defaultClient
com.apple.accessories.hid
com.apple.accessories.transport-server
com.apple.accessories.externalaccessory-server
com.apple.accessories.connection-info-server
com.apple.uarppersonalization.btleserver
com.apple.TrustedAccessory.XPC
```

---

## 2. XPC Endpoint Accessibility (from uid=501 unprivileged)

| Endpoint | Result | Notes |
|----------|--------|-------|
| com.apple.accessoryupdater.uarp | **INTERRUPTED** | Service launched then rejected |
| com.apple.accessoryupdater.observer | **TIMEOUT** | Accepted connection, no reply to ping |
| com.apple.accessoryupdater.uarp.standaloneCommandListener | **INTERRUPTED** | Rejected |
| com.apple.accessoryupdater.launchauhelper | **INTERRUPTED** | Rejected |
| com.apple.uarpassetmanager.uarp | **INTERRUPTED** | Rejected |
| com.apple.uarpassetmanager.settings | **INTERRUPTED** | Rejected |
| com.apple.uarppersonalization | **INTERRUPTED** | Rejected |
| com.apple.uarp.endpoint.control | **INTERRUPTED** | Rejected |
| com.apple.uarp.endpoint.transport | **INTERRUPTED** | Rejected |
| com.apple.uarp.asset.personalization.complete | **INTERRUPTED** | Rejected |
| com.apple.MobileAccessoryUpdater | **INTERRUPTED** | Rejected |
| com.apple.MobileAccessoryUpdater.defaultClient | **INTERRUPTED** | Rejected |
| com.apple.accessories.hid | **TIMEOUT** | Accepted connection, no reply |
| com.apple.accessories.transport-server | **INTERRUPTED** | Rejected |
| com.apple.accessories.externalaccessory-server | **INTERRUPTED** | Rejected |
| com.apple.accessories.connection-info-server | **INTERRUPTED** | Rejected |
| com.apple.uarppersonalization.btleserver | **TIMEOUT** | Accepted connection, no reply |
| com.apple.TrustedAccessory.XPC | **TIMEOUT** | Accepted connection, no reply |

**Key Finding:** 4 endpoints accept unprivileged connections without immediately rejecting:
- `com.apple.accessoryupdater.observer` -- TIMEOUT (accepted)
- `com.apple.accessories.hid` -- TIMEOUT (accepted)
- `com.apple.uarppersonalization.btleserver` -- TIMEOUT (accepted)
- `com.apple.TrustedAccessory.XPC` -- TIMEOUT (accepted)

These warrant deeper protocol-specific probing with correct XPC message keys.

Entitlement check string found: `"Connection from PID %d does not have the correct entitlement"` -- most services check `com.apple.private.accessoryupdater.client` or similar.

---

## 3. Sandbox Analysis — ALL REPORT-ONLY

### 15 Profiles, ALL `(allow (with report) default)`
Every UARP sandbox profile contains:
```scheme
;;; Training wheels ON...
(allow (with report) default)
;;; Training wheels OFF...
;;; (deny default)
```

This means:
- **Every sandbox rule violation is LOGGED but ALLOWED**
- The services effectively run **unsandboxed**
- The commented-out `(deny default)` shows Apple intends to enforce eventually but hasn't

### Critical Sandbox Permissions in accessoryupdaterd

1. **Unsandboxed exec of bless and mount:**
   ```scheme
   (allow process-fork)
   (allow process-exec* (with no-sandbox)
       (literal "/usr/sbin/bless"))
   (allow process-exec* (with no-sandbox)
       (literal "/sbin/mount")
       (literal "/sbin/mount_msdos"))
   ```
   If an attacker can influence arguments to bless/mount, they execute **outside any sandbox**.

2. **NVRAM write access:**
   ```scheme
   (allow nvram-set (nvram-variable "tbt-options"))
   (allow nvram-delete (nvram-variable "ThorUpdateResult"))
   ```
   Can modify Thunderbolt boot options via NVRAM.

3. **Network access (HTTP/443):**
   ```scheme
   (allow network-outbound (remote ip "*:80"))
   (allow network-outbound (remote ip "*:443"))
   ```

4. **IOKit UserClient access:**
   - `AppleFirmwareUpdateUserClient`
   - `IOHIDLibUserClient`
   - `AppleHPMUserClient` (USB-C PD controller)

5. **Wide file access:**
   - `/private/var/db/fud/`
   - `/private/var/db/accessoryupdater/`
   - `/private/var/db/mds/`
   - `/private/var/root/Library/Caches/`
   - `/private/var/root/Library/HTTPStorages/`
   - `/private/preboot/` (read)
   - `/private/var/hardware/FactoryData/` (read)

---

## 4. Staging Directory Analysis

### Staging Paths Identified
| Path | Owner | Permissions | Accessible? |
|------|-------|-------------|-------------|
| /var/db/accessoryupdater/ | _accessoryupdater | drwxr-x--x | Traverse only |
| /var/db/accessoryupdater/uarpd/ | _accessoryupdater | drwxr-xr-x | **Listable** |
| /var/db/accessoryupdater/uarpd/assets/ | _accessoryupdater | drwxr-xr-x | **Listable** (empty) |
| /var/db/accessoryupdater/uarpd/cachedassets/ | _accessoryupdater | drwxr-xr-x | **Listable** (empty) |
| /var/db/accessoryupdater/uarpd/device/assets/ | _accessoryupdater | drwxr-xr-x | **Listable** (subdirs: analytics, crash, heysiri, logs, mappedanalytics, voiceassist) |
| /var/db/accessoryupdater/uarpd/tmapdatabase/ | _accessoryupdater | drwxr-xr-x | Contains tmapDatabase.plist (0 bytes) |
| /var/db/accessoryupdater/uarpd/pcapfiles/ | _accessoryupdater | drwxr-xr-x | **Listable** (empty) |
| /var/db/accessoryupdater/uarpd/sysdiagnose/ | _accessoryupdater | drwxr-xr-x | **Listable** (empty) |

**Key Finding:** All subdirectories under `/var/db/accessoryupdater/uarpd/` are world-readable. While we cannot write (owner is `_accessoryupdater`), we can monitor firmware staging activity and file names, which leaks information about connected accessories and update state.

The `pcapfiles` directory suggests UARP protocol captures may be stored there during debugging.

### Symlink/Write Tests
- Cannot create symlinks in staging dirs (Permission denied -- good)
- Cannot write to staging dirs (Permission denied -- good)
- The `_accessoryupdater` user owns everything -- compromise of any UARP service gives full staging dir control

---

## 5. SuperBinary / UARP Asset Analysis

### SuperBinary Format Structure
From uarpd binary analysis:
```c
struct UARPSuperBinaryHeader {
    uint32_t superBinaryFormatVersion;  // Currently 3
    uint32_t superBinaryHeaderLength;   // 0x2c (44 bytes)
    uint32_t superBinaryLength;
    UARPVersion superBinaryVersion;     // major.minor.release.build
    uint32_t superBinaryMetadataOffset;
    uint32_t superBinaryMetadataLength;
    uint32_t payloadHeadersOffset;
    uint32_t payloadHeadersLength;
};
```

### Observed UARP file
- `/usr/standalone/firmware/PFX/PFX_J180dAP.uarp` (1.47 MB) -- PCIe accessory firmware
  - Magic: format version 3, header length 0x2c
  - Contains PCIE 4cc payload tag

### Validation Methods Found
- `_modelCertificate`, `_modelSignature` -- per-model certificate validation
- `_payloadCertificate`, `_payloadSignature` -- per-payload signature
- `_hashAlgorithm`, `_hashValue` -- hash verification on cached assets
- `endpointControllerCacheAssetFinish:assetUUID:hashData:reply:` -- hash check on cache completion
- TSS/Tatsu personalization: `_tssServerURL`, `_tatsuRequest`, `_tatsuResponse` -- Apple signing server
- `personalizeFirmwareSuperBinary` goes through TSS for personalized firmware

### Potential Validation Gaps
1. **Hash verification string:** `"Could not verify hash for controller cached asset <%@> to %@"` -- this is logged but given report-only sandbox, errors may not block the operation
2. **SuperBinary header length check:** `"SuperBinary Header length is too long"` and `"SuperBinary Header length is unexpected"` -- integer overflow potential in length fields
3. **Payload expansion methods** (`expandPayloadWithHeaderAsURL:`, `expandPayloadWithHeaderAsData:`) operate on URLs -- path handling in these could be interesting
4. **`setupTemporaryFolder`** and **`setupTemporaryFolderForExpand`** -- temp directory creation race conditions

### Asset URL Override
- `_assetURLOverride` field exists in uarpassetmanagerd
- `getAssetURLForPersonality:reply:` -- returns asset URL
- `getSandboxExtensionTokenForAssetURL:reply:` -- generates sandbox extension tokens
- `MobileAssetTokenOverride` string suggests override capability exists
- The uarpassetmanagerd has `com.apple.private.assets.change-daemon-config` entitlement

---

## 6. USB-C PD Controller Update Path

### Hardware: SN201202x PD Controllers
- **4 AppleHPMARMSPMI instances** (USB-C PD controllers)
- Connected via SPMI bus
- IONameMatch: `usbc,sn201202x,spmi`
- IOUserClientClass: `AppleHPMUserClient`
- HPM RTPC (Real-Time Power Control) enabled

### Firmware Update Protocol
From UARPUpdaterServiceUSBPD binary:
- **AccMode7 protocol** for modern firmware updates:
  - `accMode7FirmwareUpdateInitialize` -- init update
  - `accMode7AddressSpaceWrite:buffer:bufferLength:` -- raw address space write
  - `accMode7FirmwareApply` -- apply staged firmware
  - `accMode7FirmwareVerifyStagedAsset` -- verify after staging
- **LegacyPA protocol** for older power adapters:
  - `legacyPAFirmwareUpdateWriteData:offset:error:` -- direct write with offset
  - `legacyPAFirmwareUpdateInitialize` / `legacyPAFirmwareUpdateCleanup`
- **CFU (Component Firmware Update) protocol:**
  - `writeCFUa:` and `writeCFUs:` methods

### Entitlements Required
- `com.apple.USBCEntitlement` -- required for USB-C access
- `com.apple.iokit.IOPort.user-access` -- IOPort access
- `com.apple.security.iokit-user-client-class: AppleHPMUserClient` -- direct HPM access

### Embedded USB-C Firmware
- `/System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/XPCServices/USBCAccessoryUpdaterService.xpc/Contents/Resources/usbcfw-0x1657-3.56.bin`
- `/System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/XPCServices/USBCAccessoryUpdaterService.xpc/Contents/Resources/usbcfw-0x1460-2.35.bin`

### Thunderbolt Firmware
- 13 firmware binaries for Mac-27AD2F918AE68F61 board ID
- ThorUtil.efi (242 KB) -- Thunderbolt EFI utility
- ThunderboltAccessoryUpdaterService has `com.apple.USBCEntitlement`

---

## 7. Attack Surface Assessment

### HIGH — Report-Only Sandboxes (All 15 Services)
All UARP services run with sandbox violations allowed. Any code execution in these services is effectively unsandboxed. This is the most significant finding.

### HIGH — Unsandboxed Exec from accessoryupdaterd
accessoryupdaterd can fork and exec `/usr/sbin/bless` and `/sbin/mount`/`/sbin/mount_msdos` with `(with no-sandbox)`. If bless arguments can be influenced through the XPC interface, this provides a clean sandbox escape to unsandboxed code execution.

### HIGH — NVRAM Write (tbt-options)
accessoryupdaterd can write to the `tbt-options` NVRAM variable, which controls Thunderbolt boot behavior. Combined with the unsandboxed exec of bless, this could enable boot-level persistence.

### MEDIUM — 4 XPC Endpoints Accept Unprivileged Connections
- `com.apple.accessoryupdater.observer`
- `com.apple.accessories.hid`
- `com.apple.uarppersonalization.btleserver`
- `com.apple.TrustedAccessory.XPC`

These accept connections without immediate entitlement rejection. Protocol-specific messages may trigger functionality.

### MEDIUM — World-Readable Staging Directories
All staging subdirectories under `/var/db/accessoryupdater/uarpd/` are world-readable, leaking information about accessory state, crash data, analytics, and firmware update status.

### MEDIUM — Asset URL Override Capability
`assetURLOverride` and `MobileAssetTokenOverride` strings suggest firmware assets can be redirected to custom URLs. If accessible through the observer endpoint, this could enable MITM of firmware downloads.

### LOW — SuperBinary Header Parsing
Integer overflow potential in SuperBinary header length fields. The format uses uint32_t lengths without apparent bounds checking beyond basic sanity checks.

---

## 8. XPC Protocols Identified

From binary analysis:
- `AUHelperServiceProtocol` -- helper service interface
- `AUServiceProtocol` -- main service protocol
- `AUDaemonProtocol` -- daemon protocol
- `UARPPersonalizationHelperProtocol` -- personalization operations

Connection validation: `initWithMachServiceName:entitlement:delegate:queue:` shows entitlement-based checking.

---

## 9. Recommended Next Steps

1. **Protocol-specific XPC probing** of the 4 accepting endpoints with correct message keys from binary analysis
2. **AssetURL override testing** via the observer endpoint
3. **Bless argument injection** through firmware update workflow
4. **SuperBinary fuzzing** -- craft malformed .uarp files and test parsing
5. **NVRAM persistence** -- test tbt-options write impact on boot
6. **Race condition testing** on temp directory creation in SuperBinary expansion
7. **AppleHPMUserClient** IOKit fuzzing (requires com.apple.USBCEntitlement)
