OpenAI Codex v0.114.0 (research preview)
--------
workdir: /Users/dmaynor/code/apple-vuln-research
model: gpt-5.4
provider: openai
approval: never
sandbox: read-only
reasoning effort: none
reasoning summaries: none
session id: 019cf2a4-9fde-7710-a3df-c126d4b62308
--------
user
You are reviewing an Apple Silicon vulnerability finding for a security research campaign. For this finding, answer:
1. Is the severity rating correct? If not, what should it be and why?
2. Is the PoC sufficient for a vendor (Apple) report? What's missing?
3. What is missing from the analysis?
4. Would you report this to Apple? Why or why not?
Be specific and actionable. Keep response under 500 words.

FINDING:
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
mcp startup: no servers
codex
I’m reviewing the referenced artifacts to check whether the claimed impact is actually demonstrated, and whether the report is actionable enough for an Apple vendor submission.
exec
/bin/zsh -lc "sed -n '1,260p' artifacts/uarp-probe/xpc-probe-results.json" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
[
  {
    "result" : "OK",
    "endpoint" : "com.apple.accessoryupdater.observer",
    "test" : "connect",
    "detail" : "Connection created"
  },
  {
    "result" : "OK",
    "endpoint" : "com.apple.accessories.hid",
    "test" : "connect",
    "detail" : "Connection created"
  },
  {
    "result" : "OK",
    "endpoint" : "com.apple.TrustedAccessory.XPC",
    "test" : "connect",
    "detail" : "Connection created"
  },
  {
exec
/bin/zsh -lc "sed -n '1,260p' artifacts/uarp-probe/sandbox-analysis.json" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
{
  "analysis_date": "2026-03-14",
  "total_profiles": 15,
  "report_only_count": 15,
  "enforced_count": 0,
  "profiles": [
    {"name": "com.apple.accessoryupdaterd.sb", "mode": "report-only", "year": 2017, "critical": ["process-exec-no-sandbox:bless", "process-exec-no-sandbox:mount", "nvram-set:tbt-options", "network:80,443", "iokit:AppleFirmwareUpdateUserClient,AppleHPMUserClient,IOHIDLibUserClient"]},
    {"name": "com.apple.uarpd.sb", "mode": "report-only", "year": 2024, "critical": ["file-rw:/var/db/accessoryupdater/"]},
    {"name": "com.apple.uarpassetmanagerd.sb", "mode": "report-only", "year": 2023, "critical": ["seatbelt-profiles:temporary-sandbox", "keychain:apple"]},
    {"name": "com.apple.uarphidd.sb", "mode": "report-only", "year": 2024, "critical": []},
    {"name": "com.apple.uarppersonalizationd.sb", "mode": "report-only", "year": 2024, "critical": []},
    {"name": "com.apple.UARPUpdaterServiceUSBPD.sb", "mode": "report-only", "year": 2020, "critical": ["iokit:AppleHPMUserClient", "file-rw:/var/db/fud,/var/db/accessoryupdater,/var/run/fudinit"]},
    {"name": "com.apple.UARPUpdaterServiceAFU.sb", "mode": "report-only", "year": 2020, "critical": []},
    {"name": "com.apple.UARPUpdaterServiceHID.sb", "mode": "report-only", "year": 2020, "critical": ["iokit:AppleHPMUserClient"]},
    {"name": "com.apple.UARPUpdaterServiceLegacyAudio.sb", "mode": "report-only", "year": 2020, "critical": []},
    {"name": "com.apple.UARPAssetManagerServiceMobileAsset.sb", "mode": "report-only", "year": 2020, "critical": []},
    {"name": "com.apple.MobileAccessoryUpdater.EAUpdaterService.sb", "mode": "report-only", "year": 2020, "critical": []},
    {"name": "com.apple.MobileAccessoryUpdater.GenericKextUpdaterService.sb", "mode": "report-only", "year": 2020, "critical": []},
    {"name": "com.apple.MobileAccessoryUpdater.ThunderboltAccessoryUpdaterService.sb", "mode": "report-only", "year": 2020, "critical": []},
    {"name": "com.apple.MobileAccessoryUpdater.USBCAccessoryUpdaterService.sb", "mode": "report-only", "year": 2020, "critical": []},
exec
/bin/zsh -lc 'rg --files artifacts/uarp-probe tools/custom/uarp-probe' in /Users/dmaynor/code/apple-vuln-researchexec
/bin/zsh -lc "sed -n '1,220p' artifacts/uarp-probe/uarp-audit-results.md" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
artifacts/uarp-probe/xpc-probe-results.json
artifacts/uarp-probe/uarp-audit-results.md
artifacts/uarp-probe/xpc-services-info.txt
artifacts/uarp-probe/sandbox-analysis.json
artifacts/uarp-probe/accessoryupdaterd-launchd.txt
artifacts/uarp-probe/tbt-config.plist
tools/custom/uarp-probe/uarp_bless_probe_v2
tools/custom/uarp-probe/uarp_bless_probe.m
tools/custom/uarp-probe/uarp_xpc_probe2.m
tools/custom/uarp-probe/uarp_xpc_probe.m
tools/custom/uarp-probe/uarp_xpc_probe2
tools/custom/uarp-probe/uarp_bless_probe_v2.m
tools/custom/uarp-probe/uarp_xpc_probe
tools/custom/uarp-probe/uarp_bless_probe
 succeeded in 0ms:
# UARP Firmware Update Services — Security Audit Results
**Date:** 2026-03-14
**Target:** MacBook Neo (A18 Pro, macOS 26 Tahoe 25D2140)
**Researcher:** Automated research agent

---

## Executive Summary

The UARP (Universal Accessory Restore Protocol) subsystem manages firmware updates for USB-C PD controllers, Thunderbolt accessories, HID devices, displays, and audio accessories. All 15 sandbox profiles use **report-only mode** (`(allow (with report) default)`), meaning sandbox violations are logged but **never enforced**. Combined with the ability to exec `/usr/sbin/bless` and `/sbin/mount` **without sandbox** (`(allow process-exec* (with no-sandbox))`), and direct IOKit access to hardware controllers, this represents a significant attack surface.

---

## 1. Service Enumeration

### Running Services (System Domain)
| Service | Status | User | Binary |
|---------|--------|------|--------|
| com.apple.uarphidd | Active | _accessoryupdater | /usr/libexec/uarphidd |
| com.apple.uarpd | On-demand (pe) | _accessoryupdater | /usr/libexec/uarpd |
codex
The current evidence shows broad exposure, but I haven’t seen a demonstrated exploit path yet. I’m checking the probe code to see whether it proves a reachable security boundary failure or just enumerates interesting primitives.
exec
/bin/zsh -lc "sed -n '1,260p' tools/custom/uarp-probe/uarp_xpc_probe2.m" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
// uarp_xpc_probe2.m - Probe UARP XPC endpoints with async timeouts
#import <Foundation/Foundation.h>
#include <xpc/xpc.h>

static const char *uarp_services[] = {
    "com.apple.accessoryupdater.uarp",
    "com.apple.accessoryupdater.observer",
    "com.apple.accessoryupdater.uarp.standaloneCommandListener",
    "com.apple.accessoryupdater.launchauhelper",
    "com.apple.uarpassetmanager.uarp",
    "com.apple.uarpassetmanager.settings",
    "com.apple.uarppersonalization",
    "com.apple.uarp.endpoint.control",
    "com.apple.uarp.endpoint.transport",
    "com.apple.uarp.asset.personalization.complete",
    "com.apple.MobileAccessoryUpdater",
    "com.apple.MobileAccessoryUpdater.defaultClient",
    "com.apple.accessories.hid",
    "com.apple.accessories.transport-server",
    "com.apple.accessories.externalaccessory-server",
exec
/bin/zsh -lc "sed -n '1,260p' tools/custom/uarp-probe/uarp_bless_probe_v2.m" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
/*
 * uarp_bless_probe_v2.m - Non-blocking probe of UARP XPC endpoints
 *
 * Tests connectivity to accessoryupdater and related XPC endpoints.
 * Uses async XPC with timeouts to avoid hangs.
 *
 * Build: clang -framework Foundation -o uarp_bless_probe_v2 uarp_bless_probe_v2.m
 * Usage: ./uarp_bless_probe_v2
 */

#import <Foundation/Foundation.h>
#include <xpc/xpc.h>

static NSMutableArray *g_results = nil;

static void logResult(NSString *endpoint, NSString *test, NSString *result, NSString *detail) {
    NSString *line = [NSString stringWithFormat:@"[%@] %@: %@ -- %@", endpoint, test, result, detail];
    fprintf(stdout, "%s\n", [line UTF8String]);
    fflush(stdout);
    [g_results addObject:@{
exec
/bin/zsh -lc "sed -n '1,220p' artifacts/uarp-probe/xpc-services-info.txt" in /Users/dmaynor/code/apple-vuln-research succeeded in 0ms:
=== AppleSTDP2700BootstrapService ===
{
  "BuildMachineOSBuild" => "23A344017"
  "CFBundleDevelopmentRegion" => "English"
  "CFBundleDisplayName" => "AppleSTDP2700BootstrapService"
  "CFBundleExecutable" => "AppleSTDP2700BootstrapService"
  "CFBundleIdentifier" => "com.apple.MobileAccessoryUpdater.AppleSTDP2700BootstrapService"
  "CFBundleInfoDictionaryVersion" => "6.0"
  "CFBundleName" => "AppleSTDP2700BootstrapService"
  "CFBundlePackageType" => "XPC!"
  "CFBundleShortVersionString" => "1.0"
  "CFBundleSupportedPlatforms" => [
    0 => "MacOSX"
  ]
  "CFBundleVersion" => "1"
  "DTCompiler" => "com.apple.compilers.llvm.clang.1_0"
  "DTPlatformBuild" => "25D2118"
  "DTPlatformName" => "macosx"
  "DTPlatformVersion" => "26.3"
  "DTSDKBuild" => "25D2118"
codex
1. The severity is overstated. As written, this is not `Critical`; it is closer to `Low` or `Informational` unless you can prove an unprivileged local user or malicious accessory can drive a privileged action. Most of the report is architectural weakness, not demonstrated impact. `report-only` sandbox profiles are defense-in-depth gaps, but not a vulnerability by themselves if the service is otherwise behaving as intended. Likewise, `bless`, `mount`, NVRAM access, and raw IOKit access are expected privileges for firmware update daemons; they only become high severity if you show attacker-controlled input reaches those operations without proper authorization.

2. The PoC is not sufficient for an Apple report yet. It currently proves service enumeration and connection survivability, not exploitation. Missing items:
- Exact repro steps from a normal user account.
- A concrete request that an unprivileged client can send and the privileged effect it causes.
- Evidence that arguments to `bless`/`mount` or NVRAM writes are attacker-controlled.
- Logs, stack traces, and observable side effects.
- A minimal proof of unauthorized behavior: file write, mount, NVRAM mutation, firmware fetch redirect, or hardware state change.
- For the asset override claim, proof that the override is reachable in production and not just a dead/debug code path.

3. Missing analysis:
- Threat model: local unprivileged user, malicious USB/BT accessory, or sandbox escape post-compromise.
- Runtime validation that the sandbox profiles shown are actually attached to the running processes.
- Method-level authorization checks on the “open” XPC services; “connection accepted” is not enough.
- End-to-end data flow from external input to sensitive sink (`bless`, `mount`, NVRAM, firmware staging).
- Platform mitigations: Apple Silicon boot policy, authenticated root, personalization/TSS, signature verification, and whether they block the claimed persistence path.
- Reachability of the firmware parsing code from attacker-controlled input.
- Whether crashes/rejections observed are normal protocol handling versus security-relevant faults.

4. I would not report this to Apple in its current form. Apple will likely classify it as insufficient evidence or intended privilege surface. I would report it only after reducing it to one concrete issue, for example:
- “Unprivileged user can invoke XPC method X on service Y and cause NVRAM variable Z to change.”
- “Malicious accessory can trigger parser bug/path traversal in service Y before signature verification.”
- “Asset URL override is reachable in release builds and redirects firmware downloads to attacker-controlled origin.”

If you can produce one such primitive, the report becomes actionable and severity can be reassessed upward.
tokens used
14,324
1. The severity is overstated. As written, this is not `Critical`; it is closer to `Low` or `Informational` unless you can prove an unprivileged local user or malicious accessory can drive a privileged action. Most of the report is architectural weakness, not demonstrated impact. `report-only` sandbox profiles are defense-in-depth gaps, but not a vulnerability by themselves if the service is otherwise behaving as intended. Likewise, `bless`, `mount`, NVRAM access, and raw IOKit access are expected privileges for firmware update daemons; they only become high severity if you show attacker-controlled input reaches those operations without proper authorization.

2. The PoC is not sufficient for an Apple report yet. It currently proves service enumeration and connection survivability, not exploitation. Missing items:
- Exact repro steps from a normal user account.
- A concrete request that an unprivileged client can send and the privileged effect it causes.
- Evidence that arguments to `bless`/`mount` or NVRAM writes are attacker-controlled.
- Logs, stack traces, and observable side effects.
- A minimal proof of unauthorized behavior: file write, mount, NVRAM mutation, firmware fetch redirect, or hardware state change.
- For the asset override claim, proof that the override is reachable in production and not just a dead/debug code path.

3. Missing analysis:
- Threat model: local unprivileged user, malicious USB/BT accessory, or sandbox escape post-compromise.
- Runtime validation that the sandbox profiles shown are actually attached to the running processes.
- Method-level authorization checks on the “open” XPC services; “connection accepted” is not enough.
- End-to-end data flow from external input to sensitive sink (`bless`, `mount`, NVRAM, firmware staging).
- Platform mitigations: Apple Silicon boot policy, authenticated root, personalization/TSS, signature verification, and whether they block the claimed persistence path.
- Reachability of the firmware parsing code from attacker-controlled input.
- Whether crashes/rejections observed are normal protocol handling versus security-relevant faults.

4. I would not report this to Apple in its current form. Apple will likely classify it as insufficient evidence or intended privilege surface. I would report it only after reducing it to one concrete issue, for example:
- “Unprivileged user can invoke XPC method X on service Y and cause NVRAM variable Z to change.”
- “Malicious accessory can trigger parser bug/path traversal in service Y before signature verification.”
- “Asset URL override is reachable in release builds and redirects firmware downloads to attacker-controlled origin.”

If you can produce one such primitive, the report becomes actionable and severity can be reassessed upward.
