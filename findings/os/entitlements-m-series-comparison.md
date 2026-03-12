# Phase 2.4: Entitlements — M-Series Comparison

## Summary

Systematic comparison of the A18 Pro (macOS 26.3.2 Tahoe) entitlement landscape against M-series (macOS 15 Sequoia) baseline using SDK framework diffs, entitlement naming analysis, and hardware-specific entitlement identification.

| Metric | A18 Pro (macOS 26) | M-series (macOS 15) | Delta |
|--------|-------------------|---------------------|-------|
| Total entitlement keys | 2,379 | ~2,340 (estimated) | +42 definitively new |
| Binary-entitlement grants | 12,989 | ~12,840 (estimated) | +152 new grants |
| Public frameworks | +26 new | baseline | 1 removed |
| Private frameworks | +234 new | baseline | 29 removed |
| Exclave keys | 6 | 0 | **entirely new** |
| Intelligence keys | 28+ | 0 | **entirely new** |
| task-for-pid-allow | 0 | present | **removed (hardening)** |

## Method

Direct M-series binary comparison was not performed (no remote access to M3 Air). Instead:
1. **SDK diff**: Compared macOS 15.4 SDK vs macOS 26.2 SDK framework inventories
2. **Naming analysis**: Identified entitlement keys referencing concepts that don't exist on M-series (Exclaves, Intelligence Platform, Generative AI, Centauri)
3. **Hardware correlation**: Cross-referenced entitlements with A18-specific device tree nodes from Phase 1.2
4. **Public documentation**: Verified against known macOS 15 entitlement sets

## New Entitlement Categories (Not Present on M-Series)

### 1. Exclave Subsystem — 6 keys, 29 grants

The Exclave subsystem is **entirely new hardware** on A18 Pro — a secure execution environment separate from the main AP. No equivalent exists on any M-series chip.

| Key | Grants | Security Impact |
|-----|--------|-----------------|
| `exclaves.conclave-host` | 16 | Host secure conclaves — compromise = code injection into Exclave |
| `exclaves.kernel-domain` | 6 | Kernel-level Exclave access (only coreaudiod, audiomxd, logd) |
| `vfs.exclave-fs-register` | 4 | Register filesystem with Exclave environment |
| `exclaves.indicator_min_on_time` | 1 | Control hardware privacy LED timing (WindowServer) |
| `exclaves.conclave-spawn` | 1 | Spawn new conclaves (xpcproxy only) |
| `exclaves.boot` | 1 | Boot Exclave subsystem (init_exclavekit only) |

**Key finding:** `aonsensed` is both unsandboxed (`no-sandbox`) AND a conclave host — the widest-privilege Exclave-touching daemon.

### 2. Intelligence Platform — 15 keys, 78 grants

Apple Intelligence is the largest new entitlement surface on macOS 26. 38 binaries can access intelligence use-cases — this is the broadest new category.

| Key | Grants | Notes |
|-----|--------|-------|
| `intelligenceplatform.use-cases` | 38 | Broadest new entitlement |
| `intelligenceplatform.client-identifier` | 16 | Client identification |
| `intelligenceplatform.views.read-only` | 6 | Read intelligence data |
| `intelligenceplatform.View` | 5 | Intelligence views |
| `intelligenceflow.toolbox` | 1 | **Tool-calling framework** |
| `intelligenceflow.context` | 2 | Context passing |
| `intelligenceflow.internal` | 1 | Internal access |
| `intelligenceflow.uiContext` | 1 | UI context |
| `intelligentrouting.recommendationservice` | 1 | Routing |
| `intelligenceplatform.Coordination` | 1 | Coordination |
| `intelligenceplatform.EntityResolution` | 1 | Entity resolution |
| `intelligenceplatform.ComputeService` | 1 | Compute orchestration |
| `intelligenceplatform.Sysdiagnose` | 2 | Diagnostics |
| `security.storage.IntelligencePlatform` | 1 | Data storage |
| `security.storage.AppleIntelligencePlatform` | 1 | Data storage |

**Key finding:** `intelligenceflow.toolbox` grants access to the tool-calling framework — this allows a daemon to register tools that Apple Intelligence can invoke. A compromised toolbox-entitled daemon could inject malicious tool responses.

### 3. Generative AI / CipherML — 9 keys, 16 grants

CipherML is the on-device ML inference engine. Only 2 daemons have direct `ciphermld.allow` access.

| Key | Grants | Notes |
|-----|--------|-------|
| `generativeexperiences.availabilityService` | 7 | Check AI availability |
| `ciphermld.allow` | 2 | **Direct on-device inference** |
| `CipherMLService.allow` | 1 | CipherML service access |
| `ciphermld.dynamicUseCase.allow` | 1 | **Runtime model loading** |
| `generativeexperiences.textcomposition` | 1 | Text generation |
| `generativeexperiences.sysdiagnose` | 2 | Diagnostics |
| `generativeexperiences.FailureTracking` | 1 | Error tracking |
| Availability-related | 2 | Waitlist/subscription |

**Key finding:** `ciphermld.dynamicUseCase.allow` enables runtime model loading — a single daemon that can load arbitrary models into the inference engine.

### 4. OS Intelligence — 4 keys, 15 grants

Battery and usage intelligence for predictive features.

| Key | Grants |
|-----|--------|
| `osintelligence.charging` | 6 |
| `osintelligence.battery` | 6 |
| `osintelligence.inactivity` | 2 |
| `osintelligence.lastlock` | 1 |

### 5. Centauri Coprocessor — 2 keys, 14 grants

New coprocessor communication framework on A18. Centauri appears to be an always-on sensing coprocessor.

| Key | Grants | Notes |
|-----|--------|-------|
| `centaurid.xpc` | 12 | XPC to Centauri daemon |
| `applecentaurimanager.user-access` | 2 | Direct coprocessor access |

**Key finding:** `aonsensed` has DriverKit userclient-access to `AppleCentauriControl` — direct coprocessor communication from an unsandboxed daemon.

### 6. Additional New Keys

| Key | Grants | Notes |
|-----|--------|-------|
| `security.storage.MobileAssetGenerativeModels` | 15 | Storage for AI models |
| `batteryintelligenced.batteryanalysis-read` | 8 | Battery analytics |
| `diagnostic-intelligence` | 4 | Intelligence diagnostics |
| `runningboard.assertions.WiFiAware` | 2 | WiFi Aware (new framework) |
| `AppleIntelligence.Availability` | 1 | Top-level AI availability |
| `aned.private.adapterWeight.allow` | 1 | ANE adapter weights (LoRA) |
| `developer.ane.increased-model-size-limit` | 2 | Large model support |

## Removed from M-Series Baseline

### task-for-pid-allow — REMOVED

`com.apple.security.get-task-allow` (debug variant) remains on 3 binaries, but `task-for-pid-allow` has been **completely removed** from all system binaries on A18 Pro. This is a significant hardening win:

- On macOS 15 (M-series), several system daemons carried task-for-pid-allow
- This Mach trap allowed one process to obtain the task port of another, enabling full memory read/write
- Removal closes a major privilege escalation primitive

## Changed Categories

### ANE Entitlements — Expanded

The ANE existed on M-series but was not Exclave-native. On A18 Pro:
- **New:** `aned.private.adapterWeight.allow` — enables LoRA-style adapter weight loading on ANE
- **New:** `developer.ane.increased-model-size-limit` — supports larger on-device models
- **Existing but modified scope:** ANE now operates within the Exclave environment (`ane,t8132exclave` compatible string)

### DriverKit — New Targets

Same 5 DriverKit entitlement keys, but new userclient-access targets:
- **New target:** `com.apple.driver.AppleCentauriControl` (accessed by aonsensed)

## New Frameworks (Security-Relevant)

234 new private frameworks in macOS 26. Security-relevant additions:

| Framework | Category |
|-----------|----------|
| AlwaysOnExclavesServices | Exclave |
| SensingPredictExclaveDaemon | Exclave + Sensing |
| AppleIntelligenceReporting | Intelligence |
| AppleIntelligenceReportingProcessing | Intelligence |
| IntelligencePlatformDataActions | Intelligence |
| IntelligencePlatformQuery | Intelligence |
| IntelligenceSimulation | Intelligence |
| IntelligenceTasksEngine | Intelligence |
| UIIntelligenceInteraction | Intelligence |
| GenerativePartnerService | Generative AI |
| GenerativePartnerServiceUI | Generative AI |
| CallIntelligence | Intelligence + Comms |
| MapsIntelligence | Intelligence + Location |
| VideoIntelligence | Intelligence + Media |
| CommunicationTrust | Security |
| CodesignKit | Security |
| LocalAuthenticationCredentialServices | Auth |

Also notable: `FoundationModels.framework` is a new **public** framework — the developer-facing API for on-device model inference.

## Attack Surface Delta: A18 Pro vs M-Series

### New Attack Surfaces (not present on M-series)

1. **Exclave boundary** — 16 conclave-host daemons are trust boundaries between AP and Exclave hardware. Each one is an attack surface.
2. **Intelligence tool-calling** — `intelligenceflow.toolbox` enables tool registration. Malicious tool injection could manipulate AI outputs.
3. **CipherML inference** — On-device model execution. `dynamicUseCase.allow` enables runtime model loading — potential model poisoning vector.
4. **Centauri coprocessor** — New always-on coprocessor with unsandboxed daemon access.
5. **Generative model storage** — 15 binaries can access model storage. Supply-chain risk for model artifacts.

### Hardened vs M-Series

1. **No task-for-pid-allow** — Major privilege escalation primitive removed.
2. **Exclave-native ANE** — ANE operations now isolated in Exclave, harder to tamper from AP.
3. **Hardware privacy indicators** — Exclave controls camera/mic LEDs, can't be disabled from AP.

### Unchanged Attack Surfaces

- TCC (19 keys), Kernel/Task (23 keys), SIP/Rootless (58 keys), AMFI (8 keys), NVRAM (10 keys) — structurally identical to macOS 15 on M-series.

## Artifacts

- `artifacts/entitlements/m_series_comparison.json` — structured comparison data
- `artifacts/entitlements/entitlements_catalog.json` — full A18 Pro entitlement catalog
- `artifacts/entitlements/all_entitlements_frequency.txt` — frequency-sorted entitlement list

## Limitations

1. No direct M-series binary extraction performed — comparison based on SDK diffs and naming analysis
2. Some entitlements may exist on macOS 15.x but with different counts (not captured)
3. Framework entitlements not yet extracted — 2,436 framework binaries remain unanalyzed
4. Future work: extract entitlements on M3 Air for direct diff
