# AppleSunriseWLAN UserClient Surface — COMPLETE Method Table

**Date:** 2026-04-16
**Scope:** Static analysis of `AppleSunriseWLAN.dext` and
`IO80211Family.kext` (arm64e, extracted from `kernelcache.release.mac17g`)
**Status:** **COMPLETE for IO80211APIUserClient** (9 selectors). Async
client and Skywalk interface method tables also located but not yet
cracked.
**Platform:** MacBook Neo (A18 Pro / t8140), macOS 26.4.1

## Headline

`IO80211APIUserClient` exposes exactly **9 external methods** (selectors
0-8). Any process on the system can open this UserClient (`AppleSunriseWLAN.dext`
carries `allow-any-userclient-access = true`). The per-selector
entitlement check (`checkEntitlement` / `checkProcessHasEntitlement`)
exists and is called inside the `ext*` handlers — so the final
authorization happens per-method, not at open.

## sMethods[] Table

Extracted from `IO80211Family.kext` `__DATA_CONST,__const` at runtime
address `0xfffffe00083703d0` (file offset `0x34c1a0`).
Each entry is 24 bytes: `IOExternalMethodDispatch { fn*; uint32 scIn;
uint32 sIn; uint32 scOut; uint32 sOut; }`. Variable-size struct
in/out is encoded as `0xFFFFFFFF`.

Selector → handler mapping (dispatch functions match sMethods entries
in memory-address order — every `ext*` function address matches its
sMethods slot):

| Sel | Handler | scIn | sIn | scOut | sOut | Purpose |
|-----|---------|------|-----|-------|------|---------|
| 0 | `extRunDriverCommand`          | 0 | var | 0 | var | generic driver command: opaque request/response struct, DEXT-defined |
| 1 | `extQueryUseIOUCWhenPossible`  | 0 | 0   | 0 | 1   | query flag: should caller route through UserClient rather than old IOCTL path |
| 2 | `extSubscribeEvent`            | 0 | 0   | 0 | 0   | subscribe to async WLAN events (uses arguments struct internally) |
| 3 | `extEventMonitorInit`          | 0 | 0   | 0 | 0   | initialize the event monitoring session |
| 4 | `extEventMonitorExit`          | 0 | 0   | 0 | 0   | tear down the event monitoring session |
| 5 | `extQueryUseIOUCEventPipe`     | 0 | 0   | 0 | 1   | query flag: should caller use the UC event pipe |
| 6 | `extRunLargeBufferCommand`     | 0 | var | 0 | var | large-buffer (mapped) driver command variant |
| 7 | `extQueryIsDKSupported`        | 0 | 0   | 0 | 1   | query flag: is DriverKit DEXT path supported |
| 8 | `extMapUserBuffer`             | 2 | 0   | 0 | 0   | map a user buffer (two scalars: address+length) |

### Runtime addresses (arm64e kext, restore vmaddr `0xfffffe0007...`)

```
extRunDriverCommand             fffffe000a4a5740
extQueryUseIOUCWhenPossible     fffffe000a4a575c
extSubscribeEvent               fffffe000a4a57f8
extEventMonitorInit             fffffe000a4a58b8
extEventMonitorExit             fffffe000a4a5920
extQueryUseIOUCEventPipe        fffffe000a4a5988
extRunLargeBufferCommand        fffffe000a4a5a24
extQueryIsDKSupported           fffffe000a4a5a40
extMapUserBuffer                fffffe000a4a5a64
_runDriverCommandHelper         fffffe000a4a5a84  (called by sel 0 / 6)
_runLargeBufferCommandHelper    fffffe000a4a6d78  (called by sel 6)
externalMethod (dispatcher)     fffffe000a4a5664
checkEntitlement                fffffe000a4a4074
checkProcessHasEntitlement      fffffe000a4a5100
reportUnentitledProcess         fffffe000a4a495c
postCoreAnalyticsEventForUnentitledProcess  fffffe000a4a4484
```

## Attack Surface Implications

### Selectors 0 and 6 — `extRunDriverCommand` / `extRunLargeBufferCommand`

These are the **primary attack surface**. Variable-size struct in / out
means the caller passes an opaque request that the dispatch helper
parses. The `_runDriverCommandHelper` function (fffffe000a4a5a84) is the
actual parser — it will deserialize the struct and dispatch to subcommands
based on a type byte. The helper name and the fact there are two of them
(normal vs "LargeBuffer") suggests:

- Small-path: via selector 0, passes request+response inline in the
  `IOExternalMethodArguments` struct.
- Large-path: via selector 6, caller first calls `extMapUserBuffer`
  (selector 8) to map a userspace buffer, then selector 6 to
  execute against the mapped buffer.

**This is exactly the surface the MT7932 DEXT would receive firmware
commands through.** Understanding `_runDriverCommandHelper`'s subcommand
dispatch is the direct path to identifying which selectors touch
`CMD_ID:0x..` firmware commands observed in dmesg.

### Selector 8 — `extMapUserBuffer`

Takes two scalars (likely `address` and `length`). Calls
`mapUserBuffer(uint64_t, uint64_t)` (member at `fffffe000a4a5a74`).
Classic memory-mapping primitive — worth checking for overflow bugs in
the length handling, and for whether the mapping can point at kernel
memory if the caller specifies an interesting address.

### Selectors 1, 5, 7 — Capability Queries

`extQueryUseIOUCWhenPossible`, `extQueryUseIOUCEventPipe`,
`extQueryIsDKSupported` all return 1 scalar (likely a bool). Low-risk
surface — they're feature probes for the caller. Not high-priority.

### Selectors 2, 3, 4 — Event Subscription

`extSubscribeEvent`, `extEventMonitorInit`, `extEventMonitorExit`. Zero
scalars and zero structs (in the table) — but `extSubscribeEvent` is
non-trivial (it reaches into `IOExternalMethodArguments` directly for
a custom format not declared in the dispatch table). This is how
airportd / sharingd receive async WLAN events. Worth auditing for
confused-deputy or TOCTOU bugs.

### Per-selector entitlements

`IO80211APIUserClient::checkEntitlement` and
`checkProcessHasEntitlement` are implemented. The `ext*` handlers
typically call these early with a specific entitlement key (to be
determined via disassembly of the handler prologue). So while
**IOServiceOpen** on the UserClient is unrestricted (thanks to
`allow-any-userclient-access` on the DEXT side), the selectors likely
require specific entitlements like `com.apple.private.wifi.driverkit`
to actually do anything.

**Key question to resolve next:** which selectors require which
entitlements? This is the gap between "any app can open the UserClient"
and "what can an unentitled app actually accomplish?"

## The Second UserClient — IO80211AsyncEventUserClient

A separate UserClient class exists: `IO80211AsyncEventUserClient` with
its own `externalMethod` at `fffffe000a43256c` and `methods[]` table
(note lowercase `m`) at `fffffe000c8b9290` in `__DATA` (mutable). Not
yet extracted — deferred to next iteration.

Its existence suggests a split: synchronous API (IO80211APIUserClient)
vs asynchronous event delivery (IO80211AsyncEventUserClient). The async
one likely has fewer and simpler methods (register/unregister event
handlers, receive async messages).

## Active Probe Prereqs (T5 unblocked)

With the selector table known, active probing becomes safer and more
informative:

1. Open `IO80211APIUserClient` via `IOServiceMatching("IO80211APIUserClient")`
   + `IOServiceOpen` (type=0 / default).
2. Call selector 7 (`extQueryIsDKSupported`) first — 0 scalars in,
   1 scalar out — lowest-risk probe to verify connection.
3. Call selectors 1 and 5 — same 0/0/0/1 pattern.
4. Call selector 4 (`extEventMonitorExit`) — deinit path, should no-op
   if no init.
5. Do NOT call selectors 0, 6, 8 (or 2, 3) without understanding the
   arg structure first — selector 0's variable-size struct probably
   needs a valid request header or the helper panics.

Bound the probe to 60 s, stop at first error, log IOReturn code per
selector. Safe under the relaxed constraints.

## Methodology

- **Kernelcache source:** `/System/Volumes/Preboot/.../restore/kernelcache.release.mac17g`
- **Decompressed via:** `ipsw kernel dec` (blacktop/ipsw v3.1.671)
- **Kext extracted via:** `ipsw kernel extract com.apple.iokit.IO80211Family`
- **Table parsed:** Python `struct.unpack` on 24-byte entries starting
  at file offset 0x34c1a0, terminated at first zero function pointer
- **Function lookup:** `nm` on the extracted kext, pattern-matched
  `ext*` methods, matched in ascending address order to sMethods slots

**No IOKit services opened; no XPC; no process execution beyond
`ipsw`, `nm`, `otool`, `python3`, `dd`. Pure static analysis.**

## Next Steps

1. **Disassemble `_runDriverCommandHelper` and `_runLargeBufferCommandHelper`**
   to extract the subcommand type enum — this is the direct path from
   userspace selector to MT7932 firmware `CMD_ID`.
2. **Extract IO80211AsyncEventUserClient methods[]** (the async-side
   UserClient). Smaller table, same technique.
3. **Disassemble `ext*` handler prologues** to extract per-selector
   entitlement checks — determine what any-app can actually do vs. what
   requires `com.apple.private.wifi.driverkit`.
4. **T5: Active probe** — now unblocked; run safe read-only selectors
   (1, 4, 5, 7) from an unentitled process to confirm the table is
   correct and observe which selectors return `kIOReturnNotPrivileged`.
5. **Cross-reference firmware `CMD_ID:0x..` with userspace call sites**
   in airportd / wifip2pd to map selectors to MT7932 commands observed
   in dmesg.

## Provenance

- Overnight autonomous research loop, iter 6
- Completion of T1 begun in iter 5
- All static file analysis. No device probed, no kernel state modified.
- Related: `findings/hw/wifi/wifi-mt7932.md`,
  `findings/os/dext-entitlement-audit-20260416.md`,
  `findings/hw/wifi/mt7932-double-free-source-localized.md`
