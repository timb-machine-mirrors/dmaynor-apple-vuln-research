# ExclaveKit/Tightbeam IPC Protocol Analysis

**Date:** 2026-03-12
**Target:** MacBook Neo (A18 Pro / t8140), macOS 26 Tahoe (25D2140)

## Summary

Tightbeam is Apple's custom IPC framework for communication between xnu (the kernel) and Exclave
components (secure isolated execution environments). There is **no ExclaveKit.framework** on disk --
the name "ExclaveKit" refers to the ExclaveKit target OS personality within Tightbeam itself
(TARGET_OS_EXCLAVEKIT). The actual framework is **Tightbeam.framework** (private), with C headers
in `/System/Library/KernelSupport/Tightbeam/` and a massive auto-generated protocol header at
`/System/Library/KernelSupport/kern/exclaves.tightbeam.h` (814KB).

## Framework Locations

| Component | Path | Notes |
|-----------|------|-------|
| Tightbeam.framework | `/System/Library/PrivateFrameworks/Tightbeam.framework` | In dyld shared cache (broken symlink on disk) |
| Tightbeam kernel headers | `/System/Library/KernelSupport/Tightbeam/` | 21 header files, full C API |
| Exclave Tightbeam protocol | `/System/Library/KernelSupport/kern/exclaves.tightbeam.h` | 814KB auto-generated, all service definitions |
| IOService Tightbeam protocol | `/System/Library/KernelSupport/Exclaves/IOService.tightbeam.h` | IOKit exclave service stubs |
| XnuProxy definitions | `/System/Library/KernelSupport/xnuproxy/exclaves.h` | Upcall handler IDs |
| ISPExclaveKitServices | `/System/Library/PrivateFrameworks/ISPExclaveKitServices.framework` | ISP exclave commands |
| AlwaysOnExclavesServices | `/System/Library/PrivateFrameworks/AlwaysOnExclavesServices.framework` | AOE Tightbeam bridge |
| CoreSpeechExclave | `/System/Library/PrivateFrameworks/CoreSpeechExclave.framework` | Siri audio proxy |

## Protocol Architecture

### Transport Types (tb_transport_type_t)
Tightbeam supports 13 transport types, enumerated in `tb_endpoint.h`:

| Transport | Value | Description |
|-----------|-------|-------------|
| TB_TRANSPORT_TYPE_NONE | 0 | Unset |
| TB_TRANSPORT_TYPE_NULL | 1 | Null/testing |
| TB_TRANSPORT_TYPE_MACH | 2 | Mach port IPC |
| TB_TRANSPORT_TYPE_CL4 | 3 | cL4 (secure microkernel IPC) |
| TB_TRANSPORT_TYPE_EVE_SINGLETON | 4 | EVE singleton |
| TB_TRANSPORT_TYPE_EVE | 5 | EVE |
| TB_TRANSPORT_TYPE_RTKIT | 6 | RTKit coprocessor IPC |
| TB_TRANSPORT_TYPE_XNU | 7 | XNU kernel IPC |
| TB_TRANSPORT_TYPE_DARWIN | 8 | Darwin userland |
| TB_TRANSPORT_TYPE_UNIX_SOCKET | 9 | Unix socket |
| TB_TRANSPORT_TYPE_DELEGATED | 10 | Delegated |
| TB_TRANSPORT_TYPE_AFK | 11 | AFK (Apple Firmware Kit) |
| TB_TRANSPORT_TYPE_DELEGATED_C | 12 | Delegated C |
| TB_TRANSPORT_TYPE_CL4_LARGE | 13 | cL4 large messages |

The cL4 transport is the primary Exclave IPC transport (secure L4 microkernel).

### Message Wire Format

Messages are serialized into a flat byte buffer with the following characteristics:

1. **Preamble**: Version byte (TB_MESSAGE_PREAMBLE_VERS_1 = 1)
2. **Selector**: 64-bit hash identifying the method being called (checked via admission tables)
3. **Payload**: Sequential encode of typed fields (no TLV, no field IDs -- positional encoding)
4. **Capabilities**: Up to TB_MAX_CAPS (4) capability slots per message (uint64_t each)

#### Message Structure (tb_message_s)
```c
struct tb_message_s {
    tb_message_state_t state;           // UNINITIALIZED/PREPARING/READY/SENT/RECEIVED/DESTRUCTED
    tb_message_disposition_t disposition; // UNSET/QUERY/REPLY
    uintptr_t owning_connection_id;
    uint64_t client_id;
    tb_message_identifier_t msg_id;
    uint64_t thread_id;
    uint64_t capabilities[4];           // TB_MAX_CAPS
    size_t num_caps;
    tb_transport_message_buffer_t transport_buffer;
};
```

#### Transport Buffer (tb_transport_message_buffer_s)
```c
struct tb_transport_message_buffer_s {
    uint8_t *payload;      // raw message bytes
    bool wrapping;         // external buffer
    size_t position;       // read/write cursor
    size_t size;           // total buffer size
    size_t reserved;       // transport-specific header space
    bool connection_owned;
    bool destructed;
    tb_transport_flags_t flags;
    tb_transport_context_t context;
    // + 48 bytes opaque data
};
```

### Serialization Primitives

All encode/decode functions are positional (cursor-based). No field tags or type markers.

**C API** (tb_message.h):
- `tb_message_encode_bool/u8/u16/u32/u64/s8/s16/s32/s64/f32/f64`
- `tb_message_decode_bool/u8/u16/u32/u64/s8/s16/s32/s64/f32/f64`
- `tb_message_encode_capability / tb_message_decode_capability`
- `tb_message_encode_buffer / tb_message_decode_buffer` (raw byte arrays)
- `tb_message_raw_encode_*` / `tb_message_raw_decode_*` (no precheck variants)

**Swift API** (Tightbeam.framework, 692 exports):
- `TightbeamEncoder` / `TightbeamDecoder` -- Swift wrappers
- `TightbeamSizingEncoder` -- dry-run encoder to compute message size before allocation
- `TightbeamEncoderProtocol` -- encode(Bool/UInt8/UInt16/UInt32/UInt64/Int8/.../Float/Double/Capability)
- `TightbeamCapabilityDecoder` -- decode capabilities from a raw buffer

### Variable-Length Arrays

Variable-length arrays use a tagged union with 3 storage modes:
```c
typedef enum {
    _V_INVALID = 0,
    _V_PACKED = 1,     // serialized inline
    _V_REFERENCE = 2,  // reference to shared buffer
    _V_UNPACKED = 3,   // heap-allocated array
} *_v_tag_s;
```

Each variable-length array type gets generated `_v_count`, `_v_visit`, `_v_assign_copy`, `_v_assign_owned` functions.

### Multipart Messages

Large messages exceeding the transport buffer are split/accumulated:
- `message_splitter.h`: Splits outgoing messages across multiple IPC sends
- `message_accumulator.h`: Reassembles incoming multipart messages
- Transport flags: `TB_TRANSPORT_FLAG_MULTIPART_MESSAGE`, `TB_TRANSPORT_FLAG_MULTIPART_MESSAGE_COMPLETE`, `TB_TRANSPORT_FLAG_MULTIPART_REPLY_POLL`

### Transport Flags
```c
TB_TRANSPORT_FLAG_NONE                    = 0
TB_TRANSPORT_FLAG_MULTIPART_MESSAGE       = 1 << 0
TB_TRANSPORT_FLAG_MULTIPART_MESSAGE_COMPLETE = 1 << 1
TB_TRANSPORT_FLAG_MULTIPART_REPLY_POLL    = 1 << 2
TB_TRANSPORT_FLAG_ERROR                   = 1 << 3
TB_TRANSPORT_FLAG_NO_REPLY                = 1 << 4
TB_TRANSPORT_FLAG_TRANSPORT_DECODED       = 1 << 5
```

### Error Codes (tb_error_t)
```c
TB_ERROR_SUCCESS = 0
TB_ERROR_COULD_NOT_SEND
TB_ERROR_MESSAGE_CREATE_FAILED
TB_ERROR_ACTIVATION_FAILED
TB_ERROR_MESSAGE_RECEIVE_FAILED
TB_ERROR_REPLY_SEND_FAILED
TB_ERROR_MESSAGE_ENCODE_FAILED
TB_ERROR_MESSAGE_DECODE_FAILED
TB_ERROR_USER_FAILURE
TB_ERROR_MESSAGE_FORWARD_FAILURE
TB_ERROR_CONFIGURATION_INVALID
TB_ERROR_SERVICE_DISABLED
TB_ERROR_ALLOCATE_FAILED
TB_ERROR_MESSAGE_DEFERRED_SEND_UNSUPPORTED
TB_ERROR_REPLY_NOT_FOUND
TB_ERROR_SELECTOR_DISALLOWED
```

### Selector Admission Control

The `tb_component.h` header reveals a **selector admission table** mechanism:
```c
struct tb_component_admission_table_s {
    const char *identifier;     // service name
    size_t count;               // number of allowed selectors
    const uint64_t *list;       // array of allowed 64-bit selector hashes
};
```
`tb_component_admission_search()` validates a selector hash against the allowed list.
This is the Tightbeam equivalent of a message filter/firewall.

### Endpoint Types (Swift TightbeamEndpoint enum)
- `.machService(String)` -- look up by Mach service name
- `.machReceive(UInt32)` / `.machSend(UInt32)` -- raw Mach port
- `.afk(UInt32)` -- AFK transport
- `.cl4(UInt)` / `.cl4Wide(UInt)` / `.cL4NonBlocking(UInt)` -- cL4 microkernel
- `.eve(Int, URL?)` / `.eveSingleton(URL)` -- EVE
- `.unixSocket(URL)` -- Unix socket
- `.delegatedClient/Service(...)` -- delegated transports
- `.darwin(Int)` -- darwin transport
- `.null` -- testing

### TightbeamBadge (Client Identity)
```swift
TightbeamBadge.Usage:
    .unknown(UInt8)
    .clientCall
    .clientAttach
    .clientDetach
```
Badges encode: usage, variant (UInt8), component (UInt16), client (UInt16), metadata (UInt16).

## Exclave Service Catalog (29 services from exclaves.tightbeam.h)

### Kernel-side Services (XNU -> Exclave, downcall)
| Module | Service | Key Methods |
|--------|---------|-------------|
| conclave_launcher | ConclaveControl | launch(), stop(reason:onHostThread:), suspend(), status() |
| conclave_launcher | ConclaveDebug | debugInfo() |
| ExclaveAudioArbiter | ExclaveAudioArbiter | copyOrZero(allowed:buffer:offset:size:...) |
| ExclaveIndicatorController | SensorRequest | start/stop/status(sensor:), tick(), getAndClearMetrics(), getMOTState() |
| ExclaveIndicatorController | SensorCopyRequest | copy(buffer:offset:size:...) |
| ExclavesMessageQueueProxy | ExclavesMessageQueueProxy | setup(serviceId:), messageDeliver(serviceId:), workerInvoke(serviceId:) |
| FrameMint | FrameMint | populate() |
| OSLogDarwin | ConfigAdmin | setTraceMode(mode:) |
| OSLogDarwin | Consumer | getLogs() |
| OSLogDarwin | RedactedConsumer | getLogs() |
| SharedMemoryBase | SegAccessBase | mappingMap/Unmap/Destroy/GetInfo/GetPhysicalAddress(es) |
| SharedMemoryBase | SegXnuAccess | createXnuMapping(perm:mapRange:), xnuAccessStatus() |
| Stackshot | Taker | runStackshot(scids:wantRawAddresses:wantAllAddressSpaces:) |
| Stackshot | RedactedTaker | initialize(), runStackshotRedacted(...) |
| StackshotPanicSetup | PanicInit | panic_init() |
| XnuProxy | Cmd | IPCContextAllocate(), IPCContextFree(context:), pmmMemUsage(), resourceInfo() |

### Exclave-side Upcalls (Exclave -> XNU)
| Module | Service | Key Methods |
|--------|---------|-------------|
| XnuUpcalls | XnuUpcalls | alloc/free, irq_register/enable/disable/remove, timer_*, mapper_*, filesystem ops, ANE ops |
| XnuUpcallsV2 | DriverUpcallsPrivate | irq*, timer*, mapper*, lockWorkloop, asyncNotificationSignal |
| XnuUpcallsV2 | MemoryUpcallsPrivate | alloc/free/alloc_ext/free_ext |
| XnuUpcallsV2 | StorageUpcallsPrivate | open/close/read/write/create/remove/readDir/root/sync/sealState |
| XnuUpcallsV2 | ANEUpcallsPrivate | aneSetPowerState, aneWorkBegin/End/Submit |
| XnuUpcallsV2 | AOEUpcallsPrivate | workAvailable(workInfo:) |
| XnuUpcallsV2 | ConclaveUpcallsPrivate | crashInfo, stop, suspend |
| XnuUpcallsV2 | NotificationUpcallsPrivate | notificationSignal(id:mask:) |
| XnuUpcallsV2 | LPWUpcallsPrivate | createPowerAssertion, releasePowerAssertion, requestRunMode |
| XnuUpcallsV2 | TestUpcallsPrivate | helloUpcall(arg:) |

### IOKit Exclave Services
| Module | Service | Key Methods |
|--------|---------|-------------|
| IOService | IOServiceProtocol | Start() |
| IOService | IOServicePrivate | StartPrivate(id:), InterruptOccurredPrivate(index:count:), TimerFiredPrivate(timerId:) |
| IOService | IOServiceConcrete | Start() |

### XnuProxy Upcall Handler IDs
```c
XNUPROXY_UPCALL_TIGHTBEAM = 0        // default tightbeamc handler
XNUPROXY_UPCALL_HELLOUPCALL = 1      // test handler
XNUPROXY_UPCALL_HELLOTIGHTBEAMUPCALL = 2 // test handler
XNUPROXY_UPCALL_TIGHTBEAM_V2 = 3     // V2 upcall handler
XNUPROXY_PMM_UPCALL_TIGHTBEAM_V2 = 4 // PMM upcalls
```

## Key Enums (Message Types)

### Filesystem Tags
```c
XNUUPCALLSV2_FSTAG__EXCLAVE = 0x651eb370b558b85d
XNUUPCALLSV2_FSTAG__SYSTEM  = 0xabe0af511dcadfb3
XNUUPCALLSV2_FSTAG__EXCLAVEMAIN = 0x8b5ea54c1f7c41c6
```

### Sync Operations
```c
XNUUPCALLSV2_SYNCOP__BARRIER = 0xbe3f1af670508dd2
XNUUPCALLSV2_SYNCOP__FULL    = 0x26d51f659e0784ca
XNUUPCALLSV2_SYNCOP__UBC     = 0x9c58a1b24da71c32
```

### Memory Page Types
```c
XNUUPCALLSV2_PAGEKIND_ROOTDOMAIN = 1
XNUUPCALLSV2_PAGEKIND_CONCLAVE   = 2

XNUUPCALLSV2_PAGEALLOCFLAGSV2_NONE           = 0
XNUUPCALLSV2_PAGEALLOCFLAGSV2_CONCLAVE       = 1 << 0
XNUUPCALLSV2_PAGEALLOCFLAGSV2_SEC_TRANSITION = 1 << 1
```

### XnuProxy Resource Types
```c
XNUPROXY_RESOURCETYPE_NONE = 0
XNUPROXY_RESOURCETYPE_CONCLAVEMANAGER = 1
XNUPROXY_RESOURCETYPE_NAMEDBUFFER = 2
// (continued in header, too large to extract fully)
```

### Stackshot Types
```c
STACKSHOT_STACKSHOTSERVERVARIANT_REDACTED = 1
STACKSHOT_STACKSHOTSERVERVARIANT_INTERNAL = 2
STACKSHOT_STACKSHOTCONSTANTS_PANICMAGIC = 0xDEADBEEF4CAFE3BE
```

## Security-Relevant Observations

### 1. Positional Encoding = No Schema Validation
The wire format uses pure positional encoding with no type tags or field IDs. If a client and
server disagree on the message schema (e.g., version skew), fields will be silently misinterpreted.
The `tb_message_precheck_encoding/decoding` functions check only that sufficient buffer space
exists, not that types are correct.

### 2. Selector-Based Admission is Hash-Only
The admission table uses 64-bit hash values for method selectors. Hash collisions would bypass
method filtering. The `tb_component_admission_search()` function does a linear scan of allowed
selector hashes.

### 3. Capability Slots are Fixed at 4
TB_MAX_CAPS = 4 is a hard compile-time limit. Capabilities are opaque uint64_t values with no
type checking at the transport layer.

### 4. Multipart Message Reassembly
The accumulator/splitter pair handles messages too large for a single IPC. Accumulator state is
tracked per-connection in a linked list. This is a common source of bugs (ordering, cancellation,
memory management during reassembly).

### 5. SharedMemoryBase Exposes Physical Addresses
The `SharedMemoryBase.SegAccessBase.mappingGetPhysicalAddress()` and
`mappingGetPhysicalAddresses()` methods can return physical addresses from the Exclave to the
kernel. Physical address disclosure is a primitive for KASLR bypass.

### 6. ISPExclaveKitServices Has Rich Command Interface
The ISP exclave framework exports 70+ command handlers covering channel start/stop,
infiltration/exfiltration, property read/write, algorithm enable, and FID (Face ID) session
management. These are C++ methods operating on `sExclaveKitIspCmdHdr` structures.

### 7. `raw_encode/decode` Variants Skip Prechecks
The `tb_message_raw_encode_*` and `tb_message_raw_decode_*` functions bypass the
`tb_message_precheck_encoding/decoding` validation. If used with incorrect sizes, they can
read/write out of bounds.

### 8. AlwaysOnExclavesServices Provides Userland Bridge
`AlwaysOnExclavesServices.Connection.service(for:as:)` allows userland daemons to obtain
Tightbeam service proxies to Exclave services. This is the primary userland -> Exclave path.

## API Version
```c
#define TB_API_VERSION 20240820
```

## Related Files
- `/System/Library/KernelSupport/Tightbeam/` -- 21 C headers (full API)
- `/System/Library/KernelSupport/kern/exclaves.tightbeam.h` -- 814KB generated protocol defs
- `/System/Library/KernelSupport/Exclaves/IOService.tightbeam.h` -- IOKit exclave stubs
- `/System/Library/KernelSupport/xnuproxy/exclaves.h` -- upcall handler enum
- `/System/Library/PrivateFrameworks/Tightbeam.framework` -- Swift/ObjC framework (692 exports)
- `/System/Library/PrivateFrameworks/ISPExclaveKitServices.framework` -- ISP commands
- `/System/Library/PrivateFrameworks/AlwaysOnExclavesServices.framework` -- userland bridge
- `/System/Library/PrivateFrameworks/CoreSpeechExclave.framework` -- Siri audio proxy
- `/System/Library/PrivateFrameworks/MobileAssetExclaveServices.framework` -- asset management
