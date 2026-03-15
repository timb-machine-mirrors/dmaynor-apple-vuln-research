# AppleSunriseBluetooth DEXT Spontaneous Crash Cascade — SendImage Assertion Failure

## Date: 2026-03-15 (17:47 – 18:13)
## Severity: HIGH (accelerating crash cascade, kernel panic risk)

## Summary

Three spontaneous AppleSunriseBluetooth DEXT crashes occurred in rapid succession, all hitting the **exact same assertion** at `SendImage+1064`. The crashes were NOT triggered by research tools — they happened during normal Bluetooth operation. The cascade shows **accelerating failure**: the original process ran ~50.5 hours before crashing, the first restart survived ~21 minutes, the second survived only ~4 minutes.

## Crash Timeline

| # | PID | Launched | Crashed | Uptime | Notes |
|---|-----|----------|---------|--------|-------|
| 1 | 511 | 2026-03-13 15:15:04 | 2026-03-15 17:47:49 | ~50.5 hours | Original boot process |
| 2 | 58135 | 2026-03-15 17:47:49 | 2026-03-15 18:09:21 | ~21 minutes | First restart |
| 3 | 60734 | 2026-03-15 18:09:21 | 2026-03-15 18:13:24 | ~4 minutes | Second restart |

**Pattern: Accelerating failure — 50h → 21m → 4m**

## Crash Stack (identical in all 3 reports)

```
#0: __pthread_kill+8
#1: pthread_kill+268
#2: abort+124
#3: panic+236
#4: __assert_rtn+88
#5: AppleSunriseBluetoothClient::SendImage(.cold.4)+44    ← assertion failure
#6: AppleSunriseBluetoothClient::SendImage+1064
#7: AppleSunriseBluetoothClient::ExternalMethod+464
#8: IOUserClient::_ExternalMethod_Impl+188
#9: IOUserClient::_ExternalMethod_Invoke+296
#10: IOUserClient::_Dispatch+192
#11: AppleSunriseBluetoothClient::_Dispatch+224
#12: AppleSunriseBluetoothClient::Dispatch+40
#13: OSMetaClassBase::Invoke(IORPC)+992
#14: Server+484
#15: uiomessage+160/244
#16-22: libdispatch worker thread
```

## Analysis

### Same Bug as V-001 (Report #2)

This is the **exact same assertion failure** documented in V-001 and reported to Apple (Report #2: BT DEXT kernel panic, 3 vectors). The crash at `SendImage+1064` is the firmware upload assertion — something is calling SendImage (selector 7) through the IORPC channel and the DEXT asserts.

### What's Calling SendImage?

The IORPC dispatch chain shows this comes from the **kernel side** (not a userspace client):
- `Server()` → `uiomessage()` → IORPC dispatch → `ExternalMethod` → `SendImage`
- The kernel-side bluetooth stack (bluetoothd or the in-kernel IOBluetoothFamily) is attempting firmware operations that trigger the assertion
- Thread 1/2 in each crash shows `AppleSunriseBluetoothIPCClient::write` blocked on `bt_wait_for_ipc_ready` — HCI IPC channel is wedged

### Accelerating Cascade

The decreasing time-to-crash (50h → 21m → 4m) suggests:
1. After a crash, the firmware/chip is in a bad state
2. The restart attempts firmware re-upload (SendImage)
3. The assertion fires on the corrupted state
4. Each restart finds progressively worse state, crashing faster

### Kernel Panic Risk

Per V-001, the IOUserServer crash threshold (IOUserServer.cpp:4295) triggers a kernel panic after 3-5 DEXT crashes. **Three crashes in 26 minutes is dangerously close to this threshold.** If the cascade continued, the 4th or 5th restart would likely trigger a kernel panic.

The 10-second `throttleTimeout` in the crash reports confirms launchd's crash throttling is active but only delays restarts by 10s — not enough to prevent accumulation.

### Combined with WiFi DEXT Crash

The WiFi DEXT (AppleSunriseWLAN) also crashed spontaneously on 2026-03-14 (findings/os/wlan-dext-spontaneous-crash.md). If the IOUserServer crash counter is shared across both MT7932 DEXTs, the WiFi crash + 3 BT crashes = 4 total, extremely close to kernel panic threshold.

## Key Technical Details

| Field | Value |
|-------|-------|
| Process | com.apple.AppleSunriseBluetooth |
| Binary | /System/Library/DriverExtensions/com.apple.AppleSunriseBluetooth.dext/ |
| UUID | 0211d443-f6e0-3fc7-a4b3-d0c8cd8306a9 |
| Exception | EXC_CRASH / SIGABRT |
| Crash location | SendImage+1064 (assertion .cold.4) |
| Queue | AppleSunriseBluetooth_default_queue |
| UID | 270 (DriverKit daemon) |
| SIP | Enabled |
| Developer Mode | 1 |
| Boot session | 6C2FF5BD-E3A0-4321-A259-97D4572F33A4 |
| Uptime at first crash | ~98000 seconds |

## Security Assessment

- **Severity**: HIGH — spontaneous crash cascade with kernel panic risk
- **Cross-platform**: Mac only (MT7932 is Mac-specific; iPhone uses Broadcom)
- **Exploitability**: Not directly triggerable from this observation, but V-001 confirms the same crash is trivially triggerable from unprivileged via IOServiceOpen + IOConnectCallMethod selector 7
- **Impact**: 3 crashes in 26 minutes approaches IOUserServer kernel panic threshold. Combined with WiFi DEXT crash (same chip), total may be 4 of ~5 threshold.
- **Root cause**: Assertion in firmware upload path (SendImage) — likely firmware/chip state corruption after initial crash

## Relationship to Existing Findings

- **V-001 (BT DEXT kernel panic, Report #2)**: Same exact crash location. Report #2 documents 3 kernel panic vectors including SendImage. This spontaneous cascade confirms the bug exists in normal operation, not just from adversarial input.
- **WLAN DEXT crash (2026-03-14)**: Same MT7932 chip, same DriverKit IORPC framework, adds to crash counter.
- **V-004 (BT firmware upload)**: SendImage is the firmware upload selector. The assertion fires when firmware upload encounters unexpected state.

## Artifacts

- `artifacts/bt-dext-spontaneous-crash-cascade/com.apple.AppleSunriseBluetooth-2026-03-15-174750.ips`
- `artifacts/bt-dext-spontaneous-crash-cascade/com.apple.AppleSunriseBluetooth-2026-03-15-180922.ips`
- `artifacts/bt-dext-spontaneous-crash-cascade/com.apple.AppleSunriseBluetooth-2026-03-15-181324.ips`

## Implications for Report #2

This spontaneous cascade **strengthens Report #2** significantly:
1. The bug is not just an adversarial attack — it occurs in normal operation
2. The crash cascade pattern demonstrates real kernel panic risk
3. The accelerating failure (50h → 21m → 4m) shows the chip/firmware enters unrecoverable state
4. If Apple's BT stack retries firmware upload after crash, this is a self-sustaining crash loop
