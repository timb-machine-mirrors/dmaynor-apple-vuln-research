# _exclaves_ctl_trap Kernel Interface Analysis

**Date:** 2026-03-12
**Target:** MacBook Neo (A18 Pro / t8140), macOS 26 Tahoe (25D2140)

## Summary

`_exclaves_ctl_trap` is a Mach trap (syscall number **-0x58**, i.e., trap 88) that serves as the **sole kernel entry point** for all userspace-to-Exclave communication. Every Exclave operation -- endpoint calls, buffer management, sensor control, conclave launch, service lookup, notification, and AOE (Always-On Exclave) loops -- funnels through this single trap with an operation code in register `x1`.

## Syscall Mechanics

The trap is implemented in `/usr/lib/system/libsystem_kernel.dylib`:

```asm
__exclaves_ctl_trap:
    mov  x16, #-0x58    ; Mach trap number = 88 (negative encoding)
    svc  #0x80           ; Supervisor call to kernel
    ret
```

All wrapper functions call `__exclaves_ctl_trap` with:
- **x0**: scope/context identifier (often a Mach port or domain ID)
- **x1**: operation code (see table below)
- **x2-x7**: operation-specific arguments

## Operation Code Table (x1 register)

| Code (x1)    | Wrapper Function                          | Purpose |
|-------------|-------------------------------------------|---------|
| 0x01000000  | `exclaves_endpoint_call`                  | Call an Exclave endpoint (RPC) |
| 0x02000000  | `exclaves_outbound_buffer_create`         | Create outbound shared buffer (host -> exclave) |
| 0x02000000  | `exclaves_inbound_buffer_create`          | Create inbound shared buffer (exclave -> host), x5=2 distinguishes |
| 0x03000000  | `exclaves_inbound_buffer_copyin`          | Copy data into inbound buffer |
| 0x04000000  | `exclaves_outbound_buffer_copyout`        | Copy data from outbound buffer |
| 0x05000000  | `exclaves_boot`                           | Boot Exclave subsystem |
| 0x06000000  | `exclaves_launch_conclave`                | Launch a conclave (isolated domain) |
| 0x07000000  | `exclaves_lookup_service`                 | Look up an Exclave service by name (128-byte buffer) |
| 0x08000000  | `exclaves_audio_buffer_create`            | Create audio shared buffer |
| 0x09000000  | `exclaves_audio_buffer_copyout`           | Copy from audio buffer (also `_with_status` variant) |
| 0x0A000000  | `exclaves_sensor_create`                  | Create sensor handle |
| 0x0B000000  | `exclaves_sensor_start`                   | Start sensor |
| 0x0C000000  | `exclaves_sensor_stop`                    | Stop sensor |
| 0x0D000000  | `exclaves_sensor_status`                  | Query sensor status |
| 0x0E000000  | `exclaves_notification_create`            | Create kernel notification for Exclave events |
| 0x0F000000  | `exclaves_aoe_setup`                      | Set up Always-On Exclave |
| 0x10000000  | `exclaves_aoe_message_loop`               | Enter AOE message loop (blocking) |
| 0x11000000  | `exclaves_aoe_work_loop`                  | Enter AOE work loop (blocking) |
| 0x12000000  | `exclaves_indicator_min_on_time`          | Query indicator minimum on-time |

**Stubbed (return ENOSYS=0x2e):**
- `exclaves_named_buffer_create`
- `exclaves_named_buffer_copyin`
- `exclaves_named_buffer_copyout`

## Binaries Referencing exclaves_ctl

| Binary | Role |
|--------|------|
| `/usr/lib/system/libsystem_kernel.dylib` | Contains the trap and all wrapper functions |
| `/usr/lib/dyld` | References ExclaveKit paths for shared cache loading |

The trap is **not** called directly by userspace frameworks. Instead, macOS-side frameworks use the Tightbeam IPC layer, which eventually calls through `libsystem_kernel` wrappers.

## Tightbeam Framework (IPC Layer)

### macOS-side: `/System/Library/PrivateFrameworks/Tightbeam.framework`
- Binary lives in the **dyld shared cache** (stub framework on disk has no binary)
- Written in Swift + C
- Key C APIs (174 exported `_tb_*` symbols):

**Transport types:**
- `tb_mach_service_transport_create` / `tb_mach_client_transport_create` -- Mach-based transport
- `tb_eve_client_transport_create` -- EVE (Exclave Virtual Environment) transport
- `tb_afk_transport_create` / `tb_afk_interface_transport_create` / `tb_afk_user_transport_create` -- AFK transport
- `tb_darwin_client_transport_create` -- Darwin client transport
- `tb_unix_client_transport_create_with_endpoint` / `tb_unix_service_transport_create_with_endpoint` -- Unix transport
- `tb_delegated_service_transport_create` / `tb_delegated_client_transport_create` -- Delegated transport
- `tb_null_transport_create` -- Null transport

**Conclave management:**
- `tb_conclave_start` -- Start a conclave
- `tb_conclave_identifier_for_service` -- Map service to conclave
- `tb_conclave_endpoint_for_service` -- Map service to endpoint

**Message encoding/decoding:** Full serialization API for bool, u8/16/32/64, s8/16/32/64, f32/64, capabilities, and buffers.

**Exclave notifications:**
- `tb_exclave_notification_create` / `_destroy` / `_register` / `_unregister`

### ExclaveOS-side: `/System/Volumes/Preboot/Cryptexes/ExclaveOS/System/ExclaveKit/`
- Separate dyld shared cache: `dyld_shared_cache_arm64e`
- Has its own `Tightbeam.framework` inside the ExclaveOS shared cache
- Entry point: `tightbeam_stub` binary that calls `_tightbeamInitComponents` then parks

## ExclaveOS Shared Cache Structure

**Location:** `/System/Volumes/Preboot/Cryptexes/ExclaveOS/System/ExclaveKit/`

### Frameworks (44 public + 30 private)

**Security-relevant ExclaveOS frameworks:**
| Framework | Purpose |
|-----------|---------|
| ExclaveIndicatorControllerVariables | Secure indicator light control (camera/mic) |
| ExclaveCredentialManager | Credential storage in secure world |
| ExclaveFDRDecode | Factory Data Restore decode |
| SILManagerComponent | Secure Indicator Light management |
| StackshotDelegateComponent | Crash/stackshot delegation |
| DebugExfiltration | Debug data extraction from exclave |
| SharedMemory | Shared memory segment management |
| XnuNotifications | Notification bridge to XNU |
| TransitKit | Transit/payment functionality |

**ISP (Image Signal Processor):**
| Framework | Purpose |
|-----------|---------|
| T8140_RGB_ISP_EK_Component | A18 Pro ISP exclave component |
| T8140_ExclaveISPSharedLib_exclavekit | ISP shared library |
| T8140_CoreAAClientKit | Core Auto-Adjustment client |
| Common_ISP_EK_TBModule | Common ISP Tightbeam module |
| RGB_ISP_EK_TBModule | RGB ISP Tightbeam module |

**Audio/Voice:**
| Framework | Purpose |
|-----------|---------|
| AudioCaptureServer / AudioCaptureServerComponent | Secure audio capture |
| AudioDSP / AudioDSPGraph / AudioDSPAnalysis | Audio processing pipeline |
| CoreSpeechExclave / CoreSpeechExclaveComponent | Speech recognition |
| VoiceTriggerExclave / VoiceTriggerEventProviderExclave | "Hey Siri" detection |
| SpeakerRecognitionKit | Speaker identification |
| AdaptiveSiriVolumeServices | Siri volume adaptation |
| AOPVoiceTriggerSecure | AOP secure voice trigger |

**ML/Vision:**
| Framework | Purpose |
|-----------|---------|
| ANEExclaveServices | Apple Neural Engine exclave services |
| Espresso | ML inference engine |
| MLCompilerRuntime / MLCompilerServices | ML compilation |
| Vision | Computer vision |
| AppleCVA | Computer Vision Algorithms (FaceID models) |
| SoundAnalysis | Sound classification |

**Protogen** (project Protogen-347.40.3) is the code generation tool that produces Tightbeam service definitions (Swift sources for EXDataLoader, EXMobileAssetLoader, EXSimpleFileIO).

## ExclavesMessageQueue IPC Primitives

The shared cache exports `ExclavesMessageQueueTypes` with:
- `ExclavesMessage` -- byte array or buffer ID variants
- `WorkerRequest` -- worker count-based requests
- `SourceId` -- camera source identifiers (leftCamera, rightCamera)
- `ExclavesMessageQueueConsumer` / `ExclavesMessageQueueProducer` -- consumer/producer frameworks

## Kernel Headers

### Exclaves.h (IOKit layer)
**Path:** `/Library/Developer/CommandLineTools/SDKs/MacOSX26.2.sdk/System/Library/Frameworks/Kernel.framework/Versions/A/Headers/Exclaves/Exclaves.h`

Defines IOKit upcall interfaces from Exclave to XNU:
- `IOExclaveInterruptUpcallHandler` -- Interrupt registration/enable
- `IOExclaveTimerUpcallHandler` -- Timer operations
- `IOExclaveAsyncNotificationUpcallHandler` -- Async notification signaling
- `IOExclaveMapperOperationUpcallHandler` -- DART mapper activate/deactivate
- `IOExclaveANEUpcallHandler` -- ANE power state and work submission
- `IOExclaveLPWUpcallHandler` -- **NEW in Tahoe**: Low-Power Wake assertion management

### kcdata.h (Stackshot/Crash)
**Path:** `MacOSX26.2.sdk/usr/include/kern/kcdata.h`

Defines exclave stackshot structures:
- `thread_exclaves_info` -- Thread exclave state (SCID, flags: RPC active, upcall active, scheduler request)
- `exclave_scresult_info` -- Scheduling context result
- `exclave_ipcstackentry_info` -- IPC stack entry (ASID, thread numeric ID, invocation ID)
- `exclave_addressspace_info` -- Address space with slide info

### kdebug.h (Tracing)
- `DBG_MACH_EXCLAVES` (0x2A) -- General exclave events (SWITCH, XNUPROXY, RPC, UPCALL, BOOT_TASK)
- `DBG_MACH_EXCLAVES_SCHEDULER` (0x2B) -- Scheduler events (YIELD, SPAWNED, TERMINATED, WAIT, WAKE, etc.)

## Security-Relevant Observations

1. **Single syscall multiplexer**: All 18+ operations go through one trap. The kernel-side demux logic in `exclaves_ctl_trap()` is a high-value audit target -- any confusion between operation codes or buffer validation issues affects all operations.

2. **No entitlement gating visible at userland**: The `libsystem_kernel` wrappers have no entitlement checks. Access control must be entirely kernel-side (task credential checks in the trap handler).

3. **Blocking loops**: `exclaves_aoe_message_loop` (0x10000000) and `exclaves_aoe_work_loop` (0x11000000) are blocking syscalls that enter kernel event loops. These are used by `alwaysonexclavesd` (running as root, unsandboxed).

4. **128-byte service name buffers**: `exclaves_lookup_service` copies a 128-byte (0x80) name buffer from userspace. Buffer handling here is a parsing target.

5. **Shared memory buffer lifecycle**: Create/copyin/copyout operations for inbound, outbound, audio, and named buffers. The kernel must maintain buffer state and validate copy operations -- classic shared memory attack surface.

6. **Named buffers stubbed out**: `exclaves_named_buffer_*` return ENOSYS (0x2e), suggesting this API was removed or not yet enabled on this platform.

7. **Tahoe-new LPW upcalls**: The `IOExclaveLPWUpcallHandler` for Low-Power Wake assertions is new in macOS 26 vs 15.4, representing new attack surface.

8. **Protogen code generation**: Service definitions are auto-generated, meaning bugs could be systematic across all services if the generator has flaws.

9. **tightbeam_stub parks forever**: The ExclaveOS entry point (`tightbeam_stub`) calls `tightbeamInitComponents` then sleeps indefinitely -- it initializes Tightbeam services then relies on the scheduler to dispatch incoming messages.
