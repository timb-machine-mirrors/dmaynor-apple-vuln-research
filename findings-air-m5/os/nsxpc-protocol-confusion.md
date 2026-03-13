# Air M5: NSXPC Protocol Confusion Testing

**Date:** 2026-03-13
**Severity:** LOW — No exploitable differential behavior found
**Target:** MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
**Tools:** `tools/custom/air-m5-fuzzing/nsxpc_confusion`

## Summary

Tested 29 high-value XPC services with 7 different message formats to determine if NSXPC protocol confusion (sending raw XPC messages formatted like internal NSXPC protocol messages) produces different behavior than plain XPC. **No service showed differential behavior.** All services handle messages at the raw XPC layer, making NSXPC protocol confusion ineffective as an attack vector.

## Methodology

7 probe types were used against each service:

| Probe | Description | Goal |
|-------|------------|------|
| `empty_dict` | Empty XPC dictionary (baseline) | Establish normal response |
| `nsxpc_skeleton` | NSXPC keys: selector="ping", sequence=1, proxy=0 | Trigger NSXPC message handler |
| `nsxpc_invalid_sel` | selector="AAAA", proxy=999 | Trigger bad selector handling |
| `nsxpc_null_args` | Empty data in args key | NULL deref in argument parsing |
| `nsxpc_bogus_archive` | Fake bplist00 data in args | Trigger NSKeyedUnarchiver crash |
| `nsxpc_huge_proxy` | proxy=0xFFFFFFFFFFFFFFFF | Integer overflow / OOB index |
| `nsxpc_interface` | interface="NSObject" | Interface type confusion |

## Results

### No Differential Behavior (29/29 services)

Every tested service returns the **identical response** for all 7 probe types. The NSXPC-specific keys (`s`, `sequence`, `p`, `f`, `a`, `i`) are completely ignored by every service.

This means one of:
1. **Services use raw XPC** — they read only their expected keys, ignoring NSXPC internal keys
2. **Validation occurs before NSXPC layer** — entitlement/connection checks reject before message parsing
3. **Swift Codable layer** — services using `_CodableBody` pattern serialize at a higher layer than NSXPC

### Service Response Categories

**Error code only (static):**
- `com.apple.authd` → `_status: -60005` (all 7 probes identical)
- `com.apple.security.syspolicy` → `error: -67048`
- `com.apple.security.translocation` → `error: 22` (EINVAL)
- `com.apple.fairplaydeviceidentityd` → `status: -44669`
- `com.apple.logd.admin` → `errorcode: 1`
- `com.apple.ecosystem.processreporter` → `result: 8`
- `com.apple.nehelper` → `result-code: 22` (EINVAL)
- `com.apple.pcapd-local` → `status: -1`
- `com.apple.mobileassetd.v2` → `Result: 3`
- `com.apple.analyticsd` → `error: "not entitled"`

**Structured error responses (static):**
- `com.apple.securityd.systemkeychain` → `error.userinfo` (binary data, same every time)
- `com.apple.securityd.xpc` → `error.userinfo` (same pattern)
- `com.apple.containermanagerd` → `ReplyErrorExtended.ErrorType` (same every time)
- `com.apple.containermanagerd.system` → same pattern
- `com.apple.bluetooth.xpc` → `errO.errC` (error object)
- `com.apple.cfprefsd.daemon` → `CFPreferencesErrorType: 1, CFPreferencesErrorDescription`
- `com.apple.mDNSResponder.control` → `id: 0, error: -6707`

**Boolean/status responses (static):**
- `com.apple.tailspind` → `tailspin_succeeded: false`
- `com.apple.bluetooth.BTPacketLogger` → `RequiresAuth: true`

**Codable body responses (static):**
- `com.apple.diagnosticservicesd` → `_CodableBody` 68 bytes (contains "failure")
- `com.apple.modelmanager` → `_CodableBody` 297 bytes (contains "ip" — ML model state)
- `com.apple.ProactiveSummarization.server` → `_CodableBody` 97 bytes (contains "error")
- `com.apple.omniSearch.search` → `_CodableBody` 34 bytes (contains "invalidRequ...")
- `com.apple.omniSearch.personalSearch` → same 34 bytes
- `com.apple.siriactionsd.xpc` → `_CodableBody` 212 bytes (contains "error")

**Dynamic per-message responses:**
- `com.apple.backupd.xpc` → `com.apple.TimeMachine.XPC.ResponseToken` — **unique 36-char UUID per message**
  - Each probe type gets a different UUID (e.g., "140C...", "31AA...", "F8A8...", "D254...")
  - This is a minor info disclosure: unprivileged process can oracle UUID generation timing
  - Response tokens appear to be session/request identifiers generated server-side

**Crash on all probes (3 services):**
- `com.apple.siriinferenced` — 7/7 CRASHED
- `com.apple.siri.context.service` — 7/7 CRASHED
- `com.apple.siriknowledged` — 7/7 CRASHED
- No NSXPC format avoids the crash — bug is in connection/message receipt, not content parsing

## Security Implications

### Positive Finding: NSXPC Protocol Confusion Is Not Viable
All tested services handle messages at the raw XPC dictionary layer and never reach NSXPC internal parsing. This means:
- You cannot trigger NSKeyedUnarchiver deserialization bugs via raw XPC
- NSXPC proxy number is not used as an array index (no OOB)
- NSXPC selector dispatch doesn't occur (no method confusion)
- Bogus bplist data is not parsed

### Minor Finding: backupd Token Generation Oracle
`com.apple.backupd.xpc` generates unique UUIDs per request. Low severity — no sensitive data leaked, but demonstrates the service processes each message fully (allocates a session) before rejecting.

### Confirmed: Siri Crashes Are Pre-Content
All 3 Siri crashers die on every message format, confirming the crash occurs during connection setup or initial message receipt — before any content is inspected. This is consistent with the Phase 9.1 finding.

## Comparison with Neo

These services exist on both platforms. The NSXPC protocol confusion results should be identical since:
- Same daemon binaries (system services)
- Same XPC message handling code
- NSXPC layer is framework-level, not platform-specific

## Next Steps

1. NSXPC confusion is a dead end — no further investment recommended
2. Focus on services that use raw XPC with known message keys (e.g., backupd needs `com.apple.TimeMachine.XPC.*` keys)
3. The `_CodableBody` services (Swift Codable) need proper request types — worth RE'ing the Codable protocol
