/*
 * tb_struct_probe.c — Structured Thunderbolt UserClient Probe
 *
 * Based on reverse engineering of IOThunderboltLib.plugin which reveals
 * the IOThunderboltFamilyUserClient selector map:
 *
 *   Sel 0:  configRead       (6 scalar in, 0 out)
 *   Sel 1:  configWrite      (6 scalar in, 0 out)
 *   Sel 2:  i2cCommand       (7 scalar in, 0 out)
 *   Sel 3:  setI2CClockRate  (2 scalar in, 0 out)
 *   Sel 4:  iecsCommand      (8 scalar in, variable out)
 *   Sel 5:  findCapability   (5 scalar in, variable out)
 *   Sel 6:  configReadJTAG   (4 scalar in, variable out)
 *   Sel 7:  configWriteJTAG  (5 scalar in, 0 out)
 *   Sel 8:  hostDeviceConnect(1 scalar in, 0 out)
 *   Sel 9:  routerOperation  (5 scalar in, variable out)
 *   Sel 10: getTraceCount    (0 scalar in, variable out)
 *   Sel 11: getTraceInfo     (1 scalar in, variable out)
 *   Sel 12: readTraceData    (3 scalar in, 0 out)
 *
 * The official plugin opens with IOServiceOpen type 42 (0x2a), but
 * previous probing showed types 0-15 all open. This tool uses type 0
 * (as from prior research) and also tests type 42.
 *
 * Build:
 *   clang -o tb_struct_probe tb_struct_probe.c -framework IOKit -framework CoreFoundation -Wall
 *
 * Run:
 *   ./tb_struct_probe
 */

#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>

/* Error code names for readability */
static const char *err_name(kern_return_t kr) {
    switch (kr) {
        case 0x0:        return "SUCCESS";
        case 0xe00002bc: return "MIG_BAD_ID";
        case 0xe00002c1: return "Unsupported";
        case 0xe00002c2: return "BadArg";
        case 0xe00002c7: return "Exclusive";
        case 0xe00002c9: return "NotPrivileged";
        case 0xe00002e2: return "NotPermitted";
        case 0xe00002e3: return "Offline";
        case 0xe00002eb: return "NoResources";
        case 0xe00002ed: return "NoDevice";
        case 0xe00002f0: return "NotReadable";
        default:         return "Other";
    }
}

/* Print a kern_return_t with both hex and name */
static void print_kr(const char *label, kern_return_t kr) {
    printf("  %-40s => 0x%08x (%s)\n", label, kr, err_name(kr));
}

/* ================================================================
 * Phase 1: Open with official type 42 vs type 0
 * ================================================================ */
static io_connect_t try_open(io_service_t svc, uint32_t type) {
    io_connect_t conn = 0;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
    printf("  IOServiceOpen(type=%u): 0x%x (%s) conn=%u\n",
           type, kr, err_name(kr), conn);
    if (kr != KERN_SUCCESS) return 0;
    return conn;
}

/* ================================================================
 * Phase 2: Probe known selectors with correct argument shapes
 * ================================================================ */

/* Sel 0: configRead(routeString:u64, space:u32, port:u32, offset:u32, length:u32, adaptorNo:u64)
 * 6 scalar inputs, expect output in x5 pointer */
static void probe_configRead(io_connect_t conn) {
    printf("\n--- Sel 0: configRead (6 scalar) ---\n");

    /* Try with all zeros (route=0, space=0, port=0, offset=0, length=0, adaptor=0) */
    uint64_t in0[6] = {0, 0, 0, 0, 0, 0};
    uint32_t outcnt = 1;
    uint64_t out[1] = {0};
    kern_return_t kr = IOConnectCallScalarMethod(conn, 0, in0, 6, out, &outcnt);
    print_kr("zeros(route=0,space=0,port=0,off=0,len=0)", kr);
    if (kr == 0) printf("    output[0] = 0x%llx\n", out[0]);

    /* Try with route=0, space=0, port=0, offset=0, length=1 */
    uint64_t in1[6] = {0, 0, 0, 0, 1, 0};
    outcnt = 1; out[0] = 0;
    kr = IOConnectCallScalarMethod(conn, 0, in1, 6, out, &outcnt);
    print_kr("route=0,space=0,port=0,off=0,len=1", kr);
    if (kr == 0) printf("    output[0] = 0x%llx\n", out[0]);

    /* Try config space 0x60 (VS_CAP), common TB register */
    uint64_t in2[6] = {0, 0, 0, 0x60, 4, 0};
    outcnt = 1; out[0] = 0;
    kr = IOConnectCallScalarMethod(conn, 0, in2, 6, out, &outcnt);
    print_kr("route=0,space=0,port=0,off=0x60,len=4", kr);
    if (kr == 0) printf("    output[0] = 0x%llx\n", out[0]);
}

/* Sel 1: configWrite(routeString:u64, space:u32, port:u32, offset:u32, length:u32, adaptorNo:u64)
 * Same shape as configRead */
static void probe_configWrite(io_connect_t conn) {
    printf("\n--- Sel 1: configWrite (6 scalar) ---\n");

    uint64_t in0[6] = {0, 0, 0, 0, 0, 0};
    kern_return_t kr = IOConnectCallScalarMethod(conn, 1, in0, 6, NULL, NULL);
    print_kr("zeros", kr);
}

/* Sel 2: i2cCommand(routeString:u64, read:u8, offset:u32, data:u64, length:u32, adaptorNo:u64)
 * 7 scalar inputs */
static void probe_i2cCommand(io_connect_t conn) {
    printf("\n--- Sel 2: i2cCommand (7 scalar) ---\n");

    /* Read attempt: route=0, read=1, offset=0, data=0, length=1, adaptor=0, extra=0 */
    uint64_t in0[7] = {0, 1, 0, 0, 1, 0, 0};
    kern_return_t kr = IOConnectCallScalarMethod(conn, 2, in0, 7, NULL, NULL);
    print_kr("read route=0,off=0,len=1", kr);

    /* With flags variant uses same selector */
    uint64_t in1[7] = {0, 0, 0, 0, 0, 0, 0};
    kr = IOConnectCallScalarMethod(conn, 2, in1, 7, NULL, NULL);
    print_kr("write zeros", kr);
}

/* Sel 3: setI2CClockRate(routeString:u64, rate:u32) — 2 scalar inputs */
static void probe_setI2CClockRate(io_connect_t conn) {
    printf("\n--- Sel 3: setI2CClockRate (2 scalar) ---\n");

    uint64_t in0[2] = {0, 100000};  /* 100kHz standard I2C */
    kern_return_t kr = IOConnectCallScalarMethod(conn, 3, in0, 2, NULL, NULL);
    print_kr("route=0,rate=100000", kr);

    uint64_t in1[2] = {0, 0};
    kr = IOConnectCallScalarMethod(conn, 3, in1, 2, NULL, NULL);
    print_kr("route=0,rate=0", kr);
}

/* Sel 4: iecsCommand — 8 scalar inputs, variable outputs
 * This is the one that returned BadArg. Now we know the correct shape. */
static void probe_iecsCommand(io_connect_t conn) {
    printf("\n--- Sel 4: iecsCommand (8 scalar) ---\n");

    /* iecsCommand(routeString:u64, cap:u32, subcmd:u32, read:u8, offset:u32, data:u64, write:u8, length:u32) */
    uint64_t in0[8] = {0, 0, 0, 1, 0, 0, 0, 0};
    uint32_t outcnt = 2;
    uint64_t out[2] = {0};
    kern_return_t kr = IOConnectCallScalarMethod(conn, 4, in0, 8, out, &outcnt);
    print_kr("read zeros", kr);
    if (kr == 0) printf("    out[0]=0x%llx out[1]=0x%llx\n", out[0], out[1]);

    /* Try with specific IECS capability IDs */
    uint64_t in1[8] = {0, 1, 0, 1, 0, 0, 0, 4};
    outcnt = 2; out[0] = out[1] = 0;
    kr = IOConnectCallScalarMethod(conn, 4, in1, 8, out, &outcnt);
    print_kr("cap=1,read,len=4", kr);

    /* iecsCommandWithReadLength variant — same selector, extra output */
    uint64_t in2[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    outcnt = 2; out[0] = out[1] = 0;
    kr = IOConnectCallScalarMethod(conn, 4, in2, 8, out, &outcnt);
    print_kr("all zeros (8 in)", kr);
}

/* Sel 5: findCapability(routeString:u64, space:u32, vsec_id:u32, cap_id:u32, port:u32) — 5 in, var out */
static void probe_findCapability(io_connect_t conn) {
    printf("\n--- Sel 5: findCapability (5 scalar) ---\n");

    uint64_t in0[5] = {0, 0, 0, 0, 0};
    uint32_t outcnt = 1;
    uint64_t out[1] = {0};
    kern_return_t kr = IOConnectCallScalarMethod(conn, 5, in0, 5, out, &outcnt);
    print_kr("zeros", kr);
    if (kr == 0) printf("    cap_offset = 0x%llx\n", out[0]);

    /* Try common USB4/TB capability IDs */
    uint64_t in1[5] = {0, 0, 1, 0, 0};  /* vsec_id=1 */
    outcnt = 1; out[0] = 0;
    kr = IOConnectCallScalarMethod(conn, 5, in1, 5, out, &outcnt);
    print_kr("vsec_id=1", kr);
}

/* Sel 6: configReadJTAG(device:u8, offset:u32, mask:u32, length:u32) — 4 in, var out */
static void probe_configReadJTAG(io_connect_t conn) {
    printf("\n--- Sel 6: configReadJTAG (4 scalar) ---\n");

    uint64_t in0[4] = {0, 0, 0xFFFFFFFF, 4};
    uint32_t outcnt = 1;
    uint64_t out[1] = {0};
    kern_return_t kr = IOConnectCallScalarMethod(conn, 6, in0, 4, out, &outcnt);
    print_kr("dev=0,off=0,mask=all,len=4", kr);
    if (kr == 0) printf("    data = 0x%llx\n", out[0]);
}

/* Sel 7: configWriteJTAG(device:u8, offset:u32, mask:u32, length:u32, data:u32) — 5 in */
static void probe_configWriteJTAG(io_connect_t conn) {
    printf("\n--- Sel 7: configWriteJTAG (5 scalar) ---\n");

    uint64_t in0[5] = {0, 0, 0, 0, 0};
    kern_return_t kr = IOConnectCallScalarMethod(conn, 7, in0, 5, NULL, NULL);
    print_kr("zeros", kr);
}

/* Sel 8: hostDeviceConnect(flag:i32) — 1 scalar in
 * This returned "Exclusive" before — device claim mechanism */
static void probe_hostDeviceConnect(io_connect_t conn) {
    printf("\n--- Sel 8: hostDeviceConnect (1 scalar) ---\n");

    uint64_t in_connect[1] = {1};
    kern_return_t kr = IOConnectCallScalarMethod(conn, 8, in_connect, 1, NULL, NULL);
    print_kr("connect=1", kr);

    uint64_t in_disconnect[1] = {0};
    kr = IOConnectCallScalarMethod(conn, 8, in_disconnect, 1, NULL, NULL);
    print_kr("connect=0", kr);

    uint64_t in_neg[1] = {(uint64_t)-1};
    kr = IOConnectCallScalarMethod(conn, 8, in_neg, 1, NULL, NULL);
    print_kr("connect=-1", kr);
}

/* Sel 9: routerOperation(routeString:u64, op:u16, in_data:u32*, out_data:u32*, flags:i32, length:u32*)
 * 5 scalar in, variable out */
static void probe_routerOperation(io_connect_t conn) {
    printf("\n--- Sel 9: routerOperation (5 scalar) ---\n");

    /* op=0 might be a query/status */
    uint64_t in0[5] = {0, 0, 0, 0, 0};
    uint32_t outcnt = 4;
    uint64_t out[4] = {0};
    kern_return_t kr = IOConnectCallScalarMethod(conn, 9, in0, 5, out, &outcnt);
    print_kr("route=0,op=0,zeros", kr);
    if (kr == 0) {
        for (uint32_t i = 0; i < outcnt; i++)
            printf("    out[%u] = 0x%llx\n", i, out[i]);
    }

    /* Try various router operations */
    for (uint16_t op = 1; op <= 10; op++) {
        uint64_t in[5] = {0, op, 0, 0, 0};
        outcnt = 4;
        kr = IOConnectCallScalarMethod(conn, 9, in, 5, out, &outcnt);
        if (kr != 0xe00002c1 && kr != 0xe00002c2) {  /* Not Unsupported/BadArg */
            printf("  routerOp op=%u => 0x%08x (%s)\n", op, kr, err_name(kr));
        }
    }
}

/* Sel 10: getTraceCount — 0 scalar in, variable out */
static void probe_getTraceCount(io_connect_t conn) {
    printf("\n--- Sel 10: getTraceCount (0 scalar) ---\n");

    uint32_t outcnt = 1;
    uint64_t out[1] = {0};
    kern_return_t kr = IOConnectCallScalarMethod(conn, 10, NULL, 0, out, &outcnt);
    print_kr("no args", kr);
    if (kr == 0) printf("    traceCount = %llu\n", out[0]);
}

/* Sel 11: getTraceInfo(index:u32) — 1 scalar in, variable out */
static void probe_getTraceInfo(io_connect_t conn) {
    printf("\n--- Sel 11: getTraceInfo (1 scalar) ---\n");

    uint64_t in0[1] = {0};
    uint32_t outcnt = 4;
    uint64_t out[4] = {0};
    kern_return_t kr = IOConnectCallScalarMethod(conn, 11, in0, 1, out, &outcnt);
    print_kr("index=0", kr);
    if (kr == 0) {
        for (uint32_t i = 0; i < outcnt; i++)
            printf("    out[%u] = 0x%llx\n", i, out[i]);
    }
}

/* Sel 12: readTraceData(index:u32, offset:u64, length:u64) — 3 scalar in */
static void probe_readTraceData(io_connect_t conn) {
    printf("\n--- Sel 12: readTraceData (3 scalar) ---\n");

    uint64_t in0[3] = {0, 0, 64};
    kern_return_t kr = IOConnectCallScalarMethod(conn, 12, in0, 3, NULL, NULL);
    print_kr("index=0,off=0,len=64", kr);
}

/* ================================================================
 * Phase 3: Probe selectors 13-99 with method dispatch headers
 * The prior scan showed all 10-99 return BadArg, suggesting a
 * large dispatch table. Try sub-command patterns.
 * ================================================================ */
static void probe_extended_selectors(io_connect_t conn) {
    printf("\n=== Phase 3: Extended Selector Probe (13-99) ===\n");

    int found = 0;
    for (uint32_t sel = 13; sel < 100; sel++) {
        /* Try with 0-8 scalar inputs */
        kern_return_t best_kr = 0xe00002c2;  /* BadArg */
        int best_cnt = -1;

        for (uint32_t cnt = 0; cnt <= 8; cnt++) {
            uint64_t in[8] = {0};
            uint32_t outcnt = 4;
            uint64_t out[4] = {0};
            kern_return_t kr = IOConnectCallScalarMethod(conn, sel, in, cnt, out, &outcnt);

            /* Track the most interesting (non-BadArg) result */
            if (kr != 0xe00002c2 && kr != best_kr) {
                best_kr = kr;
                best_cnt = cnt;
            }
        }

        if (best_kr != 0xe00002c2) {
            printf("  Sel %2u: cnt=%d => 0x%08x (%s)\n",
                   sel, best_cnt, best_kr, err_name(best_kr));
            found++;
        }
    }

    if (found == 0)
        printf("  All selectors 13-99 return BadArg with 0-8 scalar inputs\n");
}

/* ================================================================
 * Phase 4: Compare IOThunderboltController vs IOThunderboltControllerType7
 * ================================================================ */
static void probe_controller_types(void) {
    printf("\n=== Phase 4: Controller Type Comparison ===\n");

    const char *classes[] = {
        "IOThunderboltController",
        "IOThunderboltControllerType7",
        "IOThunderboltLocalNode",
        "IOThunderboltPort",
        "IOThunderboltSwitch",
        "IOThunderboltNHI",
        NULL
    };

    for (int i = 0; classes[i]; i++) {
        io_service_t svc = IOServiceGetMatchingService(
            kIOMainPortDefault, IOServiceMatching(classes[i]));
        if (!svc) {
            printf("  %-35s NOT FOUND\n", classes[i]);
            continue;
        }

        io_connect_t conn = 0;
        /* Try type 42 (official) and type 0 */
        kern_return_t kr42 = IOServiceOpen(svc, mach_task_self(), 42, &conn);
        if (kr42 == 0) IOServiceClose(conn);

        kern_return_t kr0 = IOServiceOpen(svc, mach_task_self(), 0, &conn);
        if (kr0 == 0) IOServiceClose(conn);

        printf("  %-35s FOUND  type0=0x%x(%s) type42=0x%x(%s)\n",
               classes[i], kr0, err_name(kr0), kr42, err_name(kr42));

        IOObjectRelease(svc);
    }
}

/* ================================================================
 * Phase 5: Notification/callback registration test
 * The startStatic() function calls IOCreateReceivePort(0x39, &port)
 * after IOServiceOpen, suggesting the UC registers a notification port.
 * Test if sel 0/1 might be notification setup via async methods.
 * ================================================================ */
static void probe_notification_paths(io_connect_t conn) {
    printf("\n=== Phase 5: Notification / Async Paths ===\n");

    /* Try IOConnectSetNotificationPort */
    mach_port_t port;
    kern_return_t kr = mach_port_allocate(mach_task_self(),
                                           MACH_PORT_RIGHT_RECEIVE, &port);
    if (kr) {
        printf("  mach_port_allocate failed: 0x%x\n", kr);
        return;
    }

    /* Try setting notification ports on various types */
    for (uint32_t type = 0; type < 5; type++) {
        kr = IOConnectSetNotificationPort(conn, type, port, 0);
        printf("  IOConnectSetNotificationPort(type=%u) => 0x%08x (%s)\n",
               type, kr, err_name(kr));
    }

    /* Try async method calls on sel 0 and 1 */
    uint64_t in6[6] = {0};
    uint64_t out[4];
    uint32_t outcnt = 4;

    /* IOConnectCallAsyncScalarMethod requires a wakeup port */
    io_async_ref64_t asyncRef;
    asyncRef[kIOAsyncCalloutFuncIndex] = (uint64_t)(uintptr_t)0;  /* callback */
    asyncRef[kIOAsyncCalloutRefconIndex] = 0;

    kr = IOConnectCallAsyncScalarMethod(conn, 0, port,
                                         asyncRef, kIOAsyncCalloutCount,
                                         in6, 6, out, &outcnt);
    printf("  IOConnectCallAsyncScalarMethod(sel=0) => 0x%08x (%s)\n", kr, err_name(kr));

    kr = IOConnectCallAsyncScalarMethod(conn, 1, port,
                                         asyncRef, kIOAsyncCalloutCount,
                                         in6, 6, out, &outcnt);
    printf("  IOConnectCallAsyncScalarMethod(sel=1) => 0x%08x (%s)\n", kr, err_name(kr));

    mach_port_destroy(mach_task_self(), port);
}

/* ================================================================
 * Phase 6: Struct-based method exploration
 * Although the known API uses scalar methods, the kext may have
 * additional struct-based external methods beyond selector 12.
 * ================================================================ */
static void probe_struct_methods(io_connect_t conn) {
    printf("\n=== Phase 6: Struct Input Exploration ===\n");

    /* Try struct methods on interesting selectors */
    uint32_t test_sels[] = {0, 4, 5, 8, 9, 10, 13, 20, 50};
    int num_sels = sizeof(test_sels) / sizeof(test_sels[0]);

    for (int i = 0; i < num_sels; i++) {
        uint32_t sel = test_sels[i];

        /* Struct input: 64-byte zero buffer */
        uint8_t strin[64] = {0};
        uint8_t strout[256] = {0};
        size_t stroutsz = sizeof(strout);

        kern_return_t kr = IOConnectCallStructMethod(conn, sel,
            strin, sizeof(strin), strout, &stroutsz);
        printf("  Sel %2u struct(64 zero) => 0x%08x (%s)",
               sel, kr, err_name(kr));
        if (kr == 0 && stroutsz > 0) {
            printf(" out_sz=%zu", stroutsz);
        }
        printf("\n");

        /* Struct with sub-command header: first u32 = selector as subcmd */
        memset(strin, 0, sizeof(strin));
        *(uint32_t *)strin = sel;  /* sub-command echo */
        stroutsz = sizeof(strout);
        kr = IOConnectCallStructMethod(conn, sel,
            strin, sizeof(strin), strout, &stroutsz);
        if (kr != 0xe00002c2) {
            printf("  Sel %2u struct(subcmd=%u) => 0x%08x (%s)\n",
                   sel, sel, kr, err_name(kr));
        }

        /* TB domain UUID layout: 16-byte UUID + 8-byte route + 4-byte adapter */
        memset(strin, 0, sizeof(strin));
        /* Dummy UUID */
        strin[0] = 0x3A; strin[1] = 0x0F; strin[2] = 0x59; strin[3] = 0x6B;
        /* route string = 0 (local) */
        /* adapter = 0 */
        stroutsz = sizeof(strout);
        kr = IOConnectCallStructMethod(conn, sel,
            strin, 28, strout, &stroutsz);
        if (kr != 0xe00002c2) {
            printf("  Sel %2u struct(UUID+route) => 0x%08x (%s)\n",
                   sel, kr, err_name(kr));
        }
    }
}

int main(int argc, char **argv) {
    printf("=== IOThunderboltFamilyUserClient Structured Probe ===\n");
    printf("=== MacBook Air M5 (T8142), macOS 26.3.1           ===\n\n");

    /* Find the controller */
    io_service_t svc = IOServiceGetMatchingService(
        kIOMainPortDefault, IOServiceMatching("IOThunderboltController"));
    if (!svc) {
        printf("FATAL: IOThunderboltController not found in IORegistry\n");
        return 1;
    }

    /* Phase 4: Compare controller types first */
    probe_controller_types();

    /* Open with type 0 (known to work from prior research) */
    printf("\n=== Opening with type 0 ===\n");
    io_connect_t conn0 = try_open(svc, 0);

    /* Also try official type 42 */
    printf("\n=== Opening with type 42 (official from IOThunderboltLib) ===\n");
    io_connect_t conn42 = try_open(svc, 42);

    IOObjectRelease(svc);

    /* Use whichever connection works; prefer type 42 */
    io_connect_t conn = conn42 ? conn42 : conn0;
    if (!conn) {
        printf("FATAL: Could not open IOThunderboltController\n");
        return 1;
    }

    printf("\nUsing connection type %s (conn=%u)\n",
           conn42 ? "42" : "0", conn);

    /* Phase 2: Probe all known selectors with correct shapes */
    printf("\n=== Phase 2: Known Selector Probes ===\n");
    probe_configRead(conn);
    probe_configWrite(conn);
    probe_i2cCommand(conn);
    probe_setI2CClockRate(conn);
    probe_iecsCommand(conn);
    probe_findCapability(conn);
    probe_configReadJTAG(conn);
    probe_configWriteJTAG(conn);
    probe_hostDeviceConnect(conn);
    probe_routerOperation(conn);
    probe_getTraceCount(conn);
    probe_getTraceInfo(conn);
    probe_readTraceData(conn);

    /* Phase 3: Extended selectors */
    probe_extended_selectors(conn);

    /* Phase 5: Notification paths */
    probe_notification_paths(conn);

    /* Phase 6: Struct methods */
    probe_struct_methods(conn);

    /* Cleanup */
    if (conn0) IOServiceClose(conn0);
    if (conn42 && conn42 != conn0) IOServiceClose(conn42);

    printf("\n=== Probe Complete ===\n");
    return 0;
}
