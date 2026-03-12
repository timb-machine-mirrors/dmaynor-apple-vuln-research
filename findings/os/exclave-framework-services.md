# Exclave Framework: Service Inventory and Trust Boundary Map

**Date:** 2026-03-12
**Target:** MacBook Neo (Mac17,5), A18 Pro (t8140), macOS 26 Tahoe (25D2140)
**Status:** kern.exclaves_status=1 (active), kern.exclaves_boot_stage=100 (fully booted)

## Executive Summary

Exclaves (SPTM/TXM) are Apple's post-PPL hardware-isolated execution environment. On the A18 Pro, ExclaveOS runs as a separate OS image inside a hardware-enforced trust domain, with its own dyld shared cache, frameworks, and services. The kernel communicates with ExclaveOS via the `_exclaves_ctl_trap` syscall and mailbox hardware. Nine host daemons participate via conclave membership, and the kernel itself has direct exclave service clients.

**Key security findings:**
- 9 conclave-host daemons, each joining a named conclave
- Only 1 daemon (coreaudiod) uses `kernel-domain` without conclave-host (direct kernel-mediated access)
- WindowServer controls the hardware indicator via `indicator_min_on_time` -- a privacy-critical trust boundary
- mobileassetd has `exclave-fs-register` -- can register filesystems visible to ExclaveOS
- alwaysonexclavesd runs unsandboxed as root with auto-restart on crash
- ExclaveOS has its own 100MB dyld shared cache with 82+ frameworks including ML inference (Espresso, MIL, Vision)
- 7 named kernel-level exclave services identified
- 11 DART mapper channels for exclave coprocessor isolation

---

## 1. Architecture Overview

```
┌─────────────────────────────────────────────────────────────────────┐
│                         Hardware (A18 Pro / t8140)                  │
│  ┌─────────────┐  ┌──────────────┐  ┌───────────────────────────┐  │
│  │    SPTM     │  │     TXM      │  │     DART (11 mappers)     │  │
│  │ (Secure     │  │ (Trust       │  │  aop, aop2, sep, dcp,     │  │
│  │  Page Table │  │  Extension   │  │  dcpext0, isp-epipe0/1,   │  │
│  │  Monitor)   │  │  Manager)    │  │  isp-piodma0/1,           │  │
│  │             │  │              │  │  isp-secure1               │  │
│  └──────┬──────┘  └──────┬───────┘  └───────────────────────────┘  │
│         │                │                                          │
│  ┌──────┴────────────────┴──────────────────────────────────────┐  │
│  │                    ExclaveOS Runtime                          │  │
│  │  dyld_shared_cache_arm64e (100MB)                            │  │
│  │  82+ frameworks (audio, speech, ISP, ML, sensors, assets)    │  │
│  │  Trust cache + Integrity catalog                             │  │
│  │  Services: AlwaysOnExclavesProxy, IndicatorController,       │  │
│  │            FrameMint, LogServer, PanicInit, Stackshot         │  │
│  └──────────────────────┬───────────────────────────────────────┘  │
│                         │ mailboxes                                 │
│  ┌──────────────────────┴───────────────────────────────────────┐  │
│  │                    XNU Kernel                                 │  │
│  │  _exclaves_ctl_trap (syscall)                                │  │
│  │  IOExclaveProxy (IOKit matching)                              │  │
│  │  ExclaveKextClient, ExclaveSEPManagerProxy, ExclavesAudioKext│  │
│  └──────────────────────┬───────────────────────────────────────┘  │
│                         │ Mach / XPC                               │
│  ┌──────────────────────┴───────────────────────────────────────┐  │
│  │              Userspace Conclave Host Daemons                  │  │
│  │  alwaysonexclavesd  corespeechd    mobileassetd              │  │
│  │  aonsensed          WindowServer   cameracaptured            │  │
│  │  micactivityd       audiomxd       historicalaudiod          │  │
│  │                                                               │  │
│  │  Kernel-domain only (no conclave):                           │  │
│  │  coreaudiod                                                   │  │
│  └──────────────────────────────────────────────────────────────┘  │
└─────────────────────────────────────────────────────────────────────┘
```

---

## 2. Conclave Host Daemons (Complete Inventory)

Each daemon with `com.apple.private.exclaves.conclave-host` can join a named conclave, establishing a bidirectional communication channel with ExclaveOS services.

| Daemon | Binary Path | Conclave Name | Additional Exclave Entitlements | Runs As | Always-On |
|--------|-------------|---------------|--------------------------------|---------|-----------|
| **alwaysonexclavesd** | `/usr/libexec/alwaysonexclavesd` | `com.apple.conclave.AlwaysOnExclaves` | -- | root (unsandboxed) | Yes (KeepAlive, restart on crash) |
| **aonsensed** | `/usr/libexec/aonsensed` | `com.apple.aonsensed.conclave` | -- | _aonsensed | Yes (RunAtLoad, KeepAlive) |
| **corespeechd** | `CoreSpeech.framework/corespeechd` | `com.apple.corespeechd.conclave` | sysctl access (kern.exclaves_status, kern.task_conclave) | -- | -- |
| **WindowServer** | `SkyLight.framework/.../WindowServer` | `com.apple.backboardd.conclave` | `indicator_min_on_time`, sysctl access | -- | Yes (display server) |
| **mobileassetd** | `/usr/libexec/mobileassetd` | `com.apple.mobileassetd.conclave` | `vfs.exclave-fs-register` | -- | -- |
| **cameracaptured** | `/usr/libexec/cameracaptured` | `com.apple.cameracaptured.conclave` | sysctl access | -- | On-demand |
| **micactivityd** | `/usr/libexec/micactivityd` | `com.apple.micactivityd.conclave` | `audio.suppress-mic-indicator` | -- | -- |
| **audiomxd** | `/usr/libexec/audiomxd` | `com.apple.audiomxd.conclave` | `kernel-domain`, sysctl access | -- | -- |
| **historicalaudiod** | `/usr/libexec/historicalaudiod` | `com.apple.historicalaudiod.conclave` | `audio.suppress-mic-indicator`, sysctl access | -- | -- |

### Non-Conclave Exclave Participants

| Daemon | Binary Path | Entitlement | Role |
|--------|-------------|-------------|------|
| **coreaudiod** | `/usr/sbin/coreaudiod` | `kernel-domain` | Direct kernel-mediated exclave audio path (no conclave needed) |
| **init_exclavekit** | `/usr/libexec/init_exclavekit` | `exclaves.boot` | One-shot boot helper -- triggers ExclaveOS initialization |

---

## 3. ExclaveOS Kernel Services

Extracted from kernel strings. These are named services running inside ExclaveOS that the kernel or conclave hosts communicate with:

| Service Name | Domain | Purpose | Trust Boundary |
|---|---|---|---|
| `com.apple.service.AlwaysOnExclavesProxy` | Always-on | AON subsystem proxy -- coordinates always-on sensors/audio | Kernel <-> ExclaveOS |
| `com.apple.service.ExclaveIndicatorController` | Privacy | Hardware camera/mic indicator LED control | Kernel <-> ExclaveOS |
| `com.apple.service.ExclaveIndicatorController.SensorCopyRequest` | Privacy | Sensor data copy for indicator state | Kernel <-> ExclaveOS |
| `com.apple.service.FrameMint` | ISP/Camera | Camera frame generation inside exclave | Kernel <-> ExclaveOS |
| `com.apple.service.LogServer_xnuproxy` | Debug | ExclaveOS log forwarding to XNU | Kernel <-> ExclaveOS |
| `com.apple.service.PanicInit` | Debug | ExclaveOS panic handling initialization | Kernel <-> ExclaveOS |
| `com.apple.service.Stackshot` | Debug | Exclave stack sampling for diagnostics | Kernel <-> ExclaveOS |

---

## 4. Kernel Exclave Infrastructure

### 4.1 Loaded Kexts

| Kext | Bundle ID | Size | Purpose |
|------|-----------|------|---------|
| ExclavesAudioKext | `com.apple.driver.ExclavesAudioKext` | 0x3dbd | Audio proxy streams between kernel and ExclaveOS |
| ExclaveSEPManagerProxy | `com.apple.driver.ExclaveSEPManagerProxy` | 0xfb3 | SEP-Exclave coordination (key management, attestation) |
| ExclaveKextClient | `com.apple.ExclaveKextClient` | 0xd58 | Generic kext<->exclave client interface |

### 4.2 Syscall Interface: `_exclaves_ctl_trap`

The primary kernel entry point for exclave operations. Known related kernel exports:

- `_exclaves_ctl_trap` -- main syscall with ~19 opcodes
- `_exclaves_get_status` -- check boot/runtime status
- `_exclaves_sensor_start` / `_exclaves_sensor_stop` / `_exclaves_sensor_status` / `_exclaves_sensor_tick_rate` -- sensor subsystem control

### 4.3 Kernel Exclave Boot Stages

From `kern.exclaves_boot_stage`:
- `BOOTED_EXCLAVECORE` -- core runtime initialized
- `BOOTED_EXCLAVEKIT` -- full ExclaveKit frameworks loaded
- Current value: **100** (fully booted)

### 4.4 IOExclaveProxy

The kernel-side IOKit class that matches exclave service providers. Single global instance registered at boot with `IOExclaveProxy=1` property. Kernel methods:

- `IOService::exclaveStart()` -- start exclave service for a provider
- `IOService::exclaveEndpoint()` -- get communication endpoint
- `IOService::exclaveRegisterANEUpcallWorkBegin/Submit/End()` -- ANE (Neural Engine) upcall registration

---

## 5. Device Tree Nodes and Hardware Channels

### 5.1 Mailbox Channels (Hardware Communication)

| Node | Address | Type | Purpose |
|------|---------|------|---------|
| `aop-exclave-mailbox` | 0x5067C000 | AppleARMIODevice | Always-on processor <-> ExclaveOS |
| `aop2-exclave-mailbox` | 0x5167C000 | AppleARMIODevice | Secondary AOP <-> ExclaveOS |
| `dcp-exclave-mailbox` | 0x52E7C000 | AppleARMIODevice | Display controller <-> ExclaveOS |

### 5.2 DART Mapper Channels (Memory Isolation)

| Mapper | DART Slot | Purpose |
|--------|-----------|---------|
| `mapper-exclave-aop@1` | 1 | AOP exclave memory mapping |
| `mapper-exclave-aop2@11` | 11 | Secondary AOP exclave mapping |
| `mapper-sep-exclave@2` | 2 | SEP <-> Exclave shared memory |
| `mapper-dcp-exclave@18` | 18 | DCP display exclave mapping |
| `mapper-dcpext0-exclave@18` | 18 | External display exclave mapping |
| `mapper-isp-epipe0-exclave@4` | 4 | ISP camera pipeline 0 |
| `mapper-isp-epipe1-exclave@5` | 5 | ISP camera pipeline 1 |
| `mapper-isp-piodma0-exclave@8` | 8 | ISP programmed I/O DMA 0 |
| `mapper-isp-piodma1-exclave@9` | 9 | ISP programmed I/O DMA 1 |
| `mapper-isp-exclave-secure1@3` | 3 | ISP secure exclave mapping |

### 5.3 Other Device Tree Entries

| Node | Purpose |
|------|---------|
| `exclave-memory-map` | ExclaveOS physical memory carveout |
| `ExclaveOSIntegrityCatalog` | Runtime integrity verification catalog |
| `ExclaveOSTrustCache` | Signed code trust cache for ExclaveOS |
| `exclave-misc` | Miscellaneous exclave configuration |
| `siri-exclave-timebase@482A8000` | Siri voice trigger timebase sync |
| `hib-exclave-watchdog@482B0000` | Hibernate/watchdog for exclave health |
| `isp-exclave-proxy` | ISP proxy service node |
| `isp-exclave-s-proxy@61800000` | ISP secure proxy node |
| `dcp-exclave-ioreporting` | Display exclave telemetry |
| `exclaves-test` | Test/debug exclave node |

---

## 6. ExclaveOS Cryptex Contents

Location: `/System/Volumes/Preboot/Cryptexes/ExclaveOS/System/ExclaveKit/`

### 6.1 ExclaveOS Shared Cache
- **File:** `System/Library/dyld/dyld_shared_cache_arm64e` (100MB)
- **Symbols:** 37MB symbols file
- This is a complete arm64e userspace running inside the exclave

### 6.2 ExclaveOS Frameworks (36 public + 46 private = 82 total)

**Public Frameworks (inside ExclaveOS):**

| Framework | Category |
|-----------|----------|
| Accelerate (vImage, vecLib, BLAS, BNNS, LAPACK, vDSP) | Compute |
| AOPVoiceTriggerSecure | Voice/Siri |
| AVFAudio | Audio |
| CoreAudioTypes | Audio |
| CoreFoundation, Foundation | Base |
| Common_ISP_EK_TBModule, RGB_ISP_EK_TBModule | ISP/Camera |
| DeviceTreeKit | Hardware |
| ExclaveFDRDecodeRawDataStoreKitComponent | FDR data |
| ExclaveIndicatorControllerVariables | Privacy indicator |
| ExclavesAudioDrivers | Audio drivers |
| ExclavesMessageQueueConsumer/Producer/Types | IPC primitives |
| EXDataLoader, EXMobileAssetLoader, EXSimpleFileIO | Asset/File I/O |
| IsolatedAudioMeterClientExclaveComponent | Audio metering |
| IsolatedCoreAudioClientComponent | Audio isolation |
| MobileAssetExclaveComponent | OTA asset updates |
| MobileGestalt | Device identity |
| OSLogExclaves | Logging |
| SILManagerComponent | SIL management |
| SharedMemory | Shared memory primitives |
| SoundAnalysis | Audio ML |
| StackshotDelegateComponent | Diagnostics |
| T8140_RGB_ISP_EK_Component | A18 Pro ISP pipeline |
| TransitKit | Transit/NFC |
| Vision | Computer vision ML |
| VoiceTriggerCommon, VoiceTriggerSecure | Hey Siri |
| XnuNotifications | Kernel notifications |
| CodeCoverageDelegate | Test coverage |

**Private Frameworks (inside ExclaveOS):**

| Framework | Category |
|-----------|----------|
| ANEExclaveServices | Neural Engine |
| AdaptiveSiriVolumeServices | Siri audio |
| AppleCVA | Computer vision |
| AudioCaptureServer, AudioCaptureServerComponent | Audio capture |
| AudioDSP, AudioDSPAnalysis, AudioDSPGraph | Audio processing |
| AudioDSPControllerComponent, AudioDSPProcessorComponent | Audio DSP |
| AudioToolboxCore | Audio toolbox |
| CoreAudioResources | Audio resources |
| CoreFidClientKit, CoreMDClientKit | Core services |
| CoreMedia, CoreVideo | Media |
| CoreSpeechExclave, CoreSpeechExclaveComponent, CoreSpeechUtils | Speech |
| DebugExfiltration | Debug data export |
| Espresso | ML inference engine |
| ExclaveCredentialManager | Credential management |
| ExclaveFDRDecode | Factory data decode |
| EXDisplayPipeSwapClient, EXSurface | Display |
| MIL | ML intermediate language |
| MLCompilerRuntime, MLCompilerServices | ML compilation |
| SecureVoiceTriggerAssets_exclavekit | Siri assets |
| ShareLibCommon_EK | Shared library |
| SILManagerAssets | SIL assets |
| SISP_EK_AlgoModels | ISP algorithms |
| SpeakerRecognitionKit | Speaker ID |
| T8140_ExclaveISPSharedLib_exclavekit | A18 ISP library |
| T8140_CoreAAClientKit | A18 audio analytics |
| Tightbeam | IPC framework |
| VoiceTriggerEventProviderExclave, VoiceTriggerExclave | Voice trigger |
| caulk, CollectionsInternal | Utilities |

### 6.3 ExclaveOS Userspace

- `/usr/bin/tightbeam_stub` -- Tightbeam IPC stub process
- `/usr/lib/dyld` -- ExclaveOS dynamic linker
- `/usr/lib/system/` -- libdispatch, libsystem_blocks, libsystem_malloc (debug/profile variants)

---

## 7. Host-Side Frameworks (macOS)

These frameworks in macOS facilitate communication with ExclaveOS:

| Framework | Purpose |
|-----------|---------|
| `AlwaysOnExclavesServices.framework` | AON exclave coordination from userspace |
| `CoreSpeechExclave.framework` | Speech recognition exclave bridge |
| `ISPExclaveKitServices.framework` | ISP/camera exclave service bridge |
| `MobileAssetExclaveServices.framework` | Asset delivery to ExclaveOS |
| `SensingPredictExclaveDaemon.framework` | Sensing/prediction exclave bridge |
| `ExclaveFDRDecode.framework` | Factory data record decode |
| `ExclaveSISPTestServices.framework` | ISP test services |
| `libmalloc_exclaves_introspector.framework` | Exclave memory debugging |

---

## 8. Trust Boundary Analysis

### Trust Boundary 1: Userspace -> Kernel (Entitlement-Gated)

**Crossing mechanism:** `_exclaves_ctl_trap` syscall
**Gate:** Entitlement checks in AMFI

| Entitlement | Holders | Risk |
|---|---|---|
| `com.apple.private.exclaves.boot` | init_exclavekit only | LOW -- one-shot boot, minimal attack surface |
| `com.apple.private.exclaves.conclave-host` | 9 daemons | MEDIUM -- any compromise of these daemons grants conclave access |
| `com.apple.private.exclaves.kernel-domain` | coreaudiod, audiomxd | HIGH -- direct kernel-domain exclave access bypasses conclave isolation |
| `com.apple.private.exclaves.indicator_min_on_time` | WindowServer only | HIGH -- controls minimum indicator on-time; compromise could suppress privacy indicator |
| `com.apple.private.vfs.exclave-fs-register` | mobileassetd only | HIGH -- can register filesystems visible to ExclaveOS; asset poisoning vector |

### Trust Boundary 2: Kernel -> ExclaveOS (Hardware-Enforced)

**Crossing mechanism:** Mailbox hardware (aop, aop2, dcp) + DART memory mapping
**Gate:** SPTM page table enforcement, TXM code signing

This is the strongest boundary. The kernel cannot modify ExclaveOS memory or code. Communication is strictly via:
1. Mailbox message passing (fixed-size messages)
2. DART-mapped shared memory regions (11 mapper channels)
3. `exclaves_ctl_trap` opcode dispatch

**Attack considerations:**
- Kernel compromise does NOT automatically compromise ExclaveOS
- DART mappers define the exact memory regions the kernel can share with ExclaveOS
- TXM validates all code running in ExclaveOS against the trust cache

### Trust Boundary 3: ExclaveOS -> Coprocessors (DART-Isolated)

**Crossing mechanism:** DART mapper channels
**Coprocessors with exclave access:**

| Coprocessor | DART Mappers | Shared Data |
|---|---|---|
| AOP (Always-On Processor) | mapper-exclave-aop@1, mapper-exclave-aop2@11 | Sensor data, audio buffers |
| SEP (Secure Enclave) | mapper-sep-exclave@2 | Keys, attestation, credentials |
| DCP (Display Controller) | mapper-dcp-exclave@18, mapper-dcpext0-exclave@18 | Display frames, indicator state |
| ISP (Image Signal Processor) | mapper-isp-epipe0/1@4/5, mapper-isp-piodma0/1@8/9, mapper-isp-secure1@3 | Camera frames, ISP pipeline data |

### Trust Boundary 4: Conclave Isolation (Daemon-to-Daemon)

Each daemon joins a named conclave. The conclave name in the launchd plist determines which ExclaveOS services the daemon can reach. This is enforced by the kernel during conclave setup.

**Notable:** WindowServer uses conclave name `com.apple.backboardd.conclave` (iOS naming), suggesting shared codebase with iOS backboardd.

---

## 9. Security Assessment

### 9.1 High-Priority Attack Surfaces

**A. Privacy Indicator Bypass (WindowServer -> ExclaveIndicatorController)**
- WindowServer has `indicator_min_on_time` entitlement
- If WindowServer is compromised, attacker may be able to manipulate indicator timing
- ExclaveOS enforces a minimum on-time, but the minimum value comes from the entitled daemon
- **Mitigation:** ExclaveOS should enforce absolute minimums regardless of host requests

**B. Asset Poisoning via mobileassetd (exclave-fs-register)**
- mobileassetd can register filesystems visible to ExclaveOS
- If mobileassetd is compromised, attacker could serve malicious ML models or voice trigger assets
- ExclaveOS loads: Espresso models, Voice trigger models, ISP algo models, SIL manager assets
- **Mitigation:** TXM trust cache should validate all loaded code, but data files (models) may not be signed

**C. alwaysonexclavesd as Persistent Entry Point**
- Runs as root, unsandboxed, auto-restarts on crash
- Has conclave-host access to `com.apple.conclave.AlwaysOnExclaves`
- XPC service: `com.apple.alwaysonexclaves`
- `exclaves_aoe_message_loop` and `exclaves_aoe_work_loop` run continuously
- **Risk:** Compromise gives persistent always-on exclave access

**D. kernel-domain Entitlement (coreaudiod, audiomxd)**
- `kernel-domain` appears to grant direct kernel-level exclave access without conclave mediation
- coreaudiod is a complex daemon with significant attack surface (audio codecs, plugins)
- **Risk:** coreaudiod compromise could grant kernel-domain exclave access

**E. ANE (Neural Engine) Upcall Registration**
- Kernel exports: `exclaveRegisterANEUpcallWorkBegin/Submit/End`
- ANEExclaveServices.framework runs inside ExclaveOS
- Neural Engine work can be submitted from ExclaveOS, creating a reverse trust flow
- **Risk:** Malicious exclave code could potentially influence ANE scheduling

### 9.2 ExclaveOS Internal Attack Surface

ExclaveOS runs a substantial software stack:
- **ML inference:** Espresso, MIL, MLCompiler, Vision, SoundAnalysis -- model parsing bugs
- **Audio processing:** Full AudioDSP graph, audio capture, CoreAudio -- codec/DSP bugs
- **ISP pipeline:** Camera frame processing, RGB pipeline -- image parsing bugs
- **IPC:** Tightbeam framework, ExclavesMessageQueue -- message parsing bugs
- **Credentials:** ExclaveCredentialManager -- key/credential handling

Any bug in these ExclaveOS-internal components runs at the highest trust level.

### 9.3 Information Leakage Channels

- `com.apple.service.LogServer_xnuproxy` -- ExclaveOS logs forwarded to kernel/syslog
- `DebugExfiltration.framework` -- explicit debug data export mechanism
- `dcp-exclave-ioreporting` -- display telemetry from exclave
- `StackshotDelegateComponent` -- stack sampling from exclave context

---

## 10. Key Observations for Further Research

1. **ExclaveOS is a full OS** -- 100MB shared cache with Foundation, CoreFoundation, dispatch, and complete ML/audio/vision stacks. This is not a thin trust zone; it is a substantial codebase running at the highest privilege.

2. **Tightbeam is the IPC protocol** -- both host-side and exclave-side use Tightbeam for structured message passing. Fuzzing Tightbeam message handlers is a priority.

3. **11 DART mapper channels** create 11 distinct shared memory regions. Each is a potential confused-deputy or TOCTOU target.

4. **The ExclaveOS trust cache and integrity catalog** are loaded from device tree nodes. The boot chain integrity depends on these being verified before ExclaveOS starts.

5. **ISP has the largest exclave footprint** -- 5 DART mappers, dedicated proxy nodes, T8140-specific pipeline code, and the FrameMint service. Camera frame processing is the most complex exclave workload.

6. **Voice trigger (Hey Siri) runs entirely in exclave** -- VoiceTriggerSecure, CoreSpeechExclave, SpeakerRecognitionKit, AdaptiveSiriVolumeServices all run inside ExclaveOS. This is the always-on audio processing path.

7. **No running exclave daemon in userspace** -- `ps aux | grep exclave` shows no persistent exclave process. The daemons join conclaves on-demand via the kernel syscall interface. alwaysonexclavesd starts on first demand then stays alive.

---

## Appendix A: Entitlement Reference

```
com.apple.private.exclaves.boot              -- Trigger ExclaveOS boot sequence
com.apple.private.exclaves.conclave-host     -- Join a named conclave
com.apple.private.exclaves.conclave-spawn    -- (Not observed in any binary)
com.apple.private.exclaves.kernel-domain     -- Direct kernel-domain exclave access
com.apple.private.exclaves.indicator_min_on_time -- Set indicator minimum on-time
com.apple.private.vfs.exclave-fs-register    -- Register filesystem for ExclaveOS
com.apple.private.vfs.exclave-fs-list        -- (Kernel string, no holder found)
```

## Appendix B: Sysctl Values

```
kern.exclaves_status: 1                  -- Exclaves active
kern.exclaves_boot_stage: 100            -- Fully booted
kern.exclaves_relaxed_requirements: 0    -- Strict mode (production)
kern.task_conclave: (empty)              -- Current process has no conclave
```

## Appendix C: Named Conclaves

```
com.apple.conclave.AlwaysOnExclaves      -- alwaysonexclavesd
com.apple.aonsensed.conclave             -- aonsensed
com.apple.corespeechd.conclave           -- corespeechd
com.apple.backboardd.conclave            -- WindowServer (iOS name!)
com.apple.mobileassetd.conclave          -- mobileassetd
com.apple.cameracaptured.conclave        -- cameracaptured
com.apple.micactivityd.conclave          -- micactivityd
com.apple.audiomxd.conclave              -- audiomxd
com.apple.historicalaudiod.conclave      -- historicalaudiod
```
