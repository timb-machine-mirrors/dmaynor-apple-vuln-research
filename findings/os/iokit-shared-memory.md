# IOKit Shared Memory Regions — A18 Pro (MacBook Neo)

**Date:** 2026-03-12
**Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26.3.2 (25D2140)

## Summary

Comprehensive enumeration of shared memory regions exposed through IOKit on the A18 Pro. This covers IORegistry shared memory properties, DataQueues, IOConnectMapMemory surfaces, IOSurface clients, device tree carveouts, and coprocessor shared regions.

## 1. IORegistry Instance Counts

| Object Type | Count |
|---|---|
| IOBufferMemoryDescriptor | 1 |
| IODeviceMemory | 117 |
| IOMemoryMap | 1 |

Key observations from IOKitDiagnostics class counts:
- **IOGPUBufferMemoryDescriptor**: ~2,613 instances (GPU buffer allocations)
- **IOGPUClientSharedMachine**: 45 instances (GPU shared memory between clients)
- **AGXMemoryMap**: 1 instance
- **AGXIOFenceData**: 16 instances
- **AGXHardwareBufferBase**: 3 instances
- **AppleSEPSharedMemoryChannel**: 1 instance (SEP communication channel)
- **IOGPUKernelMappedMemory**: 1 instance

## 2. Shared Memory Properties in IORegistry

### USB PHY SHM Tunables (Device Tree)
Found in USB PHY configuration — raw tunable data for shared memory regions:
- `tunable_LN0_TX_SHM_USB_DFLT` — Lane 0 TX shared memory defaults
- `tunable_LN0_RX_SHM_USB_DFLT` — Lane 0 RX shared memory defaults
- `tunable_LN1_TX_SHM_USB_DFLT` — Lane 1 TX shared memory defaults
- `tunable_LN1_RX_SHM_USB_DFLT` — Lane 1 RX shared memory defaults
- `tunable_AUSCMN_SHM` — AUS Common shared memory

### ISP Shared Memory
The ISP (Image Signal Processor) reports "Allocated Shared Memory" as a tracked metric in its IOReportLegend, indicating dynamic shared memory allocation for camera pipeline buffers.

## 3. IOSharedDataQueue / IODataQueue Instances

### Skywalk Network DataQueues
DataQueues are actively used by the Skywalk networking stack for packet transfer between kernel and userspace. Found on three interfaces:

**Interface en0 (WiFi — AppleSunrise/MT7932):**
- TX Submission Queues: Queue IDs 1-4 (service classes 0x100080, 0x0, 0x380100, 0x400180)
- TX Completion Queue: Queue ID 5
- RX Completion Queue: Queue ID 6
- Each TX Submission Queue tracks "DataQueue Enqueue Errors"

**Interface ap1 (WiFi AP mode):**
- TX Submission Queues: Queue IDs 221-224
- TX Completion Queue: Queue ID 225
- RX Completion Queue: Queue ID 226

**Interface awdl0 (Apple Wireless Direct Link):**
- TX Submission Queues: Queue IDs 170-173
- TX Completion Queue: Queue ID 174
- RX Completion Queue: Queue ID 175

**Interface llw0 (Low Latency WLAN):**
- TX Submission Queue: Queue ID 202
- TX Completion Queue: Queue ID 203
- RX Submission Queue: Queue ID 0
- RX Completion Queue: Queue ID 205

### CoreAnalytics Hub DataQueue
Found in CoreAnalytics:
```
"dataQueue" = {
  "queueSize" = 16332,
  "tail" = 8256,
  "head" = 8256,
  "notifySpaceAvailable" = 0,
  "SpaceAvailableCnt" = 0
}
```
Also tracks "Shared Data Queue full, retry" events — indicates this queue is used for kernel-to-user event delivery.

## 4. IOSurface Shared Memory

**IOSurfaceRoot** has 47 active UserClient connections. None require entitlements (`IOUserClientEntitlements = No` on all). Key processes with IOSurface access:

| Process | PID | Notes |
|---|---|---|
| WindowServer | 448 | Primary compositor |
| ANECompilerServi | 1048 | Apple Neural Engine |
| replayd | 1421 | Screen recording |
| avconferenced | 1499 | Camera/video |
| VTDecoderXPCServ | 1533, 1831, 1835, 2178, 2213 | Video decoders (5 instances) |
| assistant_cdmd | 1404 | Siri/AI assistant |
| Safari | 1980 | Browser |
| com.apple.WebKit | 1989 | WebKit renderer |
| mediaanalysisd | 2320 | Media analysis |
| naturallanguaged | 2137 | NLP processing |
| storagekitd | 530 | Storage management |
| Terminal | 2321 | Terminal app |
| Dock | 1856 | Dock |
| Finder | 1858 | Finder |
| loginwindow | 1270 | Login (has gpu-policies: avoidRemovable) |

**Security note:** IOSurfaceRoot requires no entitlements. Any process can create an IOSurfaceRootUserClient. This is the primary shared memory mechanism for cross-process GPU buffer sharing and has been a historical target for exploitation.

## 5. vmmap Shared Memory (Finder process, PID 1858)

| Region Type | Virtual Size | Resident | Dirty | Swapped |
|---|---|---|---|---|
| shared memory | 2,048K | 240K | 240K | 1,184K |
| IOKit | 112K | 64K | 64K | 0K |
| IOAccelerator | 64K | 64K | 64K | 0K |
| IOAccelerator (graphics) | 3,152K | 768K | 0K | 768K |
| IOSurface | 512K | 400K | 0K | 400K |

Total shared memory footprint for a typical GUI process: ~5.9MB virtual, ~1.5MB resident.

## 6. Device Tree Carveout / Reserved Memory Regions

### carveout-memory-map
A dedicated `carveout-memory-map` node exists with multiple `reg-private` entries:
- `reg-private` values: `0x0000011002000000`, `0x0000111002000000`, `0x0000211002000000`, `0x0000311002000000`, `0x0000011102000000`, `0x0000111102000000`
- `display-carveout-restricted` = 1 — display carveout is access-restricted

### GPU Carveout
- `uat-enforce-gpu-carveout` = 0 (disabled — GPU carveout is NOT enforced)
- `pte-remap-carveout-only` — present on two ISP/video codec nodes

### segment-ranges (coprocessor firmware)
Multiple coprocessors have segment-ranges defining their memory layout. These are binary-encoded base/size/permissions tuples for firmware regions.

## 7. Coprocessor Shared Memory (Device Tree)

### GPU Shared Region
- `gfx-shared-region-base` = `0x0101fff380000000` (physical)
- `gfx-shared-region-size` = `0x0000000008000000` (128MB)
- `gfx-shared-l2-region-base` = `0x0101fff340000000`
- `gfx-shared-l2-region-size` = `0x0000000000400000` (4MB)

The GPU has a 128MB shared region plus a 4MB L2 shared region. These are mapped between the GPU and AP (application processor).

### DART Shared Power State
- `dart-ungang-shared-ps` = 1 — DARTs share power state configuration

### Audio Shared DART Proxy
- Node: `audio-shared-dart-proxy` (class: AppleARMIODevice)
- Exclave service: `com.apple.service.AudioSharedDARTMapper`
- Exclave EDK service: `com.apple.service.AudioSharedDARTMapper_EDK`
- External named power provider: `SharedDARTMapperProxy`

This is a shared DART mapper between the AP and audio coprocessor, managed through the Exclave framework.

### Coprocessor Shared Segments
Multiple coprocessors have `__SHARED` and `__SHARED_DATA_RW` firmware segments:
- Some have: `__SHARED;__OS_LOG`
- Some have: `__SHARED;__SHARED_DATA_RW;__OS_LOG`
- One has: `__SHARED;__SHARED_DATA_RW;__OS_LOG;unknown;unknown;unknown;unknown` (7 segments)
- Another: `__SHARED;__SHARED_DATA_RW;__OS_LOG;unknown` (4 segments)

### Shared Timestamps
- `#shared-timestamps` = 16 — indicates 16 shared timestamp channels between AP and coprocessors

### SEP Shared Memory
- `AppleSEPSharedMemoryChannel`: 1 instance — the Secure Enclave Processor communication channel

## 8. VM Shared Region (sysctl)

| Parameter | Value |
|---|---|
| vm.shared_region_version | 3 |
| vm.shared_region_count | 2 |
| vm.shared_region_peak | 2 |
| vm.shared_region_persistence | 0 |
| vm.shared_region_destroy_delay | 120 (seconds) |
| vm.shared_region_unnest_logging | 1 |
| vm.shared_region_pager_slid | 87,434 |
| vm.shared_region_pager_reclaimed | 75,638 |
| vm.reusable_pages_shared | 714 |
| vm.reusable_shared | 2,762,050 |

## 9. Kernel IPC Configuration

| Parameter | Value |
|---|---|
| kern.ipc.maxsockbuf | 8,388,608 (8MB) |
| kern.ipc.somaxconn | 128 |
| kern.ipc.nmbclusters | 65,536 |
| kern.ipc.maxsendmsgx | 256 |
| kern.ipc.maxrecvmsgx | 256 |
| kern.ipc.sorestrictrecv | 1 |
| kern.ipc.sorestrictsend | 1 |

## 10. IOKit Debug / Memory Parameters

| Parameter | Value |
|---|---|
| debug.iokit | 8,388,608 |
| debug.iosurface.iofence_ddd | 0 |
| debug.iogpu.wired_lwm_mb | 0 |
| debug.iogpu.dynamic_lwm | 1 |
| debug.iogpu.wired_limit | 0 |
| debug.iogpu.metal4_disable_async_mapping | 0 |
| debug.didevice_cache_size_default | 33,554,432 (32MB) |

## 11. UserClient clientMemoryForType Overrides (Shared Memory Providers)

Classes that override `clientMemoryForType` are the kernel-side shared memory providers — they create IOMemoryDescriptor objects that get mapped into userspace via IOConnectMapMemory64. Total: **45 unique classes** across both kernel collections.

### BootKernelExtensions.kc (18 implementations — in-kernel, always loaded)

| Class | Category | Notes |
|---|---|---|
| IOUserUserClient | DriverKit proxy | Bridges DriverKit CopyClientMemoryForType |
| AppleActuatorDeviceUserClient | Haptics | Taptic engine shared memory |
| AIDLoggerUserClient | Diagnostics | Apple Intelligence diagnostics logger |
| AppleMultitouchDeviceUserClient | HID/Input | Trackpad shared memory + createDataQueue() |
| AppleSmartBatteryUserClient | Power | Battery status shared memory |
| IO80211APIUserClient | WiFi | WiFi API shared memory |
| IOBluetoothHCIUserClient | Bluetooth | Has custom IOBluetoothDataQueue with withClientBuffer() |
| IOHIDUserClient | HID | Legacy HID shared memory |
| IOHIDLibUserClient | HID | HID library shared memory (+ gated variant) |
| IOFastPathUserClient | Audio (SPU) | Audio fastpath shared memory (+ gated variant) |
| IOHIDEventSystemUserClient | HID | Event system shared memory (+ gated variant) |
| IOHIDEventServiceUserClient | HID | Per-service event shared memory (+ gated variant) |
| IOHIDEventServiceFastPathUserClient | HID | Fast path HID events |
| IOHIDResourceDeviceUserClient | HID | Virtual HID device shared memory (+ gated variant) |
| IOReportUserClient | Diagnostics | System reporting shared memory |
| AppleUSBHostFrameworkClient | USB | USB host framework shared memory |
| AppleUSBHostInterfaceUserClient | USB | USB interface shared memory |
| CCLogPipeUserClient | Logging | CoreCapture log pipe shared memory |

### SystemKernelExtensions.kc (28 implementations — loaded on demand)

| Class | Category | Notes |
|---|---|---|
| IOAccelContext2 | GPU | **Primary GPU context shared memory** — data buffers, sideband buffers, surfaces |
| AMDRadeonX4000_AMDAccelCPContext | GPU (AMD) | AMD GPU command processor (not active on A18) |
| AMDRadeonX4000_AMDAccelVideoContext | GPU (AMD) | AMD video context (not active on A18) |
| AMDRadeonX5000_AMDAccelCPContext | GPU (AMD) | AMD GPU command processor (not active on A18) |
| AMDRadeonX5000_AMDAccelVideoContext | GPU (AMD) | AMD video context (not active on A18) |
| AMDRadeonX6000_AMDAccelCPContext | GPU (AMD) | AMD GPU command processor (not active on A18) |
| AMDRadeonX6000_AMDAccelVideoContext | GPU (AMD) | AMD video context (not active on A18) |
| AppleCIOMeshConfigUserClient | Thunderbolt | CIO mesh configuration shared memory |
| AppleRSMChannelServerClient | RSM | Remote system management shared memory |
| AppleThunderboltEDMSinkUserClient | Thunderbolt | EDM sink shared memory |
| BridgeAudioCommunicationUserClient | Audio (Bridge) | T2-bridge audio communication |
| BridgeAudioControllerUserClient | Audio (Bridge) | T2-bridge audio controller |
| IOAudioEngineUserClient | Audio | **Audio engine shared memory** — audio buffers |
| IOFramebufferUserClient | Display | Framebuffer shared memory |
| IOFramebufferSharedUserClient | Display | **Shared framebuffer** — directly exposed |
| IOStreamUserClient | Streaming | Stream shared memory (+ gated variant) |
| IOAVBStreamCaptureUserClient | AVB | Audio/Video Bridging stream capture |
| IOAVBTimeSyncCaptureUserClient | AVB | AVB time sync capture |
| IOAVB1722ApplicationControlServiceUserClient | AVB | IEEE 1722 AVB control |
| IOAVBInputStream | AVB | AVB input stream |
| IOAVBOutputStream | AVB | AVB output stream |
| IOAVBInputUserSpaceStream | AVB | AVB userspace input stream |
| IOAVBOutputUserSpaceStream | AVB | AVB userspace output stream |
| IOAVBInputUserSpaceStreamUserClient | AVB | AVB userspace input client |
| IOAVBRealtimeReceiveQueueUserClient | AVB | AVB realtime receive queue |
| IOAVBOutputUserSpaceStreamUserClient | AVB | AVB userspace output client |
| TSNCIStreamCaptureUserClient | TSN | Time-Sensitive Networking stream capture |
| TSNCITimeSyncCaptureUserClient | TSN | TSN time sync capture |

### Active on A18 Pro (filtering out AMD/x86-only classes)

The following **31 classes** are relevant to the A18 Pro attack surface:
- **GPU**: IOAccelContext2 (primary Apple Silicon GPU shared memory)
- **HID (7 classes)**: IOHIDUserClient, IOHIDLibUserClient, IOFastPathUserClient, IOHIDEventSystemUserClient, IOHIDEventServiceUserClient, IOHIDEventServiceFastPathUserClient, IOHIDResourceDeviceUserClient
- **Audio (3 classes)**: IOFastPathUserClient (SPU), IOAudioEngineUserClient, BridgeAudioCommunicationUserClient
- **WiFi/BT (2 classes)**: IO80211APIUserClient, IOBluetoothHCIUserClient
- **Display (2 classes)**: IOFramebufferUserClient, IOFramebufferSharedUserClient
- **Input (2 classes)**: AppleMultitouchDeviceUserClient, AppleActuatorDeviceUserClient
- **USB (2 classes)**: AppleUSBHostFrameworkClient, AppleUSBHostInterfaceUserClient
- **Diagnostics (3 classes)**: IOReportUserClient, AIDLoggerUserClient, CCLogPipeUserClient
- **Thunderbolt (2 classes)**: AppleCIOMeshConfigUserClient, AppleThunderboltEDMSinkUserClient
- **AVB/TSN (10 classes)**: IOAVBInputStream, IOAVBOutputStream, etc.
- **DriverKit proxy**: IOUserUserClient
- **Power**: AppleSmartBatteryUserClient
- **Streaming**: IOStreamUserClient
- **RSM**: AppleRSMChannelServerClient

## 12. Custom DataQueue Implementations

Beyond standard IOSharedDataQueue, several drivers implement custom shared memory queues:

### IOBluetoothDataQueue
- Custom subclass with `withClientBuffer(address, size, task*)` — maps user-provided memory into kernel
- Has `freeSpaceInQueue()`, `numberOfFreeBlocks()` — complex queue management
- User-controlled buffer address + size is a high-risk pattern

### IOCircularDataQueue (kernel C API)
- C-style circular data queue with cursor-based access
- Functions: Create, Destroy, Enqueue, CopyMemoryDescriptor, CopyCurrent/Next/Previous/Latest
- Cursor operations: Reset, MoveNext, MovePrevious, ResetLatest
- Used by HID subsystem and CoreCapture

### AppleMultitouchDeviceUserClient::createDataQueue()
- Creates a dedicated DataQueue for multitouch event delivery
- Shared between kernel trackpad driver and userspace multitouch framework

### AppleSunriseBluetooth IPC Shared Ring Buffer
- DriverKit extension with `getIPCSharedRingBufferMap()` / `setIPCSharedRingBufferMap(IOMemoryMap*)`
- MediaTek MT7932 Bluetooth IPC channel
- Uses IOBufferMemoryDescriptor::Create for DMA allocations
- `btmtk_allocate_dev_memory` / `btmtk_free_dev_memory` for device memory management

### AppleSunriseWLAN (WiFi) Memory
- Global buffer pools (`gBufferPools`, `gIOBuffer`, `gMemoryInitialized`)
- Skywalk integration with `dequeue_rx` function
- IODataQueueDispatchSource for CommonRxSubmissionQueue data availability
- Firmware-to-host TX status mapping (`kFirmwareToHostTxStatusMap`)

## 13. DriverKit Extensions with Shared Memory

| Extension | Memory Symbols | Key Patterns |
|---|---|---|
| AppleSunriseBluetooth (32 syms) | IPC shared ring buffer, DMA, device memory | BT coprocessor communication |
| AppleBCMWLAN (368 syms) | DART-mapped memory, chip memory class, reporter memory | Legacy Broadcom WiFi (not active on A18) |
| AppleEthernetE1000 (22 syms) | IODataQueueDispatchSource, IOBufferMemoryDescriptor | Ethernet NIC DMA |
| AppleEthernetIXGBE (22 syms) | IODataQueueDispatchSource, IOBufferMemoryDescriptor | 10GbE NIC DMA |
| AppleEthernetIXL (24 syms) | DMA allocation, IODataQueueDispatchSource | Intel XL710 NIC |
| AppleEthernetMLX5 (20 syms) | IODataQueueDispatchSource, IOBufferMemoryDescriptor | Mellanox NIC |
| AppleUserHIDDrivers (12 syms) | IOMemoryDescriptor for HID reports | HID report delivery |
| Apple16X50PCI (14 syms) | PCI MMIO read/write, DMA, IOUserSerial | Serial port MMIO |
| AppleUserECM (12 syms) | IOMemoryDescriptor::Map, IODataQueueDispatchSource, USB pipe | USB Ethernet |
| XboxGamepad (71 syms) | IOMemoryMap, USB pipe IO, HID report memory | Xbox controller (3rd party) |
| USB Serial (FTDI/PLCOM/SLCOM/CHCOM) | IOBufferMemoryDescriptor, IOUserSerial | USB-serial adapters |

## 14. IOKit Kernel Memory Infrastructure

### IOBufferMemoryDescriptor (kernel-allocated shared buffers)
Key creation methods:
- `Create(options, capacity, alignment)` — DriverKit API
- `withOptions(options, capacity, alignment)` — kext API
- `withCapacity(capacity, direction, contiguous)` — simplified
- `inTaskWithPhysicalMask(task, options, physicalMask, capacity)` — DMA-safe
- `inTaskWithGuardPages(task, options, capacity)` — guard-page protected
- `getBytesNoCopy()` — direct kernel virtual address access

### IOMemoryDescriptor Mapping
- `CreateMapping(options, address, offset, length, alignment, map**)` — DriverKit
- `createMappingInTask(task, address, options, offset, length)` — kext API
- `IOUserClient::mapClientMemory64(type, task, options, address)` — user-facing

### IODataQueue / IOSharedDataQueue (notification queues)
- `IODataQueue::withCapacity(size)` / `withEntries(count, entrySize)`
- `IODataQueue::getMemoryDescriptor()` — returns mappable descriptor
- `IODataQueue::enqueue(data, size)` / `setNotificationPort(port)`
- `IOSharedDataQueue` extends with `peek()`, `dequeue()`, `getQueueSize()`/`setQueueSize()`

### IODataQueueDispatchSource (DriverKit async queues)
- `SendDataAvailable()` — notify userspace
- `EnqueueWithCoalesce(size, canDrop, callback)` — coalescing enqueue
- `SetDataAvailableHandler(action)` — register handler
- `IsDataAvailable()` / `CanEnqueueData(size)` — status checks

## Security-Relevant Observations

### High Priority Attack Surfaces

1. **IOSurfaceRoot (47 clients, no entitlements required)** — Any process can create shared GPU memory surfaces. This is the #1 target for shared memory attacks. Historical CVEs include IOSurface use-after-free and type confusion bugs.

2. **GPU Shared Region (128MB + 4MB L2)** — Large shared memory region between GPU and AP. The `uat-enforce-gpu-carveout=0` setting means GPU carveout enforcement is disabled, potentially allowing GPU-mediated memory access beyond intended boundaries.

3. **IOAccelContext2 (GPU context shared memory)** — The primary Apple Silicon GPU shared memory provider. Exposes data buffers, sideband buffers, surfaces, and memory maps. Complex interface with `processDataBuffers`, `processSidebandBuffer`, `compactCurrentMappings`, `compactCurrentVidMemory`.

4. **IOBluetoothHCIUserClient + IOBluetoothDataQueue** — Bluetooth shared memory uses a custom DataQueue with `withClientBuffer(address, size, task*)` that maps user-provided memory into the kernel. User-controlled address + size is a classic attack pattern. The MediaTek MT7932 Bluetooth stack (AppleSunriseBluetooth.dext) adds an IPC shared ring buffer layer.

5. **HID subsystem (7 clientMemoryForType classes)** — The HID stack is the most prolific shared memory provider with 7 separate UserClient classes exposing memory. IOHIDLibUserClient, IOHIDEventServiceUserClient, IOHIDEventSystemUserClient all have "gated" variants suggesting concurrency-sensitive shared memory access. IOFastPathUserClient provides low-latency shared memory for audio/sensor data.

6. **Skywalk DataQueues (4 interfaces, ~20 queues)** — Kernel-userspace shared memory queues for networking. DataQueue corruption could enable kernel memory corruption.

7. **Audio Shared DART Proxy** — Cross-domain shared memory between AP and audio coprocessor via Exclave framework. The DART mapper is a privilege boundary.

8. **SEP Shared Memory Channel** — Single shared memory channel to Secure Enclave. Compromise here could affect key storage, biometrics.

9. **Coprocessor __SHARED segments** — Multiple coprocessors expose shared data segments. The one with 7 segments (including 4 "unknown") warrants investigation.

10. **CoreAnalytics SharedDataQueue** — Kernel-to-user data queue that can overflow (tracks "full, retry" events). Size is only 16,332 bytes.

11. **~2,613 IOGPUBufferMemoryDescriptors** — Massive number of GPU buffer descriptors that are potentially mappable to userspace.

12. **IO80211APIUserClient (WiFi shared memory)** — WiFi API exposes shared memory via clientMemoryForType. The AppleSunriseWLAN dext has global buffer pools and firmware-to-host mappings.

### Key Findings

**No entitlement gating on IOSurface:** All 47 IOSurfaceRootUserClient instances show `IOUserClientEntitlements = No`. Any process can create shared memory regions.

**Only base IOUserClient has clientMemoryForType in the kernel proper:** No kext-specific overrides exist in the main kernel binary. All 45 overrides are in the kernel collections (BootKC and SystemKC), meaning they are in loadable kexts.

**No CopyClientMemoryForType overrides found:** Only the base IOUserClient implementation exists. DriverKit extensions use the IOUserUserClient proxy to bridge memory, meaning all DriverKit shared memory flows through a single chokepoint.

**IOBluetoothDataQueue::withClientBuffer is a high-risk pattern:** It takes a user-provided virtual address and size, then maps that memory range into kernel context. This is the inverse of the normal pattern (kernel creates, user maps) and historically prone to validation bugs.

**"Gated" variants indicate race conditions were a concern:** IOHIDLibUserClient, IOHIDEventServiceUserClient, IOHIDEventSystemUserClient, IOHIDResourceDeviceUserClient, IOFastPathUserClient, and IOStreamUserClient all have `clientMemoryForTypeGated` methods, indicating the ungated path required serialization fixes — prior versions may have had TOCTOU bugs.

### 96 Total IOUserClientClass Values in Registry
The IOKit registry contains 96 unique IOUserClientClass entries. Of these, 31 classes (32%) implement clientMemoryForType, making shared memory exposure a common pattern. The remaining 65 UserClients use only external methods (scalar/struct I/O) without direct memory mapping.
