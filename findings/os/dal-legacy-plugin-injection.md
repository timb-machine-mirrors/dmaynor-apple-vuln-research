# Legacy DAL Camera Plugin Injection — macOS 26 Tahoe

## Phase 22.1 — Legacy DAL Camera Plugin Injection Test
**Date:** 2026-03-14
**Target:** MacBook Neo (A18 Pro), macOS 26 Tahoe (25D2140)

## Summary

Tested whether macOS 26 still loads legacy CoreMediaIO DAL (Device Abstraction Layer) plugins from the user-writable `~/Library/CoreMediaIO/Plug-Ins/DAL/` directory. This path was historically used by OBS Virtual Camera, Snap Camera, and similar apps to inject virtual camera devices without requiring System Extension approval.

## Key Findings

### 1. CMIO Does NOT Auto-Scan User DAL Directory
macOS 26 does **not** automatically scan `~/Library/CoreMediaIO/Plug-Ins/DAL/` for plugins during camera enumeration. Neither AVFoundation (`AVCaptureDeviceDiscoverySession`) nor direct CMIO APIs (`CMIOObjectGetPropertyData` with `kCMIOHardwarePropertyDevices`) trigger plugin loading from this path.

### 2. dlopen Loads Plugin Code Successfully
The plugin library **can** be loaded via `dlopen()` from unprivileged (UID 501):
- Library loads without error
- Factory function `ResearchProbeDALPluginFactory` is callable
- Returns valid CMIOHardwarePlugInInterface pointer
- Plugin code executes at UID 501

**However**, `CFPlugInCreate` and `NSBundle load` **fail** — library validation blocks bundle-style loading even though `CS_REQUIRE_LV` is not set on our process. This appears to be a CFPlugIn-specific check separate from library validation.

### 3. CMIO DAL Infrastructure Remains Active
Apple has NOT removed DAL infrastructure from macOS 26:
- `com.apple.cmio.registerassistantservice` is running and **accepts XPC connections** from unprivileged
- `com.apple.cmio.LaunchCMIOUserExtensionsAgent` is registered (immediately invalidates connection)
- `com.apple.cmio.ContinuityCaptureAgent` is active
- Three Apple DAL plugins exist: `ACD.plugin`, `iOSScreenCapture.plugin`, `VDC.plugin`
- 40 CMIO/DAL ObjC classes present including `CMIODALExtensionPlugIn`, `CMIODALExtensionSession`

### 4. Device Registration APIs Present
- `CMIOObjectCreate` — symbol present at 0x19ce00dbc
- `CMIOObjectsPublishedAndDied` — symbol present at 0x19ce022c4 (this is how DAL plugins announce new devices)
- `CMIOHardwareUnload` — symbol present
- `kCMIOHardwarePropertyAllowScreenCaptureDevices` — settable from unprivileged (err=0)

### 5. User-Writable Path Still Exists
- `~/Library/CoreMediaIO/Plug-Ins/DAL/` — user can create directory and install bundles
- `/Library/CoreMediaIO/Plug-Ins/DAL/` — exists with `plugins-info.txt`, root-only

## Security Assessment

**Severity: LOW** (mitigated by Apple's removal of auto-scanning)

The legacy DAL plugin auto-loading vulnerability has been effectively mitigated on macOS 26:
- CMIO no longer scans user directories for plugins
- CFPlugIn loading fails on unsigned/ad-hoc bundles
- The `registerassistantservice` accepts connections but doesn't appear to process arbitrary plugin registrations

**Residual risk:**
- `dlopen` still succeeds — if an app loads CMIO plugins via `dlopen` instead of `CFPlugInCreate`, user-planted plugins could execute
- `CMIOObjectCreate` and `CMIOObjectsPublishedAndDied` are public symbols — a process that has already loaded a valid CMIO context could potentially register fake devices
- The `registerassistantservice` XPC connection is not immediately rejected (unlike most privileged services), suggesting it may accept some operations from unprivileged

## Comparison to Prior macOS Versions
- macOS 12-14: DAL plugins auto-loaded from ~/Library path (used by OBS, Snap Camera)
- macOS 15: System Extension requirement added for new cameras; legacy path deprecated
- macOS 26: Auto-scanning removed; CFPlugIn validation blocks unsigned bundles; dlopen still works

## Tools Built
- `dal_plugin_stub.m` — Minimal DAL plugin with factory function and load markers
- `dal_load_test.m` — Tests AVFoundation, CMIO, CFPlugIn, and dlopen loading paths
- `dal_deep_test.m` — Tests library validation, code signing, and csflags
- `dal_register_test.m` — Tests registerassistantservice XPC and CMIO symbol availability
- `build.sh` — Builds and installs plugin to user DAL directory

## Raw Data
- 40 CMIO/DAL ObjC classes enumerated
- 3 DAL-related C symbols found (CMIOObjectCreate, CMIOObjectsPublishedAndDied, CMIOHardwareUnload)
- 3 Apple DAL plugins on disk (ACD, iOSScreenCapture, VDC)
- 2 CMIO services accepting connections (registerassistantservice, ContinuityCaptureAgent)
- csflags: 0x22020201 (CS_VALID | CS_KILL | CS_LINKER_SIGNED, NO CS_REQUIRE_LV)
