# ANE (Apple Neural Engine) Entitlement & Access Control Map

**Target:** MacBook Neo (A18 Pro / t8140), macOS 26 Tahoe (25D2140)
**Date:** 2026-03-12

## Executive Summary

ANE access on macOS 26 is **wide open to all applications by default**. The sandbox profiles unconditionally grant every sandboxed app both direct IOKit UserClient access to ANE and Mach service access to the `aned` daemon. There is **no entitlement required** for standard ANE usage. No TCC prompt. No user consent. The only entitlement-gated path is a private Mach service (`com.apple.appleneuralengine.private`) used by platform daemons.

## Hardware Context

- **Device node:** `ane@F0000000` (class `AppleARMIODevice`)
- **Compatible:** `ane,t8132exclave` (Exclave-assigned, runs in secure domain)
- **Architecture:** h17, 16 ANE cores, version 224.17
- **MMIO:** 33MB primary + several smaller regions
- **DARTs:** 2 IOMMU parents (iommu-parent = 2 entries)
- **Exclave services:** `com.apple.service.ANEExclave`, `com.apple.service.ANEExclave_EDK`
- **Firmware:** Pre-loaded (`pre-loaded = true`)

## Kernel Driver Stack

| Component | Bundle ID | Class | Role |
|-----------|-----------|-------|------|
| AppleH16ANEInterface.kext | com.apple.driver.AppleH16ANEInterface | H11ANEIn | Main ANE driver, handles hardware |
| AppleT8140ANEHAL.kext | com.apple.driver.AppleT8140ANEHAL | AppleT8140ANEHAL | Hardware abstraction layer |
| AppleANELoadBalancer.kext | com.apple.driver.AppleANELoadBalancer | H1xANELoadBalancer | Multi-core load balancing |

**Critical observation:** None of these kext Info.plists contain `IOUserClientEntitlementRequired`, `IOUserClientClass`, or any entitlement-gating properties. The UserClient classes are defined in compiled code, not in the plist personalities.

## IOKit UserClient Classes (4 total)

| UserClient Class | Purpose | Who can open |
|-----------------|---------|-------------|
| `H11ANEInUserClient` | Standard ANE client (via aned) | `aned`, `aneuserd` daemons only (sandbox-gated) |
| `H11ANEInDirectPathClient` | Direct hardware path (bypass aned) | ALL sandboxed apps + many system daemons |
| `H1xANELoadBalancerClient` | Load balancer client (via aned) | `aned`, `aneuserd` daemons only |
| `H1xANELoadBalancerDirectPathClient` | Direct load balancer path | ALL sandboxed apps + some system daemons |
| `AppleVirtIONeuralEngineDeviceUserClient` | VirtIO ANE (VM support) | ALL sandboxed apps, triald |
| `ANEClientHintsUserClient` | Client hints/metadata | modelmanagerd |

## Access Paths (Two Tiers)

### Path 1: Indirect — via `aned` Mach service (standard CoreML path)
```
App -> CoreML -> Espresso -> com.apple.appleneuralengine (Mach XPC) -> aned -> H11ANEInUserClient -> kernel
```
- **Sandbox:** `(allow mach-lookup (global-name "com.apple.appleneuralengine"))` — granted to ALL apps via `ane-client` function
- **Entitlement:** NONE required
- **aned** runs as root (PID 619), has `com.apple.ane.iokit-user-access` entitlement
- **aned** opens `H11ANEInUserClient` and `H1xANELoadBalancerClient`
- Model compilation happens in `ANECompilerService.xpc` (sandboxed, no IOKit ANE access)

### Path 2: Direct — IOKit DirectPathClient (low-latency path)
```
App -> H11ANEInDirectPathClient / H1xANELoadBalancerDirectPathClient -> kernel
```
- **Sandbox:** `(allow iokit-open-user-client (iokit-user-client-class "H11ANEInDirectPathClient" "H1xANELoadBalancerDirectPathClient"))` — granted to ALL apps
- **Entitlement:** NONE required
- Any sandboxed app can open these UserClients directly
- This bypasses the `aned` daemon entirely

### Path 3: Private Mach service (platform-only)
```
Platform daemon -> com.apple.appleneuralengine.private (Mach XPC) -> aned
```
- **Entitlement required:** `com.apple.appleneuralengine.private.allow`
- Only `aned` itself advertises this service
- Used by: camera daemons (appleh13camerad, appleh16camerad)

## Entitlement Map

| Entitlement | Purpose | Who has it |
|------------|---------|-----------|
| `com.apple.ane.iokit-user-access` | Open H11ANEInUserClient (non-DirectPath) | aned, aneuserd (launchd plist key) |
| `com.apple.appleneuralengine.private.allow` | Access private Mach service | Camera daemons (via sandbox filter) |
| `com.apple.ANECompilerService.allow` | Use ANE compiler XPC service | aned |
| `com.apple.aneuserd.private.allow` | Access aneuserd private interface | aneuserd |
| `com.apple.private.ANEStorageMaintainer.allow` | Maintain ANE model cache | aned, aneuserd |
| `com.apple.rootless.storage.ane_model_cache` | Write to SIP-protected ANE cache | aned, aneuserd, ANECompilerService, ANEStorageMaintainer |
| `com.apple.private.coreml.decypt_allowed` | Decrypt CoreML models | ANECompilerService |

## Sandbox Profile Analysis

### `ane-client` function (appsandbox-common.sb, line 447)
Called unconditionally by:
- `container.sb` (line 863) — ALL Mac App Store / sandboxed apps
- `application.sb` (line 810) — ALL sandboxed applications
- `cmioextension.sb` (line 228) — Camera I/O extensions

Grants:
1. `iokit-open-user-client` for `H11ANEInDirectPathClient`, `H1xANELoadBalancerDirectPathClient`, `AppleVirtIONeuralEngineDeviceUserClient`
2. `mach-lookup` for `com.apple.appleneuralengine`
3. File extension issuing via `com.apple.aned.read-only`
4. Conditional: `com.apple.appleneuralengine.private` Mach lookup only with `com.apple.appleneuralengine.private.allow` entitlement

### System daemons with explicit ANE DirectPath access (beyond default app sandbox)
- appleh16camerad, appleh13camerad
- intelligenceplatformd, IntelligencePlatformComputeService
- intelligenceflowd, intelligencecontextd
- speechrecognitiond, localspeechrecognition
- sirittsd, SiriTTSTrainingAgent
- naturallanguaged
- avconferenced
- relatived
- remindd
- knowledgeconstructiond
- WorkflowKit.BackgroundShortcutRunner
- ImageIOXPCService
- safety-inference-extension-macos
- ip-service
- replayd
- cryptex-session-template (all cryptex sessions)

## TCC Analysis

**No TCC service exists for ANE access.** There is no user consent prompt, no Privacy & Security toggle, and no `kTCCService` entry for Neural Engine. ANE usage is completely invisible to the user.

## Unsandboxed Process Access

Processes running **without a sandbox** (e.g., command-line tools, non-sandboxed Mac apps) face **no sandbox restrictions** on IOKit. They can:
1. Open `H11ANEInDirectPathClient` directly via IOKit
2. Open `H1xANELoadBalancerDirectPathClient` directly via IOKit
3. Connect to `com.apple.appleneuralengine` Mach service
4. The only potential gate is the `com.apple.ane.iokit-user-access` entitlement checked in the kext's `newUserClient` method — but this appears to only gate `H11ANEInUserClient` (non-DirectPath), not the DirectPath clients

## Attack Surface Assessment

### What's accessible without ANY entitlement (any app):
1. **H11ANEInDirectPathClient** — Direct IOKit UserClient to ANE hardware
2. **H1xANELoadBalancerDirectPathClient** — Direct load balancer access
3. **com.apple.appleneuralengine** Mach service — Standard model execution via aned
4. **AppleVirtIONeuralEngineDeviceUserClient** — VirtIO ANE interface

### What requires entitlements:
1. **H11ANEInUserClient** — Requires `com.apple.ane.iokit-user-access` (only aned/aneuserd have it)
2. **H1xANELoadBalancerClient** — Requires `com.apple.ane.iokit-user-access`
3. **com.apple.appleneuralengine.private** — Requires `com.apple.appleneuralengine.private.allow`

### Priority attack vectors:
1. **H11ANEInDirectPathClient** (P0) — Direct kernel UserClient, open to all apps, bypasses aned daemon. Any external method bugs here are reachable from any app. This is the most interesting target.
2. **aned Mach service** (P1) — The aned daemon runs as root and opens privileged UserClients. XPC message parsing bugs in aned could yield root code execution.
3. **aneuserd** (P1) — Runs as `_neuralengine` user (uid 296). Less privileged but still has direct IOKit access. XPC service at `com.apple.aneuserd`.
4. **ANE Exclave boundary** (P2) — The ANE runs in Exclave domain (`ane,t8132exclave`). Any bugs crossing the Exclave boundary are high-value.
5. **Model parsing in ANECompilerService** (P2) — Parses untrusted model files, sandboxed but with `com.apple.private.coreml.decypt_allowed`.

### Key finding: DirectPath vs. standard UserClient split
The "DirectPath" naming convention suggests these clients provide a lower-overhead path that skips the aned daemon for latency-sensitive inference. The non-DirectPath clients (`H11ANEInUserClient`, `H1xANELoadBalancerClient`) are entitlement-gated — only the aned/aneuserd daemons can open them. But the DirectPath clients are open to everyone, making them the primary attack surface.

## Daemon Details

| Daemon | Binary | Runs as | PID | Mach services |
|--------|--------|---------|-----|---------------|
| aned | /usr/libexec/aned | root | 619 | com.apple.appleneuralengine, com.apple.appleneuralengine.private |
| aneuserd | /usr/libexec/aneuserd | _neuralengine (296) | 618 | com.apple.aneuserd |

## Comparison: Direct IOKit vs. CoreML API

| Aspect | CoreML API | Direct IOKit (DirectPathClient) |
|--------|-----------|-------------------------------|
| Entitlement needed | None | None |
| Sandbox allows | Yes (all apps) | Yes (all apps) |
| TCC prompt | None | None |
| Goes through aned | Yes | No |
| Model validation | CoreML validates | Raw IOKit external methods |
| Attack surface | Model parsing + XPC | Kernel external methods |

## Summary

ANE on macOS 26 is one of the most accessible hardware accelerators from an unprivileged context. Every sandboxed app gets:
- Direct IOKit UserClient access to ANE hardware via DirectPathClient classes
- Mach service access to the aned daemon
- No entitlement, no TCC, no user consent required

The DirectPath UserClients (`H11ANEInDirectPathClient`, `H1xANELoadBalancerDirectPathClient`) are the highest-priority kernel attack surface: they are open to all apps and provide direct kernel interaction without daemon mediation.
