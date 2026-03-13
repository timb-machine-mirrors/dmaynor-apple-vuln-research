# Air M5: XPC Edge Case Hunting — Comprehensive Results

**Date:** 2026-03-13
**Target:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Tools:** `xpc_sweep`, `nsxpc_confusion`, `xpc_hang_probe`, `xpc_data_extract`

## Summary

Four-phase XPC attack surface analysis:
1. **Mass sweep** — 2,404 services, categorized by response type
2. **NSXPC protocol confusion** — 7 probe types against 29 targets, no differential behavior
3. **Hang/DoS probe** — 15 critical timeout services, 15s timeout, 3 attempts each
4. **Deep data extraction** — Full reply decoding with hex dumps for 15 data-returning services

## Phase 1: Mass Sweep (2,404 services)

| Category | Count | % |
|----------|-------|---|
| CRASHED (CONNECTION_INTERRUPTED) | 1,497 | 62% |
| REPLIED with data | 86 | 3.6% |
| REPLIED empty | 9 | 0.4% |
| TIMEOUT (>4s) | 291 | 12% |
| INVALID (unreachable) | 521 | 22% |

## Phase 2: NSXPC Protocol Confusion

**Result: NOT VIABLE.** All 29 tested services return identical responses regardless of message format. NSXPC internal keys (selector, sequence, proxy, args, interface) are ignored. Services validate at the raw XPC layer.

See `findings-air-m5/os/nsxpc-protocol-confusion.md` for full details.

## Phase 3: Timeout Service Analysis

15 high-impact services probed with 15-second timeouts, 3 attempts each:

| Service | Behavior | Impact if DoS'd |
|---------|----------|-----------------|
| thermald | TIMEOUT ×3 | Thermal protection loss |
| coreaudiod | TIMEOUT ×3 | System audio loss |
| appleh13camerad | TIMEOUT ×3 | Camera unavailable |
| timesync.manager | TIMEOUT ×3 | Time sync disruption |
| timesync.ptp.manager | TIMEOUT ×3 | PTP clock disruption |
| server.bluetooth | TIMEOUT ×3 | Bluetooth service loss |
| cameracaptured | TIMEOUT ×3 | Camera capture loss |
| fairplayd | TIMEOUT ×3 | DRM validation failure |
| nfcd | TIMEOUT ×3 | NFC unavailable |
| alwaysonexclaves | TIMEOUT ×3 | Exclave services disruption |
| WirelessRadioManager | TIMEOUT ×3 | Radio management loss |
| musicd | TIMEOUT ×3 | Music playback |
| unfreed | TIMEOUT ×3 | Unknown daemon |
| lskdd | TIMEOUT ×3 | Unknown daemon |
| **taskgated** | **CRASHED ×3** (106ms) | Code signing validation |

**Assessment:** The TIMEOUT services silently drop unrecognized messages — this is proper security behavior. No crash, no data leak, no child process hang. The message queue acceptance means rapid-fire flooding could theoretically exhaust kernel message buffers, but this is a generic XPC concern, not service-specific.

**taskgated crash** (com.apple.taskgated) is notable: crashes on empty XPC message at 106ms, consistently. taskgated performs code signing validation — crashing it could delay or prevent app launches. Low severity since launchd restarts it.

## Phase 4: Deep Data Extraction

### Information Disclosure via Reply Data

**High-value findings:**

#### 1. modelmanager — Internal Class Hierarchy Leak
```
ipcError: valueNotFound(ModelManagerServices.TaskCancellableMessage
  <ModelManagerServices.ModelXPCRequest>,
  Swift.DecodingError.Context(codingPath: [],
    debugDescription: "Received message from a process running old XPC coder",
    underlyingError: nil))
```
- Leaks: Swift module name (`ModelManagerServices`), internal class names (`TaskCancellableMessage`, `ModelXPCRequest`), error handling patterns
- Tells attacker: service uses Swift Codable XPC, expects `ModelXPCRequest` type

#### 2. siriactionsd.xpc — VoiceShortcuts Internal Error
```
error._0.errorCode: 3
error._0.errorDomain: "VoiceShortcuts.VCDaemonXPCServer.DaemonError"
error._0.localizedDescription: "Failed to decode request"
```
- Leaks: Swift module/class hierarchy, error taxonomy
- Tells attacker: `VCDaemonXPCServer` class name, expects decodable request format

#### 3. securityd / securityd.systemkeychain — NSCoding Error
```
error.domain: "NSOSStatusErrorDomain"
error.code: -50
error.userinfo.NSDescription: "no object for key query"
error.userinfo.numberOfErrorsDeep: 0
```
- **Critical info**: expects XPC message with key "query"
- Error -50 = `errSecParam` (Security framework parameter error)
- Tells attacker: send message with "query" key to reach deeper code paths

#### 4. bluetooth.xpc — CoreBluetooth Error
```
errO.errC: -6705
errO.errD: "CBErrorDomain"
errO.errM: "No message type"
```
- Tells attacker: expects a "message type" field in XPC dict
- Error domain confirms CoreBluetooth XPC protocol

#### 5. backupd.xpc — Session Token Oracle
```
com.apple.TimeMachine.XPC.ResponseToken: "A82C0E2C-6930-403E-8540-D08EDF54BB8A"
ResultCode: 2000
```
- Generates unique UUID per message from unprivileged
- Session tokens could be used in replay attacks if intercepted
- ResultCode 2000 is Time Machine-specific error

#### 6. containermanagerd — Detailed Error Taxonomy
```
ReplyErrorExtended.ErrorType: 72
ReplyErrorExtended.ErrorCategory: 3
ReplyErrorExtended.ErrorPOSIXErrno: 0
ReplyCacheable: true
```
- ErrorType 72, Category 3 reveals internal error classification
- `ReplyCacheable: true` hints at caching behavior exploitable for replay

#### 7. diagnosticservicesd — Entitlement Check Bypass Hint
```
failure._0: "Missing entitlement"
```
- Service checks entitlement but responds with data instead of rejecting connection
- The check happens at message-processing time, not connection time

### Services with Clean Error Handling (Low Value)

| Service | Response | Assessment |
|---------|----------|------------|
| authd | `_status: -60005` | Clean error code only |
| security.syspolicy | `error: -67048` | Clean error code |
| security.translocation | `error: 22 (EINVAL)` | Clean |
| fairplaydeviceidentityd | `status: -44669` | Clean |
| logd.admin | `errorcode: 1` | Clean |
| ecosystem.processreporter | `result: 8` | Clean |
| nehelper | `result-code: 22` | Clean |
| pcapd-local | `status: -1` | Clean |
| mobileassetd.v2 | `Result: 3` | Clean |
| analyticsd | `error: "not entitled"` | Clean |
| cfprefsd.daemon | `CFPreferencesErrorDescription` | Clean |
| tailspind | `tailspin_succeeded: false` | Clean |
| BTPacketLogger | `RequiresAuth: true` | Clean |
| omniSearch (4 svc) | `invalidRequest` | Clean |
| ProactiveSummarization | `"data missing"` | Clean |
| spotlight (3 svc) | `status: -1` | Clean |

## Cross-Reference: _CodableBody Protocol

Services using Swift Codable XPC (_CodableBody in response):
- `com.apple.modelmanager` (297 bytes)
- `com.apple.siriactionsd.xpc` (212 bytes)
- `com.apple.ProactiveSummarization.server` (97 bytes)
- `com.apple.diagnosticservicesd` (68 bytes)
- `com.apple.omniSearch.search` (34 bytes)
- `com.apple.omniSearch.personalSearch` (34 bytes)
- `com.apple.omniSearch.answerSynthesis` (34 bytes)
- `com.apple.omniSearch.echo` (34 bytes)

All share the same `_CodableCoderVersion: 1` and `_CodableIsSync: false` metadata.

The CodableBody binary format appears to be:
```
13 0A 11 <name_len> <padding> <name_string> 00 <type_tag> ...
```
Where type_tag `14` = nested struct, `03` = string, `06` = int, `11` = field name.

## Security Assessment

### Actionable Findings

1. **securityd expects "query" key** — Sending properly formatted query messages could probe the keychain query interface from unprivileged
2. **bluetooth.xpc expects "message type"** — Known message types could reach CoreBluetooth command handlers
3. **modelmanager leaks class hierarchy** — Aids targeted fuzzing of ML model management XPC
4. **taskgated crashes on empty message** — Potential code signing validation DoS (launchd restarts mitigate)
5. **3 Siri services crash on all formats** — Confirmed pre-content crash, sustained DoS possible

### Non-Actionable Findings

1. NSXPC protocol confusion — dead end, all services handle at raw XPC layer
2. Timeout services — proper behavior (silent drop), no crash or leak
3. Most data-returning services — only return error codes, no sensitive data
4. CodableBody services — all return error descriptions, no state leakage

## Comparison with Neo

All tested services exist on both platforms with same binaries. Results should be identical:
- Same crash behavior (Siri services, taskgated)
- Same data responses (securityd, bluetooth.xpc, etc.)
- Same timeout behavior (thermald, coreaudiod, etc.)
- Same NSXPC non-vulnerability

The XPC attack surface is OS-level, not hardware-specific.
