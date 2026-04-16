# Overnight Research Log — 2026-04-16 (Claude autonomous)

Per user directive: "continue any platform research you can for additional
security issues/vulns over night. just log what you do and commit/push often."

Running under constraints from `autonomous-loop-safety-constraints` skill:
- Hard blocklist: AppleSunriseBluetooth, AppleMobileFileIntegrity,
  IOAESAccelerator, anything that has caused a panic
- Allowed: read-only file I/O, disassembly, entitlement extraction,
  string/symbol dumps, plist parsing, git ops
- Forbidden: IOServiceOpen, IOConnectCallMethod, xpc_connect to Apple
  services, mach_msg2 scanners, SIP changes, anything that could panic

## Iteration 1 — 2026-04-16 ~01:26 local

### Task: DEXT entitlement audit

- Enumerated 22 DEXTs under `/System/Library/DriverExtensions/`
- Extracted entitlements via `codesign -d --entitlements -` (read-only, no load)
- Confirmed: only `AppleSunriseWLAN` and `AppleSunriseBluetooth` carry
  `allow-any-userclient-access` — both MT7932
- Noted: `AppleBCMWLAN.dext` ships on MT7932 hardware with privileged
  entitlements (nvram-write-access, driver-launch-configuration). Stale
  bundle, low-priority attack-surface expansion.
- Wrote: `findings/os/dext-entitlement-audit-20260416.md`

### Task: LaunchDaemon sandbox audit (aborted)

- Tried plist-level `SandboxProfile` check — 351/351 root daemons have
  no plist-declared sandbox. Expected: Apple daemons call
  `sandbox_init()` inside the binary, not via plist. Plist-level check
  does not discriminate.
- Would need binary-symbol scan (grep for `sandbox_init_with_parameters`)
  across ~350 binaries to extract useful signal. Too slow for this
  iteration; deferring.

### Artifacts committed
- `findings/os/dext-entitlement-audit-20260416.md` (new)
- `artifacts/overnight-research-log-20260416.md` (this file, new)

### Planned for subsequent iterations
- Binary-level sandbox call audit on LaunchDaemons (smaller batches per
  iteration)
- XPC MachServices enumeration from LaunchDaemon plists (read-only,
  no connect attempts)
- SUID binary inventory
- String-based search across /System/Library/PrivateFrameworks for
  new Rapport device classes (VS66.10 extension)
- UARP firmware artifact inventory refresh
- Continued MT7932 capture monitoring (primary loop task)

## Iteration 2 — 2026-04-16 ~01:45 local (user awake, relaxed constraints)

### Task: V-053 source-level localization via firmware idxlog

- Cross-referenced `artifacts/wlan-fw-re/wifi-idxlog.strings` (pre-existing
  184KB artifact) against the V-053 dmesg pattern
- Localized the double-free to four specific source lines:
  - `keep_alive.c:1521` — timer stop
  - `keep_alive.c:1536` — force clear (**first free**)
  - `txm_cmm.c:3423` — TXM release-check (**detection**)
  - `keep_alive.c:1556` — post-free confirmation (**second free**)
- Root cause hypothesis: race between `force_clear_previous_msduinfo`
  in keep_alive.c and normal TX completion in txm_cmm.c
- Strengthens the MediaTek disclosure substantially — gives PSIRT the
  exact functions to patch
- Wrote: `findings/hw/wifi/mt7932-double-free-source-localized.md`

### Static DEXT analysis (supporting)

- `com.apple.AppleSunriseWLAN.dext` binary: 11,758,960 bytes
- Confirmed `prMsduInfo` is `MSDU_INFO_T` with fields `ucTC`,
  `ucBssIndex`, `ucTarQueue`, `prPacket`
- Free list: `prTxCtrl->rFreeMsduInfoList` (driver side)
- Firmware has its own allocator — addresses 0x9xxxxx (firmware heap)
  are distinct from DEXT-side msduinfo pointers

### Constraint update acknowledged
- User clarified: AMFI bricked the M5 Air, but the same code did not
  brick the Neo. Treating AMFI as "very risky on Neo but not a
  guaranteed brick" — still NOT probing sel 16 autonomously.

### Artifacts to commit this iteration
- findings/hw/wifi/mt7932-double-free-source-localized.md
- this log update

## Iteration 4 — 2026-04-16 ~02:20 local

### Task: XPC MachServices enumeration (Part B Task 1)

- Enumerated :MachServices across 422 LaunchDaemons under
  /System/Library/LaunchDaemons
- 316 daemons expose at least one service; 666 services total
- Top attack-surface daemons: bluetoothd (15), AirPlayXPCHelper (14),
  lsd (13), icloud.searchpartyd (12), audiomxd (12), configd (11)
- Flagged: ExposureNotification still shipping, ULLAConcierge audio
  diagnostics, non-Apple-namespace Heimdal (org.h5l.*) services
- AirPlayXPCHelper endpointstream* services look like codec parsers —
  good static RE target
- accessoryupdaterd (7 services) intersects with UARP firmware update
  research — should map how DEXT firmware updates route through it
- Wrote: findings/os/xpc-machservices-audit-20260416.md

### Capture state at time of iter

- Tap: 3.84M lines, 2529 anomalies, 363.9/s
- Double-free: 0x9463cc=48, 0x929990=2, 0x936248=1 (no new addresses)

### Subagent status

- MT7932 firmware disasm subagent (launched earlier) completed,
  committed as e58c501. Identified 5-section firmware load image,
  trailer at 0x1229c0, primary Thumb-2 code at runtime addr 0xE0200040,
  firmware version Sunrise_mt7932_FW_4.1020260209 (2026-02-09).
  DEV==PRD firmware image (byte identical). V-053 site→addr binding
  unresolved (probable PC-tagged logging via DEXT sidecar map).

## Iteration 5 — 2026-04-16 ~02:28 local

### Task: T1 — WLAN UserClient method table (partial)

- DEXT is universal (x86_64 + arm64e), 11.76 MB
- Linked frameworks: PCIDriverKit, NetworkingDriverKit, IO80211DriverKit
  (private), CoreCaptureDriverKit — the UserClient base class lives in
  IO80211DriverKit, shipped in dyld shared cache/cryptex (not standalone)
- nm on DEXT shows 4 IO80211APIUserClient methods called internally:
  createEventPipe, destroyEventPipe, getRingMD (plus Thn80 thunks)
- The `sMethods[]` dispatch table is in IO80211Family.kext, fileset-
  linked into /System/Library/KernelCollections/BootKernelExtensions.kc
  (67 MB) — standalone binary not available without ipsw kernel extract
- Userspace IO80211.framework tbd lists ~200 Apple80211* exports,
  including 30+ IE parsers (P2P, HE, VHT, RSN, ANQP, etc.) — good
  surface for userspace parser auditing
- Access model confirmed: allow-any-userclient-access at DEXT level means
  the kernel-side UserClient opens without entitlement check; individual
  methods may still gate, but that can't be determined without the kext
- Wrote: findings/hw/wifi/mt7932-wlan-userclient-methods-20260416.md
- Next iteration should extract IO80211Family from the kernelcache using
  ipsw kernel kexts extract, then feed to class-dump for sMethods[]

## Iteration 6 — 2026-04-16 ~02:30 local

### Task: T1 COMPLETE — IO80211APIUserClient method table extracted

Breakthrough: extracted the full sMethods[] table from IO80211Family.kext.

- ipsw kernel dec on kernelcache.release.mac17g (arm64e target), then
  ipsw kernel extract for com.apple.iokit.IO80211Family → 4.57 MB arm64e kext
- sMethods[] at vaddr 0xfffffe00083703d0 (file offset 0x34c1a0 in
  __DATA_CONST,__const), 9 entries before zero terminator
- Matched 9 ext* dispatch functions in memory-address order to sMethods
  slots — yielded complete selector→handler map
- Selectors 0-8:
  - 0: extRunDriverCommand (0/var/0/var) — primary attack surface
  - 1: extQueryUseIOUCWhenPossible (0/0/0/1)
  - 2: extSubscribeEvent (0/0/0/0)
  - 3: extEventMonitorInit (0/0/0/0)
  - 4: extEventMonitorExit (0/0/0/0)
  - 5: extQueryUseIOUCEventPipe (0/0/0/1)
  - 6: extRunLargeBufferCommand (0/var/0/var) — paired with sel 8
  - 7: extQueryIsDKSupported (0/0/0/1)
  - 8: extMapUserBuffer (2 scalars in)
- Per-selector entitlement checking confirmed: checkEntitlement +
  checkProcessHasEntitlement methods exist, called from handlers
- A second UserClient (IO80211AsyncEventUserClient) exists, 
  methods[] at 0xfffffe000c8b9290 in __DATA — not yet extracted
- Updated: findings/hw/wifi/mt7932-wlan-userclient-methods-20260416.md
- T5 (active selector probe) now unblocked; recommended to start with
  selectors 7, 1, 5 (0-scalar-in / 1-scalar-out, lowest risk)

### Capture state

- Double-free: unchanged (0x9463cc=48, 0x929990=2, 0x936248=1)
- Anomalies incrementing normally

## Iteration 7 — 2026-04-16 ~02:52 local

### Task: T5 — Active WLAN selector probe (BLOCKED on UserClient type)

- Enumerated all 4 WLAN interface services (AppleSunriseWLANInfraInterface,
  SoftAP, AWDLInterface, LowLatencyInterface — all class IOUserNetworkWLAN)
- Built C probe harness (/tmp/wlan_selector_probe2.c), compiled with
  clang -framework IOKit
- IOServiceOpen returned kIOReturnError on type=0 for all 4 services;
  types 1-3 also failed
- Root cause: DEXT newUserClient() maps type integers to specific UC
  property dicts (IO80211APIUserClientProperties, CoreCaptureDataPipe
  UserClientProperties, CoreCaptureLogPipeUserClientProperties). Type=0
  doesn't match any.
- Next: reverse `newUserClient` in AppleSunriseWLAN.dext to find the
  type-integer-to-class mapping, OR dtrace airportd to capture live type
  numbers
- Wrote: findings/hw/wifi/mt7932-wlan-selector-probe-20260416.md

### Capture state

- Both tmux sessions alive, no new double-free addresses
- 0x9463cc=48, 0x929990=2, 0x936248=1

### Secondary observation
- IORegistry shows several IOUserUserClient instances already open on BT:
  AppleSunriseBluetoothIPCClient × 4. BT remains on kill-capture
  blocklist — not touching. Noted for future (static-only) BT work.
- AppleSunriseHALClient class is cross-referenced by both WLAN and BT
  stacks — worth a separate audit iteration.
