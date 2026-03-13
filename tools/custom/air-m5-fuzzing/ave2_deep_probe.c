/*
 * ave2_deep_probe.c — AppleAVE2Driver deep selector & struct probing
 *
 * AVE2 opens from unprivileged (types 0-10, ALL succeed).
 * Sels 1-10 return BadArg (0xe00002c2) — handlers exist, need correct format.
 * This probe:
 * 1. Extended selector sweep (0-255)
 * 2. Struct input format testing on sels 1-10
 * 3. Connection limits (how many simultaneous?)
 * 4. Memory mapping attempts
 * 5. SPU profile driver analysis
 *
 * Authorized security research — MacBook Air M5 (T8142)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>

static io_connect_t open_ave2(uint32_t type) {
    CFMutableDictionaryRef match = IOServiceMatching("AppleAVE2Driver");
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
    if (!svc) return 0;

    io_connect_t conn = 0;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
    IOObjectRelease(svc);
    return (kr == KERN_SUCCESS) ? conn : 0;
}

static io_connect_t open_spu(uint32_t type) {
    CFMutableDictionaryRef match = IOServiceMatching("AppleSPUProfileDriver");
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
    if (!svc) return 0;

    io_connect_t conn = 0;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
    IOObjectRelease(svc);
    return (kr == KERN_SUCCESS) ? conn : 0;
}

static void extended_selector_sweep(io_connect_t conn, const char *name, uint32_t type) {
    printf("\n=== %s type=%u: Selector Sweep 0-255 ===\n", name, type);

    int dispatched = 0;
    for (uint32_t sel = 0; sel < 256; sel++) {
        /* Scalar */
        uint64_t out[16] = {0};
        uint32_t outcnt = 16;
        kern_return_t kr = IOConnectCallScalarMethod(conn, sel,
            NULL, 0, out, &outcnt);

        if (kr != 0xe00002c7) { /* Not MIG_BAD_ID */
            printf("  sel %3u scalar: 0x%x", sel, kr);
            if (kr == KERN_SUCCESS && outcnt > 0) {
                printf(" out[%u]={", outcnt);
                for (uint32_t i = 0; i < outcnt && i < 4; i++)
                    printf("0x%llx,", out[i]);
                printf("}");
            }
            printf("\n");
            dispatched++;
        }
    }
    printf("  Dispatched: %d/256 selectors\n", dispatched);
}

static void struct_format_probe(io_connect_t conn, uint32_t sel) {
    printf("\n  --- sel %u struct format testing ---\n", sel);

    /* Test various struct sizes */
    size_t sizes[] = {4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096};
    for (int i = 0; i < 11; i++) {
        char *buf = calloc(1, sizes[i]);
        char outbuf[4096] = {0};
        size_t outsize = sizeof(outbuf);

        kern_return_t kr = IOConnectCallStructMethod(conn, sel,
            buf, sizes[i], outbuf, &outsize);

        if (kr != 0xe00002c2) { /* Different from BadArg = interesting */
            printf("    size=%4zu: 0x%x", sizes[i], kr);
            if (kr == KERN_SUCCESS && outsize > 0)
                printf(" out=%zu bytes", outsize);
            printf(" *** DIFFERENT ***\n");
        }
        free(buf);
    }

    /* Test with magic values at offset 0 */
    uint32_t magics[] = {0, 1, 2, 0x100, 0xFFFFFFFF, 0xDEADBEEF};
    for (int i = 0; i < 6; i++) {
        char buf[64] = {0};
        *(uint32_t *)buf = magics[i];
        char outbuf[4096] = {0};
        size_t outsize = sizeof(outbuf);

        kern_return_t kr = IOConnectCallStructMethod(conn, sel,
            buf, 64, outbuf, &outsize);

        if (kr != 0xe00002c2) {
            printf("    magic=0x%x: 0x%x", magics[i], kr);
            if (kr == KERN_SUCCESS && outsize > 0)
                printf(" out=%zu bytes", outsize);
            printf(" *** DIFFERENT ***\n");
        }
    }

    /* Try mixed scalar+struct */
    uint64_t scalars[4] = {0, 1, 2, 3};
    for (uint32_t nscalar = 1; nscalar <= 4; nscalar++) {
        char outbuf[4096] = {0};
        size_t outsize = sizeof(outbuf);
        char inbuf[64] = {0};

        kern_return_t kr = IOConnectCallMethod(conn, sel,
            scalars, nscalar, inbuf, 64,
            NULL, NULL, outbuf, &outsize);

        if (kr != 0xe00002c2 && kr != 0xe00002c7) {
            printf("    scalar[%u]+struct: 0x%x", nscalar, kr);
            if (kr == KERN_SUCCESS && outsize > 0)
                printf(" out=%zu bytes", outsize);
            printf(" *** DIFFERENT ***\n");
        }
    }
}

static void connection_limit_test(void) {
    printf("\n=== AVE2 Connection Limit Test ===\n");

    io_connect_t conns[200];
    int opened = 0;

    CFMutableDictionaryRef match = IOServiceMatching("AppleAVE2Driver");
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
    if (!svc) {
        printf("  Service not found\n");
        return;
    }

    for (int i = 0; i < 200; i++) {
        kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conns[i]);
        if (kr != KERN_SUCCESS) {
            printf("  Connection limit: %d (error 0x%x at connection %d)\n",
                opened, kr, i);
            break;
        }
        opened++;
    }

    if (opened == 200)
        printf("  200+ connections allowed (no limit found)\n");

    /* Cleanup */
    for (int i = 0; i < opened; i++)
        IOServiceClose(conns[i]);

    IOObjectRelease(svc);
}

static void memory_map_test(io_connect_t conn, const char *name) {
    printf("\n=== %s Memory Mapping Test ===\n", name);

    for (uint32_t type = 0; type < 16; type++) {
        mach_vm_address_t addr = 0;
        mach_vm_size_t size = 0;
        kern_return_t kr = IOConnectMapMemory64(conn, type,
            mach_task_self(), &addr, &size, kIOMapAnywhere);

        if (kr == KERN_SUCCESS) {
            printf("  *** Type %u: MAPPED at 0x%llx, size 0x%llx ***\n",
                type, addr, size);
            IOConnectUnmapMemory64(conn, type, mach_task_self(), addr);
        } else if (kr != 0xe00002c2 && kr != 0xe00002c7) {
            printf("  Type %u: 0x%x\n", type, kr);
        }
    }
}

static void notification_port_test(io_connect_t conn, const char *name) {
    printf("\n=== %s Notification Port Test ===\n", name);

    mach_port_t port;
    kern_return_t kr = mach_port_allocate(mach_task_self(),
        MACH_PORT_RIGHT_RECEIVE, &port);
    if (kr != KERN_SUCCESS) return;

    for (uint32_t type = 0; type < 8; type++) {
        kr = IOConnectSetNotificationPort(conn, type, port, 0);
        if (kr == KERN_SUCCESS) {
            printf("  *** Type %u: Notification port SET ***\n", type);
        } else if (kr != 0xe00002c2 && kr != 0xe00002c7) {
            printf("  Type %u: 0x%x\n", type, kr);
        }
    }

    mach_port_deallocate(mach_task_self(), port);
}

int main(void) {
    printf("=== AppleAVE2 / SPU Deep Probe ===\n");
    printf("MacBook Air M5 (T8142), macOS 26.3.1\n");
    printf("PID: %d\n", getpid());

    /* Part 1: AVE2 extended selector sweep (type 0) */
    io_connect_t ave2 = open_ave2(0);
    if (ave2) {
        extended_selector_sweep(ave2, "AppleAVE2Driver", 0);

        /* Part 2: Struct format probing on key selectors */
        printf("\n=== AVE2 Struct Format Probing ===\n");
        for (uint32_t sel = 1; sel <= 10; sel++) {
            struct_format_probe(ave2, sel);
        }

        /* Part 3: Memory mapping */
        memory_map_test(ave2, "AppleAVE2Driver");

        /* Part 4: Notification ports */
        notification_port_test(ave2, "AppleAVE2Driver");

        IOServiceClose(ave2);
    }

    /* Part 5: Connection limits */
    connection_limit_test();

    /* Part 6: SPU Profile Driver deep probe */
    io_connect_t spu = open_spu(0);
    if (spu) {
        extended_selector_sweep(spu, "AppleSPUProfileDriver", 0);

        /* Probe interesting SPU selectors (3, 8, 9 returned 0xe00002e2) */
        printf("\n=== SPU Struct Format Probing ===\n");
        uint32_t spu_sels[] = {3, 8, 9};
        for (int i = 0; i < 3; i++) {
            struct_format_probe(spu, spu_sels[i]);
        }

        memory_map_test(spu, "AppleSPUProfileDriver");
        notification_port_test(spu, "AppleSPUProfileDriver");
        IOServiceClose(spu);
    }

    printf("\n=== Complete ===\n");
    return 0;
}
