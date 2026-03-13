# CentauriAlpha WiFi Firmware Loading Path — Complete Analysis

**Date:** 2026-03-12
**Target:** MacBook Air M5 (Mac17,3 / J813AP), Apple M5 (t2026), macOS 26 Tahoe
**Component:** Apple Centauri WiFi/BT SoC ("Proxima" silicon) — Apple's first in-house WiFi chip

---

## Executive Summary

Apple's Centauri WiFi chipset uses a radically different firmware architecture from the Neo's MediaTek MT7932. Centauri firmware is:
1. **IMG4-signed** with per-device manifests (im4m) — same chain-of-trust as iBoot/SEP
2. **Delivered via ACIPC boot protocol** through a dedicated BootUserClient
3. **Packaged in a monolithic 34MB ftab.bin** containing 47 firmware sections for WiFi, BT, and PHY
4. **Loaded from Preboot volume** (not the OS volume), surviving OS reinstalls
5. **Validated via IOFileValidation framework** with SHA-based content verification

This is dramatically more secure than Neo's MediaTek path, which loads unsigned firmware blobs over PCIe via a simple connac3 SendImage interface.

---

## 1. Hardware Identification

| Property | Value |
|----------|-------|
| PCI Vendor:Device | 106b:1901 (Apple) |
| DT Compatible | `pci106b,1901`, `centauri-control` |
| Chipset Code | "Proxima" (t2026) |
| Chip Name | Centauri (Apple's first WiFi SoC) |
| PCIe Config | 3 MSIs, ASPM, PTM (Precision Time Measurement) |
| Multi-function | CentauriControl + CentauriAlpha (WiFi) + CentauriBeta (BT) |
| IOMMU Parent | DART unit 0x49 |

**Key difference from Neo:** The Neo uses MediaTek MT7932 (PCI 14c3:7932) with Broadcom-compatible DT strings. The M5 uses Apple's own silicon (PCI 106b:1901) — this is a clean-sheet Apple design.

---

## 2. Firmware File Locations and Formats

### 2.1 Primary Firmware: ftab.bin (34.4 MB)

**Location:** `/System/Volumes/Preboot/.../usr/standalone/firmware/Centauri/ftab.bin`

Full path:
```
/System/Volumes/Preboot/FEE2CB9D-802C-45F8-8943-ED385654B6AB/boot/
  F48FCDD0.../usr/standalone/firmware/Centauri/ftab.bin
```

**Format:** `rkos` firmware table — a custom Apple container format.

**Header structure:**
- Magic: `0x19300000` (offset 0x00)
- Table identifier: `rkosftabr` (offset 0x20)
- Section entries: 16 bytes each (4-byte tag + 4-byte offset + 4-byte size + 4-byte reserved)

### 2.2 ftab.bin Section Map (47 sections)

| Tag | Size | Description |
|-----|------|-------------|
| **rkos** | 856 KB | RTKit OS firmware (primary) |
| **rkol** | 799 KB | RTKit OS firmware (low-power?) |
| **aciw** | 2.4 MB | ACI WiFi firmware (primary) |
| **acib** | 1.8 MB | ACI Bluetooth firmware (primary) |
| **acim** | 1.8 MB | ACI WiFi firmware (monitor/alternate?) |
| **awma** | 2.4 MB | AWDL/WiFi Management Alternate? |
| **w2lp** | 547 KB | WiFi 2.4GHz LP (low-power) primary |
| **w5lp** | 547 KB | WiFi 5GHz LP primary |
| **w2lm** | 547 KB | WiFi 2.4GHz LP monitor |
| **w5lm** | 547 KB | WiFi 5GHz LP monitor |
| **w2pp** | 306 KB | WiFi 2.4GHz PP (performance) primary |
| **w5pp** | 492 KB | WiFi 5GHz PP primary |
| **w2pm** | 306 KB | WiFi 2.4GHz PP monitor |
| **w5pm** | 492 KB | WiFi 5GHz PP monitor |
| **w2pt** | 286 KB | WiFi 2.4GHz PP test? |
| **w5pt** | 476 KB | WiFi 5GHz PP test? |
| **wftp** | 141 KB | WiFi FTP (firmware test primary?) |
| **wfrp** | 134 KB | WiFi FRP (firmware recovery primary?) |
| **wftm** | 141 KB | WiFi FTP monitor |
| **wfrm** | 134 KB | WiFi FRP monitor |
| **btse** | 47 KB | BT SE (Secure Element?) primary |
| **btsm** | 47 KB | BT SE monitor |
| **bt5p** | 299 KB | BT 5.x primary |
| **bt5m** | 299 KB | BT 5.x monitor |
| **bt5t** | 266 KB | BT 5.x test? |
| **phyb** | 271 KB | PHY base firmware |
| **scab** | 208 KB | Scanner/BT firmware (primary) |
| **scaw** | 216 KB | Scanner WiFi firmware |
| **sbtm** | 208 KB | Scanner BT monitor |
| **sbtl** | 184 KB | Scanner BT low-power |
| **lpbt** | 801 KB | Low-power BT firmware |
| **pbtm** | 271 KB | Power BT monitor |
| **pbtl** | 227 KB | Power BT low-power |
| **pbtt** | 252 KB | Power BT test |
| **swfm** | 220 KB | Scanner WiFi monitor |
| **crta** | 27 KB | Certificate/crypto data |
| **_wfa** | 3.0 MB | WiFi calibration/configuration A |
| **_wma** | 3.1 MB | WiFi calibration/configuration MA |
| **bver** | 66 B | Build version string |
| **wfrd** | 37 KB | WiFi regulatory data |
| **P002-P019** | 283-401 KB ea | Platform-specific calibration (6 entries) |

**Total firmware payload: 34,436,312 bytes (32.8 MB)**

The firmware is split into primary/monitor/test/low-power variants for each radio subsystem (WiFi 2.4G, WiFi 5G, BT 5.x), plus shared PHY, scanner, and calibration data.

### 2.3 IMG4 Manifests (im4m files)

**Location (boot):** `Preboot/.../usr/standalone/firmware/Centauri/centauri.*.im4m`
**Location (restore):** `Preboot/.../restore/centauri/centauri.*.im4m`

Per-device manifests:
| Manifest | Device | Variants |
|----------|--------|----------|
| `centauri.j813ap.*` | MacBook Air M5 (this machine) | im4m, dev.im4m, insecure.im4m |
| `centauri.j815ap.*` | Unknown Mac (likely 15" Air or Pro) | im4m, dev.im4m, insecure.im4m |
| `centauri.j714cap.*` | Unknown (likely iPhone/iPad Centauri) | im4m, dev.im4m, insecure.im4m |
| `centauri.j714sap.*` | Unknown variant | im4m, dev.im4m, insecure.im4m |
| `centauri.j716cap.*` | Unknown variant | im4m, dev.im4m, insecure.im4m |
| `centauri.j716sap.*` | Unknown variant | im4m, dev.im4m, insecure.im4m |

Each manifest is 7,772 bytes. Three variants per device:
- `*.im4m` — production manifest
- `*.dev.im4m` — development/internal manifest
- `*.insecure.im4m` — insecure boot manifest (SIP disabled?)

**The `insecure.im4m` variant is security-relevant** — it may allow loading modified firmware when secure boot is relaxed.

### 2.4 No Broadcom-style Firmware Files

Unlike Broadcom WiFi (which uses `.trx`, `.clmb`, `.pcfb`, `.txcb`, `.sig` files in `/usr/share/firmware/wifi/`), Centauri has **zero files in `/usr/share/firmware/wifi/`** for its own use. All those files are legacy Broadcom firmware for older Macs. Centauri's firmware is entirely self-contained in the Preboot `ftab.bin`.

---

## 3. Loading Sequence

### 3.1 Driver Architecture (Three-Layer)

```
                    AppleCentauriManager (orchestrator)
                              |
            +-----------------+-----------------+
            |                 |                 |
    CentauriControl     CentauriAlpha     CentauriBeta
    (PCI base driver)   (WiFi subsystem)  (BT subsystem)
            |                 |                 |
    IOPCIDevice          IOUserService      IOUserService
    (pci106b,1901)       (Airship DK)      (Airship DK)
```

**CentauriControl** matches the PCI device (`0x1901106b`), manages the hardware, and publishes child services.
**CentauriAlpha** provides WiFi (802.11), matching on `CentauriAlpha` IONameMatch.
**CentauriBeta** provides Bluetooth, matching on `CentauriBeta` IONameMatch (not `CentauriControl`).
**AppleCentauriManager** is the top-level orchestrator (separate framework in shared cache).

### 3.2 Boot Sequence (Firmware Loading)

Based on symbol analysis, the firmware loading sequence is:

```
1. CentauriControl::Start_Impl()
   → CreateChipObject()
   → SetChipIdentifiersInRegistry()
   → TriggerClientLaunch()

2. AirshipCentauriHelperBootUserClient::open()
   → Establishes ACIPC boot channel

3. airship_acipc_boot_create()
   → Creates boot protocol state machine
   → airship_acipc_boot_create_state_monitor()

4. FIRMWARE LOADING LOOP:
   a. airship_driver_probe_exec_stage()
      → Reads current chip execution stage

   b. AirshipCentauriHelperBootUserClient::sendImage()
      → Takes IOMemoryDescriptor (firmware chunk)
      → Passes to airship_acipc_boot_send_image()
      → Chip receives via ACIPC protocol over PCIe BAR

   c. airship_acipc_boot_get_image_response()
      → Waits for chip acknowledgment
      → classify_image_response_code()

   d. airship_acipc_boot_probe_image_response()
      → Validates response, checks for errors

   e. REPEAT until all sections loaded

5. CentauriControl::ExecStageChanged()
   → Chip transitions through execution stages
   → Each stage may require different firmware sections

6. POST-BOOT:
   → CentauriAlpha attaches (WiFi subsystem)
   → CentauriBeta attaches (BT subsystem)
   → RegisterServiceOrStartDextRecovery()
```

### 3.3 Execution Stages

The chip goes through multiple execution stages during boot:
- `exec_stage` — tracked by `airship_client_get_exec_stage()`
- Stage transitions trigger `ExecStageChanged()` callbacks
- `exec_stage_interrupt` / `exec_stage_interrupt_occurred` — hardware interrupts on stage change
- Stage monitor via `airship_client_create_exec_stage_monitor()`

### 3.4 Boot State Machine

From strings: `reset=%u, boot_state=%s, ipc_state=%s`

The boot protocol tracks:
- `boot_state` — firmware loading state
- `ipc_state` — IPC channel state
- `active` and `pendingSendImage` counters
- State changes monitored via `airship_acipc_boot_get_state()`

---

## 4. sendImage Dispatch Path and Validation

### 4.1 BootUserClient External Methods

`AirshipCentauriHelperBootUserClient::ExternalMethod()` dispatches these selectors:

| Selector | Method | Description |
|----------|--------|-------------|
| ? | dispatch_open | Open boot channel |
| ? | dispatch_close | Close boot channel |
| ? | dispatch_sendImage | Send firmware image chunk |
| ? | dispatch_cancelSendImage | Cancel pending send |
| ? | dispatch_cancelOpen | Cancel pending open |
| ? | dispatch_readRegister | Read chip register |
| ? | dispatch_writeRegister | Write chip register |
| ? | dispatch_setStopHandler | Set stop handler |

### 4.2 sendImage Path

```
dispatch_sendImage()
  → sendImage(OSAction*, OSSharedPtr<IOMemoryDescriptor>, uint, uint)
    → exec_sendImage()
      → airship_acipc_boot_send_image()
        → [PCIe BAR write to chip]
```

The `sendImage` method takes:
- `OSAction*` — completion callback
- `IOMemoryDescriptor` — firmware data (shared memory)
- Two `uint` parameters (likely offset and length)

### 4.3 Register Access

The BootUserClient also provides **direct register read/write**:
- `readRegister(OSString* name, uint, uint, void*)` — read by name
- `writeRegister(OSString* name, uint, uint, void*)` — write by name
- `getRegisterNameForSelector(uint64_t)` — maps selector to register name

This is a powerful primitive — register access could potentially bypass firmware validation if the right registers are targeted.

### 4.4 Image Validation

Validation occurs at two levels:

**Level 1: IMG4 Manifest (im4m)**
- Device-specific manifests in Preboot volume
- Tied to AP nonce / device identity
- Same trust chain as iBoot

**Level 2: IOFileValidation Framework**
- `IOFileValidationRequestImageVerify()` — validates firmware files
- Uses `IOFileValidationTrustedFile_sm` structures containing trusted SHA hashes
- Checks both key SHA and content SHA: `"Key SHA [%s~] Content SHA[%s~]"`
- Debug override: `iofilevalidation.debug.csr-access` (requires CSR/SIP disabled)
- Skip key SHA option: `iofilevalidation.skip-key-sha`

**Level 3: Chip-side validation**
- `image valid : %s` log message suggests chip verifies images too
- `image_response` / `classify_image_response_code` — chip reports accept/reject

### 4.5 IOFileValidation Debug Bypass

```
IOFileValidation: %s:%d: Found 'iofilevalidation.debug.csr-access' = %u
```

When `csr-access` is enabled (SIP disabled), the validation may be relaxed. This is the **primary firmware injection vector** on a research machine with SIP disabled.

---

## 5. ACIPC Protocol Role in Firmware Delivery

### 5.1 ACIPC = Apple Coprocessor IPC

ACIPC is Apple's proprietary IPC protocol for communicating with on-chip coprocessors over PCIe. It provides:

**Boot protocol (`airship_acipc_boot_*`):**
- Create/destroy boot sessions
- Send firmware images
- Monitor boot state
- Read/write registers
- Reset chip

**Communication rings (`airship_acipc_cr_*`):**
- Transfer rings (Tx/Rx) for data
- Completion rings for acknowledgments
- Control rings for management
- Monitor rings for diagnostics

### 5.2 Ring Types

| Ring Type | Purpose |
|-----------|---------|
| AirshipControlTransferRing | Control plane (commands) |
| AirshipDataTxTransferRing | WiFi/BT data transmit |
| AirshipDataRxTransferRing | WiFi/BT data receive |
| AirshipControlCompletionRing | Control completion |
| AirshipDataTxCompletionRing | TX completion |
| AirshipDataRxCompletionRing | RX completion |
| AirshipDataMonitorTransferRing | Diagnostic monitoring |

Each ring has:
- State tracking (`airship_acipc_ring_state`)
- State monitors (`waitForStateChange`)
- Mirror support for shadow copies

### 5.3 ACIPC vs RTKit/ASCWrap

Centauri uses ACIPC, not RTKit's ASCWrap-v6 mailbox (used by AOP, DCP, SEP, etc.). This is a custom protocol optimized for the WiFi/BT workload with:
- High-throughput ring buffers
- Low-latency interrupt-driven state changes
- Multiple concurrent rings for WiFi + BT + control

---

## 6. Comparison: Centauri (M5) vs MediaTek MT7932 (Neo)

| Aspect | Centauri (M5 Air) | MT7932 (Neo) |
|--------|-------------------|--------------|
| **Silicon vendor** | Apple | MediaTek |
| **PCI ID** | 106b:1901 | 14c3:7932 |
| **Driver** | AppleCentauriControl + Alpha + Beta | AppleSunriseWLAN + BT |
| **Framework** | Airship (Apple native) | dale80211 (MTK port) |
| **Firmware format** | rkos ftab.bin (34MB monolithic) | MTK connac3 images |
| **Firmware signing** | IMG4 with per-device im4m | Not observed |
| **Firmware location** | Preboot volume | OS volume (dext bundle?) |
| **Firmware validation** | IOFileValidation + IMG4 + chip-side | Assertion check only |
| **Boot protocol** | ACIPC boot state machine | connac3 SendImage |
| **sendImage behavior** | State-machine gated, completion-driven | Assertion crash on wrong state |
| **Register access** | Named register R/W via BootUserClient | Not exposed |
| **Entitlement gating** | `com.apple.driver.centauri.publish` | None (`allow-any-userclient-access`) |
| **Debug commands** | Not exposed in production | 486 IOCTLs + debug CLI |
| **Crash behavior** | Graceful error handling | SIGSEGV + SIGABRT (2 bugs found) |
| **Recovery** | DextRecovery + reenumeration | PCIe FLR |
| **Shared cache frameworks** | 5 (Control, Alpha, Beta, HelperServices, Debug, Manager) | 1 (dext binary only) |

### 6.1 Security Comparison

**Centauri is significantly more hardened:**

1. **Signing:** IMG4 chain-of-trust (same as iBoot) vs no observed signing for MT7932
2. **Validation:** Three-layer (IMG4 + IOFileValidation SHA + chip-side) vs assertion check
3. **State machine:** ACIPC boot protocol enforces correct sequencing vs MT7932's crash on wrong state
4. **Attack surface:** BootUserClient is gated by publish entitlement vs `allow-any-userclient-access`
5. **Error handling:** Graceful recovery vs DEXT crash cascading to kernel panic

**MT7932 (Neo) weaknesses exploitable on Centauri (M5):** NONE. The architectures are completely different.

**Centauri-specific concerns:**
1. `insecure.im4m` manifests present — may allow modified firmware with SIP off
2. `readRegister`/`writeRegister` via BootUserClient — powerful primitive if accessible
3. `iofilevalidation.debug.csr-access` — firmware validation bypass when SIP disabled
4. 34MB monolithic firmware blob — large attack surface for parser bugs in chip bootloader
5. 6 platform calibration sections (P002-P019) — device-specific data may have less validation

---

## 7. Security Implications — Can Firmware Be Injected?

### 7.1 Production (SIP Enabled)
**Very difficult.** Three-layer validation:
- IMG4 manifest is device-locked (nonce + ECID)
- IOFileValidation checks content SHA against trusted list
- Chip itself validates received images

Firmware injection would require:
1. Compromising the IMG4 signing infrastructure, OR
2. Finding a bug in the chip's image parser (before validation), OR
3. Using the register R/W interface to alter chip behavior post-boot

### 7.2 Research Mode (SIP Disabled)
**Potentially possible.** With SIP disabled:
- `iofilevalidation.debug.csr-access` may relax file validation
- `insecure.im4m` manifests exist for this device (j813ap)
- The `iofilevalidation.skip-key-sha` option could bypass key validation

Research approach:
1. Check if `insecure.im4m` is honored when secure boot is "reduced security"
2. Test IOFileValidation behavior with `csr-access` override
3. Attempt register R/W via BootUserClient to understand chip state
4. Analyze `ftab.bin` parser in chip bootloader for memory corruption

### 7.3 BootUserClient as Attack Surface

The BootUserClient exposes:
- `sendImage` — firmware delivery
- `readRegister` / `writeRegister` — named register access
- `open` / `close` / `cancelOpen` — session management

If the entitlement gate (`com.apple.driver.centauri.publish`) can be bypassed or if a helper daemon has it, these primitives enable:
- Reading chip state/configuration
- Writing registers to alter chip behavior
- Sending crafted firmware images (if validation can be bypassed)

### 7.4 ftab.bin as Fuzzing Target

The 47-section ftab.bin is parsed by the chip's bootloader firmware. Each section has a different format. Fuzzing opportunities:
- Malformed section headers (tag, offset, size)
- Truncated sections
- Overlapping sections
- Invalid section content
- Out-of-bounds size values

The chip bootloader runs in a constrained environment and likely has limited memory safety protections.

---

## 8. Open Questions

1. **Which execution stages correspond to which ftab.bin sections?** The stage-to-section mapping would reveal the order firmware is loaded and which sections are loaded before validation is active.

2. **What is the `crta` section?** At 27KB, it may contain certificates or crypto material used for chip-side validation. Understanding this section could reveal the chip's trust model.

3. **Are the P002-P019 calibration sections validated with the same rigor?** Device-specific calibration data is often less scrutinized.

4. **Can the BootUserClient be accessed without the publish entitlement?** Testing required.

5. **What does `insecure.im4m` actually allow?** Testing with reduced security boot policy needed.

6. **Does the `bver` section (66 bytes) contain a parseable version string?** This would identify the firmware version.

---

## Appendix A: File Inventory

### Firmware Files
```
Preboot/.../usr/standalone/firmware/Centauri/
  ftab.bin                    34,436,312 bytes  (firmware payload)
  centauri.j813ap.im4m             7,772 bytes  (production manifest - THIS DEVICE)
  centauri.j813ap.dev.im4m         7,772 bytes  (dev manifest)
  centauri.j813ap.insecure.im4m    7,772 bytes  (insecure manifest)
  centauri.j815ap.im4m             7,772 bytes  (another Mac)
  centauri.j714cap.im4m            7,772 bytes  (another device)
  centauri.j714sap.im4m            7,772 bytes  (another device)
  centauri.j716cap.im4m            7,772 bytes  (another device)
  centauri.j716sap.im4m            7,772 bytes  (another device)
  + dev and insecure variants for each
```

### Driver Extensions
```
/System/Library/DriverExtensions/
  AppleCentauriControl.dext/     (PCI base driver + boot)
  AppleCentauriAlpha.dext/       (WiFi subsystem)
  AppleCentauriBeta.dext/        (BT subsystem)
```

### DriverKit Frameworks (in shared cache)
```
/System/DriverKit/System/Library/PrivateFrameworks/
  CentauriControl.framework/
  CentauriAlpha.framework/
  CentauriBeta.framework/
  CentauriManager.framework/
  CentauriDebug.framework/
  AirshipCentauriHelperServices.framework/
```

### Source References (from debug symbols)
```
AppleCentauri_driverkit/CentauriSubsystem/CentauriSubsystem.cpp
AppleCentauri_driverkit/CentauriSubsystem/CentauriSubsystemUserClient.cpp
```

### Appendix B: UserClient Map

| UserClient | Parent | Purpose |
|------------|--------|---------|
| CentauriControlUserClient | CentauriControl | Chip management |
| AirshipCentauriHelperBootUserClient | CentauriControl | Firmware loading |
| AirshipCentauriHelperInterfaceUserClient | CentauriControl/Alpha | Interface control |
| AirshipCentauriHelperMemregionUserClient | CentauriControl/Alpha | Memory region access |
| AirshipCentauriHelperTimesyncUserClient | CentauriControl/Alpha | Time synchronization |
| AppleWLANCLIUserClient | CentauriAlpha | WiFi CLI |
| AppleWLANVendorUserClient | CentauriAlpha | Vendor extensions |
| AppleWLANWDUserClient | CentauriAlpha | Wireless diagnostics |
| IO80211APIUserClient | CentauriAlpha | 802.11 API |
| CCDataPipeUserClient | Various | CoreCapture data |
| CCLogPipeUserClient | Various | CoreCapture logs |
