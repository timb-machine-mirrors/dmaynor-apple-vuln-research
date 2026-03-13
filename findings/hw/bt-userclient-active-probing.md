# Finding: MT7932 Bluetooth UserClient Active Probing Results

**Date:** 2026-03-12
**Severity:** HIGH (multiple unprivileged DEXT crashes → kernel panic potential)
**Target:** MacBook Neo (A18 Pro / t8140), macOS 26 Tahoe (25D2140)
**Component:** com.apple.AppleSunriseBluetooth DriverKit extension (MediaTek MT7932)

---

## Summary

Active probing of the AppleSunriseBluetooth DEXT revealed **3 distinct vulnerabilities** and
**multiple unprivileged control capabilities**, all exploitable by any process without entitlements
(`allow-any-userclient-access=true`).

| # | Type | Selector | Severity | Description |
|---|------|----------|----------|-------------|
| 1 | NULL deref crash | IPC write (empty) | HIGH | SIGSEGV in hci_ipc_send_frame → DEXT crash |
| 2 | Assertion crash | sel 7 (SendImage) | HIGH | __assert_rtn → abort() → DEXT crash |
| 3 | Unprivileged control | sel 3,4,5 | MEDIUM | powerCycle, coredump, PCIe FLR without auth |

Both crash bugs (#1 and #2) cascade to kernel panic after exceeding DEXT crash threshold
(IOUserServer.cpp:4295).

---

## Bug 1: HCI IPC Write NULL Pointer Dereference (NEW)

### Crash Details
- **Exception:** EXC_BAD_ACCESS / SIGSEGV
- **Address:** KERN_INVALID_ADDRESS at 0x0000000000000028
- **Root cause:** `OSData::getLength()` called on NULL pointer in `hci_ipc_send_frame`
- **Queue:** AppleSunriseBluetooth_serial_queue_hci

### Stack Trace
```
OSData::getLength() const +0                   ← NULL deref at this->data + 0x28
hci_ipc_send_frame +76                         ← passes NULL OSData
AppleSunriseBluetoothIPCClient::write +172     ← called with empty struct
IOUserClient::_ExternalMethod_Impl +188        ← DriverKit dispatch
```

### Reproduction
```c
// Open HCI IPC client (no entitlements needed)
IOServiceOpen(hci_ipc_service, mach_task_self(), 0, &conn);
// Write empty struct → immediate SIGSEGV
IOConnectCallMethod(conn, 1 /*write*/, NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
```

### Analysis
The write handler does not validate that the input struct (IOUserClientMethodArguments→structureInput)
is non-NULL before passing it to `hci_ipc_send_frame`, which calls `OSData::getLength()` on it.
This is a classic missing NULL check. The bug is in the fast path (serial queue), not an assertion —
this is a real memory access violation that could potentially be exploited beyond DoS if the NULL
page were mappable (it's not on modern macOS/iOS due to VM_MIN_ADDRESS).

### Crash Report
`artifacts/bt-crash-panic/com.apple.AppleSunriseBluetooth-2026-03-12-194946.ips`

---

## Bug 2: SendImage Assertion Failure (Previously Documented)

### Crash Details
- **Exception:** EXC_CRASH / SIGABRT
- **Root cause:** `__assert_rtn` in SendImage handler at offset +1064
- **Cold path:** `.cold.4` section (assertion message storage)
- **Queue:** AppleSunriseBluetooth_default_queue

### Stack Trace
```
__pthread_kill +8
pthread_kill +268
abort +124
panic +236                                     ← DriverKit panic (not kernel)
__assert_rtn +88                               ← assertion macro
SendImage(.cold.4) +44                         ← assertion message
SendImage +1064                                ← assertion check fails
ExternalMethod +464                            ← dispatch
```

### Reproduction
```c
IOServiceOpen(bt_service, mach_task_self(), 0, &conn);
// ANY call to SendImage — empty, small, or MTK-header — triggers assert
IOConnectCallMethod(conn, 7 /*SendImage*/, NULL, 0, data, size, NULL, NULL, NULL, NULL);
```

### Analysis
The SendImage handler (structureInputSize=0xFFFFFFFF, accepts any size) has an assertion that
fails for all tested input formats. The assertion is at offset +1064 from function entry, after
~1064 bytes of code execution — it validates some internal state/precondition rather than just
input format. This suggests the handler expects the firmware loading protocol to be in a specific
state before accepting images.

### Crash Reports
- `artifacts/bt-crash-panic/com.apple.AppleSunriseBluetooth-2026-03-12-182124.ips`
- `artifacts/bt-crash-panic/com.apple.AppleSunriseBluetooth-2026-03-12-182357.ips`

---

## Bug 3: Unprivileged BT Control Operations

### Findings

All main client selectors succeed without entitlements:

| Sel | Name | Result | Time | Impact |
|-----|------|--------|------|--------|
| 0 | powerModule | SUCCESS | 152us | Power state query/control |
| 1 | open | SUCCESS | 60us | Opens BT connection |
| 2 | close | SUCCESS | 61us | Closes BT connection |
| 3 | powerCycle | SUCCESS | **429ms** | Full BT power cycle — disconnects all devices |
| 4 | coredumpModule | SUCCESS | **158ms** | Triggers MT7932 firmware coredump |
| 5 | functionReset | SUCCESS | **128ms** | PCIe Function-Level Reset — resets BT hardware |
| 6 | (empty) | BadMessageID | — | No handler |
| 7 | SendImage | CRASH | — | See Bug 2 |
| 8 | TimeSync | BadArg | — | Needs arguments |
| 9+ | — | BadMessageID | — | Out of range |

### Security Implications

1. **powerCycle (sel 3):** Any app can disconnect all BT devices. Disrupts keyboards, mice,
   headphones, Apple Watch unlock, AirDrop, Handoff. 429ms = actually cycles power.

2. **coredumpModule (sel 4):** Triggers firmware memory dump. 158ms execution time confirms
   real coredump happened. Dump destination unclear (not /cores/, may be firmware-internal
   or sysdiagnose). If accessible, could leak firmware memory contents.

3. **functionReset (sel 5):** PCIe Function-Level Reset. 128ms = actual hardware reset.
   Resets BT controller state, disrupts all connections. More severe than powerCycle as it
   resets PCIe-level state.

---

## IPC Client Analysis

### HCI IPC
- **IOServiceOpen:** SUCCESS (no entitlements)
- **read (sel 0):** BadArg for all channel values 0-3 (wrong input format)
- **write (sel 1, empty):** 0xfffffecc error after 223ms, then DEXT crash (Bug 1)
- **write (sel 1, HCI cmd):** Offline (DEXT already dead from empty write)
- **Extended sels 2-5:** All Offline (DEXT dead)

### ACL/SCO/ISO IPC
- **IOServiceOpen:** Offline for all three (DEXT crash during HCI test)
- **Note:** These may also be openable when DEXT is healthy, but the HCI write crash
  prevented testing. The dispatch table shows they accept the same read/write selectors.

### IPC Implications
- HCI IPC client opens without entitlements
- The write path crashes on empty input (Bug 1)
- If proper HCI packet format is provided (without crashing), raw HCI command injection
  to the MT7932 BT controller would be possible
- ACL/SCO/ISO channels likely also accessible — would enable raw Bluetooth data injection

---

## Combined Attack Scenarios

### Scenario 1: Persistent BT DoS
1. App opens BT UserClient (no entitlements)
2. Calls SendImage (sel 7) — DEXT crashes
3. DEXT respawns, app reconnects
4. Repeat 3-5 times → kernel panic, forced reboot
5. If app auto-launches at login → boot loop

### Scenario 2: BT Disruption
1. App calls powerCycle (sel 3) or functionReset (sel 5)
2. All BT devices disconnect (keyboard, mouse, headphones)
3. Repeat on timer → persistent BT disruption without crashing DEXT

### Scenario 3: Firmware Memory Leak (Speculative)
1. App triggers coredumpModule (sel 4)
2. MT7932 firmware memory dumped somewhere accessible
3. Could leak WiFi/BT keys, firmware state, DART mappings
4. **NOTE:** Dump destination not yet identified

### Scenario 4: Raw HCI Injection (Blocked by Bug 1)
1. If the write path NULL check is fixed or correct struct format found
2. Raw HCI commands to MT7932 controller
3. Could: pair with new devices, inject ACL data, scan/advertise, configure LE Audio

---

## Comparison with Broadcom (Historical)

| Aspect | MediaTek MT7932 (this) | Broadcom (iPhone/older Mac) |
|--------|----------------------|---------------------------|
| Entitlements | NONE needed | IOBluetoothHCIController requires entitlements |
| UserClient access | allow-any-userclient-access | Entitlement-gated |
| Firmware upload | SendImage unprotected | Signed firmware only |
| Coredump | Any process can trigger | Restricted |
| PCIe reset | Any process can trigger | Not exposed |
| Raw HCI | IPC client opens freely | Entitlement-gated |
| DEXT hardened | No (no hardened-runtime) | N/A (kernel kext) |
| Prior CVEs | 0 (first deployment) | 50+ (well-researched) |

---

## Artifacts

- `artifacts/bt-crash-panic/com.apple.AppleSunriseBluetooth-2026-03-12-194946.ips` — HCI write NULL deref crash
- `artifacts/bt-crash-panic/com.apple.AppleSunriseBluetooth-2026-03-12-182124.ips` — SendImage assertion crash #1
- `artifacts/bt-crash-panic/com.apple.AppleSunriseBluetooth-2026-03-12-182357.ips` — SendImage assertion crash #2
- `artifacts/bt-crash-panic/panic-full-2026-03-12-193631.0002.panic` — Kernel panic from crash cascade
- `tools/custom/bt-probe/bt_safe_probe.c` — Safe probe tool (v2)

## Tool Used

`tools/custom/bt-probe/bt_safe_probe` — isolated per-selector probe with DEXT health monitoring.

## Update: 2026-03-13

**Active BT probing permanently blocked** after 2nd kernel panic during Phase 7.1 IPC
channel probing (ACL/SCO/ISO channels hit same crash path). All remaining BT research
uses static analysis (Ghidra RE) only.

See [bt-dext-kernel-panic-comprehensive.md](bt-dext-kernel-panic-comprehensive.md) for:
- Full documentation of both kernel panics
- Minimal reproduction code (10 lines of C)
- Cross-platform analysis (M5 Air NOT affected)
- Ghidra RE confirmation of root causes
- CVSS estimate and impact assessment

## Status of Previous Next Steps

1. ~~Responsible disclosure~~ — **BLOCKED**: human will decide when/if to disclose
2. ~~Isolate correct HCI write format~~ — **BLOCKED**: kernel panic risk, use Ghidra RE
3. ~~Find coredump destination~~ — **BLOCKED**: cannot safely trigger sel 4
4. ~~Test ACL/SCO/ISO IPC clients~~ — **CONFIRMED**: caused kernel panic #2 (2026-03-13)
5. ~~Check crash threshold~~ — **CONFIRMED**: 3-5 DEXT crashes → kernel panic
6. ~~Test on another Mac with MT7932~~ — **ANSWERED**: M5 Air uses Apple Centauri, NOT affected
