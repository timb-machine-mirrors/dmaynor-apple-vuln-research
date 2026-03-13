/*
 * ane_structs.h — VirtANEModel and related ANE IOKit struct definitions
 *
 * Reverse-engineered from AppleNeuralEngine.framework ObjC type encodings
 * and disassembly of _ANEVirtualClient on macOS 26 Tahoe (A18 Pro / t8140).
 *
 * Date: 2026-03-13
 * Source: ObjC runtime type encoding:
 *   {VirtANEModel=IqIIIIQQQQ[32I][32Q][32I][32Q]QQQcCIQIIIQIIQIQ
 *    [64I][64I][64I][64I]IQQ[64I][64I]IIIIIIQqIIQIQIQIQIQIQIQ}
 *
 * sizeof(VirtANEModel) = 0xa50 = 2640 bytes
 * Confirmed by: mov w23, #0xa50 in callIOUserClient:inParams:outParams:
 */

#ifndef ANE_STRUCTS_H
#define ANE_STRUCTS_H

#include <stdint.h>
#include <IOSurface/IOSurface.h>

#pragma pack(push, 1)

/*
 * VirtANEModel — Universal struct for ANE DirectPath IOKit external methods.
 * Passed as both structInput and structOutput to IOConnectCallMethod.
 *
 * Usage:
 *   IOConnectCallMethod(connect, selector,
 *       NULL, 0,                    // no scalar input
 *       &inParams, 0xa50,           // struct input (2640 bytes)
 *       NULL, NULL,                 // no scalar output
 *       &outParams, &outSize);      // struct output (outSize = 0xa50)
 */
typedef struct __attribute__((packed)) VirtANEModel {
    /* 0x000 */ uint32_t    status;                  /* I  — status / selector echo */
    /* 0x004 */ uint32_t    _pad0;                   /* alignment */
    /* 0x008 */ int64_t     returnCode;              /* q  — non-zero = success (checked by checkKernReturnValue) */
    /* 0x010 */ uint32_t    subStatus;               /* I  — sub-status / flags */
    /* 0x014 */ uint32_t    weightsIOSID;            /* I  — IOSurfaceGetID of weights buffer */
    /* 0x018 */ uint32_t    field_4;                 /* I  */
    /* 0x01c */ uint32_t    field_5;                 /* I  */
    /* 0x020 */ uint64_t    programHandle;            /* Q  — from [model programHandle] */
    /* 0x028 */ uint64_t    intermediateBufferHandle; /* Q  — from [model intermediateBufferHandle] */
    /* 0x030 */ uint64_t    string_id;               /* Q  — model identifier */
    /* 0x038 */ uint64_t    qos;                     /* Q  — quality of service level */

    /* Input IOSurface arrays (32 slots) */
    /* 0x040 */ uint32_t    inputIOSIDs[32];         /* [32I] — IOSurfaceGetID for each input */
    /* 0x0c0 */ uint64_t    inputSizes[32];          /* [32Q] — sizes or handles per input */

    /* Output IOSurface arrays (32 slots) */
    /* 0x1c0 */ uint32_t    outputIOSIDs[32];        /* [32I] — IOSurfaceGetID for each output */
    /* 0x240 */ uint64_t    outputSizes[32];         /* [32Q] — sizes or handles per output */

    /* Counts and indices */
    /* 0x340 */ uint64_t    numInputs;               /* Q  — count of valid input entries */
    /* 0x348 */ uint64_t    numOutputs;              /* Q  — count of valid output entries */
    /* 0x350 */ uint64_t    procedureIndex;          /* Q  — which procedure to execute */
    /* 0x358 */ char        queueDepth;              /* c  — from [model queueDepth] */
    /* 0x359 */ uint8_t     flags;                   /* C  — flags byte */
    /* 0x35a */ uint16_t    _pad1;                   /* alignment */

    /* Performance stats */
    /* 0x35c */ uint32_t    perfStatsMask;            /* I  — bitmask for which stats to collect */
    /* 0x360 */ uint64_t    perfStatsField;           /* Q  — perf stats related */
    /* 0x368 */ uint32_t    numPerfStatsEntries;      /* I  */
    /* 0x36c */ uint32_t    field_22;                 /* I  */

    /* Options data (serialized NSDictionary via IOSurface) */
    /* 0x370 */ uint32_t    optionsIOSID;             /* I  — IOSurfaceGetID of options IOSurface */
    /* 0x374 */ uint32_t    _pad2;                    /* alignment */
    /* 0x378 */ uint64_t    optionsLength;            /* Q  — byte length of serialized options */

    /* Unknown fields */
    /* 0x380 */ uint32_t    field_25;                 /* I  */
    /* 0x384 */ uint32_t    field_26;                 /* I  */
    /* 0x388 */ uint64_t    field_27;                 /* Q  */
    /* 0x390 */ uint32_t    field_28;                 /* I  */
    /* 0x394 */ uint32_t    _pad3;                    /* alignment */
    /* 0x398 */ uint64_t    field_29;                 /* Q  */

    /* Performance stats IOSurface arrays (64 slots) */
    /* 0x3a0 */ uint32_t    perfStatsIOSIDs[64];     /* [64I] — IOSurfaceGetID per perf stat entry */
    /* 0x4a0 */ uint32_t    perfStatsTypes[64];      /* [64I] — stat type per entry */

    /* Unknown arrays (64 slots each) */
    /* 0x5a0 */ uint32_t    array_32[64];            /* [64I] — possibly loopback input indices */
    /* 0x6a0 */ uint32_t    array_33[64];            /* [64I] — possibly loopback output indices */

    /* Shared events */
    /* 0x7a0 */ uint32_t    field_34;                 /* I  — signalEventCount? */
    /* 0x7a4 */ uint32_t    _pad4;                    /* alignment */
    /* 0x7a8 */ uint64_t    signalValue;              /* Q  */
    /* 0x7b0 */ uint64_t    waitValue;                /* Q  */
    /* 0x7b8 */ uint32_t    signalEventIDs[64];      /* [64I] */
    /* 0x8b8 */ uint32_t    waitEventIDs[64];        /* [64I] */

    /* Trailing fields */
    /* 0x9b8 */ uint32_t    field_39;                 /* I  — outputSetCount? */
    /* 0x9bc */ uint32_t    field_40;                 /* I  — modelType? */
    /* 0x9c0 */ uint32_t    field_41;                 /* I  */
    /* 0x9c4 */ uint32_t    field_42;                 /* I  */
    /* 0x9c8 */ uint32_t    field_43;                 /* I  */
    /* 0x9cc */ uint32_t    field_44;                 /* I  */
    /* 0x9d0 */ uint64_t    field_45;                 /* Q  */
    /* 0x9d8 */ int64_t     identifierSource;         /* q  — from [model identifierSource] */
    /* 0x9e0 */ uint32_t    field_47;                 /* I  */
    /* 0x9e4 */ uint32_t    field_48;                 /* I  */
    /* 0x9e8 */ uint64_t    sourceURLPathLength;      /* Q  — length of model source URL path */
    /* 0x9f0 */ uint32_t    ioSIDModelSourceURLPath;  /* I  — IOSurface ID for source URL path data */
    /* 0x9f4 */ uint32_t    _pad5;                    /* alignment */

    /* Model file IOSurface ID/size pairs (5 slots, interleaved [I pad Q]) */
    /* 0x9f8 */ uint64_t    sourceURLIOSurfaceSize;   /* Q  */
    /* 0xa00 */ uint32_t    modelFileIOSID_0;         /* I  — primary model binary (.hwx) */
    /* 0xa04 */ uint32_t    _pad6;
    /* 0xa08 */ uint64_t    modelFileSize_0;          /* Q  */
    /* 0xa10 */ uint32_t    modelFileIOSID_1;         /* I  */
    /* 0xa14 */ uint32_t    _pad7;
    /* 0xa18 */ uint64_t    modelFileSize_1;          /* Q  */
    /* 0xa20 */ uint32_t    modelFileIOSID_2;         /* I  */
    /* 0xa24 */ uint32_t    _pad8;
    /* 0xa28 */ uint64_t    modelFileSize_2;          /* Q  */
    /* 0xa30 */ uint32_t    modelFileIOSID_3;         /* I  */
    /* 0xa34 */ uint32_t    _pad9;
    /* 0xa38 */ uint64_t    modelFileSize_3;          /* Q  */
    /* 0xa40 */ uint32_t    modelFileIOSID_4;         /* I  */
    /* 0xa44 */ uint32_t    _pad10;
    /* 0xa48 */ uint64_t    modelFileSize_4;          /* Q  */
} VirtANEModel;
/* sizeof(VirtANEModel) = 0xa50 = 2640 */

_Static_assert(sizeof(VirtANEModel) == 0xa50,
    "VirtANEModel must be exactly 2640 bytes");


/*
 * VMData — Container wrapping two VirtANEModel instances + IOSurface pointers.
 * Used internally by _ANEVirtualClient methods (doEvaluate, doLoad, etc.).
 */
typedef struct VMData {
    /* 0x000 */ IOSurfaceRef    ioSurfaces[15];         /* named IOSurface pointers */
    /* 0x078 */ IOSurfaceRef    inputIOSurfaces[32];    /* input buffer IOSurface refs */
    /* 0x178 */ IOSurfaceRef    outputIOSurfaces[32];   /* output buffer IOSurface refs */
    /* 0x278 */ VirtANEModel    inParams;               /* sent to kernel */
    /* 0xCC8 */ VirtANEModel    outParams;              /* received from kernel */
    /* 0x1718 */ IOSurfaceRef   tailIOSurface[2];       /* additional IOSurfaces */
} VMData;
/* sizeof(VMData) = 0x1728 = 5928 */


/*
 * SharedEventEntry — 40-byte per-event record embedded in evaluate buffer.
 * Used by doEvaluateWithModel to pass shared event info to kernel.
 */
typedef struct SharedEventEntry {
    /* 0x00 */ uint32_t    eventPort;       /* Mach port for shared event */
    /* 0x04 */ uint32_t    eventType;
    /* 0x08 */ uint64_t    value;
    /* 0x10 */ uint32_t    symbolIndex;
    /* 0x14 */ uint32_t    _pad0;
    /* 0x18 */ uint64_t    agentMask;
    /* 0x20 */ uint8_t     flag;
    /* 0x21 */ uint8_t     _pad1[7];
} SharedEventEntry;
/* sizeof(SharedEventEntry) = 0x28 = 40 */


/*
 * ANEBufferStruct — Per-buffer descriptor for memory mapping operations.
 */
typedef struct ANEBufferStruct {
    /* 0x00 */ IOSurfaceRef    ioSurface;
    /* 0x08 */ uint32_t        surfaceID;
    /* 0x0c */ int32_t         symbolIndex;
    /* 0x10 */ int32_t         startOffset;
    /* 0x14 */ uint32_t        flags;
} ANEBufferStruct;
/* sizeof(ANEBufferStruct) = 0x18 = 24 */


/*
 * ANEMemoryMappingParamsStruct — Memory mapping parameters.
 * Used by _ANEProgramIOSurfacesMapper.prepareANEMemoryMappingParams:request:
 * Supports up to 128 buffer entries.
 */
typedef struct ANEMemoryMappingParamsStruct {
    /* 0x000 */ ANEBufferStruct buffers[128];   /* 128 × 24 = 3072 bytes */
    /* 0xC00 */ uint64_t        programHandle;
    /* 0xC08 */ uint32_t        bufferCount;
    /* 0xC0C */ uint32_t        flags;
    /* 0xC10 */ uint64_t        reserved;
} ANEMemoryMappingParamsStruct;
/* sizeof(ANEMemoryMappingParamsStruct) = 0xC18 = 3096 */


/*
 * BuildVersionInfo — Returned by exchangeBuildVersionInfo.
 */
typedef struct BuildVersionInfo {
    /* 0x00 */ uint32_t    field_0;
    /* 0x04 */ uint32_t    field_1;
    /* 0x08 */ uint64_t    field_2;
    /* 0x10 */ char        buildVersionStr[32];
    /* 0x30 */ uint8_t     field_4;
    /* 0x31 */ uint8_t     _pad[7];
    /* 0x38 */ uint64_t    field_5;
    /* 0x40 */ uint64_t    field_6;
    /* 0x48 */ uint64_t    capabilities[15];
} BuildVersionInfo;
/* sizeof(BuildVersionInfo) = 0xC0 = 192 */


/*
 * ANENotificationMessageStruct — Notification message from kernel.
 */
typedef struct ANENotificationMessageStruct {
    /* 0x00 */ int32_t     type;
    /* 0x04 */ int32_t     code;
    /* 0x08 */ void       *data;
    /* 0x10 */ void       *extra[4];
    /* 0x30 */ uint32_t    values[4];
} ANENotificationMessageStruct;
/* sizeof(ANENotificationMessageStruct) = 0x40 = 64 */

#pragma pack(pop)

/*
 * Known IOKit selector map (partial):
 *
 *   2  = loadModel (dict-based)
 *   3  = unloadModel (VirtANEModel in/out)
 *   9  = beginRealTimeTask (no args)
 *   10 = endRealTimeTask (no args)
 *   11 = echo (VirtANEModel or dict)
 *   13 = mapIOSurfaces (VirtANEModel in/out)
 *   19 = evaluate (6848B buffer via 16B descriptor, 48B scalar output)
 *
 * DirectPath UserClient opens unprivileged with type=1:
 *   IOServiceOpen(service, mach_task_self(), 1, &connect);
 */

#endif /* ANE_STRUCTS_H */
