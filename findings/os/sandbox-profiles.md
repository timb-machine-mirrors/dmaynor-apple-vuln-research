# Sandbox Profile Inventory — macOS 26.3.2 Tahoe (A18 Pro / t8140)

**Date:** 2026-03-12
**Target:** MacBook Neo (Mac17,5), macOS 26 Tahoe build 25D2140
**Path:** `/System/Library/Sandbox/Profiles/`

## Summary

| Metric | Count |
|--------|-------|
| Total sandbox profiles (.sb) | 501 |
| Profiles with IOKit access | 320 (64%) |
| Profiles with network access | 204 (41%) |
| Profiles with BOTH IOKit + network | 150 (30%) |
| Profiles with neither IOKit nor network | 127 (25%) |
| LaunchDaemons total | 422 |
| LaunchDaemons without sandbox reference | 415 (98%) |
| User app containers | 341 |

## Key Finding: 98% of LaunchDaemons Lack Plist-Level Sandbox References

Of 422 LaunchDaemons, only 7 reference sandbox/Sandbox in their plist. This does **not** mean 415 daemons are unsandboxed -- many apply sandbox profiles programmatically at runtime via `sandbox_init()` or have dedicated `.sb` profiles loaded by the binary itself. However, the lack of declarative sandbox binding in the plist means:

1. No easy audit path from plist to sandbox policy
2. Daemons can potentially skip sandbox initialization on code paths that don't call `sandbox_init()`
3. The 501 `.sb` profiles vs 422 daemons gap suggests some daemons share profiles and some have no profile at all

## macOS 26 New Feature Profiles

### Apple Intelligence (17 profiles)
| Profile | Notes |
|---------|-------|
| `com.apple.intelligenceplatformd.sb` | Core intelligence platform daemon (IOKit:20, Network:4) |
| `com.apple.intelligenceplatform.IntelligencePlatformComputeService.sb` | ML compute service |
| `com.apple.intelligenceflow.intelligenceflowd.sb` | Intelligence orchestration (IOKit:20, Network:3) |
| `com.apple.intelligenceflow.intelligencecontextd.sb` | Context gathering (IOKit:29) |
| `com.apple.intelligencetasksd.sb` | Task scheduling |
| `com.apple.intelligentroutingd.sb` | Request routing |
| `com.apple.callintelligenced.sb` | Call intelligence (IOKit:5, Network:2) |
| `com.apple.GenerativeFunctions.generativeexperiencesd.sb` | Generative experiences |
| `com.apple.ciphermld.sb` | CipherML on-device inference (Network) |
| `com.apple.CoreMLModelSecurityService.sb` | Model security validation |
| `com.apple.ModelCatalog.ModelCatalogAgent.sb` | Model catalog agent |
| `com.apple.ModelCatalog.modelcatalogd.sb` | Model catalog daemon |
| `modelmanagerd.sb` | Model lifecycle management |
| `com.apple.mlhostd.sb` | ML hosting daemon |
| `com.apple.mlruntimed.sb` | ML runtime (IOKit:3, Network:2) |
| `com.apple.aned.sb` | Apple Neural Engine daemon |
| `com.apple.ANECompilerService.sb` | ANE compiler |

### Safety and Private Cloud Compute (3 profiles)
| Profile | Notes |
|---------|-------|
| `safety-inference-extension-macos.sb` | On-device safety inference (IOKit:61 -- very high) |
| `com.apple.privatecloudcomputed.sb` | Private Cloud Compute client (Network) |
| `com.apple.siriinferenced.sb` | Siri on-device inference |

### Centauri/Exclave (1 profile)
| Profile | Notes |
|---------|-------|
| `com.apple.centaurid.sb` | Centauri daemon (IOKit + Network) |

Note: Only 1 sandbox profile for the 16+ Exclave services documented in the priority attack surfaces. This suggests most Exclave services either run outside the sandbox (in the Secure Exclave processor) or share a single profile.

### Other Notable macOS 26 Additions
| Profile | Notes |
|---------|-------|
| `com.apple.kernelmanagerd.sb` | Kernel manager daemon (IOKit) |
| `com.apple.kernelmanager_helper.sb` | Kernel manager helper (IOKit) |
| `com.apple.swiftuitraced.sb` | SwiftUI tracing |
| `com.apple.synapse.contentlinkingd.sb` | Content linking (new) |
| `com.apple.liveactivitiesd.sb` | Live Activities |

## Highest-Risk Profiles (Widest Capabilities)

### Top IOKit Reference Counts (hardware access breadth)
| Profile | IOKit refs | Notes |
|---------|-----------|-------|
| `quicklook-thumbnail-secure.sb` | 141 | QuickLook thumbnailing -- processes untrusted files |
| `airlock.sb` | 136 | Airlock (content processing) |
| `com.apple.audio.AudioConverterService.Hardened.sb` | 136 | Audio conversion |
| `blastdoor.sb` | 129 | iMessage processing -- high-value target |
| `com.apple.WindowServer.sb` | 123 | Window server -- root-level graphics |
| `com.apple.UARPUpdaterServiceUSBPD.sb` | 94 | USB-PD firmware updates |
| `com.apple.studentd.sb` | 84 | Classroom/student management |
| `com.apple.CoreGraphics.CGPDFService.sb` | 81 | PDF processing |
| `container.sb` | 76 | Generic app container |
| `com.apple.usbmuxd.sb` | 64 | USB multiplexer -- device communication |
| `safety-inference-extension-macos.sb` | 61 | **Safety inference -- new, very wide** |
| `com.apple.dasd.sb` | 58 | Duet Activity Scheduler |
| `com.apple.intelligenceflow.intelligencecontextd.sb` | 29 | **Intelligence context -- new** |

### Profiles with Both IOKit + Network (widest combined attack surface)
These 150 profiles can reach both hardware and the network, making them the highest-value sandbox escape targets. Notable entries:

| Profile | IOKit | Network | Risk Factor |
|---------|-------|---------|-------------|
| `com.apple.intelligenceflow.intelligenceflowd.sb` | 20 | 3 | New AI orchestrator with HW+net |
| `com.apple.intelligenceplatformd.sb` | 20 | 4 | Core AI platform, HW+net |
| `com.apple.avconferenced.sb` | 24 | 3 | A/V conferencing, camera+mic+net |
| `com.apple.sharingd.sb` | 11 | 8 | AirDrop/sharing, proximity+net |
| `com.apple.identityservicesd.sb` | 8 | 7 | iMessage identity, auth+net |
| `com.apple.assistantd.sb` | 7 | 8 | Siri daemon |
| `com.apple.nehelper.sb` | 3 | 15 | Network extension helper |
| `com.apple.WorkflowKit.BackgroundShortcutRunner.sb` | 11 | 5 | Shortcuts background execution |
| `system.sb` | 22 | 10 | Base system profile |
| `container.sb` | 76 | 13 | App sandbox container |

## Profile Categories

| Category | Count | Notes |
|----------|-------|-------|
| Store/Commerce | 22 | App Store, purchases, downloads |
| Security/Auth | 18 | Keychain, auth, crypto, trust |
| Intelligence/AI | 17 | New in macOS 26, ML pipeline |
| Remote Management | 17 | MDM, management subscribers |
| Audio | 17 | CoreAudio, converters, synthesis |
| Cryptex/Container | 13 | App containers, cryptex sessions |
| Siri/Assistant | 13 | Voice assistant stack |
| UARP (firmware) | 10 | Accessory/firmware updates |
| Network | 10 | WiFi, networking daemons |
| Game | 8 | Game center, controller, policy |
| Biome/Context | 8 | Activity context, biome data |
| Camera | 7 | H13/H16 camera, CMIO |
| Find My | 5 | FindMy, search party |
| Centauri/Exclave | 1 | Only centaurid has a profile |

## Notable Unsandboxed Daemons (Security-Critical)

The following security-critical daemons have no sandbox reference in their LaunchDaemon plist (may sandbox programmatically, but worth verifying):

| Daemon | Risk | Notes |
|--------|------|-------|
| `com.apple.bluetoothd` | HIGH | Bluetooth stack -- remote attack surface |
| `com.apple.airportd` | HIGH | WiFi stack -- remote attack surface |
| `com.apple.configd` | HIGH | Network configuration |
| `com.apple.opendirectoryd` | HIGH | Directory services, auth |
| `com.apple.securityd` | HIGH | Security framework daemon |
| `com.apple.securityd.system` | HIGH | System security daemon |
| `com.apple.WindowServer` | HIGH | Root graphics, HID input |
| `com.apple.powerd` | MEDIUM | Power management |
| `com.apple.hidd` | MEDIUM | HID (input devices) |
| `com.apple.iomfb_bics_daemon` | MEDIUM | Display framebuffer |
| `com.apple.endpointsecurity.endpointsecurityd` | MEDIUM | Endpoint security |
| `com.apple.runningboardd` | MEDIUM | Process lifecycle |
| `com.apple.installd` | MEDIUM | Package installation |
| `com.apple.alwaysonexclavesd` | HIGH | **Exclave daemon -- no sandbox** |
| `com.apple.modelmanagerd` | MEDIUM | Model management |
| `com.apple.MobileFileIntegrity` | HIGH | Code signing enforcement |
| `com.apple.kernelmanagerd` | HIGH | Kernel extension management |

## Security Implications

### 1. Apple Intelligence Stack Has Wide Hardware Access
The intelligence subsystem (17 profiles) includes services with significant IOKit access (`intelligencecontextd` at 29 IOKit refs, `intelligenceflowd` at 20). These new services process potentially adversarial content (user documents, messages, images) through ML models and have paths to both hardware and network. The `safety-inference-extension-macos.sb` profile has 61 IOKit references -- one of the highest in the system -- suggesting it needs broad hardware access for safety classification.

### 2. Exclave/Centauri Under-Sandboxed
Only `com.apple.centaurid.sb` exists for the entire Exclave framework (16+ services). `com.apple.alwaysonexclavesd` has no sandbox plist reference and no dedicated profile. If Exclave services rely on Secure Exclave hardware isolation rather than OS-level sandboxing, a bug in the userspace shim could provide broad access.

### 3. BlastDoor Pattern Applies to AI
The `blastdoor.sb` profile (129 IOKit refs) was Apple's response to NSO Group targeting iMessage. The new `safety-inference-extension-macos.sb` (61 IOKit refs) follows a similar pattern for AI content safety -- processing untrusted input in a sandboxed process. Both are high-value targets for sandbox escape.

### 4. 150 Profiles With IOKit+Network = Sandbox Escape Pivots
Any vulnerability in a service with both IOKit and network access provides a direct path from remote input to hardware interaction. The 150 profiles in this category represent the primary sandbox escape attack surface.

### 5. USB/Accessory Stack Heavily Privileged
`com.apple.usbmuxd.sb` (64 IOKit refs), USB-PD updater (94 refs), and multiple MobileAccessoryUpdater profiles have extremely broad IOKit access for managing connected devices and firmware updates.
