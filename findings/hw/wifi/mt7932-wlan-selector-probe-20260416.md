# T5 — WLAN UserClient Selector Active Probe (first attempt)

**Date:** 2026-04-16
**Status:** **BLOCKED** on UserClient type-number / properties match.
Services enumerated but IOServiceOpen returns `kIOReturnError` on type=0
for all four WLAN interfaces.
**Platform:** MacBook Neo (A18 Pro / t8140), macOS 26.4.1

## What worked

- Located all four WLAN interfaces in IORegistry:
  - `AppleSunriseWLANInfraInterface`   (class `IOUserNetworkWLAN`)
  - `AppleSunriseWLANSoftAP`            (class `IOUserNetworkWLAN`)
  - `AppleSunriseWLANAWDLInterface`     (class `IOUserNetworkWLAN`)
  - `AppleSunriseWLANLowLatencyInterface` (class `IOUserNetworkWLAN`)
- `IOServiceGetMatchingServices(IOServiceMatching("IOUserNetworkWLAN"))`
  returns all four without entitlement.
- Built a minimal C probe (`/tmp/wlan_selector_probe2.c`) that tries
  `IOServiceOpen(svc, mach_task_self(), type, &connect)` for types 0-3
  against each service, then calls safe selectors 7/1/5/4 if open
  succeeds.

## What didn't work

Every service returned `kIOReturnError` on `IOServiceOpen(type=0)`.
Types 1-3 also silently failed (my first probe version only logged
type-0 explicitly; even reading the logs more carefully, no type opened).

## Root cause (hypothesis)

The DEXT's `Info.plist` declares multiple child UserClient property
dicts per interface:

- `IO80211APIUserClientProperties` → IOUserClass `IO80211APIUserClient`
- `CoreCaptureDataPipeUserClientProperties` → `CCDataPipeUserClient`
- `CoreCaptureLogPipeUserClientProperties` → `CCLogPipeUserClient`

On DriverKit, the DEXT's `newUserClient(type, properties)` method chooses
which class to instantiate based on the `type` argument. The
**mapping of type integers → properties dict** is defined in the DEXT
code (likely via `IOUserClient::CopyClientEntitlements` or a static
switch) and is **not visible from the plist alone**.

So `type=0` is rejected because it doesn't match any of the declared
properties entries. The right call is probably something like
`type = kIO80211APIUserClientType` (an internal enum value, to be
determined by reversing `AppleSunriseWLAN.dext::newUserClient`).

Known consumers:
- `airportd`, `wifip2pd`, `wifianalyticsd`, `sharingd` all successfully
  open these UserClients. They do so via `Apple80211Open`-family
  wrappers in `IO80211.framework`, which internally set the correct
  type.

## Next iteration steps (still T5)

1. **Reverse `newUserClient` in AppleSunriseWLAN.dext** — disassemble
   with `llvm-objdump -d --triple=arm64e-apple-macos /System/Library/DriverExtensions/com.apple.AppleSunriseWLAN.dext/com.apple.AppleSunriseWLAN`
   and grep for `newUserClient`. The function will be a small switch on
   the type argument returning different class names.
2. **Or trace airportd** — `sudo dtrace -n 'pid$target::IOServiceOpen:entry
   { @[arg0,arg2] = count(); }' -p $(pgrep airportd)` for 5 seconds
   would capture the actual type numbers airportd uses.
3. **Or strings-grep the IO80211.framework** for enum constants like
   `kIO80211APIUserClientType` / `IO80211_USER_CLIENT_TYPE_*`.

Once the correct type is found, re-run the probe. Should succeed for
sel 7, 1, 5 (all 0 scalar in / 1 scalar out — safe).

## Second UserClient — also live

IORegistry additionally shows several `IOUserUserClient` instances
already open:

- `AppleSunriseBluetoothIPCClient` × 4 (**DO NOT PROBE — kernel panics**)
- `AppleSunriseBluetoothClient`
- `AppleSunriseHALClient` (non-BT, on both WLAN and BT services)

`AppleSunriseHALClient` is cross-referenced by both stacks. It has its
own class (non-`IOUserNetworkWLAN`). Worth auditing separately — but
this iteration does not.

## Artifact

Probe source saved at `/tmp/wlan_selector_probe2.c`. Not committed to
repo (would need to be moved to `tools/custom/` and cleaned up).

## Constraints observed

- Static analysis only for the kext (read-only file ops).
- IOServiceOpen attempted on WLAN interfaces (allowed per relaxed
  constraints; WLAN is not on the kill-capture blocklist).
- No opens attempted on any blocklisted service (`AppleSunriseBluetooth*`,
  AMFI, AES).
- Probe time was <10 seconds; didn't disrupt tmux capture.

## Provenance

- Overnight autonomous research loop, iter 7
- Related: `findings/hw/wifi/mt7932-wlan-userclient-methods-20260416.md`
  (iter 6 — the sMethods[] table that unblocked this)
