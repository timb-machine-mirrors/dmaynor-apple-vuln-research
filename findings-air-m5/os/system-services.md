# System Service Enumeration -- MacBook Air M5

**Date:** 2026-03-12
**Device:** MacBook Air M5
**OS:** macOS 26.3.1 (Build 25D2128)

## Summary

The MacBook Air M5 exposes a substantial service footprint across multiple launchd domains. Compared to the Neo reference device (also macOS 26.x), counts are broadly consistent, with minor variations likely due to hardware-specific daemons and user environment differences.

## Service Counts

| Metric                        | Air M5  | Neo (ref) | Delta   |
|-------------------------------|---------|-----------|---------|
| User-visible services (`launchctl list`) | 495 | 2007*  | -1512   |
| System domain services        | 416     | 664       | -248    |
| GUI domain services           | 425     | --        | --      |
| User domain services          | 71      | 1343      | -1272   |
| XPC bundles (`/System/Library`) | 437   | 380       | +57     |
| LaunchDaemons plists          | 422     | 422       | 0       |
| LaunchAgents plists           | 460     | 460       | 0       |
| KeepAlive daemons             | 92      | 87        | +5      |
| Third-party LaunchDaemons     | 0       | --        | --      |
| Third-party LaunchAgents      | 0       | --        | --      |

*Note: The Neo reference "2007 Mach services (664 system, 1343 user)" likely reflects a different enumeration method (e.g., `sudo launchctl list` for system + `launchctl list` for user). The Air M5 was enumerated without sudo access, so the system domain count (416) comes from `launchctl print system` service_count. The user-visible 495 from `launchctl list` represents the GUI/user session only. If sudo were available, the combined total would likely approach ~900+ (system 416 + GUI 425 + user 71 = 912 unique domain services). The daemon plist (422) and agent plist (460) counts match Neo exactly, confirming identical base OS image.

## Domain Breakdown

### System Domain (`launchctl print system`)
- **Service count:** 416
- **Active services:** 195
- **Active count:** 1095
- **Max shutdown time:** 71 seconds

### GUI Domain (`launchctl print gui/501`)
- **Service count:** 425
- **Active services:** 208
- **Active count:** 426

### User Domain (`launchctl print user/501`)
- **Service count:** 71
- **Active services:** 30
- **Active count:** 73

## Apple Intelligence Services (13 identified)

The following Apple Intelligence and Siri-related services were found running in the user session:

| PID  | Service Name                                         |
|------|------------------------------------------------------|
| 1155 | com.apple.intelligenceplatformd                      |
| 1169 | com.apple.intelligencecontextd                       |
| -    | com.apple.intelligencetasksd                         |
| -    | com.apple.intelligenceflowd                          |
| 848  | com.apple.generativeexperiencesd                     |
| -    | com.apple.callintelligenced                          |
| 901  | com.apple.siri.context.service                       |
| 815  | com.apple.siriactionsd                               |
| 813  | com.apple.siriknowledged                             |
| 812  | com.apple.siriinferenced                             |
| 1025 | com.apple.sirittsd                                   |
| -    | com.apple.SiriTTSTrainingAgent                       |
| -    | com.apple.CharacterPicker.RemoteGenerationViewService|

Services marked with PID "-" are registered but not currently running (on-demand activation).

## Exclave / Conclave Services

No exclave or conclave services appeared in `launchctl list` output. However, **17 Exclave-related private frameworks** exist on disk under `/System/Library/PrivateFrameworks/`, including:

- `ISPExclaveKitServices.framework` -- ISP (Image Signal Processor) exclave support
- `CoreSpeechExclave.framework` -- Speech processing in exclave
- `MobileAssetExclaveServices.framework` -- Asset management for exclaves
- `ExclaveFDRDecode.framework` -- Factory Data Record decode for exclaves
- `libmalloc_exclaves_introspector.framework` -- Memory allocator introspection

This indicates exclave functionality is present in the M5 silicon but managed at the firmware/kernel level rather than via launchd services.

## Hardware and Privacy Services

Notable security-relevant services active on this device:

| PID  | Service Name                    | Purpose                    |
|------|---------------------------------|----------------------------|
| 783  | com.apple.ContextStoreAgent     | Contextual data collection |
| 775  | com.apple.BiomeAgent            | Behavioral biome tracking  |
| 3426 | com.apple.biomesyncd            | Biome sync daemon          |
| 772  | com.apple.SecureBackupDaemon    | Secure backup operations   |
| -    | com.apple.privatecloudcomputed  | Private Cloud Compute      |
| -    | com.apple.securemessagingagent  | Secure messaging (iMessage)|

## KeepAlive Analysis

92 daemons in `/System/Library/LaunchDaemons/` have `KeepAlive` set (up from 87 on Neo). These are persistent services that auto-restart if terminated -- they represent the always-on attack surface. Key KeepAlive services include syslogd, opendirectoryd, apsd, cupsd, and adid.

## Attack Surface Observations

1. **Clean baseline:** Zero third-party LaunchDaemons/LaunchAgents installed, making this a pristine system for OS-level analysis.

2. **Apple Intelligence expansion:** 13 intelligence-related services represent a significant new attack surface. Services like `intelligenceplatformd`, `generativeexperiencesd`, and `intelligenceflowd` handle ML model execution and data flow -- potential targets for prompt injection or model manipulation.

3. **Exclave isolation:** The M5's exclave architecture (17 frameworks) suggests security-critical processing (speech, ISP, memory) runs in hardware-isolated domains outside the main OS kernel, reducing kernel attack surface but creating new exclave-specific attack vectors.

4. **Private Cloud Compute:** `com.apple.privatecloudcomputed` is registered (on-demand), indicating PCC client-side infrastructure is present even if not actively in use.

5. **KeepAlive growth:** 5 additional KeepAlive daemons vs Neo suggests slightly expanded persistent attack surface on the Air M5 build.

6. **XPC growth:** 437 XPC bundles vs 380 on Neo (+57) indicates continued expansion of the XPC service mesh, each bundle representing a potential IPC attack target.

## Artifacts

- `artifacts/air-m5/system-services/launchctl-list.txt` -- Full `launchctl list` output
- `artifacts/air-m5/system-services/system-domain.txt` -- System domain print (first 200 lines)
- `artifacts/air-m5/system-services/user-domain.txt` -- User domain print (first 200 lines)
- `artifacts/air-m5/system-services/apple-intelligence-services.txt` -- Apple Intelligence service listing
- `artifacts/air-m5/system-services/keepalive-daemons.txt` -- KeepAlive daemon plist paths
