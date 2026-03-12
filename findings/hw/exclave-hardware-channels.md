# Exclave Hardware Communication Channels — A18 Pro (t8140)

**Date:** 2026-03-12
**Target:** MacBook Neo (Mac17,5), macOS 26.3 Tahoe (25D2140)

## Summary

The Exclave subsystem on the A18 Pro communicates with multiple coprocessors (AOP, AOP2, DCP, SEP, ISP, ANE) through dedicated mailbox channels, each backed by DART IOMMU mappers. The kernel exposes these through `IOExclaveProxy`-tagged IOKit drivers using Tightbeam IPC. There are **15 registered exclave services** and **10 dedicated DART mapper regions** for exclave isolation.

## 1. Loaded Exclave Kexts

| Bundle ID | Version | Load Address | Size | Notes |
|---|---|---|---|---|
| `com.apple.driver.ExclavesAudioKext` | 300.59 | 0xfffffe0007724de0 | 0x3dbd | 5 deps, audio proxy driver |
| `com.apple.driver.ExclaveSEPManagerProxy` | 1 | 0xfffffe0007723e20 | 0xfb3 | SEP-Exclave bridge |
| `com.apple.ExclaveKextClient` | 1.0.0 | 0xfffffe00077230c0 | 0xd58 | Example/test kext client |
| `com.apple.driver.SecureRTBuddyProxy` | 1.0.0 | 0xfffffe0007af0b60 | 0x1878 | Secure coprocessor mailbox proxy |

All kexts are codeless bundles — binaries are compiled into the kernel collection (BootKernelExtensions.kc / SystemKernelExtensions.kc).

## 2. Exclave Mailbox Channels

### 2.1 AOP Exclave Mailbox (`aop-exclave-mailbox`)
- **Device Tree Node:** `aop-exclave-mailbox@50E7C000`
- **Role:** `AOP-EXCLAVE`
- **Compatible:** `iop,secure-rtbuddy-proxy`
- **MMIO Region:** `reg = <00c06750030000000040000000000000>` (16KB at phys ~0x350E7C000)
- **Interrupts:** IRQ 0x18d, 0x18a (2 interrupt lines)
- **Exclave Service:** `com.apple.service.SecureRTBuddyAOP`
- **EDK Service:** `com.apple.service.SecureRTBuddyAOP_EDK`
- **IOKit Driver:** `SecureRTBuddyProxy(AOP-EXCLAVE)` — IOExclaveProxy=Yes
- **DART Mapper:** `mapper-exclave-aop@1` (SID 1 on dart-aop)
- **Claims wake:** Yes (`claim-wake` property present)

### 2.2 AOP2 Exclave Mailbox (`aop2-exclave-mailbox`)
- **Device Tree Node:** `aop2-exclave-mailbox@51E7C000`
- **Role:** `AOP2-EXCLAVE`
- **Compatible:** `iop,secure-rtbuddy-proxy`
- **MMIO Region:** `reg = <00c06751030000000040000000000000>` (16KB at phys ~0x351E7C000)
- **Interrupts:** IRQ 0x195, 0x192
- **Exclave Service:** `com.apple.service.SecureRTBuddyAOP2`
- **EDK Service:** `com.apple.service.SecureRTBuddyAOP2_EDK`
- **IOKit Driver:** `SecureRTBuddyProxy(AOP2-EXCLAVE)` — IOExclaveProxy=Yes
- **DART Mapper:** `mapper-exclave-aop2@11` (SID 0x11 on dart-aop)
- **Claims wake with endpoint flags:** `3000000004000000` (endpoints 3 and 4)

### 2.3 DCP Exclave Mailbox (`dcp-exclave-mailbox`)
- **Device Tree Node:** `dcp-exclave-mailbox@52E7C000`
- **Role:** `DCP-EXCLAVE`
- **Compatible:** `iop,secure-rtbuddy-proxy`
- **MMIO Region:** `reg = <00c0e752040000000040000000000000>` (16KB at phys ~0x452E7C000)
- **Interrupts:** IRQ 0x2ae, 0x2ab
- **Exclave Service:** `com.apple.service.SecureRTBuddyDCP`
- **EDK Service:** `com.apple.service.SecureRTBuddyDCP_EDK`
- **IOKit Driver:** `SecureRTBuddyProxy(DCP-EXCLAVE)` — IOExclaveProxy=Yes
- **DART Mapper:** `mapper-dcp-exclave@18` (SID 0x18 on dart-dcp)
- **IOMMU parent:** phandle 0xc2

### 2.4 DCP Exclave IOReporting (`dcp-exclave-ioreporting`)
- **Compatible:** `iop,secure-rtbuddy-ioreporting`
- **Role:** `DCP-EXCLAVE`
- **Exclave Endpoint ID:** 0x4e (78)
- **IOKit Driver:** `SecureRTBuddyIOReporting(DCP-EXCLAVE)` — IOExclaveProxy=Yes
- **Note:** Separate reporting channel, not a mailbox — uses endpoint protocol

### 2.5 ESM — Exclave SEP Manager (`esm@C267C000`)
- **Compatible:** `iop,exclave-sep-manager`
- **MMIO Region:** 16KB at address 20709883904 (0x4D267C000)
- **Interrupts:** IRQ 0x15e, 0x15b
- **Exclave Service:** `com.apple.service.ExclaveSEPManager`
- **EDK Service:** `com.apple.service.ExclaveSEPManager_EDK`
- **IOKit Driver:** `ExclaveSEPManagerProxy` — IOExclaveProxy=Yes
- **DART Mapper:** `mapper-sep-exclave@2` (SID 2 on dart-sep)
- **Power States:** 2 states (on/off), currently powered on

## 3. Exclave Services (Device Tree)

15 exclave services registered in device tree:

| Service | Domain | EDK Service |
|---|---|---|
| `com.apple.service.SecureRTBuddyAOP` | AOP coprocessor | `..._EDK` |
| `com.apple.service.SecureRTBuddyAOP2` | AOP2 coprocessor | `..._EDK` |
| `com.apple.service.SecureRTBuddyDCP` | DCP display | `..._EDK` |
| `com.apple.service.ExclaveSEPManager` | SEP | `..._EDK` |
| `com.apple.service.ISPEngine` | ISP camera | `..._EDK` |
| `com.apple.service.ANEExclave` | Neural Engine | `..._EDK` |
| `com.apple.service.AudioDriver` | Audio | `..._EDK` |
| `com.apple.service.AudioDriverLPMic` | Low-power mic | `..._EDK` |
| `com.apple.service.AudioDriverVT` | Voice Trigger | `..._EDK` |
| `com.apple.service.AudioSharedDARTMapper` | Audio DART | `..._EDK` |
| `com.apple.service.HPMicAudioDriver` | HP mic audio | `..._EDK` |
| `com.apple.service.EXBrightCore` | Display brightness | `..._EDK` |
| `com.apple.service.EXDisplayPipeDriver_xnuproxy` | Display pipe | `..._EDK_xnuproxy` |
| `com.apple.service.HelloDrivers` | Hello/FaceID | N/A |
| `com.apple.service.XSPMIQueue` | SPMI bus | `..._EDK` |

Plus `com.apple.service.ExclaveDriverKit` (EDK-only, no xnu-side service).

## 4. Exclave DART Mapper Regions

10 dedicated DART mapper streams for exclave isolation:

| Mapper Name | DART Parent | SID | Cache Config |
|---|---|---|---|
| `mapper-exclave-aop@1` | dart-aop | 1 | Default |
| `mapper-exclave-aop2@11` | dart-aop | 0x11 | Default |
| `mapper-dcp-exclave@18` | dart-dcp | 0x18 | Default |
| `mapper-dcpext0-exclave@18` | dart-dcpext0 | 0x18 | Default |
| `mapper-sep-exclave@2` | dart-sep | 2 | Default |
| `mapper-isp-epipe0-exclave@4` | dart-isp | 4 | TTL=3000, size=256KB |
| `mapper-isp-epipe1-exclave@5` | dart-isp | 5 | TTL=3000, size=256KB |
| `mapper-isp-piodma0-exclave@8` | dart-isp | 8 | varies |
| `mapper-isp-piodma1-exclave@9` | dart-isp | 9 | varies |
| `mapper-isp-exclave-secure1` | dart-isp | varies | varies |

**Key Observation:** Each exclave mailbox channel gets its own DART SID, providing hardware-enforced memory isolation between the exclave and the coprocessor. The ISP has the most complex exclave DART setup with 5 separate mapper streams.

## 5. ISP Exclave Proxies

### `isp-exclave-proxy`
- **Compatible:** `isp,isp-exclave-proxy`
- **Exclave Service:** `com.apple.service.ISPEngine`
- **IOKit Driver:** `IOExclaveProxy` (generic, not ISP-specific)
- **No MMIO** — purely IPC-based proxy

### `isp-exclave-s-proxy@61800000`
- **MMIO Regions:** 3 regions totaling ~280KB at phys 0x361800000
- **No exclave-service** — appears to be the secure/hardware-side proxy
- **`exclave-assigned`** = empty (managed by exclave domain)

## 6. EIC — Exclave Indicator Controller

The `eic` node (Exclave Indicator Controller) manages hardware indicators that must be controlled from the exclave domain:

- **Node:** `eic` (child of arm-io)
- **MMIO regions:**
  - `mmio-ps` (power state): 128KB at 0x340700000
  - `mmio-wd-isp` (ISP watchdog): 32KB at 0x34863B500
  - `mmio-gpio`: 16KB at 0x35A000000
  - `mmio-gltb`: 16KB at 0x3482A8000
  - `mmio-wd-e`: 16KB at 0x3482B0000
- **MIL (Mandatory Indicator Light):** `mil = <ffffffff>` (all bits set = all indicators)
- **`exclave-assigned`** = yes

**Security Note:** The EIC enforces that camera/microphone indicator lights can only be controlled from the exclave domain, preventing kernel-level spoofing of privacy indicators.

## 7. Other Exclave Nodes

### `siri-exclave-timebase`
- Provides timebase synchronization for Siri in the exclave domain

### `hib-exclave-watchdog`
- Hibernation watchdog managed by exclave for secure sleep/wake

### `exclaves-test`
- Test node matched by `ExclaveKextClient` kext
- Has `AppleExclaveExampleKextUserClient` — exposes UserClient to userspace
- External methods available including `keventAsyncSignalMethod`

## 8. Kernel Exclave API (from Boot KC symbols)

Core kernel functions:
- `_exclaves_endpoint_call` — primary exclave IPC entry point
- `_exclaves_allocate_ipc_buffer` / `_exclaves_free_ipc_buffer` / `_exclaves_get_ipc_buffer`
- `_exclaves_register_upcall_handler` / `_exclaves_call_upcall_handler`
- `_exclaves_sensor_start` / `_exclaves_sensor_stop` / `_exclaves_sensor_status`
- `_exclaves_boot_supported` / `_exclaves_get_boot_stage` / `_exclaves_get_status`
- `__exclaves_ctl_trap` — Mach trap for userspace exclave control
- `_vfs_exclave_fs_*` — 16 VFS operations for exclave filesystem access

IOService exclave methods:
- `exclaveStart` / `exclaveEndpoint`
- `exclaveRegisterInterrupt` / `exclaveRemoveInterrupt` / `exclaveEnableInterrupt`
- `exclaveRegisterTimer` / `exclaveRemoveTimer` / `exclaveEnableTimer` / `exclaveTimerSetTimeout` / `exclaveTimerCancelTimeout`
- `exclaveAsyncNotificationRegister` / `exclaveAsyncNotificationSignal`
- `exclaveRegisterANEUpcallSetPowerState` / `exclaveRegisterANEUpcallWorkSubmit` / `exclaveRegisterANEUpcallWorkBegin` / `exclaveRegisterANEUpcallWorkEnd`

## 9. ExclaveSEPManagerProxy Interface (from SystemKC symbols)

The SEP-Exclave bridge exposes these Tightbeam RPC interfaces:

**ExclaveSEPManagerProxyInterface:**
- `outboxnotemptyinterrupt` — SEP outbox notification handler
- `mapoolbuffers` / `unmapoolbuffers` — OOL (out-of-line) buffer DART mapping
- `initiatepowertransition` / `completepowertransition` — power state management
- `_init` — initialization

**ExclaveSEPTestClientProxyInterface:**
- `sep_exclaves_test` — SEP-Exclave test RPC
- `_init`

**Power Management:**
- Has `setMapperState(IOMapper*, bool)` — enables/disables DART mapper during power transitions
- 2 power states managed through gated command gate

## 10. Active IOKit Class Instances

From IORegistry diagnostics, active Exclave-related instances:

| Class | Count |
|---|---|
| `ExclavesAudioProxyEndpoint` | 3 |
| `ExclavesAudioProxyInputStreamDriverTightbeam` | 2 |
| `ExclavesAudioProxyInputStreamDriverInterface` | 1 |
| `ExclaveSEPManagerProxy` | 1 |
| `ExclavesAudioProxyDebugInterface` | 0 (registered, not instantiated) |
| `ExclavesAudioProxyDebugTightbeam` | 0 (registered, not instantiated) |

## 11. Attack Surface Assessment

### High Priority
1. **ExclaveSEPManagerProxy OOL buffer mapping** — `mapoolbuffers`/`unmapoolbuffers` manage DART mappings. Bugs here could allow mapping SEP memory into attacker-controlled address space.
2. **`__exclaves_ctl_trap`** — Mach trap exposed to userspace. Entry point for exclave operations from user processes.
3. **ExclaveKextClient UserClient** — `AppleExclaveExampleKextUserClient` with `externalMethod` dispatch and `keventAsyncSignalMethod`. Test/example kext shipped in production.
4. **VFS exclave filesystem** — 16 VFS operations bridging xnu filesystem to exclave domain. Path traversal or TOCTOU bugs could compromise exclave storage.

### Medium Priority
5. **DART mapper SID isolation** — 10 exclave DART streams. Verify SIDs cannot be remapped by kernel-side drivers.
6. **SecureRTBuddyProxy mailbox** — 3 instances (AOP, AOP2, DCP). Each manages interrupt-driven communication with different coprocessors.
7. **ISP exclave proxy** — 5 DART mapper streams for camera pipeline. Complex multi-stream setup increases attack surface.
8. **ANE exclave upcalls** — 4 upcall registration methods for neural engine power and work management.

### Lower Priority
9. **Audio Tightbeam proxy** — 3 endpoints with 2 input stream tightbeam channels. Debug interfaces exist but have 0 instances.
10. **EIC indicator controller** — Hardware-enforced, primarily a defense mechanism rather than an attack surface.
