# Firmware Observability as a Research Primitive

**Date:** 2026-04-15
**Scope:** macOS on Apple Silicon (first observed on A18 Pro / t8140,
MacBook Neo, macOS 26.4.1), generalizes to any Apple Silicon device
running MediaTek MT79xx WiFi/BT and — as the survey in
`findings/os/dmesg-kernel-log-leak-survey-2026-04-15.md` shows —
to at least 30 other Apple subsystems.

---

## Summary

The MT7932 WiFi/BT firmware ships with **development-grade logging
left enabled in production**. It streams its internal state machine to
the macOS kernel log at sustained 140+ lines/sec. Combined with a
separate **source-file/line-number reverse lookup database** that
ships in the DEXT bundle
(`IZUBA_WIFI_RAM_CODE_MT7932_1_2_idxlog.bin`, 3,312 entries covering
195 source files), every line in the log maps back to an exact source
location in MediaTek's codebase.

This isn't a single bug. It's an **attack-surface discovery primitive**:
a way to map, observe, and eventually manipulate a closed third-party
firmware without any reverse engineering beyond reading logs.

And it's not unique to MediaTek. The kernel-log leak survey shows
Apple itself does the same thing in at least 30 subsystems: SEP,
TouchID, camera, ANE, AMFI, sandbox, APFS. The trust-model assumption
that "only the vendor reads these logs" fails on macOS as cleanly as
the IOKit-entitlement assumption fails in
`findings/analysis/mobile-to-mac-trust-model-gap.md`.

---

## The Primitive

### 1. Observation — the live firmware log stream

Any process that can read `dmesg` (privileged on macOS 26, or any
process with a diagnostic logging entitlement) gets, in real time:

- Firmware command dispatch (`CMD_ID:0xXX SECBUF:N SEQ:N LEN:N FID:N
  ECID:0xNN option:N`) — 24 distinct CMD_IDs observed, 48 unique
  (cmd_id, length) pairs
- PM state transitions (8 states, bi-directional)
- DMA scheduler resets
- Keepalive lifecycle events (`Sending KALIVE`, `kalive frame … has
  been freed`)
- Coexistence arbitration (WiFi↔BT, 3,244 unique COEX message shapes
  in 20 min of idle)
- CCA / SmartCCA state machine
- Link quality, throughput, PER
- SKB allocation tracking
- DNS packet interception in the driver (yes, DNS is intercepted in
  firmware for Bonjour offload)
- NAN (WiFi Aware) state
- mDNS record processing (firmware parses mDNS!)

The MT7932 dmesg tap tool
(`tools/custom/mt7932-dmesg-tap/mt7932_tap.py`) demonstrates
automated ingest and classification of this stream. 235K events over
20 min, 20 event types, sub-MB anomalies log per hour.

### 2. Symbolication — the idxlog database

`IZUBA_WIFI_RAM_CODE_MT7932_1_2_idxlog.bin` is a newline-delimited
text file containing 3,312 records of the form:

    $&<source_file>.c:<line>:<printf_format>

The firmware sends compact binary indexes to the host; the driver
looks them up in this file and renders the decoded strings that reach
dmesg. The file is **readable by any process with normal file-read
permissions** at `/System/Library/DriverExtensions/.../IZUBA/`. No
root, no entitlement, no SIP bypass.

With this file alone we can:

- Map every captured log line back to `source_file.c:line`
- Enumerate the 195 source files that comprise the firmware
- Grep for security-interesting format strings (`overflow`, `assert`,
  `double release`, `panic`, `bounds`)
- Compute code-density per subsystem (log count per source file as a
  proxy for complexity, hence bug density)

### 3. Correlation — scripted stimulus + timing analysis

Because the dmesg stream is continuous, any host-initiated WiFi
activity is visible in the log within milliseconds. The stimulus
driver (`tools/custom/mt7932-stimulus-driver/stimulus_driver.py`)
fires labeled, read-only WiFi operations (`wdutil info`,
`networksetup -getinfo`, `ping`, DNS burst, HTTP fetch, idle
baseline) on a rotation, and writes begin/end JSON markers to a
separate log. The correlation analyzer
(`analyze_correlation.py`) then computes, per stimulus, the
event-type rate multiplier in the stimulus window vs. idle baseline.
Events that fire at 3x+ baseline during a given stimulus are attributed
to that stimulus.

This closes the loop:
- **Observe** a CMD_ID in dmesg → **symbolicate** it to a source file
  → **correlate** it to user-visible activity → now you know what it
  does.

Over a single overnight capture (9 hours, ~104 stimulus events, 8
categories) you can build a statistically confident CMD_ID →
activity mapping for the entire command space without ever
disassembling a firmware binary.

---

## Pre-existing bug value unlocked

### V-053 (MT7932 firmware double-release)

Before tonight: "we saw `Potential risk of double release` fire in
dmesg once."

After tonight:
- **Exact source site** of the warning: `txm_cmm.c:3423`
- **Exact source site** of the companion log: `keep_alive.c:1556`
- **Adjacent "force clear" path** suggesting root cause:
  `keep_alive.c:1536: kalive frame[%u], force clear previous msduinfo %x`
- **Stimulus correlation signal**: small HTTP fetches correlate with
  `fw_kalive_free` at >3x baseline — we can drive the bug
- **Full keepalive FSM** visible in dmesg with all MAC addresses
  format-redacted but pointer/length fields intact

The bug goes from "one-shot observation" to "target we can reliably
reproduce, minimize, and probe." This is the whole qualitative shift.

### mDNS in firmware (new attack surface)

From `mdns.c` in the idxlog: the WiFi firmware has a full mDNS parser
for Bonjour offload. Six distinct overflow/bounds-error log sites
exist inside that parser. mDNS is UDP/5353, received off the air,
processed in firmware even when the host is asleep. Prior art
(Broadpwn, Project Zero on Broadcom) established that remote
firmware RCE via malformed frames is the highest-value WiFi chip
target; our access to MediaTek's mDNS source tree now gives us a
directly-auditable attack surface.

### NAN in firmware

`nan_sync.c`, `nan_action.c`, `nan_data.c`, `nan_stat.c`,
`nan_schedule.c`, `nan_warp.c`. NAN (WiFi Aware) runs in firmware
and is a peer-to-peer AP-free protocol, reachable from neighbor
devices without authentication. Separately, `WiFiAwarePublisher` /
`WiFiAwareSubscriber` classes instantiate from unprivileged macOS
processes (per `findings/os/mt7932-wifi-advanced-features.md`).
Two-sided attack surface.

---

## Same pattern, Apple subsystems

The kernel-log leak survey found the identical pattern in at least
30 Apple-owned subsystems:

- `AppleMesaSEPDriver` (TouchID) ships internal Apple build-root UUIDs
  and source file paths with 10,000+ line numbers
- `AppleSEPGenericTransfer` logs every SEP command code and length
- `AppleBiometricServices` logs every TouchID operation timing
- `AppleH16CameraInterface` logs camera UserClient open/close with
  PIDs — **TCC-bypass observation of camera use**
- `AppleH16ANEInterface` logs ML inference counters
- `AppleSystemPolicy` logs every app launch attempt with full path
- `AppleSEPKeyStore` logs every failed keychain operation with PID +
  selector + source line
- Kernel networking logs every UDP connect with process name

Every one is symmetric to the MT7932 story: production debug logging
designed for an environment where only the vendor / OS reads the
logs (iOS) shipped unchanged to macOS where anyone can.

---

## Relationship to the mobile-to-mac trust model gap

`findings/analysis/mobile-to-mac-trust-model-gap.md` identifies a
vulnerability class: iOS drivers lack access controls on macOS because
iOS provides them at the platform level.

**This finding extends the class.** The trust gap isn't just about
IOKit entitlements. It's also about **who can see debug output**:

| Property | iOS | macOS |
|----------|-----|-------|
| App can read kernel ring buffer | No | Yes (via sudo, logging entitlements, or logd exploits) |
| DEXT bundle contents readable | No (sandboxed) | Yes (`/System/Library/DriverExtensions/` is world-readable) |
| Firmware artifacts in DEXT readable | No | Yes |
| Unified log readable by apps | No (sandbox blocks logd XPC) | Yes with right entitlement |

Every leak in the survey document and every firmware observability
affordance described here is driven by the same iOS→macOS platform
assumption failure. The fix isn't per-driver — it's re-establishing
the "only the vendor can read this" guarantee that iOS provided and
macOS doesn't.

---

## Research implications going forward

1. **Don't start with disassembly. Start with dmesg.** On any
   third-party firmware loaded on Apple Silicon, check for shipped
   idxlog-style databases and for firmware-side debug logging
   reaching dmesg. If either exists, you have observability for
   free.
2. **The CMD_ID space is finite and enumerable.** 24 observed in
   20 min; overnight captures will converge to the full command
   space. Each CMD_ID has a source file and line number. This
   becomes a protocol RE project, not a binary RE project.
3. **Stimuli beat fuzzing for attribution.** Random fuzzing tells
   you "this crashed." Labeled stimuli tell you "this *specific*
   activity caused that CMD_ID to fire at an anomalous rate — now we
   know what that CMD_ID is for."
4. **The Apple-side survey is reportable.** Every entry is a
   specific, reproducible information disclosure. A bundle of the
   highest-value leaks (Mesa/SEP internal build strings, camera TCC
   bypass via log observation, kernel-pointer leak) is its own
   submission track — separate from any firmware findings.
5. **MediaTek disclosure track.** The idxlog database readability
   is, separately, a vendor-level info disclosure. Worth including
   in any future MediaTek PSIRT disclosure because it will motivate
   them to ship compiled-out release builds.

---

## Tooling produced tonight

1. `tools/custom/mt7932-dmesg-tap/` — live ingest + parsing +
   anomaly detection on the firmware log stream
2. `tools/custom/mt7932-stimulus-driver/` — labeled scripted
   stimuli that drive chip activity in a read-only, disruption-free
   manner
3. `tools/custom/mt7932-stimulus-driver/analyze_correlation.py` —
   post-hoc CMD_ID → activity attribution using baseline-vs-window
   rate analysis

All three compose: tap captures, driver stimulates, analyzer
correlates. The resulting output is an activity-attributed CMD_ID
table for every command the firmware supports.

---

## Artifacts produced

- `artifacts/wlan-fw-re/IZUBA_WIFI_RAM_CODE_MT7932_1_2_idxlog.bin`
  (188 KB) — the reverse-lookup source map
- `artifacts/wlan-fw-re/wifi-idxlog.strings` — decoded string dump
- Continuous overnight capture producing parsed + anomaly logs and
  rotating stimulus markers; details in
  `findings/hw/wifi/mt7932-firmware-static-analysis.md` and
  `findings/os/dmesg-kernel-log-leak-survey-2026-04-15.md`
