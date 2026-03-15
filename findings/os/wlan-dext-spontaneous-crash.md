# AppleSunriseWLAN DEXT Spontaneous Crash — IORPC Assertion Failure

## Date: 2026-03-15 (discovered in diagnostic reports)
## Crash Date: 2026-03-14 18:00:11 -0400

## Summary

The MediaTek MT7932 WiFi DriverKit extension (`com.apple.AppleSunriseWLAN`) crashed with SIGABRT due to an assertion failure in `OSMetaClassBase::Invoke(IORPC)` while processing a message on the `IO80211APIUserClient-Default` dispatch queue. This crash was **not triggered by our research tools** — it occurred spontaneously during normal WiFi operation.

## Key Details

| Field | Value |
|-------|-------|
| Process | com.apple.AppleSunriseWLAN (PID 514) |
| Exception | EXC_CRASH / SIGABRT |
| Cause | `__assert_rtn` → `panic` → `OSMetaClassBase::Invoke(IORPC)` assertion |
| Queue | IO80211APIUserClient-Default |
| Running since | 2026-03-13 15:15:04 (~27 hours before crash) |
| Binary | /System/Library/DriverExtensions/com.apple.AppleSunriseWLAN.dext/ |
| Binary size | 4.75 MB |
| Thread count | 14 at crash |
| SIP | Enabled |

## Crash Stack (Faulting Thread 8, ID 470653)

```
#0: __pthread_kill+8
#1: pthread_kill+268
#2: abort+124
#3: panic+236
#4: __assert_rtn+88
#5: OSMetaClassBase::Invoke(IORPC) (.cold.6)+44   ← assertion failure
#6: OSMetaClassBase::Invoke(IORPC)+708
#7: Server(void*, mach_msg_header_t*, mach_msg_header_t*)+484
#8: uiomessage(void*)+244
#9: uiomachchannel(void*, dispatch_mach_reason_t, dispatch_mach_msg_s*, int)+384
#10-19: libdispatch worker thread
```

## Analysis

### Same Chip, Same Framework Layer as BT Crashes

This crash is in the **same DriverKit IORPC dispatch layer** where the Bluetooth DEXT (AppleSunriseBluetooth) crashes on trivial input (V-001). Both DEXTs:
- Run on the MediaTek MT7932 chip
- Use DriverKit/IOUserServer infrastructure
- Crash via assertion failures in IORPC message handling
- Are first-party Apple driver extensions

### Crash Mechanism

The `OSMetaClassBase::Invoke(IORPC) (.cold.6)` symbol indicates a cold path — this is the error/assertion handler within IORPC invocation. The assertion fired while the DEXT was processing a message from the `IO80211APIUserClient-Default` queue, meaning a WiFi UserClient operation hit an unexpected state.

### Not Research-Triggered

Our WiFi research (Phase 22.3) used only:
- Apple80211 framework IOCTLs (all returned ENXIO)
- WiFiAware framework instantiation (no daemon interaction)
- IOSkywalk interface queries (all NotPrivileged)
- No direct IO80211APIUserClient probing

This crash occurred during normal system WiFi operation (device connected to home WiFi on channel 149/5GHz/80MHz).

### Implications

1. **MT7932 driver stack fragility**: Both BT and WiFi DEXTs for this chip exhibit assertion failures in DriverKit's IORPC layer. This suggests systematic issues with message validation in the MT7932 driver stack.

2. **Potential for triggered crash**: If the DEXT crashes spontaneously on normal operations, intentional malformed IORPC messages to the WLAN UserClient could likely trigger crashes more reliably. However, Phase 22.3 found the WLAN UserClient is kernel-gated by `IOUserNetworkWLAN` — direct UserClient access from unprivileged is blocked.

3. **DEXT crash threshold risk**: Per V-001, if the WLAN DEXT crashes 3-5 times, the IOUserServer crash threshold may trigger a **kernel panic** (IOUserServer.cpp:4295). Spontaneous crashes contribute to this counter.

4. **Combined BT+WiFi crash risk**: If both the BT and WiFi DEXTs are crashing on the same MT7932 chip, the IOUserServer crash threshold may aggregate crashes across both DEXTs, lowering the bar for kernel panic.

## Relationship to Existing Findings

- **V-001 (BT DEXT kernel panic)**: Same chip, same framework, same crash pattern (assertion in IORPC). BT is trivially triggerable from unprivileged; WiFi appears more robust but still crashes.
- **V-004 (BT firmware upload)**: If WLAN DEXT instability allows chip reset, firmware upload path opens.
- **Phase 22.3 (WiFi advanced features)**: WLAN UserClient properly gated by IOUserNetworkWLAN, but this crash shows the DEXT is fragile even during normal operation.

## Security Assessment

- **Severity**: MEDIUM (spontaneous crash, not trivially triggerable from unprivileged)
- **Cross-platform**: A18 Pro Mac only (MT7932 is Mac-specific, iPhone uses Broadcom)
- **Exploitability**: Low from unprivileged (UserClient kernel-gated). Higher from privileged/kernel (direct IORPC).
- **Impact**: DEXT instability contributes to IOUserServer crash counter → potential kernel panic cascade

## Firmware Log Analysis

The crash report includes 9 firmware/driver log files (~34MB total):

| File | Type | Content |
|------|------|---------|
| KalWLAN_dbg_logs-001.txt | Binary | ZEROED — circular buffer empty at crash time |
| SunriseBT_EventLogs-001.txt | Text | HCI event stream — EventID 0x3e (LE Meta), 0x05 (Disconnection), 0x0c (Read Remote Features) |
| AppleSunriseWLAN_drv_logs-121/122 | Text | MT7932 driver internals: CCA stats, RSSI/SNR, ARP, FW ownership, scan results |
| AppleSunriseWLAN_fw_logs-191/192 | Text | Firmware power management: deep sleep cycles (9210+), PM state machine transitions |
| AppleSunriseWLAN_roam_logs-001 | Text | Roaming statistics |
| AppleSunriseWLAN_ts_logs-001 | Text | Timestamp logs |
| AppleSunriseWLAN_ics_logs-001.bin | Binary | ICS binary blob |

**Key observations from logs:**
- Internal MediaTek function names exposed: `btmtk_log_events`, `halSetFWOwn`, `halSetDriverOwn`, `nicCmdEventQueryStatsStation`, `scanAddToBssDesc`, `rlmRecBcnInfoForClient`, `cnmGetBssMaxBw`, `heRlmRecHeMcsMap`, `pmStaChangeStateConfirm`
- Router BSSID leaked in scan results: `00:5f:67:6f:1b:1d` (network "BigRed")
- WiFi on channel 149/5GHz, RSSI -32, SNR 47, Noise -94
- Power management cycling normally: deep sleep wake count 9210+ at time of logs
- `gl_io80211_get_low_latency_info_stats` fires every 5s with REQ ERROR (normal stats reporting, TxFailCnt=0)
- Pre-crash debug buffer was EMPTY — cannot determine exact trigger from firmware logs
- Post-crash DEXT restarted normally and resumed WiFi operations

## Artifacts

- `artifacts/wlan-dext-crash/com.apple.AppleSunriseWLAN-2026-03-14-180013.ips` — full crash report
- `artifacts/wlan-dext-crash/firmware-logs/` — 9 firmware/driver log files (~34MB)
- `artifacts/jetsam-events/JetsamEvent-2026-03-15-125205.ips` — jetsam event from same period

## Recommendations

1. Monitor for additional WLAN DEXT crashes — if they accumulate, kernel panic risk increases
2. Cross-reference with BT DEXT crash reports to check if IOUserServer crash counter is shared
3. Static analysis of AppleSunriseWLAN binary for assertion conditions in IORPC handlers
4. Do NOT actively probe WLAN UserClient (same risk as BT — kernel panic threshold)
