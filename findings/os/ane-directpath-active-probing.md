# ANE DirectPath UserClient Active Probing Results

**Target:** MacBook Neo (A18 Pro / t8140), macOS 26 Tahoe (25D2140)
**Date:** 2026-03-12
**Tools:** `tools/custom/ane-probe/` (ane_probe, ane_deep_probe, ane_dict_probe, ane_trap_probe, ane_client_probe, ane_iosurface_dma)

---

## 1. Executive Summary

Both ANE DirectPath UserClients (`H11ANEInDirectPathClient` and `H1xANELoadBalancerDirectPathClient`) are **open to any process without entitlements** using `IOServiceOpen(service, task, type=1, &conn)`. The `type=1` argument selects DirectPath clients vs `type=0` which requires the `com.apple.ane.iokit-user-access` entitlement.

The IOKit externalMethod interface has a catch-all dispatch (all 256 selectors are "active") but validates input parameters strictly — only selector 1 succeeds with zero-argument calls. All other input combinations return `kIOReturnBadArgument`. The correct struct format is the internal `VirtANEModel` struct passed by `_ANEVirtualClient.callIOUserClient:inParams:outParams:`, which requires reverse-engineering the struct layout from the stripped kext.

The XPC path via `_ANEClient` to `aned` is fully functional from unprivileged processes. `sharedPrivateConnection` returns a restricted-access client without requiring the `com.apple.appleneuralengine.private.allow` entitlement, though it returns NO for privileged operations.

## 2. UserClient Opening

| Target | type | Result | Notes |
|--------|------|--------|-------|
| H11ANEIn (DirectPath) | 0 | Unsupported | Requires `com.apple.ane.iokit-user-access` entitlement |
| H11ANEIn (DirectPath) | 1 | **SUCCESS** | No entitlement required |
| H11ANEIn | 2 | Unsupported | — |
| H1xANELoadBalancer (DirectPath) | 0 | Unsupported | Requires entitlement |
| H1xANELoadBalancer (DirectPath) | 1 | **SUCCESS** | No entitlement required |
| H1xANELoadBalancer | 2 | Unsupported | — |

**Critical finding:** `type=1` opens DirectPath clients unprivileged. This is the primary kernel attack surface.

## 3. ExternalMethod Selector Analysis

### H11ANEInDirectPathClient
- **Total active selectors:** 256/256 (catch-all dispatch, none return Unsupported)
- **Selector 1:** SUCCESS with exactly 0 args (no scalar in, no scalar out, no struct in, no struct out)
- **All other selectors:** BadArg regardless of input format
- **Selector 1 timing:** ~21ms first call (power-on/init), ~4μs subsequent calls
- **Selector 1 behavior:** Returns SUCCESS but no output data. Likely a "connect" or "ping" operation.

### H1xANELoadBalancerDirectPathClient
- **Identical behavior** to H11ANEIn: 256 active, sel 1 SUCCESS, all others BadArg
- **Selector 1 timing:** ~65μs first call (much faster than H11ANEIn's 21ms — no hardware init needed)

### Input Format Testing (sel 0, all selectors)
Tested comprehensively:
- Scalar input: 1-16 scalars → BadArg
- Struct input: 4-4096 bytes → BadArg
- Combined scalar+struct → BadArg
- Scalar output: 1-16 → BadArg
- Struct output: 4-4096 → BadArg
- Serialized XML plist/OSDictionary → BadArg
- IOSurface IDs/mach ports as scalars → BadArg
- VirtANEModel-sized structs (256-512 bytes) → BadArg
- Stale IOSurface IDs after release → BadArg
- No struct size sensitivity detected

**Conclusion:** The externalMethod handler checks exact input/output count expectations. Without the `VirtANEModel` struct layout from kext reverse engineering, we cannot construct valid calls beyond sel 1.

## 4. Alternate Interfaces

### IOConnectTrap (indices 0-255)
- All return SUCCESS with 0μs timing
- Not argument-sensitive (any args → still SUCCESS)
- **Assessment:** Default IOUserClient behavior — `getExternalTrapForIndex` not overridden, returns NULL handler, IOKit returns 0 (success no-op). Not a real attack surface.

### IOConnectMapMemory (types 0-15)
- No mappable memory regions found
- All types return nothing (no error, no mapping)

### IOConnectSetNotificationPort (types 0-7)
- No notification port support

### Async Methods (IOConnectCallAsyncMethod)
- Selector 1 async: BadArg (unlike synchronous SUCCESS)
- All other selectors: BadArg

### IOKit Properties
- `IORegistryEntryCreateCFProperties` on the UserClient: BadArg

## 5. XPC Interface (_ANEClient)

### Connection Types
| Method | Result | Notes |
|--------|--------|-------|
| `sharedConnection` | ✓ (non-nil) | Standard XPC to aned |
| `sharedPrivateConnection` | ✓ (non-nil) | Restricted-access client, `allowRestrictedAccess=YES` |
| `_ANEDaemonConnection.daemonConnection` | ✓ | Same object as userDaemonConnection |
| `_ANEDaemonConnection.userDaemonConnection` | ✓ | Connects to aneuserd |

**Finding:** Both standard and private connections succeed from unprivileged. The `allowRestrictedAccess=YES` flag enables the private XPC protocol methods.

### Method Availability
| Method | Result | Notes |
|--------|--------|-------|
| `echo("test")` | NO | Returns false, doesn't echo |
| `beginRealTimeTask` | NO | Denied for unprivileged |
| `endRealTimeTask` | — | Not tested (begin failed) |
| `isVirtualClient` | NO | XPC path, not DirectPath |
| `virtualClient` | nil | No VirtualClient for XPC path |

### _ANEVirtualClient (Direct IOKit Path)
- `alloc/init` returns **nil** — cannot create standalone VirtualClient
- VirtualClient is created internally when `_ANEClient` opens via IOKit path (not XPC)
- 66 methods including: `connect`, `hasANE`, `numANEs`, `doEvaluateWithModel`, `doMapIOSurfacesWithModel`, `callIOUserClient:inParams:outParams:`
- The `callIOUserClient:inParams:outParams:` method is the critical IOKit external method bridge — passes `VirtANEModel` struct

### _ANEDeviceController
- `sharedPrivilegedConnection` returns non-nil (0xa50c186f0) — accessible!
- 11 methods including `initWithProgramHandle:priviledged:` (note: typo "priviledged")
- `isPrivileged`, `start`, `stop`, `programHandle`, `device`

### _ANEModel
- `alloc/init` returns nil — requires URL initializer
- Full initializer: `initWithModelAtURL:key:identifierSource:cacheURLIdentifier:modelAttributes:standardizeURL:`
- 52 methods, supports NSSecureCoding

## 6. IOSurface Creation via ANE APIs

### _ANEIOSurfaceObject.createIOSurfaceWithWidth:pixel_size:height:
| Test | w | pixel_size | h | Result | Alloc Size |
|------|---|-----------|---|--------|------------|
| normal | 224 | 2 | 224 | ✓ | 114,688 |
| tiny | 1 | 1 | 1 | ✓ | 16,384 |
| large | 4096 | 4 | 4096 | ✓ | 67,108,864 |
| huge | 16384 | 4 | 16384 | ✓ | **1,073,741,824 (1GB)** |
| zero_width | 0 | 2 | 224 | nil | — |
| zero_height | 224 | 2 | 0 | nil | — |
| zero_pixel | 224 | 0 | 224 | nil | — |
| neg_width | -1 | 2 | 224 | nil | — |
| neg_height | 224 | 2 | -1 | nil | — |
| neg_pixel | 224 | -1 | 224 | nil | — |
| big_pixel | 224 | 256 | 224 | ✓ | 12,845,056 |
| max_int | 2147483647 | 1 | 1 | ✓ | **2,147,483,648 (2GB)** |

**Observations:**
- Zero and negative dimensions correctly rejected
- No integer overflow check visible — `max_int × 1 × 1` succeeds with 2GB allocation
- 16384×16384×4 = 1GB allocation succeeds
- These are virtual allocations (lazy physical), not immediate physical memory pressure

### IOSurface Struct to DirectPath
- All struct sizes with embedded IOSurface IDs → BadArg
- IOSurface mach port as scalar + struct → BadArg
- Create/destroy race (100 iterations) → 0 non-BadArg results

## 7. Security Assessment

### Accessible Without Any Entitlement
1. **H11ANEInDirectPathClient** — kernel IOKit UserClient (type=1)
2. **H1xANELoadBalancerDirectPathClient** — kernel IOKit UserClient (type=1)
3. **_ANEClient XPC** to aned daemon (com.apple.appleneuralengine)
4. **sharedPrivateConnection** with restricted access
5. **_ANEDeviceController.sharedPrivilegedConnection** — returns non-nil
6. **_ANEIOSurfaceObject.createIOSurfaceWithWidth:pixel_size:height:** — arbitrary-sized surfaces

### Attack Surface Ranking

**P0 — DirectPath externalMethod (blocked on struct format):**
The catch-all dispatch accepts all 256 selectors. Currently blocked by unknown `VirtANEModel` struct format. Once reversed from the stripped kext, all external method operations (program create, memory map, evaluate, etc.) would be reachable from any app. The kext is 281KB with complex Exclave proxy logic — significant attack surface.

**P1 — XPC to aned (compile/load/evaluate):**
The aned daemon runs as root with `com.apple.ane.iokit-user-access`. XPC protocol methods accept model objects, sandbox extensions, and options dictionaries. Malformed model objects or sandboxExtension tokens in `compileModel:sandboxExtension:options:qos:withReply:` could lead to root code execution in aned.

**P2 — _ANEDeviceController direct access:**
`sharedPrivilegedConnection` returns non-nil from unprivileged. If `start` or other methods can be called without additional checks, this provides direct hardware device control including firmware loading and register access.

**P3 — IOSurface size manipulation:**
2GB IOSurface creation succeeds. When combined with DirectPath DMA mapping (once struct format is known), this creates potential for DART mapping manipulation with very large buffers.

### Next Steps
1. **Reverse-engineer VirtANEModel struct** from kernelcache — this is the key blocker for full externalMethod access
2. **Fuzz aned XPC interface** with malformed _ANEModel objects and sandboxExtension tokens
3. **Test _ANEDeviceController** methods (start, stop, programHandle) from unprivileged
4. **IOSurface+DART race conditions** once DMA mapping methods are reachable

## 8. Raw Artifacts
- Probe tools: `tools/custom/ane-probe/`
- Crash report (from early ObjC type mismatch, not a bug): `artifacts/ane-directpath/ane_client_probe-2026-03-12-214317.ips`
- No kernel crashes triggered
- No DEXT crashes triggered
