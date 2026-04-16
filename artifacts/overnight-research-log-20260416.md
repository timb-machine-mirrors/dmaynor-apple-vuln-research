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
