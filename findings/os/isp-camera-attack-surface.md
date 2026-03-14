# ISP & Camera Attack Surface Deep Dive — MacBook Neo (A18 Pro)

## Summary
Systematic enumeration of ISP (Image Signal Processor) and camera system attack surface. ISP is well-protected by ExclusiveAccess, Exclave isolation, and DART. Camera framework exposes device metadata without TCC but blocks actual frame capture. Key finding: camera serial number leaked via IORegistry.

## ISP Architecture

### Hardware
- **ISP MMIO**: 67MB @ 0x325C00000 + 98KB + 16KB auxiliary regions
- **DART-ISP**: ID 0x13, `dart,t8110`, 16 Stream IDs, 4MB pages, 16TB VA space
- **DART Mappers**: 3 active (isp@0, isp-mpm@C, isp-epipe0-exclave@4)
- **Exclave SIDs**: 0x04, 0x05, 0x08, 0x09, 0x03 — ISP engine runs in exclave
- **Firmware**: v5.311, linked Feb 2 2026, pre-loaded (no-firmware-service)
- **Interrupts**: 5 handlers

### Software Stack
- **Driver**: AppleH16CameraInterface (5.311), kext `com.apple.driver.AppleH16CameraInterface`
- **Exclave Proxy**: `isp-exclave-proxy` node, IOExclaveProxy=true
- **Exclave Services**: `com.apple.service.ISPEngine`, `com.apple.service.ISPEngine_EDK`
- **Daemon**: cameracaptured (PID 552, _cmiodalassistants user)
- **Frameworks**: AVFoundation, CoreMediaIO, ISPExclaveKitServices (private), AppleISPEmulator (private)

## IOKit Access (from unprivileged)

| Service | Open | Notes |
|---------|------|-------|
| AppleH16CamIn | ExclusiveAccess (0xe00002c7) | cameracaptured holds lock |
| AppleT8110DART | Error (0xe00002c2) | DART access denied |
| AppleH13CamIn | Not found | Legacy, not present |
| IODARTClient | Not found | No matching service |

**Verdict**: ISP IOKit is properly locked. ExclusiveAccess prevents any unprivileged UserClient creation.

## Camera Framework Access

### Without TCC Authorization (status=NotDetermined)
**Accessible:**
- Device discovery: name, uniqueID, modelID, manufacturer
- Format enumeration: 6 formats (720p, 1760x1328, 1328x1760, 1552x1552, 1080p, 1080x1920)
- Connection state: connected, suspended, inUseByAnotherApplication
- Transport type: 0x626c746e ("bltn" = built-in)
- AVCaptureSession.startRunning succeeds (isRunning=YES)
- AVCaptureDeviceInput creation succeeds

**Blocked by TCC:**
- Actual frame capture: 0 frames delivered in 3 seconds despite session "running"
- Camera indicator light does not activate
- No pixel data accessible

**Key insight**: Session starts but pipeline is gatekept deeper (likely in cameracaptured or ISP Exclave). Session state is misleading — `isRunning=YES` does NOT mean frames are flowing.

### Information Disclosed Without TCC

| Property | Value | Source |
|----------|-------|--------|
| Camera Name | MacBook Neo Camera | AVFoundation |
| uniqueID | 6C707041-05AC-0011-0005-000000000001 | AVFoundation |
| modelID | MacBook Neo Camera | AVFoundation |
| manufacturer | Apple Inc. | AVFoundation |
| Camera Serial | DNMHNH003V20000VE9 | IORegistry (FrontCameraModuleSerialNumString) |
| ISP Firmware | 5.311 | IORegistry |
| ISP FW Link Date | Feb 2 2026 | IORegistry |
| IR Projector Serial | XXXXXXXX (redacted) | IORegistry |
| Validation Status | FCCl=Invalid, CmPM=Invalid | IORegistry |
| Lens Smudge Detection | Enabled=NO, Status=0 | AVFoundation private |
| transportType | 0x626c746e (built-in) | AVFoundation private |

**Camera module serial number (DNMHNH003V20000VE9)** leaks via IORegistry without any authorization — potential device fingerprinting/tracking vector.

## cameracaptured Entitlements
```
com.apple.camera.iokit-user-access
com.apple.private.applecamerad.client
com.apple.private.avfoundation.metadata-cameras.allow
com.apple.private.cmio.extension.configuration
com.apple.private.exclaves.conclave-host
com.apple.pearl.iokit-user-access
com.apple.security.exception.iokit-user-client-class → AppleH13CamInUserClient
com.apple.private.tcc.allow → kTCCServiceListenEvent, kTCCServicePostEvent
com.apple.private.tcc.manager.check-by-audit-token → kTCCServiceCamera
com.apple.modelmanager.assertion
com.apple.ane.memoryUnwiringOptOutAccess.allow
```

If cameracaptured is compromised: direct IOKit UserClient access to ISP, ANE memory control, TCC camera check bypass, Exclave conclave hosting.

## CMIOExtension Surface
- `CMIOExtensionProvider`: 55 methods, includes stream start/stop, property manipulation
- `CMIOExtensionDevice` and `CMIOExtensionStream`: available
- `CMIOExtensionDeviceSource`: NOT available (provider-side only)
- CMIO extensions can create virtual cameras — potential for impersonation

## ISP-ANE Integration
16 ANE functions directly integrated via device tree:
- `ane_data_param_set/get` — parameter exchange
- `ane_power_func` — power control
- `ane_ep_control` — endpoint control
- Cross-coprocessor attack chain if either ISP or ANE is compromised

## SACA (Sensor Access) Functions
17 SACA instances (SACA0-4 with variants a/b/c/d) — sensor access control points.
- `function-device_reset` — ISP hardware reset capability
- `function-mcc_dataset` — color correction dataset loading
- `function-bw_req_interrupt`, `function-clock_req_interrupt` — resource allocation

## Security Assessment
- **ISP IOKit**: WELL PROTECTED — ExclusiveAccess + Exclave isolation
- **Camera serial leak**: LOW — device fingerprinting, no operational impact
- **TCC enforcement**: PROPER — session starts but no frames without authorization
- **cameracaptured compromise**: HIGH IMPACT if achieved — ISP, ANE, TCC bypass
- **Exclave boundary**: NOT testable from userspace — would require daemon compromise

## Tools Built
- `tools/custom/isp-probe/isp_probe.m` — IOKit service and DART probing
- `tools/custom/isp-probe/camera_tcc_probe.m` — TCC status and device discovery
- `tools/custom/isp-probe/camera_frame_capture.m` — Frame capture verification

## Artifacts
- `artifacts/isp-probe/isp-probe-results.txt`
- `artifacts/isp-probe/camera-tcc-probe-results.txt`
- `artifacts/isp-probe/camera-frame-capture-results.txt`
