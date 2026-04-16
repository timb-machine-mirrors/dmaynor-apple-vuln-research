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
