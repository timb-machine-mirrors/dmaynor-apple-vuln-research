# Control Center "WiFi Off" / "Bluetooth Off" Does Not Stop Radio Activity

**Date:** 2026-04-16
**Platform:** MacBook Neo (A18 Pro / t8140), macOS 26.4.1, MediaTek MT7932 WiFi/BT
**Severity:** MEDIUM (privacy) / HIGH (trust-model documentation)
**Status:** CONFIRMED — observed in live captures, multiple corroborating sources
**Access required:** None. User action: toggle WiFi/BT off via Control Center or System Settings.

---

## Summary

When the user turns WiFi and Bluetooth off via Control Center or System
Settings on macOS 26.4.1, the UI reports both radios as disabled:

- `ifconfig en0` → `status: inactive`
- `networksetup -getairportpower en0` → `Off`
- `Bluetooth: State: Off` (per `system_profiler SPBluetoothDataType`)

But the radio stack continues to perform active work: the WiFi agent
keeps issuing **SCAN requests** to the driver, sharingd keeps running
**Nearby scans**, bluetoothd keeps posting **status notifications**,
corecaptured keeps tapping WiFi diagnostic logs, and the MT7932 firmware
continues deep-sleep/wake cycling at ~35 Hz emitting its full state
machine to dmesg.

Most importantly, the **chip is never actually power-cycled**: the
driver logs `skipChipReset[1]` and `platformChipResetSupported[0]` on
every `setWiFiPowerState` call, meaning macOS does not support chip
reset on this hardware. "Off" is a software suppression layer, not a
hardware state.

This has two classes of consequence:

1. **Privacy**: active WiFi scans transmit RF (probe requests carrying
   the device MAC / OUI) while the user believes WiFi is off.
2. **Attack surface**: every firmware bug we've documented (V-053
   double-free, mDNS parser, NAN, etc.) remains reachable while the
   user believes the radios are off, because the firmware is still
   running.

---

## Evidence

### UI reports "off"

```
$ ifconfig en0
en0: flags=8863<UP,BROADCAST,SMART,RUNNING,SIMPLEX,MULTICAST> mtu 1500
    ...
    media: autoselect
    status: inactive

$ networksetup -getairportpower en0
Wi-Fi Power (en0): Off

$ system_profiler SPBluetoothDataType | head
  Bluetooth Controller:
      Address: NULL
      State: Off
      Chipset: MTK_7932
```

### Daemons continue radio operations anyway

**From the unified log, 10 seconds after both toggled off:**

```
sharingd[648:1470] [com.apple.sharing:SDNearbyAgentCore] NearbyInfo
  sending activity level, original: 0xb encrypted:0x2
sharingd[648:1470] [com.apple.sharing:SDNearbyAgentCore] WiFiP2P bit
  is not set, WiFi state: Off, hostAP: NO, NearbyAction scan: on,
  Manatee: YES
```

Even with WiFi "Off", sharingd explicitly states **`NearbyAction scan: on`**
and continues sending encrypted activity levels.

```
airportd[484:18a27a] Info: <airport[484]> QUERY ALL WIFI NETWORKS
  request received from pid 733 (WiFiAgent)
airportd[484:18a27a] [corewifi] BEGIN REQ [GET SUPP CHANNELS]
  (pid=733 proc=WiFiAgent bundleID=com.apple.wifi.WiFiAgent
   service=com.apple.corewlan-xpc qos=21 intf=en0 ...)
airportd[484:18a27a] Info: <airport[484]> SCAN request received from
  pid 733 (WiFiAgent) with priority=2, qos=-1 (default),
  frontmost=no, flags=0x20 (lowPriority=0, lowLatency=1)
```

WiFiAgent is actively issuing **SCAN** requests with `lowLatency=1`
while WiFi is "Off". A scan is an over-the-air active transmission —
the chip has to transmit probe requests on every channel to complete
one.

```
bluetoothd[405:18b84b] Posting Bluetooth Status Notification
corecaptured[435:18bd9c] CCLogTap::tapLoopImpl entry:13571
  Owner:com.apple.KalWLAN_driver
heard[3349:3119] HeardController: BT not yet ready, delaying shutdown check
```

bluetoothd still broadcasting status. corecaptured still running a
kernel log tap against the WiFi driver. `heard` (the macOS Hearing /
accessibility daemon) still polling BT hardware.

### Firmware still running and leaking

From the `mt7932-dmesg-tap` parsed JSONL captured continuously during
the "both off" period:

| Event type | Rate during "off" | Notes |
|------------|-------------------|-------|
| `fw_dslp_enter` / `fw_dslp_wake` pairs | ~35 Hz | Deep-sleep cycling, wake counter climbing |
| `fw_dma_reset` | Continuous | `_whPwrCtrlDoDmashdlRsetflow reset done` loops |
| `fw_coex: BWCGETMODEINFO 0` | Continuous | WiFi/BT coexistence state machine running |
| `drv_owner_change: FW OWN:1` | Continuous | Driver still requesting chip register ownership |
| `fw_double_free` | **Still firing** | V-053 continues while "off" |

### macOS does not actually power-cycle the chip

From `/var/log/wifi.log` during every `setpower off/on`:

```
setWiFiPowerState: @[5830.185211], powerState[0] isUserPowerOff[0]
  hadSSID[1], installer[0] internal[0] skipChipReset[1]
  platformNonFatalChipReset[0] platformChipResetSupported[0]
```

- **`platformChipResetSupported[0]`** — macOS on this hardware does
  not support firmware reset via the power state API
- **`skipChipReset[1]`** — skip is the default
- Verified across multiple transitions: programmatic (isUserPowerOff=0)
  and user Control Center (isUserPowerOff=1) both show the same flag
  values

Consequence: no `SendImage` firmware download, no reinitialization, no
memory reset on "power off". The chip retains its state — heap layout,
TX manager, RSN keys, channel preferences, power management state —
across any number of user toggles. Only a full reboot actually resets
it.

### Both DEXTs remain running

```
$ ps -ax -o pid,command | grep Sunrise
  560 AppleSunriseBluetooth.dext ... 0x10000099d com.apple.AppleSunriseBluetooth
  562 AppleSunriseWLAN.dext        ... 0x10000099e com.apple.AppleSunriseWLAN
```

Both DEXT UserServer processes stay running with their IOUserClients
matchable. The **allow-any-userclient-access** attack surface documented
in prior findings (SendImage selector 7, coredumpModule selector 4,
etc.) remains exposed while the user believes BT is off.

---

## Privacy Consequence: Unconsented RF Emissions

A WiFi SCAN is an **active transmission**. The chip tunes each
channel in turn and sends a probe request frame. Each probe request
includes the device's MAC address (or the randomized MAC per macOS
privacy settings). If `WiFiAgent` is issuing scan requests with `lowLatency=1`
every few seconds while the UI says "Off", then the device is
**continuously broadcasting on 2.4/5/6 GHz** despite user intent.

Combined with the sharingd `NearbyAction scan: on` line, the same
behavior applies to AirDrop/Nearby Interaction scans which transmit
over AWDL (a 5 GHz custom protocol). These transmissions carry
identifiers that allow passive observers to track the device.

Users toggling WiFi off in a privacy-sensitive context (coffee shop,
airport, protest, adversarial network environment) reasonably expect
the radio to stop transmitting. On macOS 26.4.1 with MT7932, it does
not.

---

## Attack Surface Consequence

Every MT7932 firmware finding documented so far remains exploitable
while WiFi and BT are "off":

| Finding | Still exploitable with WiFi "off"? | Why |
|---------|:---:|---|
| V-053 firmware double-free | YES | Firmware still running keepalive/PM paths |
| V-001 BT DEXT kernel panic | YES | DEXT process still running, UserClients still matchable |
| V-004 SendImage firmware upload | YES | IOServiceOpen on BT DEXT still succeeds |
| mDNS firmware parser bugs | YES | mDNS offload logic keeps running (part of WoW) |
| NAN reachable paths | YES | NAN code still executes in firmware |
| idxlog reverse-lookup readability | YES | File is on disk, readable anytime |
| Apple subsystem log leaks | YES | kernel log continues regardless of radio state |

The "off" toggle is a user-facing abstraction. The attack surface is
unchanged.

---

## Verification

Reproducible with any of these command-line tools in one terminal:

```bash
# 1) Turn WiFi and BT off via UI or CLI
sudo networksetup -setairportpower en0 off
# (and toggle BT off via Control Center — BT has no public CLI on macOS 26)

# 2) Verify UI state reports off
networksetup -getairportpower en0        # -> Wi-Fi Power (en0): Off
system_profiler SPBluetoothDataType | grep -E "^\s+State"
                                          # -> State: Off

# 3) Watch the system continue to do radio work
sudo log stream --predicate 'process == "airportd" OR process == "sharingd" OR
  process == "bluetoothd" OR process == "corecaptured"' --style compact

# 4) Watch the firmware continue to run
sudo dmesg | grep -iE "fw\.I|drv\.I"
```

Within seconds you see `QUERY ALL WIFI NETWORKS` and `SCAN request`
from airportd, `NearbyAction scan: on` from sharingd, Bluetooth
Status Notifications from bluetoothd, and the MT7932 firmware log
stream continuing uninterrupted.

---

## Relationship to the Mobile-to-Mac Trust Gap

The `findings/analysis/mobile-to-mac-trust-model-gap.md` class
documents iOS drivers / behaviors that ported to macOS without the
iOS platform guarantees. This finding is the **inverse** case: a user
interaction pattern (toggling radios off in Control Center) that
*feels* identical to iOS but behaves differently.

- On iOS, the Control Center WiFi/BT toggle is a "disconnect" — the
  chip is not powered down, but the OS stops scanning and nearby
  activity is suppressed. A dedicated Settings → Airplane Mode does
  power down the radios.
- On macOS 26.4.1 with MT7932, the UI has no Airplane Mode
  equivalent, and the Control Center toggle is an even thinner
  abstraction: scans, nearby activity, and driver activity all
  continue unchanged. The chip was never off to begin with because
  `platformChipResetSupported[0]`.

The trust-model observation: a user who has learned iOS behavior and
transfers that mental model to the MacBook Neo will believe they
have disabled their radios when in fact they have only asked nicely.

---

## Recommendations

### For Apple

1. **Implement `platformChipResetSupported`** on the MT7932 hardware
   so the OS can actually power-cycle the chip on WiFi/BT off.
2. **Stop issuing scan requests when WiFi is "off"** — WiFiAgent
   should hold scans until WiFi is explicitly re-enabled by the user.
   Current behavior (`lowLatency=1` scans while off) is a privacy
   regression.
3. **Add Airplane Mode to macOS** that actually stops the chip from
   transmitting — matching iOS parity.
4. **Document the real semantics of "WiFi Off" / "Bluetooth Off"** in
   user-facing documentation so privacy-sensitive users can make
   informed decisions.

### For users

Until the above is addressed, the **only way to stop MT7932 RF
transmissions is to shut down the system**. Sleep/standby is also
insufficient since the chip remains powered to handle wake-on-WiFi.

---

## Artifacts

- `/var/log/wifi.log` — airportd log with `platformChipResetSupported[0]`
  and `skipChipReset[1]` flag values on every state transition
- `artifacts/mt7932-dmesg/anomalies-20260415-225941.log` — V-053
  firmware double-free events continuing to fire while "off"
- `artifacts/mt7932-dmesg/parsed-20260415-225941.jsonl` — continuous
  firmware log stream during "both off" period
- Unified log predicates shown in the Verification section reproduce
  the daemon activity in real time
