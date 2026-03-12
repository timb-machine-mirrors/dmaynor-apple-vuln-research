# Phase 2.7: System Daemons — New to macOS 26 / A18 Pro

**Date:** 2026-03-12
**Target:** MacBook Neo (A18 Pro, t8140), macOS 26 Tahoe (25D2140)
**Status:** Complete

## Summary

47 daemons carry entitlements or naming indicators that are new to macOS 26 / A18 Pro, organized into 5 categories: Exclave (11), Intelligence/AI (25), Centauri (7), Hardware-specific (2), and New OS Features (2). Many are existing daemons with new capabilities added — only ~8 appear to be entirely new daemon binaries.

## Method

No direct M-series binary comparison was performed (M3 Air is available but not yet set up). Instead:
1. Cross-referenced daemon entitlements against the 42 new entitlement keys identified in Phase 2.4
2. Matched daemon names against new macOS 26 concepts (Exclave, Intelligence, Centauri, Generative)
3. Identified A18-specific hardware references (h16, t8140, liquiddetection)

## Likely Entirely New Daemons

These daemons appear to be new binaries not present in macOS 15 Sequoia:

| Daemon | User | Mach Svcs | Entitlements | Category |
|--------|------|-----------|-------------|----------|
| `alwaysonexclavesd` | root | 1 | 1 | Exclave manager |
| `centaurid` | root | 1 | 10 | Centauri framework |
| `modelcatalogd` | root | 2 | 20 | AI model catalog |
| `modelmanagerd` | _modelmanagerd | 2 | 31 | AI model management |
| `appleh16camerad` | _cmiodalassistants | 1 | 16 | A18 camera HAL |
| `liquiddetectiond` | root | 1 | 4 | Liquid/moisture detection |
| `ecosystemd` | root | 4 | 4 | Cross-device ecosystem |
| `ecosystemanalyticsd` | root | 1 | 0 | Ecosystem analytics |

### New Daemon Details

**`alwaysonexclavesd`** — Exclave subsystem manager. Root, KeepAlive conditional, unsandboxed (Phase 2.6). Only has 1 entitlement (`exclaves.conclave-host`) but manages the always-on Exclave environment. Minimal entitlements suggest it relies on kernel-level privileges rather than userspace entitlements.

**`centaurid`** — Centauri framework daemon. Root, Interactive ProcessType, KeepAlive conditional. Centauri appears to be a new Apple framework for cross-device/cloud coordination. 6 daemons have `centaurid.xpc` entitlement to communicate with it.

**`modelcatalogd`** — AI model catalog. Root, manages generative model storage (`MobileAssetGenerativeModels` + `AppleIntelligencePlatform`). Has `generativeexperiences.FailureTracking`.

**`modelmanagerd`** — AI model lifecycle. Runs as `_modelmanagerd` (de-privileged). 5 Mach services, full model catalog access, ANE access (`aned.private.allow`), increased model size limits, inference provider management.

**`appleh16camerad`** — H16-generation camera daemon, specific to A18 Pro. Separate from the older `appleh13camerad`. Both run simultaneously, suggesting ISP backward compatibility layers.

**`liquiddetectiond`** — New daemon for liquid/moisture detection via USB-C port sensors. Root, Background ProcessType, KeepAlive false (event-driven). Only 4 entitlements — minimal surface.

**`ecosystemd`** / **`ecosystemanalyticsd`** — New ecosystem coordination daemons. Root, Background ProcessType. `ecosystemd` has 4 Mach services. Likely manages cross-device features (Handoff, Universal Control, Continuity).

## Existing Daemons with New macOS 26 Capabilities

### Exclave-Enhanced (9 existing daemons)

| Daemon | New Capability | Notes |
|--------|---------------|-------|
| `WindowServer` | conclave-host + indicator control | Controls Exclave privacy LED timing |
| `aonsensed` | conclave-host | No-sandbox + Exclave = unusual combo |
| `coreaudiod` | kernel-domain | Kernel-level Exclave audio access |
| `audiomxd` | conclave-host + kernel-domain | Both Exclave access types |
| `cameracaptured` | conclave-host | Camera + Exclave for privacy indicators |
| `corespeechd` | conclave-host + Intelligence | Speech + Exclave + AI trifecta |
| `historicalaudiod` | conclave-host | Historical audio in Exclave |
| `micactivityd` | conclave-host | Mic activity privacy tracking |
| `logd` | kernel-domain | System logging into Exclave |
| `mobileassetd` | conclave-host + exclave-fs | Can register Exclave filesystems |

### Intelligence-Enhanced (25 daemons)

Key additions to existing daemons:

| Daemon | New Intelligence Entitlements | Security Concern |
|--------|-------------------------------|------------------|
| `corespeechd` (155 ents) | speechmodel-training, intelligenceflow, intelligenceplatform | Most privileged AI daemon |
| `bluetoothd` (142 ents) | centaurid.xpc | BT stack + Centauri coordination |
| `dasd` (94 ents) | intelligenceplatform, osintelligence.charging | Scheduler + AI = inference timing |
| `CoreAuthentication.daemon` | intelligenceplatform use-cases + client-id | Auth daemon with AI access |
| `DumpPanic` + `.Accessory` | diagnostic-intelligence, intelligenceplatform | Crash reporters with AI |
| `biomed` | IntelligencePlatform storage | Health/biome data + AI storage |
| `ospredictiond` | intelligenceplatform, osintelligence.battery | OS-level predictions |
| `assetsubscriptiond` | generativeexperiences availability, model storage | AI model asset management |
| `security.agent.login` | intelligenceplatform use-cases + client-id | Login agent with AI |

### Centauri-Enhanced (6 existing daemons)

| Daemon | Notes |
|--------|-------|
| `PerfPowerServices` (112 ents) | Power + Centauri |
| `PerfPowerServicesExtended` (125 ents) | Extended metrics + Centauri |
| `bluetoothd` (142 ents) | BT + Centauri |
| `perfpowermetricd` (125 ents) | Metrics + Centauri |
| `powerlogHelperd` (125 ents) | Power logging + Centauri |
| `sysdiagnose_helper` | Diag + Centauri + model inference |

## Security Observations

1. **Intelligence entitlements are shockingly widespread.** 25 existing daemons now carry Intelligence Platform entitlements. This includes crash reporters (`DumpPanic`), authentication (`CoreAuthentication`), login UI (`security.agent.login`), and the activity scheduler (`dasd`). The AI attack surface is not isolated — it's woven through the daemon landscape.

2. **`corespeechd` is the new mega-daemon.** 155 entitlements spanning Exclave hosting, Intelligence platform, speech model training, ANE access, and more. It runs as `_corespeechd` (not root) but its entitlement breadth is the widest of any daemon.

3. **`mobileassetd` is an Exclave supply chain risk.** It can register filesystems in the Exclave domain AND manage generative model assets. Compromising mobileassetd could allow injecting malicious models or filesystem content into the Exclave environment.

4. **Centauri framework touches power and Bluetooth.** All 6 Centauri-communicating daemons are power/performance related plus `bluetoothd`. Centauri appears to coordinate power-aware cross-device operations, with Bluetooth as the transport.

5. **`liquiddetectiond` is new attack surface on A18.** Liquid detection implies USB-C port sensors that weren't present on M-series Macs. The daemon is minimal (4 entitlements, event-driven) but introduces hardware-triggered code paths.

6. **Camera stack split: h13 + h16.** Both `appleh13camerad` and `appleh16camerad` run simultaneously. The h16 version is A18-specific. Two camera daemons means two code paths, potentially different bugs.

7. **`alwaysonexclavesd` has only 1 entitlement** despite being the Exclave manager. This suggests its power comes from kernel-level mechanisms rather than userspace entitlements — harder to audit via entitlement analysis alone.

## Artifacts

- `artifacts/system-daemons/new_macos26_daemons.json` — Full 47-daemon analysis with new indicators

## Verification Needed

- Direct M-series comparison (Phase 4) will confirm which daemons are truly new vs. renamed
- `ecosystemd` may exist on macOS 15 under a different name — needs verification
- Some "new" daemons may be macOS 26 additions independent of A18 silicon
