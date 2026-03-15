# accessoryupdaterd Bless/Mount Invocation Path Analysis

**Date:** 2026-03-14
**Phase:** 28.4 — UARP Bless Path Reverse Engineering
**Target:** accessoryupdaterd + ThunderboltAccessoryUpdaterService
**Risk Level:** HIGH — unsandboxed bless/mount execution from daemon with 10+ accessible XPC endpoints

## Executive Summary

accessoryupdaterd invokes `/usr/sbin/bless` via NSTask with `no-sandbox` enforcement. The bless arguments include firmware paths and device identifiers that originate from firmware metadata (Config.plist) and XPC message flow. The Thunderbolt firmware update XPC service constructs bless arguments that include EFI flasher paths, firmware payloads, and NVRAM settings. While the arguments appear to come from pre-packaged Config.plist data rather than direct XPC message content, the NVRAM write path (tbt-options=4) and the sheer number of accessible XPC endpoints (10 of 11 tested) present significant attack surface.

## 1. Binary Location and Architecture

**Main daemon:**
```
/System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/Support/accessoryupdaterd
  - Universal binary: x86_64 + arm64e
  - Size: 3.4MB
  - Runs as: _accessoryupdater user/group
  - Linked frameworks: AppleFirmwareUpdate, DiskImages, CoreUARP, IOKit, MobileAccessoryUpdater
```

**XPC Services (11 bundled):**
```
/System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/XPCServices/
  - ThunderboltAccessoryUpdaterService.xpc  (595KB — contains bless code)
  - UARPUpdaterServiceAFU.xpc
  - UARPUpdaterServiceDisplay.xpc
  - UARPUpdaterServiceHID.xpc
  - UARPUpdaterServiceLegacyAudio.xpc
  - UARPUpdaterServiceUSBPD.xpc
  - USBCAccessoryUpdaterService.xpc
  - GenericKextUpdaterService.xpc
  - AppleSTDP2700BootstrapService.xpc
  - EAUpdaterService.xpc
  - StandaloneHIDAudService.xpc
```

## 2. Bless Invocation Path (Disassembly Confirmed)

### 2.1 BlessUpdateArguments (ThunderboltAccessoryUpdaterService)

Reconstructed from disassembly at `0x100002ae3`:

```objc
- (NSArray *)BlessUpdateArguments {
    NSMutableArray *args = [NSMutableArray new];
    [args addObject:@"/usr/sbin/bless"];
    [args addObject:@"--nextonly"];
    [args addObject:@"-mount"];
    [args addObject:@"/"];
    [args addObject:@"-firmware"];
    [args addObject:firmwarePath];       // from _hardwareProperties or Config.plist
    [args addObject:@"-payload"];
    [args addObject:payloadPath];        // EFI flasher payload data
    [args addObject:@"-options"];

    // Options array built separately:
    NSMutableArray *options = [NSMutableArray arrayWithCapacity:16];
    [options addObject:@"-g"];           // legacy boot mode
    [options addObject:@"-o"];           // output
    [options addObject:@"-u"];           // USB mode?

    // UID from _hardwareProperties["UID"]
    NSNumber *uid = _hardwareProperties[@"UID"];
    // ... formats UID into options string
    return args;
}
```

**Key bless arguments:**
- `--nextonly` — bless only for next boot (single-shot)
- `-mount /` — target the root volume
- `-firmware <path>` — EFI firmware flasher (e.g., ThorUtil.efi, SmcFlasher.efi)
- `-payload <path>` — firmware payload data
- `-options` — additional device-specific options including `-g`, `-o`, `-u`

### 2.2 BlessResetArguments (ThunderboltAccessoryUpdaterService)

Reconstructed from disassembly at `0x100002ff3`:

```objc
- (NSArray *)BlessResetArgumentsWithRemoteReset:(BOOL)remote {
    NSMutableArray *args = [NSMutableArray new];
    [args addObject:@"/usr/sbin/bless"];
    [args addObject:@"--nextonly"];
    [args addObject:@"-mount"];
    [args addObject:@"/"];
    [args addObject:@"-firmware"];
    [args addObject:firmwarePath];
    [args addObject:@"-options"];

    NSMutableArray *options = [NSMutableArray arrayWithCapacity:16];
    [options addObject:@"-g"];
    [options addObject:@"-o"];
    [options addObject:@"-aceReset"];    // ACE (Access Controller Engine) reset
    [options addObject:@"-noreset"];     // prevent immediate reset
    // ... UID and routing info ...
    return args;
}
```

### 2.3 callBless (main daemon — accessoryupdaterd)

The main daemon's `callBless:` method at `0x100046f40`:
1. Receives BlessData object from handleBlessRequest:
2. Invokes `[self callBless:blessData]` via NSTask
3. Logs: `"Running bless: %@ (%@)"` and `"Completed bless=%@ ret=%d"`
4. BlessData persists to `/var/run/fudBlessRequestsList` (survives daemon restart)

### 2.4 Execution Mechanism

- **NSTask** (confirmed via symbol table: `_OBJC_CLASS_$_NSTask`)
- `launchedTaskWithLaunchPath:arguments:` pattern
- Runs with **no sandbox enforcement** (per Phase 28.3 sandbox profile)
- Daemon runs as `_accessoryupdater` user (not root), but bless itself is setuid

## 3. NVRAM Write Path (tbt-options)

### 3.1 Config.plist Analysis

The Thunderbolt Config.plist at:
```
.../ThunderboltAccessoryUpdaterService.xpc/Contents/Resources/Mac-27AD2F918AE68F61/Config.plist
```

Contains 13 device entries, each with:
```json
{
    "SetNVRAM": {"tbt-options": 4},
    "ClearNVRAM": ["ThorUpdateResult"],
    "Priority": 500,
    "Reboot Requirements": "Optional",
    "Firmware": "Mac-0x0010-B2_2.93.0.17-C1_63.3.bin"
}
```

### 3.2 NVRAM Write Code Path (Disassembly at 0x10000414d)

```objc
// SetNVRAM path:
NSDictionary *nvramDict = @{@"tbt-options": @(4)};
outDict[@"SetNVRAM"] = nvramDict;

// ClearNVRAM path:
NSArray *clearKeys = @[@"ThorUpdateResult"];
outDict[@"ClearNVRAM"] = clearKeys;
```

The NVRAM access uses:
- `IODeviceTree:/options` — standard NVRAM access via IORegistry
- `IORegistryEntrySetCFProperty` — writes the value
- `IONVRAM-DELETE-PROPERTY` — for clearing

### 3.3 tbt-options Purpose

- **tbt-options=4** signals the EFI firmware that a Thunderbolt firmware update is pending
- On next boot, EFI reads tbt-options, finds the blessed firmware, flashes it to the Thunderbolt controller
- After flashing, `ThorUpdateResult` is set in NVRAM with the result status
- The value is hardcoded to 4 in Config.plist — not controllable via XPC

### 3.4 NVRAM Validation

The tbt-options value comes from the bundled Config.plist, not from XPC messages. However:
- The daemon has the IOKit entitlement to write NVRAM
- No runtime validation on the value beyond what Config.plist specifies
- `tbtupdater_forceIntelEFIUpdate` boot-arg can force the EFI update flow

## 4. XPC Message Flow to Bless

### 4.1 Flow Reconstruction

```
XPC client message
    → accessoryupdaterd (Mach service)
    → UARPManagerAUD handles XPC stream event
    → FudStateMachine performs state transitions:
        1. bootstrapWithOptions:     — initialize plugin
        2. findFirmwareWithOptions:  — locate firmware (local or remote)
        3. downloadFirmwareWithOptions: — download from Pallas/MobileAsset
        4. prepareFirmwareWithOptions:  — validate, personalize
        5. applyFirmwareWithOptions:    — flash or queue bless
    → ThunderboltAccessoryFirmwareUpdater.prepareFirmwareWithOptions:
        → Builds BlessData (BlessUpdateArguments / BlessResetArguments)
        → Writes to /var/run/fudBlessRequestsList
    → handleBlessRequests: reads the list
    → callBless: executes NSTask with /usr/sbin/bless
```

### 4.2 Can XPC Messages Influence Bless Arguments?

**Firmware path:** Comes from Config.plist bundled in the XPC service, matched against hardware. NOT from XPC message content.

**Flasher path:** `ThorUtil.efi` or `SmcFlasher.efi` — hardcoded in the service bundle.

**Device identifiers:** Matched from IOKit hardware properties (Port Silicon Device ID, Ridge Silicon Device ID, etc.) — NOT from XPC.

**However, the staging/download path is interesting:**
- Firmware is downloaded to a UARP cache directory
- The path is constructed from accessory metadata
- `_dropboxFirmwarePath` and `/AppleInternal/FirmwareUpdates/Thunderbolt` are alternate paths
- If `/AppleInternal/` exists (dev machines), firmware can be loaded from there

## 5. XPC Endpoint Accessibility (Probe Results)

### 5.1 Endpoints Accessible from Unprivileged User

| Endpoint | Daemon | NSXPC | Raw XPC | Notes |
|----------|--------|-------|---------|-------|
| com.apple.accessoryupdater.observer | accessoryupdaterd | ALIVE | OK (no reply) | Observer registration endpoint |
| com.apple.accessories.hid | accessoryd | ALIVE | OK (no reply) | HID accessory communication |
| com.apple.TrustedAccessory.XPC | tracd | ALIVE | OK (no reply) | Trust state management |
| com.apple.uarppersonalization.btleserver | BTServer.le | ALIVE | OK (no reply) | BLE personalization |
| com.apple.accessoryupdater.uarp | accessoryupdaterd | ALIVE | INTERRUPTED | Main UARP manager |
| com.apple.MobileAccessoryUpdater | accessoryupdaterd | ALIVE | INTERRUPTED | Legacy default interface |
| com.apple.MobileAccessoryUpdater.defaultClient | accessoryupdaterd | ALIVE | INTERRUPTED | Default client interface |
| com.apple.uarppersonalization | accessoryupdaterd | ALIVE | INTERRUPTED | Personalization service |
| com.apple.accessoryupdater.uarp.standaloneCommandListener | accessoryupdaterd | ALIVE | INTERRUPTED | Standalone commands |
| com.apple.accessoryupdater.launchauhelper | accessoryupdaterd | ALIVE | INTERRUPTED | Helper launcher |

### 5.2 Endpoint Requiring Entitlement

| Endpoint | Result |
|----------|--------|
| com.apple.accessoryupdater.launchauhelper.entitled | CONNECTION_INVALID (rejected) |

### 5.3 Key Findings

- **10 of 11 endpoints accept unprivileged connections** via NSXPC
- Raw XPC messages to accessoryupdaterd services cause CONNECTION_INTERRUPTED (daemon kills connection for malformed messages)
- The 4 "primary" endpoints (observer, hid, btleserver, TrustedAccessory) accept raw XPC connections without interruption — they wait for properly formatted messages
- Only `launchauhelper.entitled` requires an entitlement

## 6. Command Injection Assessment

### 6.1 Bless Arguments

**Low risk for direct injection.** The bless arguments are constructed from:
1. Hardcoded strings (`/usr/sbin/bless`, `--nextonly`, `-mount`, `/`)
2. Config.plist bundled firmware paths (signed, part of OS image)
3. Hardware properties read via IOKit

No XPC message content flows directly into bless arguments.

### 6.2 Firmware Path Manipulation

**Moderate risk via crafted USB accessories:**
- `_dropboxFirmwarePath` suggests a pre-staged firmware path
- The UARP download path includes accessory metadata (model number, version)
- If a crafted USB/Thunderbolt accessory can influence the model number or firmware filename used in path construction, it might control where firmware is read from
- Path construction: `%@/fud_uarp_db_state_%@.txt` uses accessory identifier

### 6.3 NVRAM Values

**Low risk.** tbt-options value is hardcoded to 4 in Config.plist. The daemon's `setNVRAM` reads from Config.plist, not from XPC messages.

### 6.4 USB Accessory Metadata Attack Vector

The most promising injection vector is NOT through XPC messages but through **malicious USB/Thunderbolt accessory metadata**:
1. Accessory connects and presents device model/vendor IDs
2. These are matched against Config.plist entries
3. If no match, the firmware update path is skipped
4. But if Device Model ID can influence path construction or the matching logic has off-by-one issues, a crafted accessory could potentially trigger unexpected bless behavior

## 7. Attack Surface Summary

### High Priority
1. **10 accessible XPC endpoints** — none of the accessoryupdaterd services require entitlements for connection
2. **Observer endpoint** — can potentially register for firmware update notifications, leak accessory information
3. **NSTask bless execution without sandbox** — if any code path allows controlling arguments

### Medium Priority
4. **Firmware staging path** — if accessory metadata controls filesystem paths
5. **BlessData persistence** — `/var/run/fudBlessRequestsList` survives daemon restarts
6. **UARP personalization flow** — complex multi-step process with TSS server interaction

### Lower Priority
7. **tbt-options NVRAM** — hardcoded value, but daemon has write capability
8. **Config.plist matching** — hardware-gated, requires physical device

## 8. Recommendations for Further Research

1. **Craft NSXPC messages** matching UARPManagerListener protocol methods:
   - `addAccessoryID:assetID:sandboxExtensionToken:reply:`
   - `checkForUpdate:reply:`
   - `getSupportedAccessories:reply:`
   - `downloadFirmwareForAccessoryID:assetID:userIntent:reply:`
2. **Test observer registration** — register as observer via `addObserver:withEndpoint:` to passively monitor firmware updates
3. **Test TrustedAccessory queries** — tracd accepts connections, need to map its XPC protocol
4. **Analyze path construction** in `generateUARPCacheFilePath` and `uarpAccessoryPath` methods
5. **Test with crafted Thunderbolt device** using Tigard/Bus Pirate to inject malicious device metadata
