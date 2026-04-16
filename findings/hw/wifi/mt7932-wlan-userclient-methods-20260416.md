# AppleSunriseWLAN UserClient Surface — Static Characterization

**Date:** 2026-04-16
**Scope:** Static analysis of the AppleSunriseWLAN DEXT and its linked
dependencies to characterize the IOKit UserClient surface that any
process can reach (owing to `allow-any-userclient-access = true`).
**Status:** **PARTIAL** — the UserClient method table lives in the
kernel-side `IO80211Family.kext`, which is fileset-linked into
`BootKernelExtensions.kc` (67 MB kernelcache). Full method-table
extraction requires unpacking the fileset — deferred.

## What is concretely known

### 1. DEXT architecture

- Binary: `/System/Library/DriverExtensions/com.apple.AppleSunriseWLAN.dext/com.apple.AppleSunriseWLAN`
- Universal Mach-O: x86_64 + arm64e
- Size: 11,758,960 bytes
- Linked dylibs/frameworks:
  - `IOFileValidation.framework` (private)
  - `PCIDriverKit.framework`
  - `NetworkingDriverKit.framework`
  - `IO80211DriverKit.framework` (private) ← **UserClient base class lives here**
  - `CoreCaptureDriverKit.framework` (private)
  - `DriverKit.framework`

### 2. DEXT-side IO80211APIUserClient references

Extracted via `nm` — these are the **methods the DEXT imports from
IO80211APIUserClient** (i.e., the base-class methods called by
overriding code in the DEXT):

```
IO80211SkywalkInterface::createEventPipe(IO80211APIUserClient*)
IO80211SkywalkInterface::destroyEventPipe(IO80211APIUserClient*)
IO80211SkywalkInterface::getRingMD(IO80211APIUserClient*, uint64_t)
IO80211VirtualInterface::createEventPipe(IO80211APIUserClient*)
```

Plus `__ZThn80_` thunk variants (virtual-base adjustments). These are
**internal framework-level methods**, not the external UserClient
selectors that userspace calls.

### 3. UserClient access path (where method numbers originate)

```
┌────────────────────────────────────────────────────────────┐
│ Userspace process (airportd, wifip2pd, sharingd, ANY app)  │
│   → IOServiceOpen("IO80211APIUserClient")                  │
│   → IOConnectCallMethod(selector, …)                       │
└────────────────────────────────────────────────────────────┘
                  │
                  ▼
┌────────────────────────────────────────────────────────────┐
│ Kernel: IO80211Family.kext                                 │
│   IO80211APIUserClient::externalMethod(sel, ...)           │
│   IO80211APIUserClient::sMethods[]  ← THE METHOD TABLE     │
│   dispatch to IO80211Interface / IO80211SkywalkInterface   │
└────────────────────────────────────────────────────────────┘
                  │  message passing to DEXT via NetworkingDriverKit
                  ▼
┌────────────────────────────────────────────────────────────┐
│ Userspace DEXT: AppleSunriseWLAN                           │
│   receives dispatched calls, operates on MT7932 via PCI    │
└────────────────────────────────────────────────────────────┘
```

The `sMethods[]` table that defines selector numbers, argument sizes,
and scalar/struct counts is **in the IO80211Family.kext binary**, not
in the DEXT. On Apple Silicon the kext is fileset-linked into
`/System/Library/KernelCollections/BootKernelExtensions.kc`.

### 4. Userspace wrappers (from IO80211.framework)

The `IO80211.framework` (TBD at
`/Library/Developer/CommandLineTools/SDKs/MacOSX26.4.sdk/.../IO80211.tbd`)
exports the userspace API that airportd and friends use to hit the
UserClient. These wrap `IOConnectCallMethod` with specific selector
numbers. Notable exports (partial; TBD has ~200):

```
Apple80211Scan / Apple80211ScanAsync / Apple80211ScanDynamic
Apple80211Get / Apple80211Set / Apple80211SetProperty
Apple80211RangeAsync / Apple80211RangingStopAsync
Apple80211RawGet / Apple80211RawSet
Apple80211RawStartMonitoringEventAll
Apple80211RawEventMonitoringInit / ...P2PEventMonitoringInit
Apple80211StartMonitoringEvent / Apple80211StopMonitoringEvent
Apple80211SetPower
Apple80211ParseAppleIE / Apple80211ParseHE_IEs / ...30+ parser funcs
airportd_send_command
```

Plus an extensive set of **parser functions** for 802.11 IEs (HE, HT,
VHT, RSN, P2P, ANQP, etc.). These parsers run **userspace** — if
reachable via XPC or other IPC from sandboxed apps, they're worth
auditing.

The parser list is large and notable for attack surface. Bugs in
`Apple80211ParseP2PIE` / `Apple80211ParseANQPData` / etc. would be
userspace issues (not kernel), but still exploitable cross-process
where parser output is trusted.

### 5. Active consumers (verified)

| Daemon | Entitlement | Role |
|--------|-------------|------|
| airportd | `com.apple.private.wifi.driverkit` | primary mgmt, scan, set |
| wifip2pd | `com.apple.private.wifi.driverkit`, `app-sandbox=true` | AWDL/AirDrop (sandboxed) |
| wifianalyticsd | ditto | diagnostics |
| sharingd | — (uses airportd/wifip2pd indirectly) | AirDrop sharing |

Note: **no kernel-level entitlement check gates UserClient opens** on the
DEXT (per `allow-any-userclient-access = true`). The above daemons have
entitlements for driver-access but the check happens in airportd/wifip2pd,
not at the kernel UserClient boundary.

## What remains unknown (blocked this iteration)

1. **`sMethods[]` method table contents** — size, selector count,
   per-method argument schema. Requires extracting IO80211Family from
   `BootKernelExtensions.kc`. Options:
   - `ipsw kernel kexts extract IO80211Family BootKernelExtensions.kc`
   - Apple's `kmutil` doesn't expose the internal binary directly
   - Manual Mach-O fileset unpacking
2. **Per-selector entitlement checks** — once the method table is
   extracted, each dispatch target must be read to see if it calls
   `IOUserClient::entitlementCheck` or similar. The DEXT-level
   `allow-any-userclient-access = true` means no entitlement is
   required to *open* the UserClient, but individual methods may
   still check.
3. **Which selectors reach the MT7932 firmware** — the TX command
   path (`CMD_ID:0x..` in dmesg) is one end of the chain; need to
   trace which userspace selector calls translate to which firmware
   commands.

## Next Steps

- **Next research iteration should extract IO80211Family from the
  kernelcache** (T-new: "kernelcache kext extraction").
  Install `ipsw` if not present; run `ipsw kernel kexts extract` on
  `/System/Library/KernelCollections/BootKernelExtensions.kc`.
  Feed the extracted binary to `class-dump` or `otool -ov` to get the
  UserClient method table.
- **Apple80211* parser audit** — cross-reference the parser list with
  known CVE classes (malformed IE → buffer overflow / OOB read). The
  list is roughly 30-40 parsers, good candidate for pattern-matching
  against common IE parsing bugs.
- **T5 (active selector probe)** can proceed in parallel — build a
  simple harness that opens `AppleSunriseWLANAppClient` /
  `IO80211APIUserClient` via IOServiceMatching and iterates low-number
  selectors to see which return `kIOReturnUnsupported` vs a real
  response. Time-box to 60s, one selector at a time. Allowed under
  the relaxed constraints.

## Provenance

- Overnight autonomous research loop, iter 5
- Static file reads only: nm, otool -L, strings, TBD grep
- No IOKit services opened, no XPC calls, no kernelcache extraction
- Related: `findings/hw/wifi/wifi-mt7932.md`,
  `findings/os/dext-entitlement-audit-20260416.md`
