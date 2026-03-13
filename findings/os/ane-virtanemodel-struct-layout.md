# VirtANEModel Struct Layout — ANE DirectPath UserClient

**Date:** 2026-03-13
**Target:** macOS 26 Tahoe (25D2140), Apple A18 Pro (t8140)
**Framework:** `/System/Library/PrivateFrameworks/AppleNeuralEngine.framework/AppleNeuralEngine`
**Class:** `_ANEVirtualClient`
**Method:** `callIOUserClient:inParams:outParams:`

## Summary

The `VirtANEModel` struct is a **2640-byte (0xa50)** C struct passed as both `structureInput` and `structureOutput` to `IOConnectCallMethod` on the ANE DirectPath UserClient. The exact layout was recovered from ObjC runtime type encodings and confirmed via disassembly of the userspace framework.

## ObjC Type Encoding (Canonical)

```
{VirtANEModel=IqIIIIQQQQ[32I][32Q][32I][32Q]QQQcCIQIIIQIIQIQ[64I][64I][64I][64I]IQQ[64I][64I]IIIIIIQqIIQIQIQIQIQIQIQ}
```

## Struct Size Confirmation

In `-[_ANEVirtualClient callIOUserClient:inParams:outParams:]`:
```
sub sp, sp, #0xa70           ; stack frame (2640 + overhead)
mov w23, #0xa50              ; struct size = 2640 bytes, used as IOConnectCallMethod structInputSize
```

## IOConnectCallMethod Calling Convention

### Via callIOUserClient:inParams:outParams:

```c
IOConnectCallMethod(
    self->_connect,          // io_connect_t (ivar at offset 8, type uint32_t)
    selector,                // uint32_t method selector
    NULL,                    // no scalar input
    0,                       // no scalar input count
    inParams,                // VirtANEModel* (2640 bytes)
    inParams ? 0xa50 : 0,    // structInputSize (0 if NULL)
    NULL,                    // no scalar output
    NULL,                    // no scalar output count
    outParams,               // VirtANEModel* (2640 bytes)
    &outSize                 // outSize = 0xa50
);
```

### Direct in doEvaluateWithModel (selector 19 / 0x13)

```c
// Uses a different 6848-byte (0x1ac0) struct, passed via a 16-byte descriptor:
struct { void *data; uint64_t size; } descriptor = { buffer, 0x1ac0 };
IOConnectCallMethod(
    self->_connect,
    0x13,                    // selector 19 = evaluate
    NULL, 0,
    &descriptor, 16,         // 16-byte descriptor pointing to 6848-byte buffer
    NULL, NULL,
    scalarOutput, &48        // 48-byte output
);
```

## VirtANEModel Field Layout (2640 bytes / 0xa50)

| # | Offset | Hex | Size | Type | Encoding | Annotation |
|---|--------|-----|------|------|----------|------------|
| 0 | 0 | 0x000 | 4 | uint32_t | I | status / selector echo |
| - | 4 | 0x004 | 4 | padding | - | alignment to 8 |
| 1 | 8 | 0x008 | 8 | int64_t | q | **return code** (checked by checkKernReturnValue, non-zero = success) |
| 2 | 16 | 0x010 | 4 | uint32_t | I | sub-status / flags |
| 3 | 20 | 0x014 | 4 | uint32_t | I | weightsIOSID (IOSurfaceGetID of weights buffer) |
| 4 | 24 | 0x018 | 4 | uint32_t | I | unknown |
| 5 | 28 | 0x01c | 4 | uint32_t | I | unknown |
| 6 | 32 | 0x020 | 8 | uint64_t | Q | programHandle |
| 7 | 40 | 0x028 | 8 | uint64_t | Q | intermediateBufferHandle |
| 8 | 48 | 0x030 | 8 | uint64_t | Q | string_id (model identifier) |
| 9 | 56 | 0x038 | 8 | uint64_t | Q | qos (quality of service) |
| 10 | 64 | 0x040 | 128 | uint32_t[32] | [32I] | inputIOSIDs[32] (IOSurface IDs for input buffers) |
| 11 | 192 | 0x0c0 | 256 | uint64_t[32] | [32Q] | inputSizes[32] or inputHandles[32] |
| 12 | 448 | 0x1c0 | 128 | uint32_t[32] | [32I] | outputIOSIDs[32] (IOSurface IDs for output buffers) |
| 13 | 576 | 0x240 | 256 | uint64_t[32] | [32Q] | outputSizes[32] or outputHandles[32] |
| 14 | 832 | 0x340 | 8 | uint64_t | Q | numInputs |
| 15 | 840 | 0x348 | 8 | uint64_t | Q | numOutputs |
| 16 | 848 | 0x350 | 8 | uint64_t | Q | procedureIndex |
| 17 | 856 | 0x358 | 1 | char | c | queueDepth |
| 18 | 857 | 0x359 | 1 | unsigned char | C | flags |
| - | 858 | 0x35a | 2 | padding | - | alignment to 4 |
| 19 | 860 | 0x35c | 4 | uint32_t | I | perfStatsMask |
| 20 | 864 | 0x360 | 8 | uint64_t | Q | perfStats-related |
| 21 | 872 | 0x368 | 4 | uint32_t | I | numPerfStatsEntries |
| 22 | 876 | 0x36c | 4 | uint32_t | I | unknown |
| 23 | 880 | 0x370 | 4 | uint32_t | I | **optionsIOSID** (confirmed via copyOptions:vmData:) |
| - | 884 | 0x374 | 4 | padding | - | alignment to 8 |
| 24 | 888 | 0x378 | 8 | uint64_t | Q | **optionsLength** (confirmed via copyOptions:vmData:) |
| 25 | 896 | 0x380 | 4 | uint32_t | I | unknown |
| 26 | 900 | 0x384 | 4 | uint32_t | I | unknown |
| 27 | 904 | 0x388 | 8 | uint64_t | Q | unknown |
| 28 | 912 | 0x390 | 4 | uint32_t | I | unknown |
| - | 916 | 0x394 | 4 | padding | - | alignment to 8 |
| 29 | 920 | 0x398 | 8 | uint64_t | Q | unknown |
| 30 | 928 | 0x3a0 | 256 | uint32_t[64] | [64I] | perfStatsIOSIDs[64] |
| 31 | 1184 | 0x4a0 | 256 | uint32_t[64] | [64I] | perfStatsTypes[64] |
| 32 | 1440 | 0x5a0 | 256 | uint32_t[64] | [64I] | unknown array |
| 33 | 1696 | 0x6a0 | 256 | uint32_t[64] | [64I] | unknown array |
| 34 | 1952 | 0x7a0 | 4 | uint32_t | I | unknown |
| - | 1956 | 0x7a4 | 4 | padding | - | alignment to 8 |
| 35 | 1960 | 0x7a8 | 8 | uint64_t | Q | unknown |
| 36 | 1968 | 0x7b0 | 8 | uint64_t | Q | unknown |
| 37 | 1976 | 0x7b8 | 256 | uint32_t[64] | [64I] | unknown array |
| 38 | 2232 | 0x8b8 | 256 | uint32_t[64] | [64I] | unknown array |
| 39 | 2488 | 0x9b8 | 4 | uint32_t | I | unknown |
| 40 | 2492 | 0x9bc | 4 | uint32_t | I | unknown |
| 41 | 2496 | 0x9c0 | 4 | uint32_t | I | unknown |
| 42 | 2500 | 0x9c4 | 4 | uint32_t | I | unknown |
| 43 | 2504 | 0x9c8 | 4 | uint32_t | I | unknown |
| 44 | 2508 | 0x9cc | 4 | uint32_t | I | unknown |
| 45 | 2512 | 0x9d0 | 8 | uint64_t | Q | unknown |
| 46 | 2520 | 0x9d8 | 8 | int64_t | q | **identifierSource** (confirmed via copyModelMetaData) |
| 47 | 2528 | 0x9e0 | 4 | uint32_t | I | unknown |
| 48 | 2532 | 0x9e4 | 4 | uint32_t | I | unknown |
| 49 | 2536 | 0x9e8 | 8 | uint64_t | Q | **sourceURLPathLength** (confirmed via copyModelMetaData) |
| 50 | 2544 | 0x9f0 | 4 | uint32_t | I | **ioSIDModelSourceURLPath** (confirmed via copyModelMetaData) |
| - | 2548 | 0x9f4 | 4 | padding | - | alignment to 8 |
| 51 | 2552 | 0x9f8 | 8 | uint64_t | Q | sourceURL IOSurface size |
| 52 | 2560 | 0xa00 | 4 | uint32_t | I | **modelFileIOSID_0** (model binary, e.g., .hwx) |
| - | 2564 | 0xa04 | 4 | padding | - | alignment to 8 |
| 53 | 2568 | 0xa08 | 8 | uint64_t | Q | **modelFileSize_0** |
| 54 | 2576 | 0xa10 | 4 | uint32_t | I | **modelFileIOSID_1** |
| - | 2580 | 0xa14 | 4 | padding | - | alignment to 8 |
| 55 | 2584 | 0xa18 | 8 | uint64_t | Q | **modelFileSize_1** (confirmed via copyModel VMData+0xc90) |
| 56 | 2592 | 0xa20 | 4 | uint32_t | I | **modelFileIOSID_2** (confirmed via copyModel VMData+0xc98) |
| - | 2596 | 0xa24 | 4 | padding | - | alignment to 8 |
| 57 | 2600 | 0xa28 | 8 | uint64_t | Q | **modelFileSize_2** (confirmed via copyModel VMData+0xca0) |
| 58 | 2608 | 0xa30 | 4 | uint32_t | I | **modelFileIOSID_3** (confirmed via copyModel VMData+0xca8) |
| - | 2612 | 0xa34 | 4 | padding | - | alignment to 8 |
| 59 | 2616 | 0xa38 | 8 | uint64_t | Q | **modelFileSize_3** (confirmed via copyModel VMData+0xcb0) |
| 60 | 2624 | 0xa40 | 4 | uint32_t | I | modelFileIOSID_4 |
| - | 2628 | 0xa44 | 4 | padding | - | alignment to 8 |
| 61 | 2632 | 0xa48 | 8 | uint64_t | Q | modelFileSize_4 |

## VMData Wrapper Struct (5928 bytes / 0x1728)

The `VMData` struct wraps two `VirtANEModel` instances along with IOSurface pointers:

```c
typedef struct VMData {
    IOSurfaceRef ioSurface[15];              // 0x000 - 0x077 (120 bytes)
    IOSurfaceRef inputIOSurfaces[32];        // 0x078 - 0x177 (256 bytes)
    IOSurfaceRef outputIOSurfaces[32];       // 0x178 - 0x277 (256 bytes)
    VirtANEModel inParams;                   // 0x278 - 0x6c7 (2640 bytes)
    VirtANEModel outParams;                  // 0xcc8 - 0x1717 (2640 bytes)
    IOSurfaceRef tailIOSurface[2];           // 0x1718 - 0x1727 (16 bytes)
} VMData;                                    // Total: 5928 bytes
```

## C Header Reconstruction

```c
typedef struct VirtANEModel {
    uint32_t    status;                      // 0x000
    // 4 bytes padding
    int64_t     returnCode;                  // 0x008 - checked for success (non-zero)
    uint32_t    subStatus;                   // 0x010
    uint32_t    weightsIOSID;                // 0x014
    uint32_t    field_4;                     // 0x018
    uint32_t    field_5;                     // 0x01c
    uint64_t    programHandle;               // 0x020
    uint64_t    intermediateBufferHandle;     // 0x028
    uint64_t    string_id;                   // 0x030
    uint64_t    qos;                         // 0x038
    uint32_t    inputIOSIDs[32];             // 0x040
    uint64_t    inputSizes[32];              // 0x0c0
    uint32_t    outputIOSIDs[32];            // 0x1c0
    uint64_t    outputSizes[32];             // 0x240
    uint64_t    numInputs;                   // 0x340
    uint64_t    numOutputs;                  // 0x348
    uint64_t    procedureIndex;              // 0x350
    char        queueDepth;                  // 0x358
    uint8_t     flags;                       // 0x359
    // 2 bytes padding
    uint32_t    perfStatsMask;               // 0x35c
    uint64_t    perfStatsField;              // 0x360
    uint32_t    numPerfStatsEntries;         // 0x368
    uint32_t    field_22;                    // 0x36c
    uint32_t    optionsIOSID;                // 0x370
    // 4 bytes padding
    uint64_t    optionsLength;               // 0x378
    uint32_t    field_25;                    // 0x380
    uint32_t    field_26;                    // 0x384
    uint64_t    field_27;                    // 0x388
    uint32_t    field_28;                    // 0x390
    // 4 bytes padding
    uint64_t    field_29;                    // 0x398
    uint32_t    perfStatsIOSIDs[64];         // 0x3a0
    uint32_t    perfStatsTypes[64];          // 0x4a0
    uint32_t    array_32[64];               // 0x5a0
    uint32_t    array_33[64];               // 0x6a0
    uint32_t    field_34;                    // 0x7a0
    // 4 bytes padding
    uint64_t    field_35;                    // 0x7a8
    uint64_t    field_36;                    // 0x7b0
    uint32_t    array_37[64];               // 0x7b8
    uint32_t    array_38[64];               // 0x8b8
    uint32_t    field_39;                    // 0x9b8
    uint32_t    field_40;                    // 0x9bc
    uint32_t    field_41;                    // 0x9c0
    uint32_t    field_42;                    // 0x9c4
    uint32_t    field_43;                    // 0x9c8
    uint32_t    field_44;                    // 0x9cc
    uint64_t    field_45;                    // 0x9d0
    int64_t     identifierSource;            // 0x9d8
    uint32_t    field_47;                    // 0x9e0
    uint32_t    field_48;                    // 0x9e4
    uint64_t    sourceURLPathLength;         // 0x9e8
    uint32_t    ioSIDModelSourceURLPath;     // 0x9f0
    // 4 bytes padding
    uint64_t    sourceURLIOSurfaceSize;      // 0x9f8
    uint32_t    modelFileIOSID[5];           // 0xa00, 0xa10, 0xa20, 0xa30, 0xa40 (stride 16)
    uint64_t    modelFileSize[5];            // 0xa08, 0xa18, 0xa28, 0xa38, 0xa48 (stride 16)
    // Note: IOSIDs and sizes interleave as [I pad Q] pairs
} VirtANEModel;  // sizeof = 0xa50 = 2640 bytes
```

## IOKit Selector Map (Partial)

Recovered from disassembly cross-referencing `callIOUserClient`, `callIOUserClientWithDictionary`, and `do*` methods:

| Selector | Operation | Input | Output | Source Method |
|----------|-----------|-------|--------|---------------|
| 2 | loadModel | dict-based | — | `doLoadModel:options:qos:error:` |
| 3 | unloadModel | VirtANEModel* | VirtANEModel* | `doUnloadModel:options:qos:error:` |
| 9 | beginRealTimeTask | NULL | NULL | `beginRealTimeTask` |
| 10 | endRealTimeTask | NULL | NULL | `endRealTimeTask` |
| 11 | echo | VirtANEModel*/dict | NULL | `echo:` |
| 13 | mapIOSurfaces | VirtANEModel* | VirtANEModel* | `doMapIOSurfacesWithModel:request:...` |
| 19 (0x13) | evaluate | 6848B via descriptor | 48B scalar | `doEvaluateWithModel:options:request:...` |

**Note:** Selectors 0-1, 4-8, 12, 14-18, 20+ are not yet mapped. The catch-all dispatch in the kext accepts all 256 selectors but returns BadArg for unknown input formats.

## Related Structs

### SharedEventEntry (40 bytes per entry)

From `doEvaluateWithModel` disassembly, shared events are packed as 40-byte records in the evaluate buffer:

```c
typedef struct SharedEventEntry {
    uint32_t    eventPort;       // +0x00 (from sharedEvent.eventPort)
    uint32_t    eventType;       // +0x04 (from eventType)
    uint64_t    value;           // +0x08 (from value)
    uint32_t    symbolIndex;     // +0x10 (from symbolIndex)
    uint32_t    padding;         // +0x14
    uint64_t    agentMask;       // +0x18 (from agentMask)
    uint8_t     flag;            // +0x20
    uint8_t     padding2[7];     // +0x21
} SharedEventEntry;  // sizeof = 0x28 = 40 bytes
```

### ANEBufferStruct (24 bytes)
```c
typedef struct ANEBufferStruct {
    IOSurfaceRef    ioSurface;       // +0x00 (8 bytes, pointer)
    uint32_t        surfaceID;       // +0x08
    int32_t         symbolIndex;     // +0x0c
    int32_t         startOffset;     // +0x10
    uint32_t        flags;           // +0x14
} ANEBufferStruct;  // sizeof = 0x18 = 24 bytes
```

### ANEMemoryMappingParamsStruct (3096 bytes / 0xc18)

Used by `_ANEProgramIOSurfacesMapper.prepareANEMemoryMappingParams:request:`:

```c
typedef struct ANEMemoryMappingParamsStruct {
    ANEBufferStruct buffers[128];    // 0x000 — 128 buffer entries (128 × 24 = 3072 bytes)
    uint64_t        programHandle;   // 0xc00
    uint32_t        bufferCount;     // 0xc08
    uint32_t        flags;           // 0xc0c
    uint64_t        reserved;        // 0xc10
} ANEMemoryMappingParamsStruct;  // sizeof = 0xc18 = 3096 bytes
```

### BuildVersionInfo (192 bytes / 0xc0)
Returned by `exchangeBuildVersionInfo`:
```c
typedef struct BuildVersionInfo {
    uint32_t    field_0;                     // 0x00
    uint32_t    field_1;                     // 0x04
    uint64_t    field_2;                     // 0x08
    char        buildVersionStr[32];         // 0x10
    uint8_t     field_4;                     // 0x30
    // 7 bytes padding
    uint64_t    field_5;                     // 0x38
    uint64_t    field_6;                     // 0x40
    uint64_t    capabilities[15];            // 0x48
} BuildVersionInfo;  // sizeof = 0xc0 = 192 bytes
```

### ANENotificationMessageStruct (64 bytes)
```c
typedef struct ANENotificationMessageStruct {
    int32_t     type;            // +0x00
    int32_t     code;            // +0x04
    void       *data;            // +0x08
    void       *extra[4];        // +0x10
    uint32_t    values[4];       // +0x30
} ANENotificationMessageStruct;  // sizeof = 0x40 = 64 bytes
```

### ANEDeviceStruct (40 bytes / 0x28)
```c
typedef struct ANEDeviceStruct {
    void       *ptr_0;                       // 0x00
    void       *ptr_1;                       // 0x08
    void       *ptr_2;                       // 0x10
    uint8_t     field_3;                     // 0x18
    // 3 bytes padding
    int32_t     field_4;                     // 0x1c
    uint64_t    field_5;                     // 0x20
} ANEDeviceStruct;  // sizeof = 0x28 = 40 bytes
```

## _ANEVirtualClient Class Info

- **Instance size:** 24 bytes
- **Superclass:** NSObject
- **Ivars:**
  - `_connect` (uint32_t) at offset 8 — IOKit connection handle
  - `_queue` (dispatch_queue_t) at offset 16

## Key Class Instance Sizes

| Class | Size | Key Fields |
|-------|------|------------|
| `_ANEVirtualClient` | 24B | `_connect` (io_connect_t, offset 8), `_queue` (dispatch_queue_t, offset 16) |
| `_ANEModel` | 136B | programHandle(Q), intermediateBufferHandle(Q), state(Q), string_id(Q), perfStatsMask(I), queueDepth(c) |
| `_ANERequest` | 96B | inputArray, outputArray, weightsBuffer, sharedEvents, procedureIndex, perfStats |
| `_ANEProgramForEvaluation` | 56B | controller, programHandle(Q), intermediateBufferHandle(Q), queueDepth(c) |
| `_ANEDeviceController` | 40B | isPrivileged(B), usecount(q), device(^ANEDeviceStruct), programHandle(Q) |
| `_ANEChainingRequest` | 80B | inputBuffer, outputSets, loopback indices, signalEvents, procedureIndex, fwEnqueueDelay, memoryPoolId |

## Security-Relevant Observations

1. **IOSurface ID passing:** The struct passes raw IOSurface IDs (uint32_t) to the kernel. The kernel must validate that these IDs belong to the calling process. All 32+32 input/output slots plus 64 perfStats slots are potential confusion targets.

2. **Array bounds:** The struct has fixed arrays (32 inputs, 32 outputs, 64 perf stats entries). The kernel must validate `numInputs <= 32`, `numOutputs <= 32`, `numPerfStatsEntries <= 64`. If `numInputs` exceeds 32, the kernel could read past the `inputIOSIDs` array into the `inputSizes` array, treating uint64_t values as IOSurface IDs.

3. **File data via IOSurfaces:** Model files are copied into IOSurfaces and their IDs/sizes are passed in the struct. 5 model file IOSID/size pairs at the end of the struct (0xa00-0xa48). The kernel must validate that the ioSIDs reference valid, authorized IOSurfaces.

4. **Options blob:** Serialized NSKeyedArchiver data is passed via IOSurface (optionsIOSID + optionsLength). Deserialization in the kernel could be an attack surface.

5. **Two calling patterns:** `callIOUserClient` passes the 2640-byte struct directly, while `doEvaluateWithModel` uses a larger 6848-byte buffer with a 16-byte descriptor pattern. Both reach the same kext. The evaluate path also embeds SharedEventEntry records (40 bytes each, Mach ports passed by value).

6. **No integrity checks:** The struct has no checksum, signature, or version field. Any field can be manipulated by a malicious caller.

7. **VMData double-copy:** The VMData container holds two VirtANEModel copies (inParams at 0x278, outParams at 0xcc8). The kernel writes results back to outParams. Field overlap between in/out could lead to type confusion if not properly separated.

8. **128-buffer memory mapping:** ANEMemoryMappingParamsStruct has 128 ANEBufferStruct entries (each 24 bytes with IOSurfaceRef + indices). Index confusion in this 128-element array is a rich target for corruption.

9. **Unprivileged DirectPath access:** Confirmed that `type=1` opens DirectPath clients without entitlements. With the struct format now known, all mapped selectors are reachable from any process.

## Active Probing Results (2026-03-13)

### DirectPath Client Dispatch — All Selectors Except 1 Reject Input

With the VirtANEModel struct format now known, comprehensive testing was performed using `ane_struct_probe` and `ane_struct_probe2`. Results:

| Test Pattern | Selectors Tested | Result |
|---|---|---|
| No args (NULL/0 everything) | 0-255 | Only sel 1 = SUCCESS (1/256) |
| Zeroed VirtANEModel (2640B in+out) | 0-25 | All BadArg |
| VirtANEModel with valid IOSurface IDs | 0-25 | All BadArg |
| IOConnectCallStructMethod (no scalars) | 0-25 | All BadArg |
| Scalar input (1-4) + struct | 0-25 | All BadArg |
| Scalar output only (1-16) | 0-25 | Only sel 1 = SUCCESS (0 scOut) |
| Various struct sizes (4-8192B) | 0, 3, 11, 13 | All BadArg |
| Struct input only (no output) | 0-25 | All BadArg |
| BuildVersionInfo (192B) on sel 11 | 11 | BadArg |
| After sel 1 init, then struct calls | 0-25 | All BadArg |

**Conclusion: The DirectPath client's externalMethod dispatch rejects ALL struct-based calls from unprivileged processes.** The 2640-byte VirtANEModel format is correct (confirmed by ObjC runtime and disassembly), but the kext enforces per-call entitlement validation inside `externalMethod()`, returning `kIOReturnBadArgument (0xe00002c2)` rather than `kIOReturnNotPrivileged`.

### Access Control Assessment

The effective DirectPath access model is:

| Client | Open | Sel 1 (ping) | Sel 2-255 (operations) | Requires |
|--------|------|--------------|------------------------|----------|
| H11ANEInDirectPathClient (type=1) | YES | YES | **NO** (BadArg) | Nothing to open; entitlement for ops |
| H11ANEInUserClient (type=0) | **NO** | — | — | `com.apple.ane.iokit-user-access` |

This means the DirectPath kernel attack surface is effectively **gated by entitlement**, despite the UserClient being openable without one. The open+sel1 are harmless health checks. All interesting operations require the entitlement held only by `aned` (root daemon).

**Attack vector shift:** The primary ANE attack surface from unprivileged is now the **XPC path to aned** (com.apple.appleneuralengine), not direct IOKit. A bug in aned's XPC input validation would allow forwarding malformed VirtANEModel structs to the kernel through aned's privileged IOKit connection.

## Methods That Populate VirtANEModel

| Method | Action |
|--------|--------|
| `copyModel:options:vmData:` | Sets model file IOSIDs/sizes (fields 50-61) |
| `copyOptions:vmData:` | Sets optionsIOSID (field 23) and optionsLength (field 24) |
| `copyModelMetaData:options:dictionary:vmData:` | Sets identifierSource (field 46), sourceURLPath fields (49-51) |
| `copyModelOptionFiles:options:vmData:` | Additional file IOSurface setup |
| `doEvaluateWithModel:...` | Sets programHandle, string_id, qos, IO arrays, procedureIndex, queueDepth, perfStats |
