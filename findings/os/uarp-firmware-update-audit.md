# UARP Firmware Update Service Security Audit — macOS 26 (A18 Pro)
## Date: 2026-03-14

## Executive Summary

All 15 UARP-related sandbox profiles use report-only enforcement (`(allow (with report) default)`). These firmware update services effectively run unsandboxed. Key findings include unsandboxed process execution (bless/mount forked without sandbox), NVRAM write access (Thunderbolt boot config), 4 XPC endpoints accessible from unprivileged, and asset URL override capability in the asset manager.

## Critical Findings

### C1: Unsandboxed Process Execution via accessoryupdaterd
- `accessoryupdaterd` can fork/exec `/usr/sbin/bless` and `/sbin/mount`/`/sbin/mount_msdos` with `(with no-sandbox)`
- Child processes escape the sandbox entirely
- If bless arguments can be influenced via XPC, this provides unsandboxed code execution
- Combined with report-only sandbox = no enforcement layer at all

### C2: NVRAM Write Access
- `accessoryupdaterd` can write to `tbt-options` NVRAM variable (Thunderbolt boot configuration)
- Can delete `ThorUpdateResult` NVRAM variable
- Combined with unsandboxed bless execution, this could enable boot-level persistence
- NVRAM writes from a report-only sandboxed process = no audit trail enforcement

## High Findings

### H1: 15 Report-Only Sandbox Profiles
Every UARP service profile has `(allow (with report) default)`. Many contain commented-out `(deny default)` lines dating back to 2017+, showing Apple intends to enforce but hasn't completed the transition. Services include:
- accessoryupdaterd (orchestrator, root)
- uarpd (UARP protocol handler)
- uarpassetmanagerd (firmware asset downloads)
- uarphidd (HID accessory updates)
- uarppersonalizationd (device personalization)
- 5 UARPUpdaterService variants (AFU, HID, LegacyAudio, USBPD)
- 4 MobileAccessoryUpdater variants (EA, GenericKext, Thunderbolt, USB-C)

### H2: 4 XPC Endpoints Accept Unprivileged Connections
| Endpoint | Service | Notes |
|----------|---------|-------|
| com.apple.accessoryupdater.observer | accessoryupdaterd | Observer registration |
| com.apple.accessories.hid | uarphidd | HID accessory access |
| com.apple.uarppersonalization.btleserver | uarppersonalizationd | BTLE personalization |
| com.apple.TrustedAccessory.XPC | TrustedAccessory | Accessory trust management |

Most other services check `com.apple.private.accessoryupdater.client` entitlement.

### H3: Asset URL Override Capability
- `uarpassetmanagerd` binary contains `assetURLOverride` and `MobileAssetTokenOverride` strings
- Has `platform-application` entitlement with `keychain-access-groups: apple`
- Uses `temporary-sandbox` (even more permissive than report-only)
- If the override can be triggered, firmware assets could be redirected to attacker-controlled URLs

### H4: USB-C PD Controller Raw Write Access
- 4 SN201202x PD controllers on SPMI bus
- UARPUpdaterServiceUSBPD supports `accMode7AddressSpaceWrite:buffer:bufferLength:` — raw address space writes
- Direct firmware apply via `AppleHPMUserClient`
- Protected by `com.apple.USBCEntitlement` but the updater service itself has report-only sandbox

## Medium Findings

### M1: World-Readable Staging Directories
- `/var/db/accessoryupdater/uarpd/` subdirectories (assets, cachedassets, device, pcapfiles, sysdiagnose) are world-readable
- Leaks accessory state, firmware versions, device identifiers
- Writes properly restricted to `_accessoryupdater` user

### M2: Firmware Validation Concerns
- SuperBinary format parsing in UARP framework handles multi-payload firmware bundles
- UARP protocol negotiation is complex (version, capabilities, data transfer modes)
- No evidence of cryptographic signature verification in the protocol handler (may be done at a different layer)

## Security Assessment

The UARP subsystem represents a significant under-hardened attack surface:
1. **All 15 services have no real sandbox enforcement** — 8 years of transition from report-only to deny-default hasn't completed
2. **accessoryupdaterd can execute bless without sandbox** — this is the highest-value primitive
3. **4 XPC endpoints accept from unprivileged** — attack entry points exist
4. **Asset URL override** — could redirect firmware downloads
5. **USB-C PD raw writes** — hardware-level firmware manipulation

The combination of USB/Thunderbolt accessory protocol parsing (untrusted external input) with no sandbox enforcement is architecturally concerning.

## Cross-Platform Relevance

UARP is a universal Apple protocol — the same services handle firmware updates on iOS (iPhone, iPad, Apple TV, HomePod). Findings may apply to:
- AirPods firmware updates
- MagSafe/Lightning accessory updates
- Apple Pencil updates
- HomePod updates via companion device

## Artifacts
- `artifacts/uarp-probe/uarp-audit-results.md` — Full detailed audit
- `artifacts/uarp-probe/xpc-probe-results.json` — XPC endpoint test results
- `artifacts/uarp-probe/sandbox-analysis.json` — Structured sandbox analysis
- `tools/custom/uarp-probe/uarp_xpc_probe2.m` — XPC probe tool
