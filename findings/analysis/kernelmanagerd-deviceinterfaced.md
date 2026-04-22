# kernelmanagerd and deviceinterfaced Enumeration

**Date:** 2026-04-22
**Trigger:** Apple Configurator activated both as root

---

## kernelmanagerd

**Binary:** `/usr/libexec/kernelmanagerd`
**LaunchDaemon:** `com.apple.kernelmanagerd` (`/System/Library/LaunchDaemons/com.apple.kernelmanagerd.plist`)
**Sandbox:** `/System/Library/Sandbox/Profiles/com.apple.kernelmanagerd.sb`
**Runs as:** root
**Present on Air:** Yes (same path)

### What It Manages

kernelmanagerd is the **kernel extension and driver extension lifecycle manager**. It handles:

- **Kext loading/unloading** - receives kernel load requests, builds kernel collections
- **DriverKit (dext) management** - approval, installation, launch of DriverKit extensions
- **System extension coordination** - via SystemExtensions.framework
- **Kernel collection building** - auxiliary kernel collections (auxKC) for third-party kexts
- **Boot policy management** - writes to Preboot/iSCPreboot volumes
- **Kext approval workflow** - admin user approval database, SystemPolicy integration

### Mach Services Exposed

| Service | Notes |
|---------|-------|
| `com.apple.KernelExtensionServer` | Primary kext management interface |
| `com.apple.KernelManagementPingServer` | HostSpecialPort 15 - kernel can reach this directly |
| `com.apple.kernelmanagerd.system-extensions` | System/driver extension management |
| `com.apple.KernelManagementHelperServer` | Helper process (separate sandbox profile) |

### Entitlements (Key Ones)

| Entitlement | Impact |
|-------------|--------|
| `com.apple.private.security.kext-management` | Core kext management |
| `com.apple.private.security.kext-collection-management` | Build/modify kernel collections |
| `com.apple.private.security.iocatalog-management` | Modify IOKit driver catalog |
| `com.apple.private.security.bootpolicy` | Modify boot policy (Preboot volume) |
| `com.apple.private.allow-bless` | Bless boot volumes |
| `com.apple.private.spawn-driver` | Spawn DriverKit drivers |
| `com.apple.private.iokit.nvram-panicmedic` | NVRAM panic medic access |
| `com.apple.private.iokit.system-nvram-allow` | System NVRAM read/write |
| `com.apple.private.KextAudit.user-access` | Kext audit system |
| `com.apple.private.tcc.allow` -> `kTCCServiceSystemPolicyAllFiles` | Full disk access |
| `com.apple.rootless.storage.KernelExtensionManagement` | SIP-bypassing writes to kext dirs |
| `com.apple.rootless.storage.KernelExtensionStaging` | SIP-bypassing writes to staging |
| `com.apple.rootless.volume.Preboot` | SIP-bypassing writes to Preboot |
| `com.apple.private.xpc.launchd.job-manager` | Can manage launchd jobs |
| `com.apple.keystore.filevault` | FileVault keystore access |

### IOKit Connections

Yes - direct IOKit access:
- Links `libswiftIOKit.dylib` and `KernelManagement.framework`
- `kextAuditIOConnection` - connects to kernel kext audit subsystem
- IORegistry reads (ECID, device properties)
- IOKit personality/catalog management
- `(allow iokit*)` in sandbox - unrestricted IOKit access

### Linked Frameworks (Notable)

- `KernelManagement.framework` - core kext/dext management
- `libKernelCollectionBuilder.dylib` - builds kernel caches
- `libbootpolicy.dylib` - boot policy manipulation
- `libauthinstall.dylib` - authenticated install (code signing verification)
- `libimage4.dylib` - Image4 (Apple's secure boot chain)
- `SystemExtensions.framework` - system extension lifecycle
- `SystemPolicy.framework` - kext approval policy
- `LocalAuthentication.framework` - biometric/password auth for approvals
- `DiskImages2.framework`, `DiskManagement.framework` - volume management
- `AppleKeyStore.framework` - keystore operations
- `RunningBoardServices.framework` - process lifecycle

### Sandbox Analysis

- `(allow iokit*)` - **unrestricted IOKit**
- `(allow process-exec*)` - can execute any process
- `(allow file-read*)` - can read any file
- Write access to: `/Library/DriverExtensions`, `/Library/KernelCollections`, `/Library/StagedExtensions`, `/private/var/db/KernelExtensionManagement`, Preboot volumes
- Has `mach-priv-host-port` - privileged host port access

### Can Unprivileged Connect?

**Partially.** The `com.apple.KernelExtensionServer` service is reachable via standard XPC but the daemon checks entitlements and admin approval status. Kext loading requires:
1. Admin user approval (via SystemPolicy)
2. Proper entitlements on the calling process
3. SIP checks on the kext bundle

However, `com.apple.KernelManagementPingServer` on HostSpecialPort 15 means the **kernel itself** can reach kernelmanagerd directly for load requests - this is a kernel-to-userspace channel.

### LaunchDaemon Config Notes

- `_PanicOnCrash` -> `PanicOnConsecutiveCrash: true` - **will kernel panic if it crashes repeatedly**
- `WatchPaths`: `/Library/Extensions`, `/AppleInternal/Library/Extensions`
- `LimitLoadToHardware`: `use_kernelmanagerd: [1]` - hardware-gated
- `RunAtLoad: true`

---

## deviceinterfaced

**Binary:** `/System/Library/Templates/Data/Library/Apple/System/Library/PrivateFrameworks/DeviceInterface.framework/Support/deviceinterfaced`
**Runtime path:** `/Library/Apple/System/Library/PrivateFrameworks/DeviceInterface.framework/Support/deviceinterfaced`
**LaunchDaemon:** Embedded in framework: `com.apple.deviceinterfaced.plist`
**Sandbox:** None found (no sandbox profile)
**Runs as:** root
**Present on Air:** Yes (same template path)

### What It Manages

deviceinterfaced is a **low-level device communication arbitrator** for Apple diagnostic/development interfaces. It manages:

- **DockChannel** - Apple's proprietary debug/diagnostic channel over USB-C
- **RSM (Remote System Management)** channel - system management over hardware interfaces
- **KIS (Kernel Inspection Service)** - kernel debug sniffer via AppleKIS driver
- **TADFU (Targeted Apple DFU)** - targeted firmware update transport
- **Debug USB** - debug USB device/interface management
- **External interfaces** - general external device interface arbitration

### Mach Services Exposed

| Service | Notes |
|---------|-------|
| `com.apple.deviceinterfaced.device-interface-client` | General device interface client access |
| `com.apple.deviceinterfaced.tadfu-transport-server` | TADFU firmware update transport |

### Entitlements

| Entitlement | Impact |
|-------------|--------|
| `com.apple.developer.driverkit.userclient-access` | IOUserDockChannelSerial, driverkit.serial |
| `com.apple.private.AppleRSMChannel.access` | RSM channel access - **system management** |
| `com.apple.security.iokit-user-client-class` | Direct IOKit user client: AppleRSMChannelControllerClient, AppleUSBHostFrameworkDeviceClient, AppleUSBHostFrameworkInterfaceClient |

### IOKit Matching (Launch Triggers)

deviceinterfaced launches on-demand when specific Apple USB devices connect:

| Match | VID:PID | Description |
|-------|---------|-------------|
| `debug.usb` | 05AC:1881 | Apple Debug USB device |
| `hub` | 05AC:168D | Apple USB Hub (likely internal hub on debug cables) |

Both match `IOUSBHostDevice` provider class.

### Is It Related to USB-C PD Controllers (AppleHPM)?

**Not directly.** deviceinterfaced operates at the USB host interface level, not the PD controller level. However:
- It uses **DockChannel** which is the communication layer over USB-C debug connections
- RSM (Remote System Management) channels may traverse the same USB-C physical path
- It has `AppleRSMChannelControllerClient` IOKit access which could interact with the same hardware subsystem
- The DockChannel serial interface is the physical layer that AppleHPM USB-C controllers provide

**Relationship:** deviceinterfaced is a **consumer** of the transport that USB-C PD controllers provide, not a manager of the PD controllers themselves.

### Linked Frameworks

- `IOKit.framework` - direct IOKit access
- `DeviceInterface.framework` (private) - core framework
- `Foundation.framework`, `CoreFoundation.framework`
- Minimal dependencies - low-level daemon

### Interface Listeners (from strings)

The arbitrator sets up these listeners:
1. `externalInterfaceListener` - external device connections
2. `dockChannelSerialInterfaceListener` - DockChannel serial
3. `dockChannelProbeDeviceListener` - DockChannel device probing
4. `dockChannelProbeHubListener` - DockChannel hub probing
5. `dockChannelProbeKISListener` - KIS over DockChannel
6. `dockChannelInterfaceListener` - DockChannel interface
7. `rsmChannelInterfaceListener` - RSM channel
8. `rsmChannelSystemInterfaceListener` - RSM system channel
9. `tadfuInterfaceListener` - TADFU firmware update
10. `rsmInterfaceListener` - RSM interface
11. `kisInterfaceListener` - KIS (Kernel Inspection Service)
12. `debugUSBDeviceListener` - Debug USB device
13. `debugUSBInterfaceListener` - Debug USB interface

### KIS (Kernel Inspection Service) Details

- References `com.apple.driver.AppleKIS` and `com.apple.driver.kis.AppleKIS`
- Sets up `KISSnifferController` - packet sniffer for kernel debug
- KIS interfaces are created via debug USB managers
- RSM interfaces can be layered over KIS

### Can Unprivileged Connect?

**No sandbox profile found** - access control relies entirely on:
1. The entitlements required to look up the Mach services
2. IOKit matching requiring specific entitlements to open user clients

The `com.apple.deviceinterfaced.device-interface-client` service accessibility is unclear without runtime testing. The TADFU transport server likely requires entitlements.

### LaunchDaemon Config Notes

- `EnablePressuredExit: true` - can be killed under memory pressure
- `EnableTransactions: true` - transaction-based lifecycle
- Launches on IOKit matching only (not RunAtLoad) - activates when specific Apple USB devices connect
- `ProcessType: Interactive`

---

## Security Assessment

### kernelmanagerd - HIGH VALUE TARGET

1. **Kext/dext loading primitive** - if you can talk to KernelExtensionServer with proper entitlements, you can influence what code loads into the kernel
2. **Kernel collection building** - manipulating the auxKC build could inject code
3. **Boot policy modification** - Preboot volume writes could affect secure boot chain
4. **NVRAM access** - system-nvram-allow + panicmedic = persistent storage manipulation
5. **IOKit catalog management** - can modify which drivers match which devices
6. **PanicOnConsecutiveCrash** - crasher = kernel panic DoS
7. **HostSpecialPort 15** - kernel-to-userspace channel, bidirectional trust
8. **SIP-bypassing file writes** - rootless.storage entitlements bypass SIP for specific paths
9. **No code signing validation on sandbox** - `(allow process-exec*)` means it can exec anything

### deviceinterfaced - INTERESTING FOR PHYSICAL ATTACKS

1. **No sandbox** - root daemon with no sandbox profile
2. **TADFU transport** - firmware update transport server running as root unsandboxed
3. **Debug USB interface** - manages debug/diagnostic USB connections
4. **KIS sniffer** - kernel inspection/debug packet capture
5. **RSM channel** - remote system management, could be leveraged for persistent access
6. **IOKit user clients** - direct access to AppleUSBHost and AppleRSMChannel
7. **Activates on USB device connect** - physical USB trigger activates root unsandboxed daemon
8. **Apple Configurator triggered it** - means enterprise/MDM device management flows activate this attack surface

### Combined Attack Scenario

Apple Configurator activating both daemons creates a chain:
1. **deviceinterfaced** activates on USB connection (physical access or Configurator)
2. **TADFU transport** becomes available for firmware operations
3. **kernelmanagerd** handles any kext/dext that needs loading for the connected device
4. If Configurator pushes a MDM profile that approves a kext, kernelmanagerd loads it

### Key Questions for Further Research

- Can the TADFU transport server be reached without Apple-signed entitlements?
- What validation does `com.apple.deviceinterfaced.device-interface-client` perform on connecting clients?
- Can a malicious USB device with VID 05AC:1881 trigger deviceinterfaced and abuse the debug interfaces?
- Does the KIS sniffer capture kernel memory contents accessible via the Mach service?
- Can kernelmanagerd's `PanicOnConsecutiveCrash` be weaponized as a DoS from a kext load race?
