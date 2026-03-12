# Shared Memory Regions — A18 Pro (MacBook Neo)

**Date:** 2026-03-12
**Target:** MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26.3.2 (25D2140)
**Phase:** 3.2 Internal Boundaries

## Summary

The A18 Pro has **7 distinct shared memory categories** spanning hardware carveouts, coprocessor IPC, IOKit kernel-userspace mappings, GPU regions, networking queues, and OS-level mechanisms. We identified **45 kernel classes** that expose shared memory to userspace via `clientMemoryForType`, **104 DART carveouts** totaling ~14GB of reserved address space, a **128MB GPU shared region** with carveout enforcement disabled, and **52 IOSurface clients** requiring no entitlements. The most security-critical findings are the IOBluetoothDataQueue reverse-mapping pattern, the MTP/DCP shared firmware base address, and 13 DARTs lacking hardware address protection filters.

## 1. Hardware Memory Layout

### DRAM Configuration
- **Base:** `0x10000000000` (1 TB physical)
- **Size:** 8 GB (`0x200000000`)
- **End:** `0x10200000000`
- **Page size:** 16K (arm64 standard)

### TrustZone (TZ0)
- **Size:** 32.6 MB (`0x2098000`)
- **Location:** Top of DRAM
- **tz0-size-set:** 1 (iBoot explicitly configured)
- **DARTs with TZ access:** Only dart-dcp (ID 8, 29 SIDs) and dart-usb (ID 7, 29 SIDs) have `inclusive-tz-range`

### DAPF (Hardware Address Filters)
- **8 of 21 DARTs** have DAPF hardware filters: dart-aop, dart-pmp, dart-mtp, dart-usb, dart-dcp, dart-dcpext0, dart-ave, dart-isp, dart-ane
- **13 DARTs lack DAPF** — rely solely on page table enforcement (dart-sep, dart-sio, dart-rsm, dart-scaler, dart-jpeg*, dart-avd, dart-apr, dart-dispgrt, dart-apcie0)
- dart-dcp has the most complex DAPF config (~22 range entries)

## 2. Carveout Memory Map (104 Regions)

### Major Carveouts

| Region | Base | Size | Purpose |
|--------|------|------|---------|
| 102 | 0xff00000000 | 4.0 GB | PCIe aperture (WiFi MT7932, NVMe BARs) |
| 24 | 0x10003448000 | 7.6 GB | Main OS memory pool |
| 45 | 0x10004000000 | 512 MB | GPU carveout |
| 46 | 0x10024000000 | 480 MB | GPU/display buffer |
| 48 | 0x10042100000 | 512 MB | Framebuffer / display pipeline |
| 186 | 0x10062400000 | 256 MB | ISP camera buffer pool |
| 167 | 0x10074004000 | 124 MB | ANE working memory |
| 14 | 0x101eb4b8000 | 87.3 MB | Firmware staging area |
| 4 | (top of DRAM) | 32.6 MB | TZ0 / SEP (matches tz0-size exactly) |
| 74 | (high DRAM) | 12 MB | DCP firmware |
| 57 | (high DRAM) | 12 MB | PRAM (persistent storage) |

### GPU Carveout Status
- **`uat-enforce-gpu-carveout = 0`** — GPU carveout enforcement is DISABLED
- Total GPU reserved: ~1.5 GB across regions 45+46+48
- `pte-remap-carveout-only` present on ISP/video codec nodes

## 3. Coprocessor Shared Memory

### GPU Shared Region (Largest)
- `gfx-shared-region-base` = `0x101fff380000000` — 128 MB
- `gfx-shared-l2-region-base` = `0x101fff340000000` — 4 MB
- Mapped between GPU firmware and Application Processor
- ~2,613 IOGPUBufferMemoryDescriptor instances active
- 45 IOGPUClientSharedMachine instances (cross-process GPU sharing)

### Coprocessor Firmware Base Addresses

| Coprocessor | Firmware Base | Size | Notes |
|------------|--------------|------|-------|
| AOP | 0x100019c0000 | 2.6 MB | Always-on audio/sensor |
| AOP2 | 0x300500000 | 16 MB | **Shared SRAM with PMP** |
| PMP | 0x300500000 | 16 MB | **Shared SRAM with AOP2** |
| SEP | 0x100018f8000 | 112 KB data | Minimal exposed segments |
| SIO | 0x10000004000 | 2.1 MB | Serial I/O at DRAM start |
| SMC | 0x314c00000 | 16 MB | System management controller |
| MTP | 0x101ea7a0000 | 17.8 MB | **Shared base with DCP** |
| DCP | 0x101ea7a0000 | 17.8 MB | **Shared base with MTP** |
| DCPext | 0x101e9ac0000 | 17.8 MB | External display |
| GFX ASC | 0x1000009bc000 | 1.2 MB | GPU microcontroller |

### Shared Firmware Segments
Multiple coprocessors expose `__SHARED` and `__SHARED_DATA_RW` firmware segments:
- Standard: `__SHARED;__OS_LOG`
- Extended: `__SHARED;__SHARED_DATA_RW;__OS_LOG`
- Complex (7 segments): `__SHARED;__SHARED_DATA_RW;__OS_LOG;unknown;unknown;unknown;unknown`

### Shared Timestamps
- 16 shared timestamp channels (`#shared-timestamps = 16`) between AP and coprocessors

### SEP Shared Memory
- 1 `AppleSEPSharedMemoryChannel` instance — single shared memory interface to Secure Enclave

### Audio Shared DART Proxy
- Exclave service: `com.apple.service.AudioSharedDARTMapper`
- Cross-domain shared DART between AP and audio coprocessor via Exclave framework

### ExclaveOS Memory
- ExclaveOSIntegrityCatalog: 0.98 MB (validates all Exclave payloads)
- ExclaveOSTrustCache: 1.5 KB (code signing trust for Exclave domain)

## 4. IOKit Shared Memory Providers (45 Classes)

### clientMemoryForType Overrides — Kernel to Userspace

**Always loaded (BootKC — 18 classes):**

| Class | Category | Risk Notes |
|-------|----------|-----------|
| IOAccelContext2 | GPU | Primary GPU shared memory — data/sideband buffers, surfaces |
| IOBluetoothHCIUserClient | Bluetooth | **withClientBuffer(addr, size, task*) — user-controlled mapping** |
| IOHIDLibUserClient | HID | Gated variant for race protection |
| IOHIDEventSystemUserClient | HID | Gated variant |
| IOHIDEventServiceUserClient | HID | Gated variant |
| IOHIDEventServiceFastPathUserClient | HID | Low-latency sensor data |
| IOHIDResourceDeviceUserClient | HID | Virtual HID device |
| IOHIDUserClient | HID | Legacy |
| IOFastPathUserClient | Audio/SPU | Gated variant, low-latency |
| IO80211APIUserClient | WiFi | WiFi API shared memory |
| AppleMultitouchDeviceUserClient | Input | Creates custom DataQueue |
| AppleActuatorDeviceUserClient | Haptics | Taptic engine |
| AppleUSBHostFrameworkClient | USB | USB host |
| AppleUSBHostInterfaceUserClient | USB | USB interface |
| AppleSmartBatteryUserClient | Power | Battery status |
| IOReportUserClient | Diagnostics | System reporting |
| AIDLoggerUserClient | Diagnostics | AI diagnostics logger |
| CCLogPipeUserClient | Logging | CoreCapture log pipe |
| IOUserUserClient | DriverKit | Proxy for all DEXT shared memory |

**Loaded on demand (SystemKC — relevant to A18):**

| Class | Category |
|-------|----------|
| IOAudioEngineUserClient | Audio engine buffers |
| IOFramebufferUserClient | Display |
| IOFramebufferSharedUserClient | Shared framebuffer (directly exposed) |
| IOStreamUserClient | Streaming (gated) |
| AppleCIOMeshConfigUserClient | Thunderbolt mesh |
| AppleRSMChannelServerClient | Remote system management |
| AppleThunderboltEDMSinkUserClient | Thunderbolt EDM |
| 10 AVB/TSN classes | Audio/Video Bridging, Time-Sensitive Networking |

**32% of all 96 IOUserClientClass entries implement shared memory mapping.**

## 5. Custom DataQueue Implementations

### IOBluetoothDataQueue (HIGH RISK)
- `withClientBuffer(address, size, task*)` — maps **user-provided** memory into kernel
- Inverse of normal pattern (kernel creates, user maps)
- User-controlled address + size = classic validation bug pattern

### IOCircularDataQueue
- C-style circular queue with cursor-based access
- Used by HID subsystem and CoreCapture
- Functions: Create, Destroy, Enqueue, CopyMemoryDescriptor, CopyCurrent/Next/Previous/Latest

### AppleSunriseBluetooth IPC Ring Buffer
- DriverKit extension with `getIPCSharedRingBufferMap()` / `setIPCSharedRingBufferMap(IOMemoryMap*)`
- MediaTek MT7932 BT IPC channel
- `btmtk_allocate_dev_memory` / `btmtk_free_dev_memory` for device memory

### AppleSunriseWLAN (WiFi) Memory
- Global buffer pools (`gBufferPools`, `gIOBuffer`)
- Skywalk integration with IODataQueueDispatchSource
- Firmware-to-host TX status mapping

### Skywalk Network DataQueues
- ~20 queues across 4 interfaces (en0, ap1, awdl0, llw0)
- Each interface has TX submission (4 queues), TX completion, RX completion
- DataQueue Enqueue Errors tracked per queue

## 6. IOSurface (Cross-Process GPU Sharing)

- **52 active IOSurfaceRootUserClient instances**
- **No entitlements required** (`IOUserClientEntitlements = No`)
- Clients include: WindowServer, ANE compiler, video decoders (5 instances), Safari, WebKit, Siri, media analysis
- Primary cross-process shared memory mechanism for GPU buffers, display compositing, video codecs

## 7. OS-Level Shared Memory

### dyld Shared Cache
- Location: `/System/Cryptexes/OS/System/Library/dyld/dyld_shared_cache_arm64e`
- Size: 2.68 GB, shared (COW) across all arm64e processes
- Shared region version 3, 87K+ ASLR-slid pages
- 2 active shared regions

### System V Shared Memory
- Configured but unused: shmmax=4MB, shmmni=32, shmseg=8
- No active segments (macOS uses Mach IPC instead)

### POSIX Shared Memory
- No `/dev/shm` (Linux convention not present on macOS)
- `shm_open()` uses kernel-managed namespace

### Commpage
- Kernel-to-userspace read-only shared page at fixed address
- Provides time, CPU features, memory ordering constants
- Present in every process but not visible in vmmap

### Per-Process Shared Memory (example: Finder)
- 24 shared memory regions, 2MB virtual, 240K resident
- IOKit SM=SHM regions include read-write mappings (bidirectional kernel-userspace)
- 7 IOKit shared regions (16K each)

## 8. Security-Critical Findings

### P0: IOBluetoothDataQueue Reverse Mapping
`IOBluetoothDataQueue::withClientBuffer(address, size, task*)` takes user-provided virtual address and size, maps into kernel. This is the inverse of the normal IOKit pattern and historically prone to validation bugs (double-mapping, TOCTOU, missing bounds checks). Combined with MediaTek MT7932's `allow-any-userclient-access=true` and test-driver entitlement in production — the Bluetooth stack is the highest-priority shared memory target.

### P0: GPU Carveout Enforcement Disabled
`uat-enforce-gpu-carveout = 0` means GPU operations may not be confined to their carved-out regions. With 1.5 GB of GPU carveouts and ~2,613 active buffer descriptors, a GPU-mediated attack could potentially access memory beyond intended boundaries.

### P1: MTP/DCP Shared Firmware Base
Both Multi-Touch Processor and Display Co-Processor share firmware base `0x101ea7a0000`. A vulnerability in DCP (which processes external display data) could affect MTP (keyboard/trackpad input). DCP has `inclusive-tz-range` — it can also map TZ memory.

### P1: 13 DARTs Without DAPF
13 of 21 DARTs lack hardware address protection filters. Their isolation relies entirely on software page tables. If DART page tables can be corrupted, these coprocessors have no secondary protection.

### P1: IOSurface — 52 Clients, No Entitlements
IOSurfaceRoot is the primary cross-process shared memory mechanism with zero entitlement gating. Any process can create shared GPU memory surfaces. Historical exploitation target (use-after-free, type confusion).

### P2: ISP 256MB Buffer Pool
Camera ISP has 256 MB of reserved buffer memory. ISP processes raw sensor data before privacy controls — compromise enables silent image capture.

### P2: Skywalk DataQueues
~20 kernel-userspace shared memory queues for networking. DataQueue corruption could enable kernel memory write primitives.

### P2: "Gated" clientMemoryForType Variants
6 HID/audio/stream classes have `clientMemoryForTypeGated` methods, indicating prior race condition concerns. The ungated path may still have TOCTOU windows.

### P2: ExclaveOS Trust Cache (1.5 KB)
The Exclave code signing trust cache is only 1.5 KB — a small hardcoded allowlist. Dumping this would reveal all permitted Exclave binaries.

## 9. Attack Surface Summary

| Category | Count | Entitlement Required | Key Risk |
|----------|-------|---------------------|----------|
| IOKit shared memory classes | 45 | Varies (many: none) | Kernel-userspace boundary |
| IOSurface clients | 52 | None | Cross-process GPU memory |
| DART carveouts | 104 | N/A (hardware) | Memory isolation boundaries |
| DARTs without DAPF | 13 | N/A (hardware) | No secondary HW protection |
| DARTs with TZ access | 2 | N/A (hardware) | TrustZone boundary |
| Network DataQueues | ~20 | None (kernel internal) | Packet handling |
| Coprocessor shared segments | 10+ | N/A (firmware) | Cross-processor trust |
| GPU shared region | 132 MB | GPU client access | GPU-mediated attacks |
| GPU buffer descriptors | ~2,613 | GPU client access | Large attack surface |
| Custom DataQueues | 4 implementations | Varies | Non-standard parsing |

---
*Collected: 2026-03-12 on MacBook Neo (Mac17,5), A18 Pro (t8140), macOS 26 Tahoe 25D2140*
*Cross-references: findings/os/iokit-shared-memory.md, findings/hw/dart-iommu/carveouts-trustzones.md*
