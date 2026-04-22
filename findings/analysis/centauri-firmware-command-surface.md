# Centauri Framework Firmware Command Surface Analysis

**Date:** 2026-04-22
**Target:** MacBook Neo (A18 Pro, MT7932) and MacBook Air M5 (Centauri N1)
**Component:** Centauri.framework + centaurid XPC service
**Binary:** `/System/Library/PrivateFrameworks/Centauri.framework/Versions/A/Centauri` (in dyld shared cache)
**Daemon:** `/usr/libexec/centaurid` (632KB, arm64e)

---

## Executive Summary

Centauri.framework is a thin XPC client library that talks to `centaurid` via `com.apple.centaurid.xpc`. All four target exports (CENSendRawCommand, CENSendShellCommand, CENGetSiKPublicKey, CENRebootIntoLowPowerMode) are XPC proxy calls to centaurid, which then forwards commands to the coprocessor via CentauriController.framework and IOKit UserClients.

**Key findings:**
1. `CENSendRawCommand` uses a GID/OID command addressing scheme with NSData payload -- potentially 65,536 distinct firmware commands
2. `CENSendShellCommand` sends arbitrary NSString commands to the coprocessor firmware shell
3. `CENGetSiKPublicKey` extracts the Silicon Identification Key -- centaurid has `com.apple.keystore.sik.access`
4. The XPC service IS entitlement-gated (`"not entitled"` rejection in centaurid)
5. The Centauri.framework binary is **byte-identical** between Neo and Air -- same shared cache image
6. centaurid has `com.apple.developer.driverkit.userclient-access` for `com.apple.driver.AppleCentauriControl`

---

## 1. Architecture

```
Caller (e.g., wifid, bluetoothd, diagnostic tool)
  |
  | CENSendRawCommand() / CENSendShellCommand() / etc.
  v
Centauri.framework (thin XPC client, no IOKit)
  |
  | NSXPCConnection -> "com.apple.centaurid.xpc"
  v
centaurid (/usr/libexec/centaurid)
  |  Entitlement check: "not entitled" rejection
  |  XPCServer class implements CENXPCServerProtocol
  |
  | CentauriController.framework (IOKit, C++)
  v
IOKit UserClient -> AppleCentauriControl.dext
  |
  | PCI BAR MMIO / ACIPC protocol
  v
MT7932 (Neo) or Centauri N1 (Air) coprocessor firmware
```

### Dependency Chain
- **Centauri.framework** -> Foundation, libobjc, libSystem, CoreFoundation (NO IOKit)
- **CentauriController.framework** -> IOKit, CoreFoundation, libc++, libSystem
- **centaurid** -> Both frameworks + CentauriBooter, CentauriDiagnostic, AirshipCentauriHelper, etc.

---

## 2. XPC Protocol: CENXPCServerProtocol

The XPC service name is `com.apple.centaurid.xpc`, hosted by centaurid as an NSXPCListener.

### Complete Method Signatures (decoded from ObjC type encodings)

| Method | Signature | Returns |
|--------|-----------|---------|
| `helloCommand:` | `(void(^)(NSString*))reply` | Firmware identification string |
| `rawCommand:gid:oid:reply:` | `(NSData*)data gid:(uint8_t)gid oid:(uint8_t)oid reply:(void(^)(NSData*))reply` | Raw response bytes |
| `shellCommand:reply:` | `(NSString*)command reply:(void(^)(NSString*))reply` | Command output string |
| `getPowerStats:reply:` | `(BOOL)detailed reply:(void(^)(NSDictionary*))reply` | Power statistics dict |
| `getPMUFaultInfo:` | `(void(^)(NSDictionary*))reply` | PMU fault dictionary |
| `collectLogs:fatal:reply:` | `(NSString*)reason fatal:(BOOL)fatal reply:(void(^)(BOOL))reply` | Success/failure |
| `preflightQuery:` | `(void(^)(NSString*))reply` | Preflight status string |
| `rebootIntoLowPowerMode:debugMode:reply:` | `(NSData*)lpmData debugMode:(BOOL)debug reply:(void(^)(int64_t))reply` | Error code |
| `getSiKPublicKey:` | `(void(^)(NSData*))reply` | SiK public key bytes |
| `checkForNewPowerTables:` | `(void(^)(NSError*))reply` | Error or nil |
| `setPowerTableEvaluationReadinessForSession:client:ready:reply:` | `(NSString*)session client:(int64_t)client ready:(BOOL)ready reply:(void(^)(BOOL))reply` | Success |
| `castPowerTableVoteForSession:client:vote:reply:` | `(NSString*)session client:(int64_t)client vote:(BOOL)vote reply:(void(^)(BOOL))reply` | Success |

---

## 3. Detailed Export Analysis

### 3.1 CENSendRawCommand

**Prototype:** `CENSendRawCommand(NSData *payload, uint8_t gid, uint8_t oid, void(^reply)(NSData*))`

**XPC method:** `rawCommand:gid:oid:reply:`

**Protocol details from centaurid strings:**
- Format: `"gid %u, oid %u, payload %lu bytes"` -- GID/OID command addressing
- GID (Group ID) and OID (Operation ID) are `uint8_t` (type encoding `C` = unsigned char)
- This gives 256 groups x 256 operations = **65,536 possible firmware commands**
- Payload is arbitrary NSData bytes forwarded to the coprocessor

**Error conditions:**
- `"payload too large: %lu"` -- payload size validation exists
- `"received gid %u, expected %u"` -- response GID must match request
- `"received oid %u, expected %u"` -- response OID must match request  
- `"no response payload"` -- command got no response
- `"failed to allocate command buffer"` -- buffer allocation failure

**Internal path:** centaurid calls `sendCommand:gid:oid:` which allocates a command buffer and sends it through CentauriController's IOKit interface to the chip. The chip responds with a matching GID/OID and optional payload.

**Assessment:** This is the most powerful primitive. The GID/OID scheme is standard for MediaTek firmware command dispatch. With knowledge of valid GID/OID combinations, this provides direct firmware-level control. The command buffer format and valid GID/OID space need enumeration.

### 3.2 CENSendShellCommand

**Prototype:** `CENSendShellCommand(NSString *command, void(^reply)(NSString*))`

**XPC method:** `shellCommand:reply:`

**Protocol details:**
- Sends an NSString directly to the coprocessor firmware
- Returns an NSString response (command output)
- Log: `"data %lu bytes, debug mode %u"` -- tracks data size and debug mode flag
- The firmware has a text-based command shell/CLI

**Assessment:** This literally sends shell commands to the coprocessor's firmware CLI. On MediaTek chips, this typically provides access to debug/diagnostic commands, register dumps, memory reads, firmware state queries, and potentially configuration changes. The string-based interface means the command set could be enumerated by sending "help" or similar.

### 3.3 CENGetSiKPublicKey

**Prototype:** `CENGetSiKPublicKey(void(^reply)(NSData*))`

**XPC method:** `getSiKPublicKey:`

**Protocol details:**
- Returns raw NSData containing the Silicon Identification Key public key
- centaurid has entitlement: `com.apple.keystore.sik.access`
- centaurid also has `com.apple.security.iokit-user-client-class` including `AppleKeyStoreUserClient`

**Assessment:** SiK (Silicon Identification Key) is a device-unique cryptographic key burned into the silicon. The public portion identifies the specific chip. Access to this key could enable:
- Device fingerprinting/tracking
- Correlation with other Apple services that use SiK for attestation
- Understanding the trust chain for firmware attestation

The entitlement gating means unprivileged callers cannot retrieve this directly. However, the question is whether the XPC entitlement check can be bypassed or if other entitled clients (bluetoothd, wifid) can be confused into proxying the request.

### 3.4 CENRebootIntoLowPowerMode

**Prototype:** `CENRebootIntoLowPowerMode(NSData *lpmData, BOOL debugMode, void(^reply)(int64_t))`

**XPC method:** `rebootIntoLowPowerMode:debugMode:reply:`

**Protocol details:**
- First parameter is NSData (LPM configuration data), not a string
- Second parameter is BOOL debugMode -- **enables debug path during reboot**
- Returns int64_t error code
- centaurid logs: `"mode %@, lpmData %s"`
- centaurid checks: `"already in low power mode"`, `"starting up in low power mode"`
- Boot modes tracked: `bootMode`, `bootModeAsString:`
- Boot path: `bootInMode:lpmData:powerTablePaths:failureReason:`

**Async variant:** `CENRebootIntoLowPowerModeAsync` exists with the same parameters.

**Assessment:** This reboots the wireless coprocessor into a low-power mode with attacker-controlled configuration data. The `debugMode` boolean is particularly interesting -- it enables a debug boot path for the coprocessor. Combined with the `insecure.im4m` manifests found on the Air, this could potentially allow loading modified firmware during a debug-mode LPM reboot.

---

## 4. Access Control Analysis

### 4.1 centaurid Entitlements

```
com.apple.bluetooth.system = true
com.apple.developer.driverkit.userclient-access = ["com.apple.driver.AppleCentauriControl"]
com.apple.developer.hardened-process = true
com.apple.duet.activityscheduler.allow = true
com.apple.keystore.sik.access = true
com.apple.private.applecentaurimanager.user-access = true
com.apple.private.kernel.global-proc-info = true
com.apple.private.osanalytics.write-logs.allow = true
com.apple.security.iokit-user-client-class = [
    "IOUserUserClient",
    "AppleKeyStoreUserClient",
    "AppleCentauriManagerUserClient"
]
```

**Critical entitlements:**
- `driverkit.userclient-access` for AppleCentauriControl -- centaurid is the **sole authorized client** for the Centauri driver's UserClients
- `keystore.sik.access` -- can read the Silicon Identification Key from the Secure Enclave
- `applecentaurimanager.user-access` -- private access to CentauriManager
- `iokit-user-client-class` for AppleKeyStoreUserClient -- direct SEP key access

### 4.2 XPC Service Access Control

centaurid implements `listener:shouldAcceptNewConnection:` and calls `valueForEntitlement:` on connecting clients. Rejection message: `"not entitled"`.

**Known entitled clients:**
- `bluetoothd` -- has `com.apple.centaurid.xpc` in its mach-lookup entitlements
- `wifid` -- references centauri controller strings but no explicit centaurid.xpc entitlement found

### 4.3 LaunchDaemon Configuration

```xml
<key>MachServices</key>
<dict>
    <key>com.apple.centaurid.xpc</key>
    <true/>
</dict>
```

The service is registered as a Mach service. Access requires:
1. Mach port lookup rights (sandbox profile must allow)
2. Entitlement check in `shouldAcceptNewConnection:`

### 4.4 Attack Vectors for Access

| Vector | Feasibility | Notes |
|--------|-------------|-------|
| Direct XPC connection | Blocked | Entitlement check on connection |
| Via bluetoothd confused deputy | Medium | bluetoothd has centaurid.xpc access |
| Via wifid confused deputy | Medium | wifid interacts with centauri controller |
| SIP-disabled override | Possible | centaurid may relax checks with csrutil disabled |
| Diagnostic tools | Unknown | DiagnosticExtensions listed in centaurid strings |
| Root with entitlement injection | High | On research devices with SIP off |

---

## 5. Firmware Command Protocol: GID/OID Analysis

The GID/OID scheme is characteristic of MediaTek's firmware command interface. From centaurid's strings, the coprocessor has these subsystems:

| Subsystem | Description |
|-----------|-------------|
| CCPU | Central Control Processing Unit (main firmware CPU) |
| WiFiUMAC | WiFi Upper MAC |
| WiFiPHY2G | WiFi 2.4GHz PHY |
| WiFiPHY5G | WiFi 5GHz PHY |
| WiFiTX | WiFi transmit path |
| WiFiRX | WiFi receive path |
| WiFiLMAC | WiFi Lower MAC (common) |
| WiFiLMAC2G | WiFi Lower MAC 2.4GHz |
| WiFiLMAC5G | WiFi Lower MAC 5GHz |
| WiFiScan | WiFi scanning engine |
| BTMain | Bluetooth main controller |
| BTSecondary | Bluetooth secondary controller |
| BTScan | Bluetooth scanning |
| BTPHY2G | Bluetooth 2.4GHz PHY |
| BTPHY5G | Bluetooth 5GHz PHY |

Each subsystem likely has its own GID, with OIDs for specific operations (get stats, set config, debug dump, etc.).

### Firmware Assert/Capture Points

centaurid contains 50+ `CAPTURE_POINT_ASSERT_*` strings that reveal internal firmware error conditions. Notable ones:

- `CAPTURE_POINT_ASSERT_LC_CMD_IF_INVALID_COMMAND` -- command interface validation
- `CAPTURE_POINT_ASSERT_LC_CMD_INVALID_COMMAND` -- invalid command error
- `CAPTURE_POINT_ASSERT_NO_COMMAND_BUFFERS` -- command buffer exhaustion
- `CAPTURE_POINT_ASSERT_BLE_TIMED_CMD_INVALID_CMD` -- invalid BLE timed command
- `CAPTURE_POINT_ASSERT_IDMA_PUSH_DESTINATION_CMD_INVALID_CHANNEL` -- DMA channel error
- `CAPTURE_POINT_HCI_CMD_TRIGGER` -- HCI command trigger point
- `CAPTURE_POINT_WARNING_INFRA_CMD_DURATION_TOO_LONG` -- command timeout

These assert strings are the firmware's crash reporting identifiers. Each represents a code path that can be reached and potentially triggered.

---

## 6. Neo vs Air Comparison

### Centauri.framework Binary
**Identical.** Zero string differences between Neo (10.10.10.10) and Air (10.10.10.11). Same macOS 26.4.1 shared cache build. The framework is platform-agnostic -- it talks to whichever coprocessor is present via centaurid.

### Underlying Hardware Difference
| Property | Neo (A18 Pro) | Air (M5) |
|----------|--------------|----------|
| WiFi/BT chip | MediaTek MT7932 | Apple Centauri N1 (t2026) |
| PCI ID | 14c3:7932 | 106b:1901 |
| Driver | AppleSunriseWLAN | AppleCentauriControl |
| Firmware signing | Not observed | IMG4 per-device manifests |
| CENSendRawCommand | Routes to MT7932 connac3 | Routes to Centauri ACIPC |
| CENSendShellCommand | MT7932 debug CLI | Centauri firmware shell |

**Critical insight:** The same `CENSendRawCommand(data, gid, oid)` API dispatches to completely different firmware on each platform. On Neo, it reaches the MT7932's less-hardened command interface. On Air, it reaches Centauri's IMG4-validated firmware. **The Neo is the weaker target for raw command injection.**

---

## 7. Crash Log and Debug Paths

centaurid collects extensive crash/debug data:

### Crash Log Locations
```
/Library/Logs/CrashReporter/CoreCapture/
  Data/com.apple.driver.AppleCentauriControl/CoexFirmwareLogs
  Data/com.apple.driver.AppleCentauriAlpha/AlphaFirmwareLogs
  Data/com.apple.driver.AppleCentauriBeta/BetaFirmwareLogs
  Data/com.apple.driver.AppleCentauriManager/DriverLogs
  Data/com.apple.driver.AppleCentauriControl/DriverLogs
  Data/com.apple.driver.AppleCentauriControl/DebugDriverLogs
```

### Crash Log Formats
- `Crashlog.CTRL.bin` -- Control processor crash dump (binary)
- `Crashlog.WDMAInfo.txt` -- WDMA information
- `COEX.rta.bin` -- Coexistence runtime analysis
- `CTRL.regdump.bin` -- Control register dump
- `CTRL.sram.clientport.bin` -- SRAM client port dump
- `CTRL.sram.loadport.bin` -- SRAM load port dump
- `MemSwapWorkingCopy.bin` -- Memory swap state
- `CTRL.memswapptt.bin` -- Memory swap page table
- BT subsystem: `BT2G/BT5G/BTLPS/BTMAIN/BTS` dumps with dmem/imem/mxwrap/regdump/sram sections

### Debug Commands
- `abort_debug` -- triggers debug abort
- `BT_ABORT_DEBUG_INFO` -- BT abort debug info
- `BT_TCM_DEBUG_INFORMATION` -- BT TCM debug data
- `BT_TCM_DEBUG_MEMORY` -- BT TCM memory dump
- `AlwaysDumpBooterDiagnostics` -- force booter diagnostics
- `analytics_test_mode` -- enable test mode analytics
- `test mode enabled` log message

---

## 8. Research Recommendations

### Priority 1: Enumerate GID/OID command space on Neo
The MT7932 on Neo is the weaker target. Use CENSendRawCommand to systematically probe GID/OID combinations (0-255 x 0-255) with empty payloads. Log which combinations return responses vs errors. This maps the firmware's command surface.

### Priority 2: CENSendShellCommand on Neo
Send "help", "?", common CLI commands to the MT7932's firmware shell via CENSendShellCommand. The response will reveal available commands.

### Priority 3: CENSendHelloCommand for fingerprinting
Use CENSendHelloCommand to get firmware version strings from both Neo and Air. This identifies the exact firmware build.

### Priority 4: Crash log analysis
The crash dump files in `/Library/Logs/CrashReporter/CoreCapture/` contain register dumps, SRAM contents, and memory state. Analyze existing crash logs for information leakage.

### Priority 5: Confused deputy via bluetoothd
bluetoothd has `com.apple.centaurid.xpc` access. If bluetoothd can be manipulated (e.g., via crafted BLE packets or HCI commands) to make centaurid XPC calls with attacker-controlled parameters, this bypasses the entitlement gate.

### Priority 6: debugMode in CENRebootIntoLowPowerMode
The debugMode boolean in the LPM reboot path is a potentially powerful primitive. On a research device with SIP disabled, determine what the debug boot path enables.

---

## Raw Data Files

- Framework strings (Neo): `artifacts/framework-comparison/centauri-strings.txt`
- Framework strings (Air): `artifacts/framework-comparison/air-centauri-strings.txt`
- Controller strings: `artifacts/framework-comparison/centauri-controller-strings.txt`
- centaurid strings: `artifacts/framework-comparison/centaurid-strings.txt`
- Export lists: `artifacts/framework-comparison/Centauri-exports.txt`, `CentauriController-exports.txt`, `CentauriBooter-exports.txt`
- Dependencies: `artifacts/framework-comparison/Centauri-dependents.txt`, `centauri-deps.txt`
- Prior CentauriControl analysis: `artifacts/air-m5/centauri-control/centauri-control-analysis.md`
- Prior firmware loading analysis: `artifacts/air-m5/centauri-firmware/centauri-firmware-loading-analysis.md`
