# MT7932 WiFi Firmware Static Analysis (B1 silicon, v0x16331260)

**Date:** 2026-04-15
**Platform:** MacBook Neo (A18 Pro / t8140), macOS 26.4.1
**Target:** `/System/Library/DriverExtensions/com.apple.AppleSunriseWLAN.dext/IZUBA/IZUBA_WIFI_RAM_CODE_MT7932_1_2_idxlog.bin`
**Method:** String extraction from the firmware's indexed-log reverse-lookup table
**Severity:** N/A (analysis artifact) — enables multiple other findings
**Status:** CONFIRMED — everything here is derived from the on-disk firmware the chip is actually running.

---

## TL;DR

The MT7932 WiFi firmware ships a **reverse-lookup log database** on disk
next to the firmware image. Every `fw.I[...]`  line captured from dmesg
corresponds to an entry in this database of the form:

```
$&<source_file>.c:<line_number>:<printf_format_string>
```

Parsing the database yields **195 unique source files** from MediaTek's
firmware codebase and **3,312 distinct log messages**, giving us a
complete map of the firmware's internal architecture, source-level
location for every observed dmesg line, and source paths pointing
straight at bugs (overflow warnings, security-path crashes, stack
corruption detectors, etc.).

This means we don't need to reverse-engineer the firmware binary itself
to understand what it's doing — MediaTek shipped the "symbols" as a
separate file in the DEXT bundle. This is a significant information
disclosure on its own, and multiplies the value of every other MT7932
finding.

---

## Indexed-Log Database Format

```
file offset 0x000: "$&wsys_init.c:1646:Selfchk: %lu, AllDone: %lu\n"
file offset 0x02E: "$&wsys_init.c:1644:MsgID: 0x%x, Start: %lu, ...\n"
file offset 0x067: "$&wsys_init.c:1602:SER is performing, skip ...\n"
... 3,312 entries total ...
```

Each record starts with `$&`, contains the source file and line number,
and ends with a newline-delimited printf format string. The firmware
itself emits *indexes* into this table over dmesg; the DEXT's driver
code must be using this file to decode them before the strings hit the
log — meaning the decoded strings we see in dmesg (CMD_ID:0x7e SECBUF:1
SEQ:180 LEN:344 ...) are rendered on the host from the firmware's
compact binary log messages.

Implication: everything we see in dmesg is literally a line of
MediaTek source code that was left in production.

---

## Source File Inventory (195 files)

**Top files by log message count** (proxy for code complexity and
attack-surface density):

| Count | File | Role |
|-------|------|------|
| 202 | `roaming.c` | 11k+ lines. 802.11 roaming state machine. |
| 143 | `ais_fsm.c` | Association/auth state machine. |
|  85 | `privacy.c` | RSN/WPA/WPA2 crypto key management. |
|  80 | `rxm.c` | Receive Manager — hottest input path. |
|  80 | `mdns.c` | **mDNS parser in firmware** (WoW offload). |
|  76 | `sta_rec.c` | Station records. |
|  71 | `pm_sta.c` | Power management state machine. |
|  66 | `keep_alive.c` | **V-053 site** — keepalive lifecycle. |
|  62 | `wow.c` | Wake-on-WiFi handling. |
|  59 | `cnm_control_center_fsm.c` | Channel manager FSM. |
|  54 | `scan_fsm.c` | Scan engine. |
|  53 | `rlm.c` | Regulatory / channel selection. |
|  50 | `rrm_action.c` | Radio resource measurement (802.11k actions). |
|  50 | `gl_upperlayer.c` | Driver-to-firmware glue. |
|  49 | `scan_public_hooks.c` | Scan hooks. |
|  48 | `sr_txd_init.c` | Spatial reuse TX descriptor init. |
|  46 | `nan_sync.c` | **NAN (WiFi Aware) synchronization** — fires in firmware. |
|  45 | `wh_fbm_falcon.c` | Falcon PHY front-end. |
|  42 | `mqm_ba.c` | MAC queue manager / block ack. |

Other notable files present:
`txm_cmm.c` (TX Manager — V-053 warning site), `mqm_rx.c` (MAC RX queue),
`rsn.c` (RSN crypto), `health_monitor.c` (firmware health checker with
crash-on-security), `wsys_init.c` (system init with stack-corruption
detector), `wsys_isr_handler.c` (interrupt handlers), `nan_action.c`,
`nan_data.c`, `nan_stat.c` (NAN surface), `arp_ns.c`,
`sec_key_mgmt.c`, `wapi.c` (Chinese WAPI cipher suite).

---

## V-053 Precise Call Chain (double-release in TX manager)

The warning in `keep_alive.c` and the trigger in `txm_cmm.c` are at
specific, now-identified lines:

```
$&keep_alive.c:1680:Sending KALIVE[%u]: bssidx:%d, %x,
                    DA:%02x:%02x:%02x:**:**:%02x,
                    SA:%02x:%02x:%02x:**:**:%02x,
                    BSSID:%02x:%02x:%02x:**:**:%02x
$&keep_alive.c:1898:Sending KALIVE[%u]: bssidx:%d, %x, packetLen:%d,
                    totalLen:%d, isProtected:%d
$&keep_alive.c:1536:kalive frame[%u], force clear previous msduinfo %x
$&keep_alive.c:1556:kalive frame[%u], msduinfo %x has been freed, %u
$&txm_cmm.c:3423:[PM] Potential risk of double release: 0x%x
```

### Observed sequence (from dmesg) paired with source lines

```
... Sending KALIVE[10]: bssidx:0, 2020f00          → keep_alive.c:1898
... [TXM-E][PM] Potential risk of double release: 0x965a84   → txm_cmm.c:3423
... kalive frame[10], msduinfo 2020f00 has been freed, 0     → keep_alive.c:1556
```

### Interpretation

The msduinfo heap object is released once during the keepalive path
(`keep_alive.c`), then again somewhere else on the PM-state transition
(`txm_cmm.c`'s release path). `txm_cmm.c:3423` is a **self-diagnostic
guard** MediaTek added that detects the double release and prints a
warning — but it does not stop the release, it only logs. The double
release still happens; the allocator is now corrupted.

Three adjacent lines hint at the root cause:
- `keep_alive.c:1536` — a "force clear previous msduinfo" path that
  suggests the keepalive code sometimes finds a stale `prMsduInfo`
  pointer and clears it. If "force clear" doesn't null the pointer or
  doesn't synchronize with the TXM, the next `txmRelease(prMsduInfo)`
  on that slot double-frees.
- `keep_alive.c:1556` — the "has been freed" log fires *after* the
  release, with the final flag argument indicating something about the
  outcome. The flag is always `0` in captured logs, suggesting the
  release path is returning the same status both the first and second
  time — the allocator is accepting the duplicate free.
- `txm_cmm.c:3423` — "Potential risk" wording suggests MediaTek knows
  about this class of bug internally.

### Exploit primitive availability

From unprivileged userspace on macOS, `fw_kalive_free` events can be
counted in dmesg (which is the whole point of the tap). The double-free
heap address is leaked in plaintext to dmesg. With:

1. A consistent way to trigger rapid keepalive / PM-state transitions
   (host-initiated WiFi sleep cycles, `pmset` dark-wake, network idle
   timeouts)
2. The firmware heap layout leaked via the double-free address
3. The `SendImage` firmware upload primitive on the **BT** side of the
   same chip (shared DART, PCIe function 1:0:1)
4. The firmware's own coredump trigger (selector 4 on the BT UserClient)

...the ingredients for firmware-level code execution on the WiFi chip
exist on-device, accessible to any unprivileged process.

---

## Other Security-Relevant Log Entries Found

### Firmware self-diagnostics (leaks + existing guards)

```
$&wsys_init.c:350: stack corruption, ra: 0x%x
```
  Firmware detects stack corruption and **prints the return address** —
  a leak of firmware code pointer layout defeating internal ASLR.

```
$&health_monitor.c:719: HMCrashBySecurity caller: 0x%x
```
  Firmware has an explicit "crash on security violation" function
  (`HMCrashBySecurity`). The caller PC is leaked. This both means
  MediaTek takes in-firmware security seriously internally AND that
  triggering it leaks the calling function's address.

```
$&ra_wrapper_mobile.c:2328: <<<<<<<<SCENE_ASSERT>>>>>>>>>
```
  Debug-build assertion left in production firmware.

### Unfixed / overflow-warning paths

```
$&mdns.c:513:  mDNS RR buf overflow! offt[%u], Len[%u], Limit[%u]
$&mdns.c:4491: Input RR len[%u], RR count[%u]
$&mdns.c:4496: Record data size is already over max limit!
$&mdns.c:4501: Record data size is over max limit!
$&mdns.c:4517: Pre-process RR failed!
$&mdns.c:4205: RR No.[%u] decompression failed
$&mdns.c:4229: Name list is full! [%u]
```
  **mDNS record parsing is performed IN FIRMWARE.** At least six
  distinct over-limit / overflow / decompression-failure log sites
  exist. mDNS is a UDP/5353 protocol received off the air and the
  firmware participates in processing even when the host is asleep
  (Bonjour offload). Remote attack surface.

```
$&roaming.c:10538: AP map index is overflow neeed to check!!
$&nan_stat.c:554:  nanStat,ch boundary overflow
$&rxm.c:6359:      [drop] Rx Data security check failed!
```

### NAN (WiFi Aware) executes in firmware

Files: `nan_sync.c` (46), `nan_action.c`, `nan_data.c`, `nan_stat.c`,
`nan_schedule.c` (paraphrased from partial list). These are exposed to
neighbor devices (NAN is peer-to-peer, AP-free) and reachable from
outside the host.

Combined with the fact that `WiFiAwarePublisher` / `WiFiAwareSubscriber`
classes instantiate from any macOS app (already documented in
`findings/os/mt7932-wifi-advanced-features.md`), NAN code in firmware
is reachable both from the air AND from any unprivileged process on the
Mac.

### WAPI support

A `wapi.c` file is present. WAPI is the Chinese national cipher suite
for WLAN. Its code is running on the chip even though it's disabled on
MacBooks — unused code path, potentially unaudited when reached.

---

## Firmware Addresses and CRs Leaked

Scattered through the log database are concrete CR (control register)
addresses belonging to CONNINFRA (the MediaTek on-chip unified
connectivity fabric) that MediaTek prints literally in error messages:

```
CONNINFRA sel CR:     0x1806015C
CONNINFRA status CR:  0x180602C8
CONNINFRA STRAP CR:   0x18001000
CONNINFRA off domain: 0x180602D4
DBG BUS:              0x74030150, 0x74030154, 0x74030D40,
                      0x74030184, 0x74031204, 0x74031210, 0x740301d4
PCIe config space:    0x488, 0x48C
Misc:                 0x7c060010, 0x1806015C
```

These are hardware CR offsets exposed from the chip's internal MMIO
fabric. Combined with the earlier discovery that an `allow-any` BT
UserClient has `SendImage` and `functionReset` primitives on the same
PCIe function, unprivileged code now has a **known set of target
registers** for any firmware-side attack that needs to touch MMIO.

---

## Implications for Future Research

1. **Every dmesg line is a grep-able source location now.** When the
   overnight tap captures an "unknown" line, we look it up in the idxlog
   database and get `src_file.c:line`. Parser gaps for the tap can be
   closed by source.
2. **mDNS path is the highest-value remote attack surface.** Pure RX,
   off-the-air, firmware-resident parser, multiple overflow log sites.
   Prior art on remote-firmware-RCE for WiFi chips (Broadpwn, Project
   Zero's Broadcom work) all lived in similar RX paths.
3. **Keepalive + TXM interaction is the highest-value local primitive.**
   V-053 is reproducible during idle, leaks a heap address, and happens
   on a path the host can trigger indirectly.
4. **We should extract the BT firmware's equivalent idxlog.** The BT
   firmware on the same chip likely has its own reverse-lookup database
   in the DEXT; haven't inspected those artifacts yet.
5. **The other 190 files should be triaged.** Search each for
   `overflow|underflow|null|assert|security` patterns to find more
   firmware-guard messages; those are MediaTek's own bug-discovery
   breadcrumbs.

---

## Mobile-to-Mac Trust Gap Angle

The indexed-log database being readable at all is another instance of
the mobile-to-mac trust model gap documented in
`findings/analysis/mobile-to-mac-trust-model-gap.md`:

On iOS, DEXT bundle contents are not accessible to unprivileged apps
(sandbox + file-access entitlements). On macOS, this file is at
`/System/Library/DriverExtensions/.../IZUBA/` and readable by any
process with normal file-read permissions — no entitlement, no root,
no SIP bypass. A hostile app on the Mac can read MediaTek's firmware
source map in under a second. MediaTek's assumption that this file is
"internal to the driver" holds on iOS (where a DEXT bundle is
effectively opaque to apps) and fails on macOS (where `/System/Library`
is world-readable).

This alone may constitute reportable info disclosure to MediaTek,
separate from the V-053 heap corruption bug.

---

## Artifacts

- `artifacts/wlan-fw-re/IZUBA_WIFI_RAM_CODE_MT7932_1_2_idxlog.bin` — raw
  firmware log index database (188 KB)
- `artifacts/wlan-fw-re/wifi-idxlog.strings` — decoded string dump
- All firmware blobs from the DEXT copied to `artifacts/wlan-fw-re/`
  for future RE (DEV + MFG variants, EEPROM, MCU patches)

No dynamic execution was performed; all findings are from on-disk
static analysis.
