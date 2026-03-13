# Exclave Framework Analysis - MacBook Air M5 (T8142)

**Date:** 2026-03-12
**Device:** MacBook Air M5 (T8142)
**Comparator:** Neo (reference baseline)

---

## 1. Exclave Boot Status

```
kern.exclaves_boot_stage: 100        (fully booted)
kern.exclaves_status: 1              (active)
kern.exclaves_relaxed_requirements: 0 (strict mode - production enforcement)
```

**Assessment:** Exclave subsystem is fully operational with production-grade enforcement. No relaxed requirements, meaning all trust cache and integrity checks are active.

---

## 2. Exclave Kernel Extensions (3 loaded)

| Index | Refs | Bundle ID | Version |
|-------|------|-----------|---------|
| 104 | 0 | com.apple.ExclaveKextClient | 1.0.0 |
| 121 | 5 | com.apple.driver.ExclavesAudioKext | 300.59 |
| 149 | 0 | com.apple.driver.ExclaveSEPManagerProxy | 1 |

**M5 vs Neo comparison:** M5 has exactly 3 kexts, matching the Neo baseline count (3). The note about Neo having 8 kexts appears to be incorrect per the reference data stating 3.

### Kext Analysis:
- **ExclaveKextClient** (0 refs): Generic exclave kernel client interface. No active consumers -- likely a library kext used on-demand.
- **ExclavesAudioKext** (5 refs): Most actively referenced. Proxies audio hardware to ExclaveOS for secure mic/speaker indicator enforcement.
- **ExclaveSEPManagerProxy** (0 refs): SEP-to-Exclave bridge. Critical for credential and biometric operations.

---

## 3. Exclave Device Tree Nodes

The IODeviceTree registry contains extensive Exclave-related class registrations within IOKitDiagnostics:

- `ExclavesAudioProxyInputStreamDriverInterface` (1 active instance)

ExclaveOS device tree nodes are embedded within the SoC firmware rather than exposed as discrete IODeviceTree entries on macOS, consistent with the T8142 architecture where Exclave hardware is AOP/SEP-adjacent.

---

## 4. Exclave IOService Nodes

Unique Exclave IOKit classes registered in IORegistry:

| Class | Purpose |
|-------|---------|
| ExclavesAudioProxyDebugInterface | Debug interface for exclave audio proxy |
| ExclavesAudioProxyDebugTightbeam | Tightbeam debug channel for audio |
| ExclavesAudioProxyEndpoint | Audio proxy endpoint abstraction |
| ExclavesAudioProxyInputStreamDriverInterface | Input stream driver (1 active instance) |
| ExclavesAudioProxyInputStreamDriverTightbeam | Tightbeam transport for input streams |
| ExclaveSEPManagerProxy | SEP manager proxy service |

**Key observation:** Audio proxy dominates the IOService surface. 5 of 6 registered classes are audio-related, reflecting Apple's Secure Indicator Light (SIL) architecture for mic/camera privacy.

---

## 5. Conclave-Host Daemons (9 identified)

| Daemon | Conclave Name | Function |
|--------|---------------|----------|
| com.apple.alwaysonexclavesd | com.apple.conclave.AlwaysOnExclaves | Always-on exclave management |
| com.apple.audio.micactivityd | com.apple.micactivityd.conclave | Microphone activity indicator |
| com.apple.audiomxd | com.apple.audiomxd.conclave | Audio mixing (EIC/exclave calls) |
| com.apple.historicalaudiod | com.apple.historicalaudiod.conclave | Historical audio processing |
| com.apple.cameracaptured | com.apple.cameracaptured.conclave | Camera capture indicator |
| com.apple.WindowServer | com.apple.backboardd.conclave | Display/UI compositing |
| com.apple.corespeechd.system | com.apple.corespeechd.conclave | Voice trigger / Siri |
| com.apple.aonsensed | com.apple.aonsensed.conclave | Always-on sensing |
| com.apple.mobileassetd | (binary plist - conclave ref) | Asset management |

**Matches Neo count:** 9 conclave-host daemons confirmed.

**Notable:** audiomxd plist contains comment: "Even though we don't actually have a conclave on macOS, this is required so that MX can make EIC/exclave calls" -- revealing that some conclave declarations are for API compatibility rather than true isolation.

---

## 6. Tightbeam Framework

Tightbeam is Apple's IPC mechanism for Exclave communication:

```
/System/Library/KernelSupport/Tightbeam                          (kernel support)
/System/Library/PrivateFrameworks/Tightbeam.framework             (userspace framework)
/System/Library/PrivateFrameworks/Tightbeam.framework/Tightbeam   (binary)
```

Additionally present inside ExclaveOS:
```
/System/Volumes/Preboot/Cryptexes/ExclaveOS/System/ExclaveKit/System/Library/PrivateFrameworks/Tightbeam.framework
/System/Volumes/Preboot/Cryptexes/ExclaveOS/System/ExclaveKit/usr/bin/tightbeam_stub
```

**Assessment:** Tightbeam exists on both sides of the exclave boundary (host kernel + ExclaveOS), forming the core RPC channel. The `tightbeam_stub` binary inside ExclaveOS is the exclave-side endpoint.

---

## 7. Exclave-Related Entitlements in LaunchDaemons

Daemons referencing exclave/conclave functionality:

- **micactivityd**: `_Conclave`, checks `kern.exclaves_status`, `kern.task_conclave`
- **audiomxd**: `_Conclave` (macOS compatibility shim for EIC/exclave calls)
- **historicalaudiod**: `_Conclave`, checks `kern.exclaves_status`, `kern.task_conclave`
- **alwaysonexclavesd**: `_Conclave`, Mach service `com.apple.alwaysonexclaves`
- **cameracaptured**: `_Conclave`
- **WindowServer**: `_Conclave` (as backboardd.conclave)
- **corespeechd**: `_Conclave`
- **aonsensed**: `_Conclave`

**Sysctl gates:** `kern.exclaves_status` and `kern.task_conclave` are checked by audio daemons before engaging exclave functionality -- these are runtime feature gates.

---

## 8. ExclaveOS Image and Shared Cache

### Firmware Images (Preboot)

| File | Size | Description |
|------|------|-------------|
| Ap,ExclaveOS.dmg | 254 MB | Full ExclaveOS disk image |
| Ap,ExclaveOSIntegrityCatalog.img4 | -- | Integrity verification catalog |
| Ap,ExclaveOSTrustCache.img4 | -- | Trust cache for code signing |
| Ap,ExclaveOSVolume.img4 | -- | Volume descriptor |

### Exclavecore Firmware Bundles

| Target | Size |
|--------|------|
| exclavecore_bundle.t8142.RELEASE.im4p | 30 MB (this device) |
| exclavecore_bundle.t8140.RELEASE.im4p | 30 MB (M4) |
| exclavecore_bundle.t6050.RELEASE.im4p | 28 MB (T6050) |

### ExclaveOS Shared Cache (Cryptex)

```
Path: /System/Volumes/Preboot/Cryptexes/ExclaveOS/System/ExclaveKit/System/Library/dyld/dyld_shared_cache_arm64e
Size: 96 MB
```

**vs Neo:** 96 MB vs reported 100 MB. Close but slightly smaller, possibly due to framework delta.

### ExclaveOS Private Frameworks (45 total)

Key frameworks by category:

**Audio/Voice:**
- AudioCaptureServer, AudioCaptureServerComponent, AudioDSP, AudioDSPAnalysis
- AudioDSPControllerComponent, AudioDSPGraph, AudioDSPProcessorComponent
- AudioToolboxCore, CoreAudioResources, AdaptiveSiriVolumeServices
- CoreSpeechExclave, CoreSpeechExclaveComponent, CoreSpeechUtils
- VoiceTriggerEventProviderExclave, VoiceTriggerExclave
- SecureVoiceTriggerAssets_exclavekit, SpeakerRecognitionKit

**Vision/Camera:**
- AppleCVA (computer vision with FaceKit models, H17/H17G/H17C ANE models)
- CoreVideo, CoreMedia
- EXDisplayPipeSwapClient, EXSurface

**ISP (chip-specific):**
- T8142_ExclaveISPSharedLib_exclavekit (this device)
- T8140_ExclaveISPSharedLib_exclavekit (M4)
- T8132_ExclaveISPSharedLib_exclavekit (M2 Pro)
- T6050_ExclaveISPSharedLib_exclavekit (T6050)

**ML/Neural Engine:**
- ANEExclaveServices, Espresso, MIL, MLCompilerRuntime, MLCompilerServices

**Security/Identity:**
- ExclaveCredentialManager, ExclaveFDRDecode

**Infrastructure:**
- Tightbeam, DebugExfiltration, caulk, CollectionsInternal
- ShareLibCommon_EK, SILManagerAssets, SISP_EK_AlgoModels
- CoreFidClientKit, CoreMDClientKit, AppleSauce
- T8140_CoreAAClientKit, T8142_CoreAAClientKit

**No /System/ExclaveOS or /System/Library/ExclaveOS directories exist.** ExclaveOS lives entirely within the Preboot Cryptex volume.

---

## 9. Exclave Mailboxes

No explicit `mailbox.*exclave` or `exclave.*mailbox` IORegistry entries found. Exclave communication on T8142 uses Tightbeam RPC over shared memory regions rather than traditional mailbox hardware, consistent with the AOP coprocessor architecture.

---

## 10. alwaysonexclavesd Status

### Runtime Status
```
State: not running (demand-loaded)
Runs: 0
Last exit code: (never exited)
```

The daemon has never been activated this boot session -- it launches on-demand via its Mach service endpoint.

### Configuration
```
Program: /usr/libexec/alwaysonexclavesd
Conclave: com.apple.conclave.AlwaysOnExclaves
Mach Service: com.apple.alwaysonexclaves
Jetsam priority: 140
Memory limit: 15 MB (active soft), 15 MB (inactive hard)
Thread limit: 32
KeepAlive: AfterInitialDemand=true, Crashed=true
```

### Entitlements
```
com.apple.private.exclaves.conclave-host: true
```

**Single entitlement only.** This is the conclave-host entitlement that allows the daemon to manage exclave resources.

### Sandbox Status
**No sandbox profile found.** No references to alwaysonexclavesd exist in `/System/Library/Sandbox/Profiles/`.

**SECURITY CONCERN: alwaysonexclavesd runs unsandboxed as root with conclave-host entitlement.** This matches the Neo finding. A compromise of this daemon would grant an attacker the ability to interact with the Exclave subsystem as a privileged conclave host.

---

## Security Assessment Summary

### Attack Surface Map

```
                    macOS userspace
                         |
    +--------------------+--------------------+
    |                    |                    |
 conclave-host      Tightbeam.framework   ExclaveKextClient
 daemons (9)        (userspace IPC)       (kernel client)
    |                    |                    |
    +--------------------+--------------------+
                         |
                   kernel boundary
                         |
              ExclavesAudioKext (5 refs)
              ExclaveSEPManagerProxy
                         |
                   Tightbeam RPC
                         |
                +--------+--------+
                |                 |
           ExclaveOS          SEP/AOP
        (96MB shared cache)   coprocessors
        (45 frameworks)
```

### Key Findings vs Neo Baseline

| Metric | M5 (T8142) | Neo (Reference) | Delta |
|--------|-----------|-----------------|-------|
| Exclave kexts | 3 | 3 | Match |
| Conclave-host daemons | 9 | 9 | Match |
| ExclaveOS shared cache | 96 MB | ~100 MB | -4 MB |
| ExclaveOS DMG | 254 MB | -- | -- |
| ExclaveOS frameworks | 45 | -- | -- |
| alwaysonexclavesd sandboxed | No | No | Match |
| Boot stage | 100 | -- | Fully booted |
| Relaxed requirements | 0 (strict) | -- | Production |

### Kext Count Investigation

The prompt suggested M5 should have fewer kexts (3 vs 8 on Neo). Our findings show M5 has exactly 3 Exclave kexts. The reference Neo data also stated 3 kexts. If Neo truly has 8, the additional 5 may include:
- Chip-specific ISP exclave drivers (not loaded on M5 MacBook Air due to no ProRes/ProMotion hardware)
- Neural Engine exclave kexts (possibly merged into ExclaveKextClient on M5)
- Display exclave proxy (desktop-class displays on Neo vs. integrated panel on Air)

The MacBook Air's simpler hardware configuration (no ProMotion, no ProRes, single display) would naturally require fewer kernel-level exclave proxies. Hardware drivers for ISP, display pipe, and media engine that require separate kexts on Neo (Mac Pro/Studio class) are either absent or consolidated on the consumer M5 Air.

### Vulnerability Notes

1. **Unsandboxed conclave-host (alwaysonexclavesd):** Runs as root with no sandbox. Compromise gives exclave management capability. Mitigation: demand-loaded with 15 MB jetsam limit, but no process isolation.

2. **audiomxd conclave shim:** The explicit comment about "not actually having a conclave on macOS" suggests the conclave boundary may not be enforced for audio mixing on macOS, potentially allowing audio data access without full exclave isolation.

3. **DebugExfiltration.framework in ExclaveOS:** A debug data exfiltration framework exists inside the production ExclaveOS shared cache. Worth investigating whether debug exfiltration channels can be activated in production builds.

4. **Multi-chip ISP libraries:** ExclaveOS contains ISP libraries for T8142, T8140, T8132, and T6050. Only T8142 is relevant to this device. The presence of other chip libraries in the shared cache increases the code surface without functional benefit.

5. **Tightbeam attack surface:** Tightbeam exists on both sides of the exclave boundary with a `tightbeam_stub` binary in ExclaveOS. Malformed Tightbeam messages from a compromised host could target ExclaveOS parsing.

6. **H17/H17G/H17C ANE models in AppleCVA:** FaceKit neural network models are bundled inside ExclaveOS. Model parsing bugs in the exclave-side ML stack could be exploitable.
