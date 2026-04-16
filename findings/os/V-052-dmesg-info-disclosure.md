# V-052: Production dmesg Information Disclosure (Multiple Sources)

**Severity:** MEDIUM-HIGH (aggregate info disclosure from multiple kernel subsystems)
**Category:** Information Disclosure
**Attack Vector:** Local, unprivileged (dmesg readable)
**Status:** CONFIRMED — macOS 26.4.1 (25E253), A18 Pro (t8140)
**Date:** 2026-04-15

## Summary

The kernel ring buffer (readable via \`dmesg\` from unprivileged) leaks
sensitive information from at least 6 different kernel subsystems simultaneously.
Combined, this provides a comprehensive view of hardware state, firmware
internals, thermal management, WiFi/BT coexistence, and kernel object lifecycle.

## Sources and Leaked Data

### 1. MT7932 WiFi Firmware (MediaTek)

Full firmware debug trace at production verbosity:

| Data | Example | Impact |
|------|---------|--------|
| Command IDs + sequence numbers | \`CMD_ID:0x7e SEQ:153 LEN:376\` | Protocol reverse engineering |
| Secure buffer operations | \`SECBUF:1\` | Crypto operation visibility |
| Rate adaptation | \`MCS/BW/NSS/STBC/RSSI/PER = 11/3/2/0/-43/29%\` | Radio state |
| Coexistence arbitration | \`BtOn=1, WfRatio=96, BT:RSSI=-55\` | BT/WiFi scheduling |
| CCA state machine | \`Noise WF0=-84 WF1=-86 ED_Th=-70\` | Channel assessment |
| Power management | \`ACTIVE → WAIT_PS_READY → POWER_SAVE → DSLP\` | Sleep state |
| DMA operations | \`_whPwrCtrlDoDmashdlRsetflow reset done\` | DMA engine state |
| SKB allocator | \`allocated_Rxskb=2358 peak=2647\` | Memory pressure |
| Hardware registers | \`ARB[0x3f10f840] LUT values\` | Physical register state |

### 2. IOSurface Lifecycle (V-050 related)

\`\`\`
SID: 0x0 task: <ptr> buffer: 0  buffer->fClientTask = 0 not found
\`\`\`
Fires repeatedly (~every 100ms). Confirms the V-050 race condition is
actively occurring during normal system operation, not just under fuzzing.

### 3. DRAM Controller Thermal (AppleH17PPlatformErrorHandler)

\`\`\`
_dcsWritePTD: pmgr 3 offset 0xf00 @ <ptr>[0x3003d0f00] <- 0x9
\`\`\`
Leaks **physical MMIO address** (0x3003d0f00) for the PMGR temperature
register. Constant across boots — useful for DART/DMA attacks.

### 4. AWDL/P2P State (IO80211)

\`\`\`
IO80211PeerMonitor::checkForDPS()
monitorInfraTraffic: Infra Traffic type changed from Transition Wait to None
\`\`\`
Reveals WiFi Direct / AirDrop state machine transitions.

### 5. DYLD VM Map Handle

\`\`\`
sudo triggered unnest of range 0x1e6000000->0x1ea000000 in VM map 0xd1ac946ad4c2541
\`\`\`
Leaks kernel VM map object identifier for the DYLD shared region.

### 6. Link Quality Metrics

\`\`\`
LQM-WiFi: BE: Count:42 avgLatencyMs:1 maxLatencyMs:16
Total TP[324] TX[164] RX[160] Rate[4804] RCPI[133]
\`\`\`
WiFi traffic statistics and latency measurements.

## Frequency

In a 2-second window of dmesg output:
- ~10 IOSurface fClientTask errors
- ~6 DCS thermal writes
- ~30 WiFi firmware messages
- ~5 AWDL state messages
- Continuous, unprompted, production system

## Impact

An unprivileged process can passively monitor:
- WiFi firmware command flow (protocol reversing)
- BT/WiFi coexistence state (timing attacks)
- Thermal state (power analysis)
- IOSurface lifecycle (race condition timing)
- DYLD region layout (ASLR weakening)
- Physical MMIO addresses (DMA attack enabler)

All without any IOKit access, entitlements, or elevated privileges.
