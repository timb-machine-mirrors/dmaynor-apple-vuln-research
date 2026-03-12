# ANE Sandbox Profiles & IPC Surface Analysis

**Target:** MacBook Neo (A18 Pro / t8140), macOS 26 Tahoe (25D2140)
**Date:** 2026-03-12
**IOKit match:** `ane,t8132exclave` — H11ANEIn driver (com.apple.driver.AppleH16ANEInterface)
**ANE Hardware:** h17 architecture, 16 cores, ANE version 224.17, Exclave-proxied

---

## 1. Daemon Architecture Overview

Three ANE processes run on the system:

| Process | PID | User | Mach Services | IOKit Access |
|---------|-----|------|---------------|--------------|
| `aned` | 619 | root | `com.apple.appleneuralengine`, `com.apple.appleneuralengine.private` | H11ANEInUserClient, H1xANELoadBalancerClient, IOSurfaceRootUserClient |
| `aneuserd` | 618 | _neuralengine (uid 296) | `com.apple.aneuserd` | H11ANEInUserClient, H1xANELoadBalancerClient |
| `ANECompilerService` | 1048,1264 | root | (XPC service, multiple instances) | IOSurfaceRootUserClient only |

**Key architectural observation:** `aned` runs as root, `aneuserd` runs as a dedicated low-privilege user `_neuralengine`. Both have direct IOKit access to the ANE kernel driver. ANECompilerService is an XPC service (not a Mach service) that can spawn multiple instances.

---

## 2. Sandbox Profile Analysis

### 2.1 com.apple.aned.sb (aned — root daemon)

**Base policy:** `(deny default)` — restrictive baseline.

**Denied explicitly:**
- `file-map-executable`, `process-info*`, `nvram*` — no code injection, no process snooping, no NVRAM
- `dynamic-code-generation` — no JIT
- `mach-priv-host-port` — no host special port access
- `user-preference*` — no preference domains (silently denied)

**Allowed — IOKit:**
- `H11ANEInUserClient` — main ANE kernel interface
- `H1xANELoadBalancerClient` — multi-core load balancing
- `IOSurfaceRootUserClient` — shared memory surfaces (for model data transfer)

**Allowed — Mach services (outbound):**
- `com.apple.powerlog.plxpclogger.xpc` — power telemetry
- `com.apple.PerfPowerTelemetryClientRegistrationService` — perf telemetry

**Allowed — File system:**
- R/W: `/Library/Caches/com.apple.aned` (model cache)
- R/W: `TMPDIR` parameter
- Read: `/usr/libexec/aned` (self)
- Read: extensions `com.apple.aned.read-only`, `com.apple.app-sandbox.read`

**Allowed — Extension issuance:**
- Can issue `com.apple.app-sandbox.read` and `com.apple.app-sandbox.read-write` for cache paths

**Network:** NONE. No network rules. Confirmed via lsof — zero network connections.

**Notable:** aned's sandbox does NOT list its own registered Mach services (`com.apple.appleneuralengine`, `com.apple.appleneuralengine.private`) in allow rules — these are registered via launchd before sandbox application.

### 2.2 com.apple.aneuserd.sb (aneuserd — _neuralengine user)

Nearly identical to aned with key differences:

- **No IOSurfaceRootUserClient access** — cannot create/open IOSurfaces directly
- **No TMPDIR access** — no temp file writing
- **No outbound Mach service lookups** — completely isolated from other services
- Cache path: `/Library/Caches/com.apple.aneuserd` (separate from aned)
- Extension: `com.apple.aneuserd.read-only` (separate from aned)

**This is more restrictive than aned.** The aneuserd daemon appears to handle user-space model caching with minimal privileges.

### 2.3 com.apple.ANECompilerService.sb (ANE compiler — root, XPC service)

The most restricted of the three:

- **No direct ANE IOKit access** — cannot open H11ANEInUserClient or H1xANELoadBalancerClient
- **IOSurfaceRootUserClient only** — for compiled model data transfer
- Cache path: parameterized via `MODELCACHEDIR` (not hardcoded)
- Read extension: parameterized via `SBEXTENSION` (set by parent process)
- Outbound Mach: same two telemetry services as aned

**Notable entitlement:** `com.apple.private.coreml.decypt_allowed` (sic — typo "decypt" in the entitlement name). This allows the compiler to decrypt CoreML models.

### 2.4 Summary: Sandbox Boundary Comparison

| Capability | aned | aneuserd | ANECompilerService |
|-----------|------|----------|-------------------|
| ANE kernel driver | YES | YES | NO |
| IOSurface | YES | NO | YES |
| Network | NO | NO | NO |
| Outbound Mach | 2 telemetry | NONE | 2 telemetry |
| Dynamic code gen | NO | NO | NO |
| NVRAM | NO | NO | NO |
| Temp files | YES | NO | YES |

---

## 3. ane-client Sandbox Function (App Access to ANE)

Defined in `/System/Library/Sandbox/Profiles/appsandbox-common.sb` (line 447).

**Called unconditionally by:**
- `container.sb` — all sandboxed App Store apps
- `application.sb` — all sandboxed Mac apps
- `cmioextension.sb` — Camera/media I/O extensions

**What ane-client grants to EVERY sandboxed app:**

1. **IOKit direct-path user clients:**
   - `AppleVirtIONeuralEngineDeviceUserClient` — virtualized ANE (for VMs)
   - `H11ANEInDirectPathClient` — **DIRECT kernel path, bypasses aned**
   - `H1xANELoadBalancerDirectPathClient` — **DIRECT load balancer, bypasses aned**

2. **Mach service lookup:**
   - `com.apple.appleneuralengine` — standard ANE daemon service

3. **File extension issuance** (for `com.apple.aned.read-only`):
   - Application bundle (`application_bundle` param)
   - Container `/Documents`, `/Library`, `/tmp`
   - Any path already granted via `com.apple.app-sandbox.read`, `read-write`, `cfprefsd.read`, `cfprefsd.read-write`

4. **Conditional (entitlement-gated):**
   - `com.apple.appleneuralengine.private.allow` entitlement grants access to `com.apple.appleneuralengine.private` Mach service

**CRITICAL FINDING:** Every sandboxed app gets `H11ANEInDirectPathClient` and `H1xANELoadBalancerDirectPathClient` access. These are DIRECT kernel user clients that bypass the aned daemon entirely. This means the aned sandbox is not the security boundary — the kernel driver's own validation is the boundary for direct-path clients.

---

## 4. IPC Flow Mapping

### 4.1 Standard Path (app -> aned -> kernel)
```
App (sandboxed)
  |-- Mach lookup: com.apple.appleneuralengine
  |       |
  |       v
  |    aned (root, sandboxed)
  |       |-- XPC: _ANEDaemonProtocol interface
  |       |-- Spawns ANECompilerService (XPC, multiple instances)
  |       |       |-- _ANECompilerServiceProtocol
  |       |       |-- Compiles model -> IOSurface
  |       |-- IOKit: H11ANEInUserClient (kernel)
  |       |-- IOKit: H1xANELoadBalancerClient (kernel)
  |       |-- IOKit: IOSurfaceRootUserClient (shared memory)
  |       v
  |    Kernel (H11ANEIn driver, Exclave-proxied)
  |
  v (file extension passed back to app for reading cached model)
```

### 4.2 Direct Path (app -> kernel, bypasses aned)
```
App (sandboxed)
  |-- IOKit: H11ANEInDirectPathClient (kernel)
  |-- IOKit: H1xANELoadBalancerDirectPathClient (kernel)
  v
Kernel (H11ANEIn driver, Exclave-proxied)
```

### 4.3 Private Path (entitlement-gated)
```
Privileged App (com.apple.appleneuralengine.private.allow entitlement)
  |-- Mach lookup: com.apple.appleneuralengine.private
  |       |
  v       v
       aned -> _ANEDaemonProtocol_Private interface
```

### 4.4 XPC Protocols (from binary strings)

| Protocol | Exposed By | Purpose |
|----------|-----------|---------|
| `_ANEDaemonProtocol` | aned | Standard model load/unload/evaluate |
| `_ANEDaemonProtocol_Private` | aned | Private/privileged operations |
| `_ANEMaintenanceProtocol` | aned | Cache GC, temp file cleanup |
| `_ANEStorageMaintainerProtocol` | aned/aneuserd | Storage maintenance |
| `_ANECompilerServiceProtocol` | ANECompilerService | Model compilation |

### 4.5 XPC Message Operations (from aneuserd strings)

The daemon supports these operations via XPC:
- `ANED_ADAPTER_LOAD`
- `ANED_COMPILED_MODEL_EXISTS`
- `ANED_MODEL_COMPILE`
- `ANED_MODEL_COMPILE_CONT`
- `ANED_MODEL_LOAD`
- `ANED_MODEL_PURGE_COMPILED`
- `ANED_MODEL_READ_ADVISE`
- `ANED_MODEL_UNLOAD`
- `ANED_MODELCACHE_GC`
- `ANED_PREPARE_CHAINING`
- `ANED_PURGE_COMPILED_MODEL`
- `ANED_WEIGHT_READ_ADVISE`

---

## 5. Launchd Configuration Analysis

### 5.1 aned plist

- **Runs as:** root
- **RunAtLoad:** false (on-demand only)
- **ProcessType:** Adaptive (power-aware scheduling)
- **EnablePressuredExit:** true (can be killed under memory pressure)
- **EnableTransactions:** true (graceful shutdown)
- **IOKit matching launch triggers:** Watches `IOResources` for `aned=true/false` property to launch/exit
- **distnoted triggers:** LaunchServices app registration/state/unregistration events
- **Special key:** `com.apple.ane.iokit-user-access = true` (custom key, likely checked by kernel driver)

### 5.2 aneuserd plist

- **Runs as:** `_neuralengine` (uid 296, unprivileged dedicated user)
- **Same launch triggers** as aned (IOKit matching, LaunchServices events)
- **Mach service:** `com.apple.aneuserd` only (no public/private split)
- **No MobileAssetGenerativeModels** storage entitlement (unlike aned)

---

## 6. Debug/Development Paths

### 6.1 Boot-arg Entitlement Bypass (HIGH VALUE)

From aned binary strings:
```
%@: Internal Build with boot-arg: %@ set to true. Skipping entitlement check
```

On internal builds (`isInternalBuild` check), a boot-arg can **skip entitlement verification** for XPC connections. The `isInternalBuild` flag is reported as `No` in IORegistry (`ANEDevicePropertyIsInternalBuild=No`), so this code path is currently dead on production hardware. However:
- If `isInternalBuild` can be spoofed (e.g., via IOKit property manipulation), this would allow unauthenticated XPC access
- The specific boot-arg name is not visible in strings but could be recovered via disassembly

### 6.2 Entitlement Checking Architecture

From aned strings:
```
initWithMachServiceName:interface:delegate:requiresEntitlement:entitlementString:
Rejecting XPC connection requests from client(%d) : missing entitlement(%@)
%@: client(%d) : has entitlement(%@)
%s: %@ : No entitlement! [%@ = %d]
```

The XPC service uses per-method entitlement checking via `requiresEntitlement:entitlementString:`. This means individual XPC methods can have different entitlement requirements.

### 6.3 ANECompilerService Typo Entitlement

`com.apple.private.coreml.decypt_allowed` — the typo "decypt" (should be "decrypt") suggests this entitlement was added hastily or early in development. Worth checking if the entitlement name is consistently misspelled across the system or if there's a mismatch somewhere.

---

## 7. Attack Surface Assessment

### 7.1 Priority Targets

1. **H11ANEInDirectPathClient (HIGHEST):** Every sandboxed app can open this. It's a direct kernel IOKit user client. Any vulnerability here is reachable from any app. The kernel driver is Exclave-proxied (`IOExclaveProxy = Yes`), which adds isolation but also complexity.

2. **com.apple.appleneuralengine Mach service:** Standard path, but goes through aned's entitlement/validation layer. Message format uses NSXPCConnection with `_ANEDaemonProtocol`. Model load/compile/unload are the main operations.

3. **ANECompilerService model parsing:** Takes model data (potentially attacker-controlled .mlmodel files) and compiles them. Runs as root with `_MultipleInstances = true`. Model parsing bugs = code execution as root.

4. **IOSurface shared memory:** Both aned and ANECompilerService use IOSurfaces for data transfer. Race conditions or size validation bugs in shared memory handling are classic targets.

### 7.2 Privilege Boundaries

```
Any app (sandboxed) --[IOKit]--> H11ANEInDirectPathClient (kernel) -- DIRECT
Any app (sandboxed) --[Mach]---> aned (root, sandboxed) --[IOKit]--> kernel
Entitled app        --[Mach]---> aned (private) --[IOKit]--> kernel
aned (root)         --[XPC]----> ANECompilerService (root, multi-instance)
aneuserd (_neuralengine) --[IOKit]--> kernel
```

### 7.3 What's NOT Gated

- Direct-path IOKit clients: **no entitlement required**, every sandboxed app gets access
- Standard `com.apple.appleneuralengine` Mach service: **no entitlement required**
- Only `com.apple.appleneuralengine.private` requires `com.apple.appleneuralengine.private.allow`

---

## 8. Key Findings Summary

1. **Every sandboxed app gets direct ANE kernel access** via `H11ANEInDirectPathClient` — aned is not the security boundary, the kernel driver is.

2. **aned runs as root** with direct kernel driver access — compromise of aned = root + kernel IOKit.

3. **No network access** anywhere in the ANE stack — fully local attack surface.

4. **Boot-arg entitlement bypass** exists in aned code but is gated on `isInternalBuild` (currently false).

5. **ANECompilerService parses model files as root** with multiple instances — model file fuzzing target.

6. **Typo entitlement** `com.apple.private.coreml.decypt_allowed` on ANECompilerService.

7. **aneuserd is the most restricted** daemon — no IOSurface, no outbound Mach, no temp files, runs as unprivileged user.

8. **16-core h17 ANE architecture** with Exclave proxy — the Exclave isolation adds a security boundary but also increases the complexity of the kernel-to-hardware interface.
