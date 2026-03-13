# Apple Centauri WiFi Stack Analysis -- MacBook Air M5 (T8142 / J813AP)

**Date:** 2026-03-12
**Target:** MacBook Air M5 (T8142), board identifier J813AP
**Subject:** Apple Centauri -- Apple's first in-house WiFi silicon

---

## 1. Executive Summary

Centauri is Apple's first fully custom WiFi silicon, codenamed **"Proxima"** (silicon revision **ProximaB1**). It replaces both the Broadcom (BCM4387/4388) and MediaTek Sunrise stacks used in prior generations. The architecture is a **multi-function PCI device** with three distinct Driver Extensions (DEXTs), a kernel-resident manager kext, and several private frameworks. The Centauri chip is integrated directly into the Apple Silicon SoC package -- it is NOT a discrete chip on a separate bus.

Key security findings:
- **No `allow-any-userclient-access` entitlement** (major improvement over SunriseWLAN which HAS it)
- **No `test-driver` entitlement** on any DEXT
- **No JTAG, ATE, or debug command strings** found in any Centauri binary (stark contrast to SunriseWLAN)
- **App sandbox enforced** on all three DEXTs
- Thin DEXT binaries (132KB each) -- logic lives in shared frameworks, reducing per-DEXT attack surface
- Multiple UserClient classes exposed -- potential attack surface for local privilege escalation
- Firmware runs on-chip with coprocessor logging -- firmware attack surface exists but is gated

---

## 2. Centauri DEXT Inventory

Three DEXTs found in `/System/Library/DriverExtensions/`:

| DEXT | Binary | Size | Role |
|------|--------|------|------|
| AppleCentauriAlpha.dext | AppleCentauriAlpha | 132KB | **WiFi data plane** (802.11 a/b/g/n/ac/ax/be) |
| AppleCentauriBeta.dext | AppleCentauriBeta | 132KB | **Bluetooth data plane** |
| AppleCentauriControl.dext | AppleCentauriControl | 132KB | **Multi-function controller** (coexistence, boot, power) |

All binaries are **universal (x86_64 + arm64e)** with PAC (arm64e).

### Supporting Components

| Component | Path | Type |
|-----------|------|------|
| AppleCentauriManager | /System/Library/Extensions/AppleCentauriManager.kext | **Kernel extension** (loaded, in-kernel) |
| Airship.framework | /System/Library/PrivateFrameworks/ | Transport abstraction layer |
| AirshipCentauriHelper.framework | /System/Library/PrivateFrameworks/ | Hardware helper interfaces |
| CentauriBooter.framework | /System/Library/PrivateFrameworks/ | Firmware boot/load logic |
| CentauriDiagnostic.framework | /System/Library/PrivateFrameworks/ | Diagnostics interface |
| CentauriBetaPatchBay.framework | /System/Library/PrivateFrameworks/ | Bluetooth patch/coex bridge |

---

## 3. Entitlements Analysis

### AppleCentauriAlpha (WiFi)
```
com.apple.developer.driverkit                          = true
com.apple.developer.driverkit.transport.pci            = true
com.apple.driver.centauri.publish                      = true
com.apple.private.corecaptureclient.driverkit          = true
com.apple.private.custom-coredump-location             = "AppleCentauriAlpha-dextcrash-%P.%T.core"
com.apple.private.driverkit.driver-launch-configuration = true
com.apple.private.enable-coredump-on-panic             = "cent-alpha"
com.apple.private.wifi.driverkit                       = true
com.apple.security.app-sandbox                         = true
```

### AppleCentauriBeta (Bluetooth)
```
com.apple.developer.driverkit                          = true
com.apple.developer.driverkit.transport.pci            = true
com.apple.driver.centauri.publish                      = true
com.apple.private.corecaptureclient.driverkit          = true
com.apple.private.custom-coredump-location             = "AppleCentauriBeta-dextcrash-%P.%T.core"
com.apple.private.driverkit.driver-launch-configuration = true
com.apple.private.enable-coredump-on-panic             = "cent-beta"
com.apple.security.app-sandbox                         = true
```

### AppleCentauriControl (Controller)
```
com.apple.developer.driverkit                          = true
com.apple.developer.driverkit.transport.pci            = true
com.apple.private.coprocessor-logging                  = true   <-- UNIQUE: coprocessor log access
com.apple.private.corecaptureclient.driverkit          = true
com.apple.private.custom-coredump-location             = "AppleCentauriControl-dextcrash-%P.%T.core"
com.apple.private.driverkit.allows-publish             = true   <-- UNIQUE: can publish services
com.apple.private.driverkit.driver-launch-configuration = true
com.apple.private.enable-coredump-on-panic             = "cent-ctrl"
com.apple.security.app-sandbox                         = true
```

### Critical Security Observations

**ABSENT entitlements (POSITIVE finding):**
- `com.apple.developer.driverkit.allow-any-userclient-access` -- **NOT PRESENT** on any Centauri DEXT
- `com.apple.developer.driverkit.family.networking` -- **NOT PRESENT** (Centauri uses a different networking model)
- `com.apple.developer.driverkit.transport.pci.bridge` -- **NOT PRESENT** (no PCI bridge access)
- `com.apple.private.iokit.nvram-write-access` -- **NOT PRESENT** (no NVRAM write, unlike BCM WLAN)
- `com.apple.developer.hardened-process` -- **NOT PRESENT** (but sandboxed)
- No filesystem write exceptions (unlike SunriseWLAN which has /cores/ write access)

---

## 4. Comparison with SunriseWLAN (MediaTek) and BCM WLAN (Broadcom)

| Property | Centauri (Alpha) | SunriseWLAN (MediaTek) | BCM WLAN (Broadcom) |
|----------|-----------------|----------------------|-------------------|
| Binary Size | **132KB** | 11MB | 10MB |
| allow-any-userclient-access | **NO** | **YES (DANGEROUS)** | NO |
| App Sandbox | YES | NO | YES |
| NVRAM Write | NO | NO | **YES** |
| PCI Bridge | NO | **YES** | **YES** |
| Filesystem Write Exception | NO | **YES (/cores/)** | NO |
| JTAG strings in binary | **NONE** | **YES ("jtag error!!")** | N/A |
| ATE/test mode strings | **NONE** | YES (MediaTek ATE) | N/A |
| Debug command strings | **NONE** | YES (extensive) | N/A |
| Architecture | Thin DEXT + frameworks | Monolithic DEXT | Monolithic DEXT |

### SunriseWLAN JTAG Reference (for comparison)
The SunriseWLAN binary contains the string:
```
(INIT ERROR) [SER][L0.5] jtag error!!
```
This indicates MediaTek firmware has JTAG error handling paths compiled in. **No equivalent exists in any Centauri binary.**

---

## 5. PCI Device Topology

The Centauri chip presents as a **multi-function PCI device** under Apple vendor ID 0x106B:

```
centauri (AppleARMIODevice)
  +-- centauri-control@0     PCI 106B:1901  (class ff0000 - unclassified)
  |     subsystem-id: 0x1901
  |     IODeviceMemory: BAR0=64KB @ 0xB83700000, BAR1=32MB @ 0xB62000000
  |     MSIs: 3
  |     +-- CentauriControl (IOUserService)
  |           +-- CentauriControlRemoteInterface
  |           +-- CCPipe (CoreCapture logging)
  |           +-- AirshipDriverDKControl
  |           +-- CentauriDebugControl
  |           +-- CoProcBinaryLogger
  |
  +-- centauri-alpha@0,1     PCI 106B:1902  (class 0d2000 - network/wireless)
  |     MSIs: 10
  |     +-- CentauriAlpha (IOUserService)
  |           +-- AirshipDriverDKAlpha -> AppleWLANDriver
  |           +-- CentauriDebugAlpha
  |           +-- CentauriAlphaCCPlugin
  |
  +-- centauri-beta@0,2      PCI 106B:1903  (assumed, Bluetooth)
        +-- CentauriBeta (IOUserService)
              +-- AirshipDriverDKBeta
```

Key: The device tree node `centauri` has property `centauri-boot-args` in NVRAM -- this is a **firmware boot argument vector** that could be an attack surface if writable.

---

## 6. UserClient Attack Surface

### Exposed UserClient Classes

**AppleCentauriAlpha (WiFi):**
| UserClient Class | Purpose | Risk |
|-----------------|---------|------|
| CentauriAlphaUserClient | Direct hardware control | HIGH |
| AirshipCentauriHelperInterfaceUserClient | Airship transport interface | MEDIUM |
| AirshipCentauriHelperMemregionUserClient | **Memory region access** | HIGH |
| AirshipCentauriHelperTimesyncUserClient | Time synchronization | LOW |
| AppleWLANCLIUserClient | WiFi CLI interface | MEDIUM |
| AppleWLANVendorUserClient | Vendor-specific commands | HIGH |
| AppleWLANWDUserClient | Watchdog/diagnostics | MEDIUM |
| IO80211APIUserClient | 802.11 API (per-interface) | MEDIUM |
| CCDataPipeUserClient | CoreCapture data | LOW |
| CCLogPipeUserClient | CoreCapture logging | LOW |

**AppleCentauriControl:**
| UserClient Class | Purpose | Risk |
|-----------------|---------|------|
| CentauriControlUserClient | Multi-function control | HIGH |
| AirshipCentauriHelperBootUserClient | **Firmware boot control** | CRITICAL |
| AirshipCentauriHelperInterfaceUserClient | Interface control | MEDIUM |
| AirshipCentauriHelperMemregionUserClient | **Memory region access** | HIGH |
| AirshipCentauriHelperTimesyncUserClient | Time sync | LOW |

**AppleCentauriBeta (Bluetooth):**
| UserClient Class | Purpose | Risk |
|-----------------|---------|------|
| CentauriBetaUserClient | BT hardware control | HIGH |
| AirshipCentauriHelperInterfaceUserClient | Interface control | MEDIUM |
| AirshipCentauriHelperMemregionUserClient | **Memory region access** | HIGH |
| AirshipCentauriHelperTimesyncUserClient | Time sync | LOW |

### Access Gating
Since `allow-any-userclient-access` is **absent**, these UserClients require **specific entitlements** to open. This is a significant security improvement. The gating entitlement is `com.apple.driver.centauri.publish` for inter-DEXT communication and likely process-level entitlements for userspace access.

---

## 7. WiFi Interface Architecture

The Alpha DEXT creates multiple `IOUserNetworkWLAN` virtual interfaces via the Skywalk networking stack:

| Interface | IOUserClass | Role | Band/Purpose |
|-----------|-------------|------|-------------|
| IO80211InfraInterface | AppleWLANInterfaceSTA | **Primary STA** (en0) | Infrastructure |
| IO80211AwdlInterface | AppleWLANInterfaceAWDL | **AWDL** (awdl0) | AirDrop/AirLink |
| IO80211HotspotInterface | AppleWLANInterfaceHotspot | **SoftAP** | Personal Hotspot |
| IO80211NANInterface | AppleWLANInterfaceNAN | **WiFi Aware Discovery** | NAN |
| IO80211NANDataInterface | AppleWLANInterfaceNANData | **WiFi Aware Data** | NAN Data |
| IO80211AWDLLLWInterface | AppleWLANLowLatencyInterface | **Low Latency AWDL** | Gaming/AirPlay |
| IO80211NANLLWInterface | AppleWLANLowLatencyInterface | **Low Latency NAN** | Low latency NAN |

### Skywalk Pool/Queue Configuration
```
packetBufferSize:       4096 bytes
PacketsPerBuffer:       1
PoolSize:               4096 packets
RxCompletionQueueSize:  1024
RxSubmissionQueueSize:  1024
TxCompletionQueueSize:  4096
TxSubmissionQueueSize:  1536
```

---

## 8. WiFi Capabilities

**Firmware Version:** `Rev 72.11.260 ProximaB1 devFused=0`
- Chip ID: 0x11
- API Version: 1.2
- PHY Version: 17.1.17.0
- Core80211: 324.10.260 proxima_silicon_b
- IO80211 Family: 12.0 (1200.13.1)
- IO80211_driverkit: 1540.16

**Supported PHY Modes:** 802.11 a/b/g/n/ac/ax/**be** (WiFi 7)

**Supported Bands:**
- 2.4 GHz: Channels 1-13
- 5 GHz: Channels 36-165 (full DFS)
- **6 GHz: Channels 1-233** (full 6 GHz band, WiFi 6E/7)

**Security Note:** `devFused=0` in the firmware version string. This indicates the chip is **NOT development-fused** -- it is a production silicon revision. If devFused were 1, additional debug interfaces might be exposed.

---

## 9. Firmware and Debug Infrastructure

### Debug Ring Architecture
The Centauri stack uses a **ring-buffer debug architecture** with dedicated rings per subsystem:

**Alpha (WiFi) Debug Rings:**
| Ring | Name | CR Size | TR Size | Buffer Size | Purpose |
|------|------|---------|---------|-------------|---------|
| AlphaDebugRing0 | fw_debug | 128 entries | 32 entries | 8192 bytes | Firmware debug events |
| AlphaDebugRing1 | hw_debug | 32 entries | 8 entries | 2048 bytes | Hardware debug events |

**Control Debug Ring:**
| Ring | Name | TR Size | Buffer Size | Purpose |
|------|------|---------|-------------|---------|
| ControlDebugRing0 | coexlogger-rx | 4 entries | 4096 bytes | Coexistence (WiFi/BT) logs |

### CoreCapture Logging
All DEXTs use CoreCapture for persistent logging:
- WiFi logs: `~/Library/Logs/DiagnosticReports/WiFi/CentauriAlphaFwLogs`
- WiFi HP logs: `~/Library/Logs/DiagnosticReports/WiFi/CentauriAlphaFwLogsHp`
- Coex logs: `~/Library/Logs/DiagnosticReports/MultiFunctionManager/CentauriCoexLogs`
- Log format: **PCAP** (LogDataTypePcap=true) -- can be analyzed with Wireshark

### Coredump Configuration
All DEXTs have `EnableCoreDumps = true` with custom crash file patterns:
- `AppleCentauriAlpha-dextcrash-%P.%T.core`
- `AppleCentauriBeta-dextcrash-%P.%T.core`
- `AppleCentauriControl-dextcrash-%P.%T.core`

These coredumps are a **valuable post-exploitation artifact** source.

### CoProcBinaryLogger
The Control DEXT includes a `CoProcBinaryLogger` personality -- this logs **binary data from the Centauri coprocessor**. Combined with the `com.apple.private.coprocessor-logging` entitlement, this provides direct visibility into firmware-level events.

---

## 10. Firmware Loading Attack Surface

The `CentauriBooter.framework` handles firmware loading. The `AirshipCentauriHelperBootUserClient` in the Control DEXT is the **boot control interface**.

Key observations:
- Firmware files are NOT in the standard `/usr/share/firmware/wifi/` directory (which contains only Broadcom C-43xx firmware)
- No `*centauri*` or `*proxima*` named files found in `/usr/share/firmware/` or `/System/Library/Firmware/`
- This suggests firmware is either:
  1. Embedded in the SoC ROM (most likely for first-party silicon)
  2. Loaded from a signed IMG4 container via the Secure Boot chain
  3. Bundled inside the CentauriBooter.framework or Airship.framework binaries

The absence of filesystem-accessible firmware blobs is a **security positive** -- it eliminates firmware replacement attacks that are possible with Broadcom (which loads .trx/.bin from `/usr/share/firmware/wifi/`).

---

## 11. NVRAM Attack Surface

The IORegistry shows `centauri-boot-args` as an NVRAM variable (in the Stats dictionary, `"02:centauri-boot-args"={"Present"=No,"Read"=2}`). While currently not set, this variable could influence firmware boot behavior if writable by an attacker with NVRAM access.

Notably:
- Centauri DEXTs do **NOT** have `com.apple.private.iokit.nvram-write-access` (unlike BCM WLAN which does)
- The variable is in partition 02 (system NVRAM), not 01 (user NVRAM)
- Read count of 2 suggests the boot sequence checks this variable

---

## 12. Architecture: "Airship" Transport Layer

The Centauri stack uses a shared transport abstraction called **"Airship"**:

```
Airship.framework           -- Transport abstraction (shared across Alpha/Beta/Control)
AirshipCentauriHelper.framework -- Hardware-specific helpers
  - AirshipCentauriHelperInterfaceUserClient
  - AirshipCentauriHelperMemregionUserClient  <-- MEMORY REGION ACCESS
  - AirshipCentauriHelperTimesyncUserClient
  - AirshipCentauriHelperBootUserClient        <-- FIRMWARE BOOT (Control only)
```

The `AirshipDeviceClass` for all DEXTs is `CentauriSubsystemPCI`, confirming PCI as the transport.

Configuration identifier: `t2026-CentauriAlpha`, `t2026-CentauriControl` -- the "t2026" prefix likely refers to a target/configuration year.

The `AirshipDriverDK` is the DriverKit-side transport driver. Each function (Alpha/Beta/Control) gets its own AirshipDriverDK instance that bridges between the CentauriSubsystem PCI interface and the higher-level protocol drivers (AppleWLANDriver for WiFi, Bluetooth stack for BT).

---

## 13. Kernel-Resident Component: AppleCentauriManager.kext

```
kextstat entry:
  178  0  0xfffffe00073b0870  0x5b00  com.apple.driver.AppleCentauriManager (1.0.0d1)
  Dependencies: <56 49 48 7 6 5 3>
```

This is a **kernel extension** (NOT a DEXT) -- it runs in kernel space. Size is 0x5b00 (23,296 bytes) -- small. Its role is likely:
- PCI device enumeration and multi-function management
- Creating the IORegistry node structure
- Bridging between the hardware and userspace DEXTs
- Power management coordination

**This is the highest-privilege Centauri component** and a priority target for kernel-level vulnerability research.

---

## 14. Security Posture Assessment

### Strengths (vs. prior WiFi stacks)
1. **No allow-any-userclient-access** -- UserClients are entitlement-gated
2. **App sandbox on all DEXTs** -- limits blast radius of DEXT compromise
3. **No JTAG/ATE/debug command residue** -- clean production binaries
4. **Thin DEXT architecture** -- 132KB binaries with shared framework logic reduces redundant attack surface
5. **No filesystem firmware blobs** -- eliminates firmware replacement attacks
6. **No NVRAM write access** -- cannot persist across reboots via NVRAM
7. **arm64e with PAC** -- pointer authentication on all binaries
8. **devFused=0** -- production fusing, no debug interfaces exposed
9. **Multi-process isolation** -- Alpha/Beta/Control run in separate processes (IOUserServerOneProcess=true)

### Weaknesses / Attack Surface
1. **AirshipCentauriHelperMemregionUserClient** -- present in ALL three DEXTs; memory region access is inherently dangerous
2. **AirshipCentauriHelperBootUserClient** -- firmware boot control in Control DEXT
3. **AppleCentauriManager.kext** -- kernel-resident code (23KB), any bug here is a kernel vuln
4. **10 MSI interrupt vectors** on Alpha -- large interrupt handling surface
5. **Multiple UserClient classes** -- 10+ unique UserClient types across the three DEXTs
6. **centauri-boot-args NVRAM variable** -- if writeable, could influence firmware boot
7. **32MB PCI BAR** on Control (BAR1) -- large MMIO region, shared memory attacks if mappable
8. **CoreCapture PCAP logs** -- may leak sensitive WiFi frame data to disk
9. **CoProcBinaryLogger** -- binary coprocessor logs could leak firmware state
10. **WiFi 7 (802.11be)** -- new protocol, new parsing code, new bugs

### Priority Research Targets

| Priority | Target | Rationale |
|----------|--------|-----------|
| P0 | AppleCentauriManager.kext | Kernel-resident, any bug = kernel code execution |
| P0 | AirshipCentauriHelperMemregionUserClient | Memory region mapping -- potential arbitrary R/W |
| P1 | AirshipCentauriHelperBootUserClient | Firmware boot control -- could enable persistent compromise |
| P1 | CentauriAlphaUserClient | Direct WiFi hardware control from userspace |
| P1 | 802.11be frame parsing | WiFi 7 is new protocol surface, first implementation |
| P2 | centauri-boot-args NVRAM | Firmware boot parameter injection |
| P2 | Debug ring buffers | Information disclosure from fw_debug / hw_debug rings |
| P2 | CentauriControlUserClient | Multi-function controller access |
| P3 | CoreCapture log files | Post-compromise information gathering |

---

## 15. Recommended Next Steps

1. **Reverse engineer AppleCentauriManager.kext** -- at 23KB this is tractable; look for IOUserClient dispatch tables and MMIO handling
2. **Enumerate ExternalMethod selectors** for CentauriAlphaUserClient and CentauriControlUserClient via class-dump or binary analysis of the Airship/AirshipCentauriHelper frameworks
3. **Analyze AirshipCentauriHelperMemregionUserClient** -- determine what memory regions can be mapped and with what permissions
4. **Fuzz 802.11be frame handling** -- inject malformed WiFi 7 management/data frames over the air
5. **Monitor centauri-boot-args** -- determine if any userspace process writes to this NVRAM variable
6. **Collect and analyze CoreCapture PCAP logs** under various WiFi operations to understand firmware behavior
7. **Analyze CentauriBooter.framework** for firmware image validation logic -- look for signature bypass opportunities
8. **Compare Proxima firmware versions across OS updates** to identify patch patterns

---

*Analysis performed on macOS with IO80211_driverkit-1540.16, firmware Rev 72.11.260 ProximaB1.*

---

## 16. Detailed Sunrise (MediaTek MT7922) Comparison -- Live Data

*Added 2026-03-12 from live system comparison on MacBook Air M5*

### Sunrise DEXTs Present on System
```
/System/Library/DriverExtensions/com.apple.AppleSunriseWLAN.dext    (11MB binary)
/System/Library/DriverExtensions/com.apple.AppleSunriseBluetooth.dext
```

### Sunrise Entitlements (AppleSunriseWLAN)
```
com.apple.developer.driverkit                                   = true
com.apple.developer.driverkit.allow-any-userclient-access       = true   <-- DANGEROUS
com.apple.developer.driverkit.family.networking                  = true
com.apple.developer.driverkit.transport.pci                     = true
com.apple.developer.driverkit.transport.pci.bridge              = true   <-- PCI bridge access
com.apple.private.custom-coredump-location                      = "wifi-sunrise-dextcrash-%P.%T.core"
com.apple.private.driverkit.driver-launch-configuration         = true
com.apple.private.enable-coredump-on-panic                      = "wifi-sunrise-dext"
com.apple.private.wifi.driverkit                                = true
com.apple.security.exception.files.absolute-path.read-write     = ["/cores/"]  <-- FS write
```

**Key difference:** Sunrise has `allow-any-userclient-access` + filesystem write to `/cores/` +
PCI bridge access. Centauri has NONE of these. Sunrise also lacks `com.apple.security.app-sandbox`
which all Centauri DEXTs have.

### Sunrise Binary Intelligence Leaks

The 11MB SunriseWLAN binary leaks extensive internal source paths:
```
/AppleInternal/.../AppleSunriseWLAN_driverkit/MTK/chips/mt7922/mt7922.c
/AppleInternal/.../AppleSunriseWLAN_driverkit/MTK/chips/mt7922/dbg_mt7922.c
/AppleInternal/.../AppleSunriseWLAN_driverkit/MTK/chips/common/cmm_asic_connac2x.c
/AppleInternal/.../AppleSunriseWLAN_driverkit/MTK/chips/common/dbg_connac2x.c
/AppleInternal/.../AppleSunriseWLAN_driverkit/MTK/chips/common/fw_dl.c
/AppleInternal/.../AppleSunriseWLAN_driverkit/MTK/drv_hostapd/hostapd/src/ap/beacon.c
/AppleInternal/.../AppleSunriseWLAN_driverkit/MTK/os/dale/gl_init.c
/AppleInternal/.../AppleSunriseWLAN_driverkit/MTK/awdl/awdl_data_engine.c
/AppleInternal/.../AppleSunriseWLAN_driverkit/MTK/awdl/awdl_dev.c
/AppleInternal/.../AppleSunriseWLAN_driverkit/Apple/AppleSunriseWLAN.cpp
/AppleInternal/.../AppleSunriseWLAN_driverkit/Apple/AppleSunriseWLANAWDLInterface.cpp
/AppleInternal/.../AppleSunriseWLAN_driverkit/AppleSunriseKext/AppleSunriseHALClient_user.cpp
```

This reveals:
- MediaTek source is organized under `MTK/` with chip-specific code in `MTK/chips/mt7922/`
- Full hostapd (access point daemon) is embedded: `MTK/drv_hostapd/hostapd/src/ap/beacon.c`
- ConnAC 2.x architecture (MediaTek's connectivity acceleration platform)
- AWDL support bolted onto MTK driver stack
- Even specific line numbers are leaked: `mt7922.c:2343`, `mt7922.c:2361`, etc.

**Centauri comparison:** Zero source paths leaked from any Centauri binary. Zero.

### Sunrise ATE/Test Mode Strings
```
RF Test ATE fgTestMode=%u
ATESTART
SwTestMode
TpTestMode
```

These indicate manufacturing RF test interfaces (ATE = Automated Test Equipment) are compiled
into the production Sunrise binary. `ATESTART` is a command string that could potentially
activate RF test mode.

**Centauri comparison:** No ATE, test mode, or RF test strings found in any Centauri binary.

### Sunrise Debug Functions
```
wlanDebugInit
wlanUpdateChannelTable
```

Plus extensive error/info logging with formatted strings revealing internal state machine names
and protocol implementation details.

**Centauri comparison:** No debug function names or formatted debug strings found.

### Sunrise WPA/Hostapd Code Embedded
The Sunrise binary contains full WPA/hostapd protocol implementation:
```
WPA: KCK not set - cannot calculate MIC
WPA: IP Address Allocation in EAPOL-Key
hostapd_build_ap_extra_ies
BSS Load: Invalid BSS load update configuration
hostapd_ht_operation_update
ieee802_11_build_ap_params
Failed to allocate PTKSA cache
wpa_validate_wpa_ie_offload
MLME-AUTHENTICATE.indication
MLME-DEAUTHENTICATE.indication
MLME-ASSOCIATE.indication
MLME-REASSOCIATE.indication
MLME-DISASSOCIATE.indication
```

This means the entire WPA authentication state machine and SoftAP beacon construction
runs in the host-side DEXT. Any parsing bug in WPA IE validation, EAPOL handling, or
beacon construction is exploitable from the host side.

**Centauri comparison:** No WPA/hostapd code in host DEXT. Protocol processing runs on the
Centauri coprocessor, behind the Airship transport boundary. Host-side attack surface is
limited to the Airship message parsing, not full 802.11 protocol parsing.

### Quantitative Comparison Summary

| Metric | Centauri (Alpha+Beta+Control) | Sunrise WLAN |
|--------|------|---------|
| Total host binary size | 396KB (3 x 132KB) | 11MB (1 binary) |
| Source path strings | 0 | 20+ unique files |
| ATE/test mode strings | 0 | 4 (ATESTART, SwTestMode, etc.) |
| Debug function names | 0 | 2+ (wlanDebugInit, etc.) |
| WPA/hostapd code in host | NO | YES (full hostapd) |
| UserClient gating | Entitlement-required | Open to any process |
| App sandbox | YES (all DEXTs) | NO |
| Filesystem write exceptions | NONE | /cores/ |
| PCI bridge access | NO | YES |
| Process isolation | 3 separate processes | 1 monolithic process |
| Protocol parsing in host | Airship messages only | Full 802.11 + WPA + hostapd |

### Security Posture Verdict

Centauri represents a **generational security improvement** over Sunrise:

1. **Attack surface reduction:** ~28x smaller host binary, protocol parsing moved to coprocessor
2. **Access control:** Entitlement-gated vs open UserClient access
3. **Information leakage:** Zero strings vs extensive internal source/function leaks
4. **Fault isolation:** 3 sandboxed processes vs 1 unsandboxed monolith
5. **Test interface elimination:** No ATE/debug modes vs active manufacturing test code

The primary remaining concern is the **opacity of the Centauri coprocessor firmware** -- by
moving protocol processing onto the chip, Apple has reduced host attack surface but concentrated
risk in firmware that is harder to audit. The IOMMU/DART configuration for the Centauri PCIe
endpoint is now the critical security boundary if the chip firmware is compromised via OTA attack.
