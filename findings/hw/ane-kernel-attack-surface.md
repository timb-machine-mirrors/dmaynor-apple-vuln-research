# ANE Kernel Driver Attack Surface Analysis
## MacBook Neo / A18 Pro (t8140) — macOS 26 Tahoe

**Date:** 2026-03-12
**Method:** IORegistry enumeration, kernel binary analysis, kext plist parsing, userspace framework analysis

---

## 1. Executive Summary

The Apple Neural Engine (ANE) kernel attack surface on the A18 Pro consists of two primary entry points:

1. **Direct kernel path** via `H11ANEInDirectPathClient` / `H11ANEInUserClient` (requires `com.apple.ane.iokit-user-access` entitlement on `aned` daemon)
2. **Load balancer path** via `H1xANELoadBalancerClient` / `H1xANELoadBalancerDirectPathClient` (accessed through `aned` daemon)

The ANE runs as an **Exclave** (hardware-isolated execution domain), making the kernel driver a proxy that bridges userspace requests across the Exclave boundary. This creates a multi-layered trust boundary: `userspace app -> aned daemon -> kernel kext -> Exclave ANE firmware`.

**Key attack surface metrics:**
- Kext code size: **281 KB** (AppleH16ANEInterface) + 4.6 KB (AppleT8140ANEHAL)
- IOKit class count: **~50 registered classes** (ANE-related in kernel diagnostics)
- UserClient types: **6** (4 IOKit UserClients + 2 helper classes)
- DART mappers: **9** (1 primary + 7 isolation + 1 MPM)
- DART bypass SIDs: **2** (SID 10, SID 13 — skip IOMMU translation)
- Exclave upcall handlers: **4** (SetPowerState, WorkBegin, WorkEnd, WorkSubmit)

---

## 2. UserClient Attack Surface

### 2.1 Registered UserClient Classes

From IOKit diagnostics (class allocation counts at runtime):

| Class | Current Instances | Parent Service | Type |
|---|---|---|---|
| `H11ANEInUserClient` | 0 | H11ANEIn | Standard client |
| `H11ANEInDirectPathClient` | 0 | H11ANEIn | Direct path (no aned) |
| `H1xANELoadBalancerClient` | 0 | H1xANELoadBalancer | LB standard |
| `H1xANELoadBalancerDirectPathClient` | 0 | H1xANELoadBalancer | LB direct path |
| `ANEClientHintsUserClient` | 0 | ANEClientHints | Hints interface |
| `ANEPrivilegedVMAccessUserClient` | 0 | Unknown | VM access |

**Note:** All UserClient instance counts are 0 at enumeration time because no client had opened a connection. The `aned` daemon opens connections on demand.

### 2.2 Entitlement Gating

The `aned` daemon (`/usr/libexec/aned`) holds the key entitlement:
```
com.apple.ane.iokit-user-access = true
```

This entitlement is set as a property in the aned launchd plist (`/System/Library/LaunchDaemons/com.apple.aned.plist`), meaning it is checked by the kernel when the daemon opens IOKit UserClients.

The aned sandbox profile (`/System/Library/Sandbox/Profiles/com.apple.aned.sb`) explicitly allows:
```scheme
(allow iokit-open
    (iokit-user-client-class "H11ANEInUserClient")
    (iokit-user-client-class "H1xANELoadBalancerClient")
    (iokit-user-client-class "IOSurfaceRootUserClient"))
```

**Critical observation:** The sandbox only allows `H11ANEInUserClient` and `H1xANELoadBalancerClient` — NOT the `DirectPathClient` variants. This means:
- `H11ANEInDirectPathClient` and `H1xANELoadBalancerDirectPathClient` may be unreachable from sandboxed aned
- The "DirectPath" clients likely bypass aned entirely and would be reachable from unsandboxed processes
- `ANEPrivilegedVMAccessUserClient` is not in the sandbox allow list — requires separate entitlement or unsandboxed access

### 2.3 Unprivileged Access Path

An unprivileged app accesses ANE via this call chain:
```
App (CoreML/coremlcompiler)
  -> XPC to aned (com.apple.appleneuralengine)
    -> IOKit: IOServiceOpen(H11ANEInUserClient) or IOServiceOpen(H1xANELoadBalancerClient)
      -> kernel: H11ANEIn::newUserClient() / H1xANELoadBalancer::newUserClient()
        -> externalMethod() dispatch table
          -> Exclave proxy calls (ANEExclave, ANEExclave_EDK)
            -> ANE hardware
```

The XPC interface is the primary gatekeeping layer. The aned daemon validates requests before forwarding to the kernel.

---

## 3. Kext Binary Analysis

### 3.1 Loaded Kexts

| Kext | Version | Size | Dependencies |
|---|---|---|---|
| `com.apple.driver.AppleH16ANEInterface` | 9.300.0 | **287,711 bytes (281 KB)** | IOSurface, IODARTFamily, RTBuddy, corecrypto, IOReportFamily |
| `com.apple.driver.AppleT8140ANEHAL` | 9.300.3 | **4,710 bytes (4.6 KB)** | AppleARMPlatform, corecrypto |

### 3.2 Size Comparison with Other Coprocessor Drivers

| Driver | Size | Notes |
|---|---|---|
| AppleAVE2 (video encode) | 851 KB | Largest, historically vulnerable |
| AppleAVD (video decode) | 737 KB | Also historically vulnerable |
| **AppleH16ANEInterface** | **281 KB** | ANE (this analysis) |
| AppleH16CameraInterface (ISP) | 153 KB | Camera/ISP |
| AGXG17P (GPU) | 93 KB | GPU driver stub |
| AppleT8140ANEHAL | 4.6 KB | ANE HAL (minimal) |

The ANE driver is the 3rd largest coprocessor driver, indicating significant kernel-side complexity.

### 3.3 IOKit Personality Matching

From `AppleH16ANEInterface.kext/Contents/Info.plist`:

| Personality | IOClass | IOProviderClass | Match Criteria |
|---|---|---|---|
| `t8132exclave` | `H11ANEIn` | `AppleARMIODevice` | `IONameMatch=ane,t8132exclave`, `IOExclaveProxy=true`, ProbeScore=10000 |
| `t8020` | `H11ANEIn` | `AppleARMIODevice` | `IONameMatch=ane,t8020` |
| `RTBuddyBringup` | `H11ANEIn` | `RTBuddyService` | `IOPropertyMatch={role=ANE}` |
| `RTBuddyBringup1` | `H11ANEIn` | `RTBuddyService` | `IOPropertyMatch={role=ANE1}` |
| `ANEDriver` | `H1xANELoadBalancer` | `IOResources` | Matches IOKit (always loads) |

**On this t8140:** The `t8132exclave` personality matches (with highest probe score 10000), confirming the ANE runs as an IOExclaveProxy.

### 3.4 Library Dependencies (Attack Surface Implications)

The kext links against:
- **`com.apple.iokit.IOSurface`** (52.6.0) — IOSurface for data transfer to/from ANE
- **`com.apple.driver.IODARTFamily`** — DART/IOMMU management
- **`com.apple.driver.RTBuddy`** — RTBuddy firmware interface (for non-exclave fallback)
- **`com.apple.kec.corecrypto`** — Cryptographic operations
- **`com.apple.kpi.unsupported`** — Uses unsupported KPIs (private kernel interfaces)
- **`com.apple.kpi.private`** (22.0) — Uses private kernel interfaces

### 3.5 Kernel Symbols (Exported)

The kernel exports 4 ANE-specific symbols (demangled):

```
IOService::exclaveRegisterANEUpcallSetPowerState(IOService::IOExclaveProxyState*, bool (unsigned int) block_pointer)
IOService::exclaveRegisterANEUpcallWorkBegin(IOService::IOExclaveProxyState*, bool (unsigned long long, unsigned long long, unsigned long long) block_pointer)
IOService::exclaveRegisterANEUpcallWorkEnd(IOService::IOExclaveProxyState*, bool (unsigned long long, unsigned long long, unsigned long long) block_pointer)
IOService::exclaveRegisterANEUpcallWorkSubmit(IOService::IOExclaveProxyState*, bool (unsigned long long, unsigned long long, unsigned long long) block_pointer)
```

The kext's own symbols are stripped in the kernelcache (not individually resolvable via nm).

### 3.6 Registered Kernel Classes (from IOKit diagnostics)

All ANE-related classes registered in the kernel:

| Class | Instances | Purpose |
|---|---|---|
| `H11ANEIn` | 1 | Main ANE driver |
| `H11ANEInUserClient` | 0 | Standard UserClient |
| `H11ANEInDirectPathClient` | 0 | Direct path UserClient |
| `H1xANELoadBalancer` | 1 | Load balancer |
| `H1xANELoadBalancerClient` | 0 | LB UserClient |
| `H1xANELoadBalancerDirectPathClient` | 0 | LB Direct path |
| `ANEClientHints` | 1 | Client hints nub |
| `ANEClientHintsUserClient` | 0 | Hints UserClient |
| `ANEClientDevice` | 0 | Client device |
| `ANEClientInterface` | 0 | Client interface |
| `ANECoreInterface` | 2 | Per-core interface |
| `ANECoredump` | 0 | Coredump handler |
| `ANEDartAllocationInfo` | 0 | DART allocation tracking |
| `ANEDriver` | 1 | Driver singleton |
| `ANEDriverEventSource` | 1 | Event source |
| `ANEHWDevice` | 1 | Hardware device |
| `ANEInVMAllocator` | 1 | VM allocator |
| `ANEMessage` | 0 | Message passing |
| `ANENotificationMsg` | 0 | Notification messages |
| `ANEPatchedWeightInfo` | 0 | Patched weight metadata |
| `ANEPerfRequest` | 0 | Performance requests |
| `ANEPowerOnMsg` | 0 | Power on messages |
| `ANEPrivilegedVMAccess` | 0 | Privileged VM access |
| `ANEPrivilegedVMAccessUserClient` | 0 | Privileged VM UserClient |
| `ANEProcess` | 0 | Process tracking |
| `ANEProgramLegacyResource` | 0 | Legacy program resource |
| `ANEProgramResource` | 0 | Program resource |
| `ANEProgramRTResource` | 0 | RT program resource |
| `ANERequest` | 0 | Request object |
| `ANERequestCompletionMsg` | 0 | Request completion |
| `ANEScheduler` | 1 | Work scheduler |
| `ANEWorkLoop` | 3 | Work loops (3 active) |
| `AppleANEEPFunction` | 3 | EP functions (3 active) |
| `AppleANEMPMMapMemoryFunction` | 0 | MPM memory map |
| `AppleANEMPMUnmapMemoryFunction` | 0 | MPM memory unmap |
| `AppleANEPerfCounterReadFunction` | 1 | Perf counter reader |
| `AppleANEPowerOnOffFunction` | 0 | Power management |

---

## 4. Exclave Proxy Interface

### 4.1 Exclave Architecture

The ANE on t8140 operates as an Exclave — a hardware-isolated execution domain separate from the AP kernel. The kernel driver (`H11ANEIn`) acts as an `IOExclaveProxy`:

- **`IOExclaveProxy = true`** in the matched personality
- **Compatible:** `ane,t8132exclave` (Exclave support inherited from t8132 design)
- **Exclave Services:**
  - `com.apple.service.ANEExclave` — primary Exclave service
  - `com.apple.service.ANEExclave_EDK` — Exclave Development Kit service
- **Exclave register region:** Physical 0x441C00000, size 544 KB

### 4.2 Exclave Upcall Interface

The kernel provides 4 registered upcall handlers for the ANE Exclave. These are callbacks from the Exclave firmware into the kernel:

| Upcall | Parameters | Purpose |
|---|---|---|
| `aneSetPowerState` | `(uint32_t state)` | Power state transitions |
| `aneWorkBegin` | `(uint64_t, uint64_t, uint64_t)` | Work item started |
| `aneWorkEnd` | `(uint64_t, uint64_t, uint64_t)` | Work item completed |
| `aneWorkSubmit` | `(uint64_t, uint64_t, uint32_t, uint64_t)` | Work item submitted |

There are **two protocol versions** in the kernel:
- **v1:** `xnuupcalls_xnuupcalls_ane_*` (simpler result type with uint32 error)
- **v2:** `xnuupcallsv2_aneupcallsprivate_ane*` (richer result type with uint64 error code)

**Security relevance:** These upcalls cross the Exclave trust boundary. The Exclave firmware triggers them, and the kernel must validate all parameters. A compromised Exclave could use malformed upcall parameters to attack the kernel.

### 4.3 Kernel Assertion Strings

The kernel contains assertion checks for the Exclave interface:
```
TB_ASSERT: (server->ane_setpowerstate != ((void*)0)) && "implementation for ane_setpowerstate is not present"
TB_ASSERT: (server->ane_workbegin != ((void*)0)) && "implementation for ane_workbegin is not present"
TB_ASSERT: (server->ane_workend != ((void*)0)) && "implementation for ane_workend is not present"
TB_ASSERT: (server->ane_worksubmit != ((void*)0)) && "implementation for ane_worksubmit is not present"
TB_FATAL: invalid error returned from ane_setpowerstate @%s:%d
TB_FATAL: invalid error returned from ane_workbegin @%s:%d
TB_FATAL: invalid error returned from ane_workend @%s:%d
TB_FATAL: invalid error returned from ane_worksubmit @%s:%d
```

The `TB_FATAL` strings indicate that invalid return values from Exclave upcalls trigger kernel panics — these are crash-triggerable paths if Exclave behavior can be influenced.

### 4.4 IOExclaveProxy Handler

The kernel also registers a generic handler:
```
IOExclaveANEUpcallHandler
```

---

## 5. DART/IOMMU Deep Analysis

### 5.1 DART Configuration Summary

| Property | Value |
|---|---|
| DART Type | `dart,t8110` (same as all DARTs on t8140) |
| DART ID | 0x14 (20) |
| Total SID Slots | 16 |
| Active SIDs | 5 kernel + 7 Exclave = 12 |
| Bypass SIDs | 2 (SID 10, SID 13) |
| Page Size | 16 KB (0x4000) |
| 3 DART tunables instances | Binary configuration blobs |
| 1 DAPF instance | Device Address Protection Filter |

### 5.2 SID Assignment Map

| SID | Mapper | Purpose | DART Translation | Bypass |
|---|---|---|---|---|
| 0 | mapper-ane@0 | Primary ANE DMA | **Yes** (with iomd-cache 128KB, TTL=2000) | No |
| 1 | mapper-ane-iso1@1 | Exclave isolation 1 | No | No |
| 2 | mapper-ane-iso2@2 | Exclave isolation 2 | No | No |
| 3 | mapper-ane-iso3@3 | Exclave isolation 3 | No | No |
| 4 | mapper-ane-iso4@4 | Exclave isolation 4 | No | No |
| 5 | mapper-ane-iso5@5 | Exclave isolation 5 | No | No |
| 6 | mapper-ane-iso6@6 | Exclave isolation 6 | No | No |
| 7 | mapper-ane-iso7@7 | Exclave isolation 7 | No | No |
| 8-9 | (unassigned) | — | — | — |
| **10** | (no mapper) | **BYPASS** | **NONE** | **Yes** |
| 11 (0xB) | mapper-ane-mpm@B | MPM (memory perf monitor) | **Yes** (with iomd-cache 128KB, TTL=2000) | No |
| 12 | (unassigned) | — | — | — |
| **13** | (no mapper) | **BYPASS** | **NONE** | **Yes** |
| 14 | (unassigned) | — | — | — |
| 15 (0xF) | (in SID list but no mapper) | Unknown | — | — |

### 5.3 DART Bypass SIDs — Critical Security Finding

**SID 10 and SID 13 bypass DART translation entirely.** This is indicated by the `bypass-10` and `bypass-13` properties (present with empty values = enabled).

What this means:
- DMA transactions tagged with SID 10 or SID 13 access **physical memory directly** without IOMMU address translation
- The DAPF (Device Address Protection Filter) is the only remaining hardware protection for these bypass paths
- If ANE firmware (or an attacker who controls the ANE) can issue DMA with SID 10 or 13, it can potentially read/write arbitrary physical memory within DAPF-allowed ranges
- The bypass SIDs likely exist for performance-critical paths (e.g., direct firmware loading, or DMA to fixed physical buffers)

### 5.4 DAPF (Device Address Protection Filter)

The DART has one DAPF instance (`dapf-instance-0`) containing hardware filter rules that restrict which physical address ranges the ANE DART can access, even on bypass SIDs. The DAPF configuration is a binary blob with 4 filter entries. Precise parsing requires knowledge of the DAPF register format, but the purpose is to limit DMA access to specific physical memory windows (preventing a compromised coprocessor from doing arbitrary physical DMA).

### 5.5 DART Tunables

Three tunables instances are configured:
- **Instance 0:** Base DART configuration
- **Instance 1:** Additional per-SID bandwidth and address range limits (longer blob, includes per-SID offset entries at 0x0800-0x3C08 with 16 entries = 16 SIDs)
- **Instance 2:** Similar to instance 1 with slightly different limits

The per-SID tunables in instances 1 and 2 configure address range masks and bandwidth limits for each SID individually.

---

## 6. IOSurface Interaction

### 6.1 IOSurface Dependency

The ANE kext depends on `com.apple.iokit.IOSurface` (version 52.6.0). IOSurface is the primary mechanism for sharing image/tensor data between userspace and the ANE hardware.

### 6.2 Userspace IOSurface Classes

From the `AppleNeuralEngine.framework` exports:
- `_ANEIOSurfaceObject` — Wraps an IOSurface for ANE use
- `_ANEIOSurfaceOutputSets` — Manages output IOSurface sets
- `_ANEPerformanceStatsIOSurface` — Performance stats via IOSurface
- `_ANEProgramIOSurfacesMapper` — Maps program data via IOSurfaces

### 6.3 Memory Mapping Flow

```
Userspace:
  App creates IOSurface (input tensor data)
  -> IOSurface shared with aned via XPC
  -> aned maps IOSurface into kernel via IOSurfaceRootUserClient

Kernel:
  H11ANEInUserClient receives IOSurface reference
  -> Maps IOSurface backing memory into ANE DART (mapper-ane@0)
  -> Programs ANE DMA descriptors to reference DART-translated addresses

ANE Hardware:
  DMA engine reads input data via DART SID 0
  -> DART translates virtual DMA addresses to physical pages
  -> ANE cores process data
  -> Results written back to output IOSurface via DMA

Back to Userspace:
  Output IOSurface available to app
```

### 6.4 Security Implications

- IOSurface is a complex kernel subsystem with historical vulnerabilities
- The ANE driver must correctly manage IOSurface lifecycle (map, process, unmap)
- Race conditions between IOSurface unmapping and ANE DMA completion could lead to use-after-free
- Multiple IOSurface types (input, output, weights) increase the interaction surface

---

## 7. Userspace Client Architecture

### 7.1 ANE Daemon (aned)

- **Binary:** `/usr/libexec/aned`
- **LaunchDaemon:** `/System/Library/LaunchDaemons/com.apple.aned.plist`
- **Mach services:** `com.apple.appleneuralengine`, `com.apple.appleneuralengine.private`
- **Sandbox:** `/System/Library/Sandbox/Profiles/com.apple.aned.sb`
- **Launch trigger:** IOKit matching on `IOResources` with `aned=true` property

Entitlements on aned:
```
com.apple.ane.iokit-user-access = true
com.apple.ANECompilerService.allow = true
com.apple.private.ANEStorageMaintainer.allow = true
com.apple.private.kernel.override-cpumon = true
platform-application = true
```

### 7.2 Key Userspace Frameworks

| Framework | Path | Purpose |
|---|---|---|
| `AppleNeuralEngine.framework` | PrivateFrameworks | Main ANE interface library |
| `ANEServices.framework` | PrivateFrameworks | Low-level IOKit service layer |
| `ANECompiler.framework` | PrivateFrameworks | Model compilation |
| `ANEClientSignals.framework` | PrivateFrameworks | Session/signal management |
| `ParavirtualizedANE.framework` | PrivateFrameworks | VM/paravirtualization support |

### 7.3 ANEServices API (IOKit Interface Layer)

Key exported functions from `ANEServices.framework`:

| Function | Purpose |
|---|---|
| `ANEServicesDeviceOpen` | Open IOKit connection to ANE |
| `ANEServicesDeviceClose` | Close connection |
| `ANEServicesHandleDeviceOpen` | Handle device open response |
| `ANEServicesLocateAndOpenHintedDevice` | Open via ANEClientHints |
| `ANEServicesCheckPrivilegedVMAccess` | Check for privileged VM access entitlement |
| `ANEServicesProgramCreate` | Create ANE program |
| `ANEServicesProgramCreateNewInstance` | New program instance |
| `ANEServicesProgramDestroy` | Destroy program |
| `ANEServicesProgramPrepare` | Prepare program for execution |
| `ANEServicesProgramInputsReady` | Signal inputs ready |
| `ANEServicesProgramOutputSetEnqueue` | Enqueue output set |
| `ANEServicesProgramProcessRequestDirect` | **Direct processing (bypasses scheduler?)** |
| `ANEServicesProgramMemoryMapRequest` | Map memory for program |
| `ANEServicesProgramMemoryUnmapRequest` | Unmap memory |
| `ANEServicesProgramChainingPrepare` | Chained execution setup |
| `ANEServicesProgramChainingSetActiveProcedure` | Set active procedure in chain |
| `ANEServicesProgramCancelAllRequests` | Cancel pending requests |
| `ANEServicesProgramCompleteAllRequests` | Complete pending requests |
| `ANEServicesProgramStop` | Stop program execution |
| `ANEServicesSessionHintRequest` | Session hint request |
| `ANEServicesInitializePlatformServices` | Platform initialization |
| `ANEServicesDeviceUpdateParameters` | Update device parameters |

The `ZinComputeProgram*` functions handle compiled ANE program binary format parsing.

---

## 8. Panic Strings and Error Handling

### 8.1 Kernel Panic Paths

The kernel contains these TB_FATAL (Tightbeam fatal) assertions related to ANE:

```
TB_FATAL: invalid error returned from ane_setpowerstate @%s:%d
TB_FATAL: invalid error returned from ane_workbegin @%s:%d
TB_FATAL: invalid error returned from ane_workend @%s:%d
TB_FATAL: invalid error returned from ane_worksubmit @%s:%d
TB_FATAL: invalid error returned from aneSetPowerState @%s:%d
TB_FATAL: invalid error returned from aneWorkBegin @%s:%d
TB_FATAL: invalid error returned from aneWorkEnd @%s:%d
TB_FATAL: invalid error returned from aneWorkSubmit @%s:%d
```

These indicate 8 kernel panic paths triggered by invalid Exclave responses.

### 8.2 Error Handling Patterns

The kext registers classes for error scenarios:
- `ANECoredump` — Coredump capture on ANE firmware crash
- `ANENotificationMsg` — Notification messaging (likely error/completion notifications)
- `ANERequestCompletionMsg` — Request completion tracking

---

## 9. Security Assessment

### 9.1 Priority Attack Vectors (from userspace)

**P0 — IOKit externalMethod dispatch table:**
The `H11ANEInUserClient` and `H1xANELoadBalancerClient` are the primary kernel entry points. An attacker who compromises `aned` (or finds a way to open the UserClient directly) can invoke all selector methods in the dispatch table. The number of selectors is not determinable from static analysis alone (kext symbols are stripped), but based on the ANEServices API surface, there are likely 15-25 selectors covering:
- Program create/destroy/prepare
- Memory map/unmap
- Work submit/cancel/complete
- Device parameter updates
- Session management

**P1 — IOSurface lifecycle bugs:**
The ANE driver maps IOSurfaces into DART address space and programs DMA descriptors. Race conditions between IOSurface teardown and ANE DMA completion are a classic vulnerability pattern in Apple coprocessor drivers.

**P2 — DART bypass SID exploitation:**
If an attacker can trigger DMA with SID 10 or SID 13 (bypass SIDs), they get physical memory access limited only by DAPF filters. This requires influencing ANE firmware or the driver's SID selection logic.

**P3 — Exclave boundary crossing:**
The Exclave proxy interface has 4 upcall handlers with specific parameter types. Invalid parameters from the Exclave side trigger TB_FATAL (kernel panic). From userspace, the attack would be to craft requests that cause the Exclave to return unexpected values.

### 9.2 Access Control Summary

| Layer | Protection | Bypass Difficulty |
|---|---|---|
| App -> aned | XPC + sandbox | Must find XPC bug in aned |
| aned -> kernel | `com.apple.ane.iokit-user-access` entitlement | Must compromise aned or find entitled process |
| aned sandbox | Explicit iokit-open allow list | Only H11ANEInUserClient and H1xANELoadBalancerClient |
| Kernel -> Exclave | IOExclaveProxy protocol | Must find protocol bug |
| ANE -> memory | DART (SID 0, 11) with translation | Must corrupt DART tables |
| ANE -> memory | DART bypass (SID 10, 13) | Only DAPF protects |

### 9.3 Comparison with iPhone

The A18 Pro (t8140) ANE is identical silicon to iPhone 16 Pro. On iPhone:
- Additional app sandbox restrictions limit XPC access to aned
- Same kernel driver code (shared kext)
- Same DART bypass SIDs
- Same Exclave architecture
- Vulnerabilities found on Mac are directly applicable to iPhone

### 9.4 Recommendations for Further Research

1. **Dynamic analysis:** Open IOKit connections to H11ANEInUserClient with proper entitlements and enumerate external methods via fuzzing selectors 0-N
2. **Reverse engineer the kext code** from the kernelcache to identify the externalMethod dispatch table and selector count
3. **IOSurface race conditions:** Test concurrent IOSurface unmap + ANE DMA completion scenarios
4. **DART bypass SID investigation:** Determine what triggers DMA with SID 10/13 and whether userspace can influence SID selection
5. **Exclave protocol fuzzing:** Craft ANE programs that cause unusual Exclave responses to trigger TB_FATAL paths
6. **ANEPrivilegedVMAccessUserClient:** Investigate what entitlement gates this UserClient and what VM operations it allows

---

## 10. Raw Data References

- IORegistry ANE device tree: See `findings/hw/ane-neural-engine.md`
- Kernel binary: `/System/Library/Kernels/kernel.release.t8140`
- Kext plists:
  - `/System/Library/Extensions/AppleH16ANEInterface.kext/Contents/Info.plist`
  - `/System/Library/Extensions/AppleT8140ANEHAL.kext/Contents/Info.plist`
  - `/System/Library/Extensions/AppleANELoadBalancer.kext/Contents/Info.plist`
- aned: `/usr/libexec/aned`
- aned sandbox: `/System/Library/Sandbox/Profiles/com.apple.aned.sb`
- aned launchd: `/System/Library/LaunchDaemons/com.apple.aned.plist`
- Userspace frameworks: `/System/Library/PrivateFrameworks/ANEServices.framework/`, `AppleNeuralEngine.framework/`
