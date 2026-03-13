/*
 * agx_probe.c — AGXDeviceUserClient comprehensive probe for A18 Pro (G17P)
 *
 * Probes:
 * 1. IOServiceOpen from unprivileged process (types 0-5)
 * 2. External method selector enumeration (0-511) with timing
 * 3. Struct vs scalar input discrimination
 * 4. Shared memory mapping via clientMemoryForType (0-31)
 * 5. Notification port registration
 * 6. IOConnectTrap probing (trap0-trap5)
 * 7. GPU shared memory region analysis (128MB carveout)
 *
 * Build: clang -o agx_probe agx_probe.c -framework IOKit -framework CoreFoundation
 * Usage: ./agx_probe [max_selector]
 *
 * Authorized security research — MacBook Neo A18 Pro (t8140)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/time.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>

#define DEFAULT_MAX_SEL 512
#define STRUCT_BUF_SIZE 4096

static const char *kr_name(kern_return_t kr) {
    switch (kr) {
        case KERN_SUCCESS:        return "SUCCESS";
        case 0xe00002c2:          return "NotPrivileged";
        case 0xe00002bc:          return "NotPermitted";
        case 0xe00002be:          return "Unsupported";
        case 0xe00002c7:          return "NotReady";
        case 0xe00002c9:          return "ExclusiveAccess";
        case 0xe00002ed:          return "BadArgument";
        case 0xe00002eb:          return "InternalError";
        case 0xe00002d8:          return "NoMemory";
        case 0xe00002cd:          return "Aborted";
        case 0xe00002f0:          return "NoResources";
        case 0xe00002c5:          return "Busy";
        case 0xe00002e2:          return "NoDevice";
        case 0xe00002d2:          return "NotOpen";
        case 0xe00002e9:          return "Timeout";
        case 0xe00002ca:          return "BadMessageID";
        case 0xe00002c1:          return "NotAttached";
        case 0xe00002ce:          return "NotFound";
        default:                  return "Other";
    }
}

static long time_us(struct timeval *t1, struct timeval *t2) {
    return (t2->tv_sec - t1->tv_sec) * 1000000 + (t2->tv_usec - t1->tv_usec);
}

/* Phase 1: Open AGX UserClient */
static io_connect_t open_agx(void) {
    /* Try the correct class for A18 Pro */
    const char *classes[] = {
        "AGXAcceleratorG17P",  /* A18 Pro */
        "AGXAccelerator",      /* Generic */
        "IOGPUDevice",         /* Framework path */
        NULL
    };

    for (int ci = 0; classes[ci]; ci++) {
        for (uint32_t type = 0; type < 6; type++) {
            CFMutableDictionaryRef match = IOServiceMatching(classes[ci]);
            if (!match) continue;

            io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
            if (!svc) continue;

            io_connect_t conn = 0;
            kern_return_t kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
            printf("[*] IOServiceOpen(%s, type=%u) = 0x%x (%s)\n",
                   classes[ci], type, kr, kr_name(kr));
            IOObjectRelease(svc);

            if (kr == KERN_SUCCESS) return conn;
        }
    }

    /* Try iterating all IOGPUDevice instances */
    printf("\n[*] Trying IOGPUDevice iterator...\n");
    io_iterator_t iter;
    CFMutableDictionaryRef m = IOServiceMatching("IOGPUDevice");
    if (m && IOServiceGetMatchingServices(kIOMainPortDefault, m, &iter) == KERN_SUCCESS) {
        io_service_t svc;
        while ((svc = IOIteratorNext(iter))) {
            io_name_t name;
            IORegistryEntryGetName(svc, name);
            for (uint32_t type = 0; type < 4; type++) {
                io_connect_t conn = 0;
                kern_return_t kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
                printf("  [*] IOServiceOpen(%s, type=%u) = 0x%x (%s)\n",
                       name, type, kr, kr_name(kr));
                if (kr == KERN_SUCCESS) {
                    IOObjectRelease(svc);
                    IOObjectRelease(iter);
                    return conn;
                }
            }
            IOObjectRelease(svc);
        }
        IOObjectRelease(iter);
    }

    return 0;
}

/* Phase 2: Selector enumeration with timing and error classification */
typedef struct {
    uint32_t sel;
    kern_return_t kr;
    long time_us;
    int has_output;
    uint64_t output[4];
    uint32_t output_cnt;
} sel_result_t;

static void probe_selectors(io_connect_t conn, uint32_t max_sel, sel_result_t *results) {
    printf("\n=== Phase 2: Selector Enumeration (0-%u) ===\n", max_sel - 1);

    int counts[16] = {0};  /* Bucket by error code category */
    long max_time = 0;
    uint32_t max_time_sel = 0;

    for (uint32_t sel = 0; sel < max_sel; sel++) {
        uint64_t output[4] = {0};
        uint32_t outputCnt = 4;
        struct timeval t1, t2;

        gettimeofday(&t1, NULL);
        kern_return_t kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, output, &outputCnt);
        gettimeofday(&t2, NULL);
        long us = time_us(&t1, &t2);

        results[sel].sel = sel;
        results[sel].kr = kr;
        results[sel].time_us = us;
        results[sel].output_cnt = outputCnt;
        if (kr == KERN_SUCCESS) {
            results[sel].has_output = 1;
            memcpy(results[sel].output, output, sizeof(output));
        }

        if (us > max_time) { max_time = us; max_time_sel = sel; }

        /* Print interesting results */
        if (kr == KERN_SUCCESS) {
            printf("  [+] sel %3u: SUCCESS (outputCnt=%u, %ldus)", sel, outputCnt, us);
            for (uint32_t i = 0; i < outputCnt && i < 4; i++)
                printf(" out[%u]=0x%llx", i, output[i]);
            printf("\n");
        } else if (kr != 0xe00002be && kr != 0xe00002ed && kr != 0xe00002c2) {
            /* Not Unsupported/BadArg/NotPrivileged — unusual */
            printf("  [!] sel %3u: 0x%x (%s) %ldus\n", sel, kr, kr_name(kr), us);
        } else if (us > 1000) {
            /* Timing anomaly */
            printf("  [T] sel %3u: %s but %ldus (slow)\n", sel, kr_name(kr), us);
        }
    }

    /* Summary */
    int success = 0, bad_arg = 0, not_priv = 0, unsup = 0, other = 0;
    for (uint32_t i = 0; i < max_sel; i++) {
        switch (results[i].kr) {
            case KERN_SUCCESS:   success++; break;
            case 0xe00002ed:     bad_arg++; break;
            case 0xe00002c2:     not_priv++; break;
            case 0xe00002be:     unsup++; break;
            default:             other++; break;
        }
    }

    printf("\n  Summary:\n");
    printf("    SUCCESS:       %d\n", success);
    printf("    BadArgument:   %d (handler exists)\n", bad_arg);
    printf("    NotPrivileged: %d\n", not_priv);
    printf("    Unsupported:   %d (no handler)\n", unsup);
    printf("    Other:         %d\n", other);
    printf("    Max timing:    sel %u = %ldus\n", max_time_sel, max_time);
}

/* Phase 3: Struct input probing for BadArgument selectors */
static void probe_struct_input(io_connect_t conn, uint32_t max_sel, sel_result_t *results) {
    printf("\n=== Phase 3: Struct Input Probing (BadArg selectors) ===\n");

    int changed = 0;
    for (uint32_t sel = 0; sel < max_sel; sel++) {
        if (results[sel].kr != 0xe00002ed) continue; /* Only BadArgument */

        /* Try various struct sizes */
        uint32_t sizes[] = {8, 16, 32, 64, 128, 256, 512, 1024, 4096};
        for (int si = 0; si < (int)(sizeof(sizes)/sizeof(sizes[0])); si++) {
            char inbuf[4096] = {0};
            char outbuf[4096] = {0};
            size_t outsize = sizeof(outbuf);

            kern_return_t kr = IOConnectCallStructMethod(conn, sel,
                inbuf, sizes[si], outbuf, &outsize);

            if (kr != results[sel].kr) {
                printf("  [!] sel %3u: scalar=BadArg → struct(%u bytes)=0x%x (%s) outsize=%zu\n",
                       sel, sizes[si], kr, kr_name(kr), outsize);
                changed++;
                break; /* Found different behavior, move on */
            }
        }
    }
    printf("  %d selectors changed behavior with struct input\n", changed);
}

/* Phase 4: Shared memory mapping */
static void probe_shared_memory(io_connect_t conn) {
    printf("\n=== Phase 4: Shared Memory Mapping (types 0-31) ===\n");

    int mapped = 0;
    for (uint32_t type = 0; type < 32; type++) {
        mach_vm_address_t addr = 0;
        mach_vm_size_t size = 0;

        kern_return_t kr = IOConnectMapMemory64(conn, type, mach_task_self(),
                                                 &addr, &size, kIOMapAnywhere);
        if (kr == KERN_SUCCESS) {
            printf("  [+] type %2u: MAPPED at 0x%llx, size %llu bytes (%.2f MB)\n",
                   type, addr, size, (double)size / (1024*1024));
            mapped++;

            /* Read first 64 bytes to check content */
            printf("       first 32 bytes:");
            unsigned char *p = (unsigned char *)(uintptr_t)addr;
            for (int i = 0; i < 32; i++) printf(" %02x", p[i]);
            printf("\n");

            /* Check if writable */
            unsigned char orig = p[0];
            p[0] = 0xAA;
            if (p[0] == 0xAA) {
                printf("       [!] WRITABLE — shared memory is read-write\n");
                p[0] = orig; /* Restore */
            } else {
                printf("       [i] Read-only mapping\n");
            }

            IOConnectUnmapMemory64(conn, type, mach_task_self(), addr);
        } else if (kr != 0xe00002be && kr != 0xe00002ed) {
            printf("  [?] type %2u: 0x%x (%s)\n", type, kr, kr_name(kr));
        }
    }
    printf("  %d memory types mapped\n", mapped);
}

/* Phase 5: Notification port */
static void probe_notifications(io_connect_t conn) {
    printf("\n=== Phase 5: Notification Port Registration (types 0-15) ===\n");

    mach_port_t port;
    mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);

    for (uint32_t type = 0; type < 16; type++) {
        kern_return_t kr = IOConnectSetNotificationPort(conn, type, port, 0);
        if (kr == KERN_SUCCESS) {
            printf("  [+] type %2u: Notification registered\n", type);
        } else if (kr != 0xe00002be) {
            printf("  [?] type %2u: 0x%x (%s)\n", type, kr, kr_name(kr));
        }
    }

    mach_port_deallocate(mach_task_self(), port);
}

/* Phase 6: IOConnectTrap probing */
static void probe_traps(io_connect_t conn) {
    printf("\n=== Phase 6: IOConnectTrap Probing ===\n");

    for (int trap = 0; trap <= 6; trap++) {
        struct timeval t1, t2;
        gettimeofday(&t1, NULL);
        kern_return_t kr;

        switch (trap) {
            case 0: kr = IOConnectTrap0(conn, 0); break;
            case 1: kr = IOConnectTrap1(conn, 0, 0); break;
            case 2: kr = IOConnectTrap2(conn, 0, 0, 0); break;
            case 3: kr = IOConnectTrap3(conn, 0, 0, 0, 0); break;
            case 4: kr = IOConnectTrap4(conn, 0, 0, 0, 0, 0); break;
            case 5: kr = IOConnectTrap5(conn, 0, 0, 0, 0, 0, 0); break;
            default: kr = IOConnectTrap6(conn, 0, 0, 0, 0, 0, 0, 0); break;
        }

        gettimeofday(&t2, NULL);
        long us = time_us(&t1, &t2);
        printf("  [*] IOConnectTrap%d: 0x%x (%s) %ldus\n", trap, kr, kr_name(kr), us);
    }
}

/* Phase 7: Scalar input sensitivity testing for interesting selectors */
static void probe_scalar_sensitivity(io_connect_t conn, sel_result_t *results, uint32_t max_sel) {
    printf("\n=== Phase 7: Scalar Input Sensitivity (Success + BadArg selectors) ===\n");

    uint64_t test_values[] = {0, 1, 0xFFFFFFFF, 0xFFFFFFFFFFFFFFFF, 0xdeadbeef};
    uint32_t scalar_counts[] = {1, 2, 4, 8};

    for (uint32_t sel = 0; sel < max_sel && sel < 128; sel++) {
        if (results[sel].kr != KERN_SUCCESS && results[sel].kr != 0xe00002ed) continue;

        int any_diff = 0;
        kern_return_t base_kr = results[sel].kr;

        for (int sc = 0; sc < 4; sc++) {
            for (int vi = 0; vi < 5; vi++) {
                uint64_t input[8];
                for (int k = 0; k < 8; k++) input[k] = test_values[vi];
                uint64_t output[4] = {0};
                uint32_t outputCnt = 4;

                kern_return_t kr = IOConnectCallScalarMethod(conn, sel,
                    input, scalar_counts[sc], output, &outputCnt);

                if (kr != base_kr) {
                    if (!any_diff) {
                        printf("  [!] sel %3u (base=%s):\n", sel, kr_name(base_kr));
                        any_diff = 1;
                    }
                    printf("       %u scalars, val=0x%llx → 0x%x (%s)\n",
                           scalar_counts[sc], test_values[vi], kr, kr_name(kr));
                }
            }
        }
    }
}

int main(int argc, char *argv[]) {
    printf("=== AGX GPU Probe — MacBook Neo A18 Pro (t8140) ===\n");
    printf("uid=%d, pid=%d\n\n", getuid(), getpid());

    uint32_t max_sel = DEFAULT_MAX_SEL;
    if (argc > 1) max_sel = atoi(argv[1]);
    if (max_sel > 1024) max_sel = 1024;

    /* Phase 1: Open */
    printf("=== Phase 1: Opening AGXDeviceUserClient ===\n");
    io_connect_t conn = open_agx();
    if (!conn) {
        printf("\n[-] No AGX UserClient accessible. Exiting.\n");
        return 1;
    }
    printf("\n[+] Got AGX connection: 0x%x\n", conn);

    /* Allocate results array */
    sel_result_t *results = calloc(max_sel, sizeof(sel_result_t));
    if (!results) { perror("calloc"); return 1; }

    /* Phase 2: Selector enumeration */
    probe_selectors(conn, max_sel, results);

    /* Phase 3: Struct input probing */
    probe_struct_input(conn, max_sel, results);

    /* Phase 4: Shared memory */
    probe_shared_memory(conn);

    /* Phase 5: Notifications */
    probe_notifications(conn);

    /* Phase 6: Traps */
    probe_traps(conn);

    /* Phase 7: Scalar sensitivity */
    probe_scalar_sensitivity(conn, results, max_sel);

    free(results);
    IOServiceClose(conn);
    printf("\n=== Done ===\n");
    return 0;
}
