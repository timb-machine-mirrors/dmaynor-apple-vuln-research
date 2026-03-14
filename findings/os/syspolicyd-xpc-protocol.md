# syspolicyd XPC Protocol Reverse Engineering — MacBook Neo (A18 Pro)

**Date:** 2026-03-14
**System:** macOS 26 Tahoe (25D2140), Apple A18 Pro (t8140)
**Phase:** 15.6 — syspolicyd XPC Protocol RE
**Method:** Binary string extraction, ObjC class/method analysis, NSXPCConnection probing

## Summary

Reverse-engineered syspolicyd's XPC protocol from the binary at `/usr/libexec/syspolicyd`. Discovered two ObjC service classes (`ExecManagerService` and `KextManagerService`) with 60+ methods. The `.exec` endpoint returned one successful query result from unprivileged before killing the connection. Most operations are properly auth-gated.

## Binary Analysis

### ObjC Service Classes

**ExecManagerService** (Gatekeeper execution policy):
- `getGatekeeperPolicyWithReply:`
- `getFastGatekeeperOverrideModeEnabledWithReply:`
- `isGatekeeperPolicyAllowed:withReply:`
- `urlHasGatekeeperException:withReply:`
- `allowGatekeeperPolicy:withReply:`
- `setGatekeeperPolicy:withReply:`
- `addExceptionForURL:withReply:`
- `logGatekeeperOverrideForURL:withReply:`
- `showGatekeeperPreflightError:forApp:forUser:withReply:`
- `performGatekeeperScan:withScanOptions:withShouldOverridePolicy:withPolicy:withUserID:withProgress:withReply:`

**KextManagerService** (Kernel extension policy):
- `copyCurrentPolicyWithReply:`
- `copyKernelExtensionHistoryWithReply:`
- `copyPendingApprovalsWithReply:`
- `getApprovalRequiresAdministratorWithReply:`
- `getCurrentUAKLHashWithReply:`
- `areKernelExtensionsApproved:withReply:`
- `canLoadKernelExtension:withReply:`
- `canLoadKernelExtensionInCache:withReply:`
- `teamIdentifierIsAllowed:withReply:`
- `isKernelExtensionApprovedByUser:withBundleID:withReply:`
- `enableKernelExtensionManagementForMDM:withReply:`
- `installMDMPayload:withTeams:withExtensions:withContext:withReply:`
- `setApprovalRequiresAdministrator:withReply:`
- `setUserApprovalAllowed:withReply:`
- `triggerKernelCollectionRebuildFlow:withKernelExtensions:withReply:`
- `notifyUnsupportedKernelExtensions:withReply:`

**Policy/Provenance methods** (on multiple service classes):
- `isDeveloperModeEnabledWithReply:`
- `isDeveloperToolEnvironmentWithReply:`
- `getGatekeeperInsightEnabledWithReply:`
- `copyBlockedExecutionPolicyItemsWithReply:`
- `getAllProvenanceEntriesWithReply:`
- `getStrictGatekeeperEnabledForDomain:withReply:`
- `setDeveloperModeEnabled:withReply:`
- `setGatekeeperInsightEnabled:withReply:`
- `setStrictGatekeeperEnabled:forDomain:withReply:`
- `setBlockedSoftwareOverride:isEnabled:withReply:`

**Additional high-value methods found:**
- `canInstallPackage:withUserConsent:withHash:evaluateOnly:synchronousPrompt:withReply:`
- `trustPackagePayload:withDestinationTarget:withHashMap:withUserConsent:withReply:`
- `addBlockedSoftwareOverride:withReply:`
- `getScriptScanEvaluationFor:scriptHash:scanResult:withReply:`
- `sendBundleProtectionMetricFromTCC:withPID:withReply:`
- `reportEvent:withData:withReply:`

### MIG Interface

Binary also uses `dispatch_mig_server` — indicates a separate MIG-based IPC interface on `com.apple.security.AppleSystemPolicy.mig` (host-special port 29). This is used for kernel-to-daemon communication during exec evaluation.

### Additional ObjC Classes

- `SPDatabase` — Policy database (SQLite-based, see SQL strings)
- `ProcessTarget` / `ProcessTargetCache` — Process evaluation targets
- `ScanTarget` / `ScanTargetBuilder` — XProtect scan targets
- `TicketService` — Notarization ticket service
- `BootPolicy` / `LegacyTeamPolicy` — Boot and team policies
- `NVRAM` — NVRAM interaction class
- `EvaluationPolicy` — Policy evaluation engine

## XPC Probing Results

### Endpoint: `com.apple.security.syspolicy` (base)
- All protocols: Error 4101 (connection invalidated by remote)
- Daemon actively rejects unprivileged connections on this endpoint

### Endpoint: `com.apple.security.syspolicy.exec`
- **`getFastGatekeeperOverrideModeEnabled` → SUCCESS: enabled=0**
- First query returns before auth check kills connection
- Subsequent queries fail with 4099 (connection invalidated)
- One-shot info leak: Gatekeeper override mode state

### Endpoint: `com.apple.security.syspolicy.kext`
- All protocols: Connection invalidated after first message
- Same pattern as `.exec` but no successful replies observed

## Security Assessment

### FINDING: One-Shot Gatekeeper State Leak (LOW)

**What:** `com.apple.security.syspolicy.exec` endpoint returns `getFastGatekeeperOverrideModeEnabled = 0` before killing the connection.

**Impact:** Reveals whether Gatekeeper fast override mode is enabled. Low value on its own, but demonstrates the daemon's protocol is reachable. The reply-before-auth pattern suggests the daemon validates caller entitlements after first dispatch.

**Root cause:** NSXPCConnection's `shouldAcceptNewConnection:` delegate accepts the connection, and the first message is dispatched before the daemon's entitlement check runs (audit token validation likely happens per-method or after first dispatch).

### Protocol Security Model

syspolicyd uses a `listener:shouldAcceptNewConnection:` delegate that appears to check:
1. Platform binary status (logged: "Connection not trusted, code is not platform")
2. Audit token verification
3. Per-method entitlement requirements

The base `.syspolicy` endpoint is most restrictive (immediate 4101). The `.exec` endpoint is slightly less restrictive (processes first message). The `.kext` endpoint is somewhere between.

### What Could Be Accessible With Correct Entitlements

If an attacker compromised a process with `com.apple.private.syspolicy.perform-evaluations`:
- Full Gatekeeper policy read/write
- Exception management (add/remove for any URL)
- Kext approval bypass
- Developer mode enable/disable
- MDM policy injection
- XProtect scan control

## Comparison with Phase 12 Raw XPC Results

Phase 12 found syspolicyd returned `{"error": -67048}` via raw XPC. This was the MIG endpoint (`AppleSystemPolicy.mig`) responding with `errSecCSBadDiskImageFormat`. The NSXPC endpoints (`.exec`, `.kext`) use a different protocol and are more interesting.

## Tools Built

- `tools/custom/xpc-probe/syspolicyd_probe.m` — NSXPCConnection-based probe with 3 protocol definitions

## Artifacts

- `artifacts/syspolicyd-xpc/syspolicyd-probe-results.txt` — Full probe output
