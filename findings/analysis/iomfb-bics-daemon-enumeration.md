# IOMFB_bics_daemon Enumeration

**Date:** 2026-04-22
**Binary:** `/usr/libexec/IOMFB_bics_daemon`
**Arch:** Mach-O arm64e, 130032 bytes
**Signed:** Apple Software Signing, Platform ID 26
**LaunchDaemon:** `com.apple.iomfb_bics_daemon`
**Runs as:** root (PID 109 on Neo, PID 338 on Air)
**Sandbox:** `iomfb_bics` (declared via seatbelt-profiles entitlement, but NO profile file found in /System/Library/Sandbox/Profiles)

## What is BICS?

**Built-In Compensation/Calibration System** -- NOT content security/DRM.

BICS manages display panel burn-in compensation, backlight calibration, and pixel uniformity correction. The strings reveal:
- `BICS pixel support` / `BICS backlight support` / `BICS no support`
- Burn-In Metric tracking: `com.apple.bim`, `com.apple.tbim` (tiled BIM)
- LTH = Luminance Transfer History (burn-in tracking per-pixel)
- TBICS = Tiled BICS (per-tile gain map for OLED panels)
- LAC/LACS = Luminance Aging Compensation
- BIC = Burn-In Compensation data
- BICAB = BIC Adaptive Brightness

Two known commands: `init` and `epoch`.

## Entitlements (Full List)

| Entitlement | Purpose |
|---|---|
| `com.apple.AppleNVMeEAN.allow` | Access to EAN (Embedded Apple NVMe) partition for persistent calibration data |
| `com.apple.QuartzCore.display-state` | Display state notifications |
| `com.apple.afk.user` | AFK (Apple Firmware Kit) endpoint access |
| `com.apple.private.applesepmanager.allow` | SEP manager access |
| `com.apple.private.iomfb.set-block` | Direct IOMFB framebuffer block writes |
| `com.apple.private.iomfb.set-block-client-profile` = `iomfb_bics_daemon` | Named client profile for IOMFB |
| `com.apple.private.power.notifications-temp` | Power state notifications |
| `com.apple.private.security.disk-device-access` | Raw disk device access |
| `com.apple.private.touch.eeprom.access` | Touch EEPROM access |
| `com.apple.private.xpc.launchd.ios-system-session` | iOS system session (macOS convergence) |
| `com.apple.security.exception.iokit-user-client-class` | RootDomainUserClient, AFKEndpointInterfaceUserClient |
| `com.apple.security.iokit-user-client-class` | IOMobileFramebufferUserClient |
| `platform-application` | Platform binary trust |
| `seatbelt-profiles` = `[iomfb_bics]` | Sandbox profile name |

## IOKit Connections

1. **IOMobileFramebufferUserClient** -- primary framebuffer interface for uploading compensation data
2. **RootDomainUserClient** -- power management (sleep/wake notifications)
3. **AFKEndpointInterfaceUserClient** -- Apple Firmware Kit (DCP/display coprocessor communication)
4. **AppleNVMeEAN** -- NVMe EAN partition for persistent storage of calibration data
5. **AppleANS2NVMeController** -- NVMe controller for BIS (Built-In Storage) partition access
6. **IOPMrootDomain** -- power notifications (registered listener)

## Linked Libraries

- CoreAnalytics (telemetry)
- libMobileGestalt (device identity)
- libamsupport, libauthinstall (auth/signing)
- AggregateDictionary (analytics)
- IOKit, IOMobileFramebuffer (display hardware)
- Foundation, CoreFoundation

## LaunchDaemon Configuration

- `RunAtLoad: true` -- starts at boot
- `EnablePressuredExit: false` -- cannot be killed under memory pressure
- `EnableTransactions: false` -- no graceful transaction handling
- Repeating XPC activity every 172800s (48 hours), GracePeriod 43200s (12h)
- `RequireScreenSleep: false` -- runs even with display awake
- `AllowBattery: false` -- only runs on AC power (burn-in compensation is power-intensive)
- `ProcessType: Background`

## Persistent Storage Locations

- `/private/var/iomfb_bics_daemon/` -- filesystem working directory
  - `.history`, `.unsecure_history`, `.bic`, `.test`
  - `.tbics_history`, `.tbics_gain_map`
  - `.lac`, `.test_lac`
  - `history_%R_%F` format (per-panel dated history)
- `/var/hardware/done` -- completion semaphore
- **EAN partition** (NVMe) -- persistent calibration data survives OS reinstall
- **BIS partition** (NVMe) -- Built-In Storage for disaster recovery LTH

## Why disk-device-access?

The daemon accesses raw NVMe partitions (EAN and BIS) to persist display calibration data that must survive OS reinstall. This is NOT about file-level disk access -- it's raw block device access to special NVMe namespaces. The `com.apple.AppleNVMeEAN.allow` entitlement pairs with `disk-device-access` for this purpose.

## Why SEP manager access?

Likely for authenticating panel identity. The daemon checks `panelID verification` and detects `new panel detected; invalidate stored LTH & BIC`. SEP may sign/verify panel identity to prevent calibration data spoofing between different panels (important for display warranty claims and ensuring compensation matches the actual panel installed).

## Device Coverage

Hardcoded model identifiers suggest this daemon is active on:
- iPhone 16/16 Plus (D421, D431)
- iPhone 15 Pro/Max (D52G, D53G)
- iPhone 16 Pro/Max (D53P, D54P)
- iPad variants (N157B, N158B, N157S, N158S)

All OLED-equipped devices where burn-in compensation matters.

## Air Comparison

Present and running on Air (PID 338), same binary path. This confirms M5 Air also has OLED panel compensation active (expected -- Air M5 has OLED display).

## C++ Class Hierarchy

From mangled names: `IOMFBDaemon` -> `BICSDaemon`, `LACSDaemon`, `FDReader`, `Reader`, `MemReader`

## Attack Surface Assessment

### High-Value Aspects
1. **Root + no sandbox profile found** -- the `seatbelt-profiles` entitlement declares `iomfb_bics` but no corresponding .sb file was found. If the profile is missing or empty, this daemon runs effectively unsandboxed as root.
2. **Raw NVMe partition access** -- can read/write EAN and BIS partitions directly. Compromise gives persistent storage that survives OS reinstall.
3. **SEP manager access** -- can interact with Secure Enclave for panel authentication.
4. **Direct framebuffer writes** -- `set-block` entitlement allows writing compensation data directly to the display pipeline.
5. **AFK endpoint access** -- direct communication with the Display Coprocessor (DCP).
6. **Touch EEPROM access** -- can write to touch controller persistent storage (unusual for a display daemon).

### Attack Vectors to Investigate
1. **XPC service `com.apple.disp.store.client`** -- the daemon connects to `display_storage_service` with commands: `erase`, `write`, `read`. Can this be spoofed?
2. **File migration logic** -- the daemon copies/migrates data between paths and has `%s/%s` format string patterns. Path traversal?
3. **Panel ID spoofing** -- if panel identity verification can be bypassed, could inject crafted calibration data.
4. **`unsecure_history`** -- there is explicitly a non-secure history file alongside the secure one. What is the trust boundary?
5. **48-hour epoch cycle** -- the daemon wakes every 48h to save burn-in metrics. Predictable timing.
6. **Disaster recovery path** -- `load_recovery_lth` reads from BIS partition. Crafted BIS data could potentially exploit parsing bugs.

### Interesting Strings
- `"totally bogus daemon pointer."` -- developer commentary suggesting pointer validation issues were encountered
- `"Not enough space allocated for the ibic header"` -- buffer size validation
- `"unexpected struct version for BICS parameters"` -- version checking (version confusion attack?)
- `"unknown BIC header version; panelID verification skipped"` -- **version confusion bypasses panel verification**
- `"3kmXfug8VcxLI5yEmsqQKw"` -- base64-encoded constant (possibly a key or identifier)

## Key Finding: Version Confusion Bypasses Panel Verification

The string `"unknown BIC header version; panelID verification skipped"` is significant. If an attacker can write a BIC header with an unrecognized version to the EAN/BIS partition, the daemon will skip panel ID verification entirely. This could allow injecting arbitrary calibration data for a different panel, or more critically, crafting a malformed BIC payload that exploits parsing code downstream after verification was skipped.

## Priority

**MEDIUM-HIGH.** The daemon is small (130KB, 319 strings) but has an unusual combination of privileges for what is essentially a display calibration service. The missing sandbox profile, raw NVMe access, SEP entitlement, and the version-confusion verification bypass make it worth deeper RE. The small binary size makes Ghidra analysis tractable.

## Next Steps

1. Ghidra RE of the binary -- focus on `upload_bic`, `save_recovery_lth`, `load_recovery_lth`, and the version parsing logic
2. Verify sandbox status: `sandbox-exec -n iomfb_bics -p "(version 1)" /bin/true` or check if profile is embedded
3. Decode `3kmXfug8VcxLI5yEmsqQKw` (base64 -> 16 bytes, likely a UUID or key)
4. Examine `/private/var/iomfb_bics_daemon/` contents (file formats, permissions)
5. Monitor XPC traffic to `display_storage_service`
6. Check if `unsecure_history` is world-readable and what data it contains
