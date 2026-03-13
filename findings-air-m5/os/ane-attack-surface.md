# Apple Neural Engine (ANE) Attack Surface Analysis

**Device:** MacBook Air M5 (T8142)
**Date:** 2026-03-12
**Architecture:** h17 (ANE version 224, minor version 32)
**Cores:** 16 ANE cores

---

## 1. IOKit Driver Stack

### Device Nodes (ioreg)

| IOClass | Bundle | Role |
|---------|--------|------|
| `H11ANEIn` | com.apple.driver.AppleH16ANEInterface (9.300.0) | Main ANE interface driver |
| `AppleT8142ANEHAL` | com.apple.driver.AppleT8142ANEHAL (9.300.3) | Hardware Abstraction Layer |
| `H1xANELoadBalancer` | com.apple.driver.AppleH16ANEInterface | Multi-ANE load balancer |

### Key Observations

- **IONameMatch** = `ane,t8132exclave` -- ANE runs as an Exclave (ExclaveOS)
- **IOExclaveProxy** = Yes -- confirms Exclave isolation model on M5
- H1xANELoadBalancer reports `ANEDevicePropertyNumANEs = 1` (single ANE block)
- Active UserClient: `H1xANELoadBalancerClient` observed in ioreg

### Kernel Extensions

```
com.apple.driver.AppleH16ANEInterface  9.300.0  (0x463df bytes)
com.apple.driver.AppleT8142ANEHAL      9.300.3  (0x1196 bytes)
```

The HAL kext is tiny (4.5 KB) -- most logic lives in AppleH16ANEInterface (287 KB).

---

## 2. DART (Device Address Resolution Table) Configuration

**DART node:** `dart-ane@11800000`
**DART ID:** 28 (0x1c)
**Compatible:** `dart,t8110`
**Page size:** 16 KB (0x4000)
**Total SID count:** 16

### Stream IDs (SIDs)

| Type | SIDs | Notes |
|------|------|-------|
| Standard SIDs | 0, 10, 11, 13, 15 | Kernel/driver accessible |
| Exclave SIDs | 1, 2, 3, 4, 5, 6, 7 | ExclaveOS managed |
| **Bypass SIDs** | **10, 13** | `bypass-10`, `bypass-13` properties present |

### DART Security Implications

- **bypass-10 and bypass-13** are declared as bypass SIDs, meaning DMA through these SIDs can access physical memory without DART translation
- SID 10 (0x0a) is also in the standard SID list -- a bypass SID that is kernel-accessible is a high-value target
- The split between standard SIDs (5) and exclave SIDs (7) shows Apple is shifting ANE DMA operations into ExclaveOS
- 6 IODeviceMemory regions mapped for DART, spanning multiple MMIO ranges

---

## 3. Userspace Access Path

### Daemons

| Daemon | Binary | User | Entitlements |
|--------|--------|------|-------------|
| `aned` | `/usr/libexec/aned` | root | com.apple.ane.iokit-user-access, com.apple.ANECompilerService.allow, com.apple.rootless.storage.ane_model_cache |
| `aneuserd` | `/usr/libexec/aneuserd` | `_neuralengine` (uid 296) | com.apple.ane.iokit-user-access, com.apple.aneuserd.private.allow, com.apple.ANECompilerService.allow |

Both daemons hold the `com.apple.ane.iokit-user-access` entitlement, which gates direct IOKit access to the ANE driver.

### Access Model: App -> aned/aneuserd -> Kernel

Applications access ANE through:
1. **CoreML.framework** (public) / **MLCompute.framework** (public) -- high-level API
2. **ANEServices.framework** (private) -- XPC to aned/aneuserd Mach services
3. **aned** / **aneuserd** -- privileged daemons with IOKit entitlement
4. **H1xANELoadBalancerClient** -- IOUserClient in kernel

### UserClient Access Without Entitlements — LIVE PROBE RESULTS

**IOServiceOpen probe from unprivileged (UID 501, no entitlements):**

| Service | Type 0 | Type 1 | Type 2 | Type 3 |
|---------|--------|--------|--------|--------|
| **H11ANEIn** | kIOReturnUnsupported | **SUCCESS** | kIOReturnUnsupported | kIOReturnUnsupported |
| **H1xANELoadBalancer** | kIOReturnUnsupported | **SUCCESS** | kIOReturnUnsupported | kIOReturnUnsupported |
| ANEClientHints | kIOReturnUnsupported | kIOReturnUnsupported | kIOReturnUnsupported | kIOReturnUnsupported |

**CRITICAL FINDING: IOServiceOpen type=1 succeeds on both H11ANEIn and H1xANELoadBalancer from an unprivileged process with no entitlements.** Type 1 maps to `H1xANELoadBalancerClient` (the DirectPathClient variant). This is identical behavior to the Neo (A18 Pro).

The `com.apple.ane.iokit-user-access` entitlement gates type 0 (full-privilege aned path), but type 1 is open to any process. Apps route through aned/aneuserd XPC for the managed path, but can bypass it entirely via direct IOServiceOpen(type=1).

**Correction**: Previous analysis stated "No DirectPathClient observed" — this was an ioreg enumeration limitation. The DirectPathClient is instantiated on-demand when IOServiceOpen(type=1) is called. It does NOT appear in static ioreg until a connection is opened.

---

## 4. Frameworks (Attack Surface Width)

### Public Frameworks (2)

- `CoreML.framework`
- `MLCompute.framework`

### Private Frameworks (14)

| Framework | Role |
|-----------|------|
| ANEClientSignals.framework | Client-side signaling/notifications |
| ANECompiler.framework | Model compilation to ANE bytecode |
| ANEServices.framework | XPC service interface to aned |
| AppleNeuralEngine.framework | Low-level ANE interface |
| Espresso.framework | Neural network runtime (legacy) |
| MilAneflow.framework | ANE ML intermediate layer |
| NeuralNetworks.framework | NN API abstraction |
| ParavirtualizedANE.framework | VM/hypervisor ANE passthrough |
| CoreMLOdie.framework | CoreML model optimization |
| CoreMLTestFramework.framework | Testing (should not ship) |
| LighthouseCoreMLFeatureStore.framework | Feature store for models |
| LighthouseCoreMLModelAnalysis.framework | Model analysis tooling |
| LighthouseCoreMLModelStore.framework | Model storage management |
| RemoteCoreML.framework | Remote/distributed ML inference |

**Total:** 2 public + 14 private = **16 frameworks** (up from 14 in previous Neo findings)

New frameworks on M5: `MilAneflow`, `ParavirtualizedANE`, `RemoteCoreML` suggest expanded VM support and distributed inference.

---

## 5. Entitlement Landscape

### ANE-Specific Entitlement Keys (13 unique)

```
com.apple.ane.iokit-user-access                    -- IOKit driver access gate
com.apple.ane.memoryUnwiringOptOutAccess.allow      -- Memory pinning opt-out
com.apple.ANECompilerService.allow                  -- Model compiler access
com.apple.aned.private.adapterWeight.allow          -- Adapter weight loading
com.apple.aned.private.allow                        -- aned private API
com.apple.aned.private.ANEAccess.allow              -- Direct ANE access
com.apple.aneuserd.private.allow                    -- aneuserd private API
com.apple.developer.ane.increased-model-size-limit  -- Large model support
com.apple.private.ane.allow-set-client-hints        -- Client hint tuning
com.apple.private.ane.allow-share-coalition-hints   -- Coalition sharing
com.apple.private.ANEStorageMaintainer.allow        -- Model cache maintenance
com.apple.rootless.storage.ane_model_cache          -- SIP-protected model cache
com.apple.security.ts.ane-client                    -- Transparent security ANE
```

Also related:
```
com.apple.developer.coreml.neural-engine-access     -- Developer ANE access
```

---

## 6. CoreML Model Files

**System mlmodelc count:** 319

These compiled model bundles are potential fuzzing targets -- a malformed .mlmodelc could trigger parsing bugs in ANECompiler or Espresso.

---

## 7. M5 vs Previous Generations: Security Posture

| Feature | Previous (M1-M4) | M5 (T8142) |
|---------|-------------------|-------------|
| DirectPathClient | Present, accessible without entitlement | **SAME — type=1 open from unprivileged** |
| Exclave isolation | Not present (M1-M3), partial (M4) | **Full ExclaveOS proxy** |
| DART bypass SIDs | Present | Present (SIDs 10, 13) |
| Entitlement enforcement | Type 0 gated, type 1 open | **SAME — type 0 gated, type 1 open** |
| UserClient exposure | H11ANEInDirectPathClient open | **H1xANELoadBalancerClient open (type=1)** |
| Architecture | h11-h15 | **h17** |
| Core count | 2-16 | 16 |
| Frameworks | ~14 | **16 (new: MilAneflow, ParavirtualizedANE, RemoteCoreML)** |
| Daemon user | root / _neuralengine | root / _neuralengine (unchanged) |

---

## 8. Attack Vectors (Prioritized)

### HIGH -- DART Bypass SIDs (10, 13)
If an attacker can issue DMA through bypass SIDs 10 or 13, they bypass IOMMU translation entirely. Requires kernel or Exclave compromise first, but yields full physical memory access.

### HIGH -- aned Running as Root
The `aned` daemon runs as root with IOKit access. XPC input from any app through `com.apple.appleneuralengine` is a privilege escalation vector. Malformed model data, compilation requests, or memory mapping requests could yield root code execution.

### MEDIUM -- Model Parsing (319 mlmodelc + ANECompiler)
Compiled models are parsed by ANECompiler.framework and Espresso.framework. A malicious .mlmodelc could exploit parsing bugs in aned (root) or aneuserd (_neuralengine). Third-party apps can supply arbitrary CoreML models.

### MEDIUM -- ParavirtualizedANE (New on M5)
The ParavirtualizedANE.framework suggests ANE passthrough in virtualized environments. VM escape via ANE command injection is a new attack class.

### MEDIUM -- Exclave Boundary
The ANE now runs behind ExclaveOS (`IOExclaveProxy = Yes`). While this is a security improvement, bugs in the Exclave mailbox protocol or shared memory interface could allow kernel-to-Exclave or Exclave-to-kernel attacks.

### LOW -- aneuserd as _neuralengine
Lower privilege than aned but still holds IOKit access. Sandbox escape from _neuralengine to root is a viable chain.

---

## 9. M5 vs Neo (A18 Pro) Detailed Comparison

| Property | M5 (T8142) | Neo (A18 Pro/T8140) | Delta |
|----------|-----------|---------------------|-------|
| ANE Architecture | h17 | h17 | Identical |
| ANE Version | 224 | 224 | Identical |
| ANE Minor Version | **32** | **17** | M5 newer silicon rev |
| ANE Cores | 16 | 16 | Identical |
| ANE HW Board Type | **528 (0x210)** | **512 (0x200)** | Different |
| DART compatible | dart,t8110 | dart,t8110 | Identical |
| DART ID | 28 | 20 | Different (SoC layout) |
| DART SIDs | 0, 10, 11, 13, 15 | 0, 10, 11, 13, 15 | Identical |
| DART Bypass SIDs | **10, 13** | **10, 13** | Identical — same risk |
| Exclave SIDs | 1-7 | 1-7 | Identical |
| Exclave isolation | Yes (IOExclaveProxy) | Yes (IOExclaveProxy) | Identical |
| IOServiceOpen type=1 | **OPEN** | **OPEN** | Identical — no entitlement needed |
| Interface kext | AppleH16ANEInterface 9.300.0 | AppleH16ANEInterface 9.300.0 | Identical |
| HAL kext | AppleT8142ANEHAL 9.300.3 | AppleT8140ANEHAL 9.300.3 | Chip-specific, same version |
| PMGR region | 256 KB | 192 KB | M5 is 64 KB larger |
| DART MMIO regions | 6 | 5 | M5 has 1 extra region |

**Key finding**: The ANE security model is functionally identical between M5 and Neo. All Neo ANE findings apply directly to M5.

## 10. Conclusion

The M5 (T8142) ANE has the **same security posture** as the Neo (A18 Pro):

1. **IOServiceOpen type=1 is OPEN from unprivileged** — any process can create an H1xANELoadBalancerClient without entitlements. This is the same DirectPathClient pattern as Neo.
2. **Exclave proxy model** adds hardware-enforced isolation, but the kernel-side UserClient is still accessible
3. **DART bypass SIDs 10 and 13** remain — identical to Neo
4. **ANEMinorVersion 32 (vs 17)** suggests a silicon revision, but no observable security model changes

Attack surface remains significant:
- **IOServiceOpen type=1 from any app** — direct kernel ANE interface without entitlements
- `aned` runs as **root** and accepts XPC from any application
- DART bypass SIDs 10 and 13 still exist
- 16 frameworks (including 14 private) provide broad code surface
- 319 system model files are potential fuzzing seeds
- New `ParavirtualizedANE` and `RemoteCoreML` frameworks expand attack surface into VM and network domains
- All Neo ANE exploit primitives port directly to M5
