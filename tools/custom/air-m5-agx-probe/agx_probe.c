/*
 * agx_probe.c — AGXDeviceUserClient access and selector probe
 * Air M5 Phase 8.9: GPU attack surface analysis
 *
 * Tests:
 * 1. IOServiceOpen from unprivileged (type 0-3)
 * 2. External method selector enumeration (0-63)
 * 3. Shared memory mapping via clientMemoryForType
 * 4. Notification port registration
 *
 * Build: clang -o agx_probe agx_probe.c -framework IOKit -framework CoreFoundation
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/time.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>

static const char *kern_return_name(kern_return_t kr) {
    switch (kr) {
        case KERN_SUCCESS: return "SUCCESS";
        case 0xe00002c2: return "kIOReturnNotPrivileged";
        case 0xe00002bc: return "kIOReturnNotPermitted";
        case 0xe00002be: return "kIOReturnUnsupported";
        case 0xe00002c7: return "kIOReturnNotReady";
        case 0xe00002c9: return "kIOReturnExclusiveAccess";
        case 0xe00002ed: return "kIOReturnBadArgument";
        case 0xe00002eb: return "kIOReturnInternalError";
        case 0xe00002d8: return "kIOReturnNoMemory";
        case 0xe00002cd: return "kIOReturnAborted";
        case 0xe00002f0: return "kIOReturnNoResources";
        case 0xe00002c5: return "kIOReturnBusy";
        default: return "UNKNOWN";
    }
}

/* Phase 1: Try to open AGXDeviceUserClient */
static io_connect_t try_open_agx(int type) {
    CFMutableDictionaryRef match = IOServiceMatching("AGXAcceleratorG17G");
    if (!match) {
        fprintf(stderr, "[-] IOServiceMatching failed\n");
        return 0;
    }

    io_service_t service = IOServiceGetMatchingService(kIOMainPortDefault, match);
    if (!service) {
        fprintf(stderr, "[-] No AGXAcceleratorG17G service found\n");
        return 0;
    }

    io_connect_t conn = 0;
    kern_return_t kr = IOServiceOpen(service, mach_task_self(), type, &conn);
    printf("[*] IOServiceOpen(AGXAcceleratorG17G, type=%d) = 0x%x (%s)\n",
           type, kr, kern_return_name(kr));

    IOObjectRelease(service);
    if (kr != KERN_SUCCESS) return 0;
    return conn;
}

/* Phase 2: Probe external method selectors */
static void probe_selectors(io_connect_t conn, uint32_t max_sel) {
    printf("\n[*] Probing selectors 0-%u...\n", max_sel - 1);

    int success_count = 0, unsupported = 0, not_priv = 0, bad_arg = 0;
    int not_ready = 0, other = 0;

    for (uint32_t sel = 0; sel < max_sel; sel++) {
        /* Try scalar call first (simplest) */
        uint64_t input[1] = {0};
        uint64_t output[4] = {0};
        uint32_t outputCnt = 4;

        struct timeval t1, t2;
        gettimeofday(&t1, NULL);

        kern_return_t kr = IOConnectCallScalarMethod(conn, sel, input, 0, output, &outputCnt);

        gettimeofday(&t2, NULL);
        long us = (t2.tv_sec - t1.tv_sec) * 1000000 + (t2.tv_usec - t1.tv_usec);

        switch (kr) {
            case KERN_SUCCESS:
                printf("  [+] sel %3u: SUCCESS (outputCnt=%u, time=%ldus)\n", sel, outputCnt, us);
                if (outputCnt > 0) {
                    printf("       output:");
                    for (uint32_t i = 0; i < outputCnt; i++)
                        printf(" 0x%llx", output[i]);
                    printf("\n");
                }
                success_count++;
                break;
            case 0xe00002be: unsupported++; break;
            case 0xe00002c2: not_priv++;
                if (sel < 32) printf("  [!] sel %3u: NotPrivileged (time=%ldus)\n", sel, us);
                break;
            case 0xe00002c7: not_ready++; break;
            case 0xe00002ed:
                bad_arg++;
                if (sel < 64) printf("  [?] sel %3u: BadArgument — handler exists, needs input (time=%ldus)\n", sel, us);
                break;
            default:
                other++;
                printf("  [?] sel %3u: 0x%x (%s) time=%ldus\n", sel, kr, kern_return_name(kr), us);
                break;
        }
    }

    printf("\n[*] Selector summary (%u total):\n", max_sel);
    printf("    SUCCESS:       %d\n", success_count);
    printf("    BadArgument:   %d (handler exists, needs valid input)\n", bad_arg);
    printf("    NotPrivileged: %d\n", not_priv);
    printf("    Unsupported:   %d\n", unsupported);
    printf("    NotReady:      %d\n", not_ready);
    printf("    Other:         %d\n", other);
}

/* Phase 2b: Probe with struct input for selectors that returned BadArgument */
static void probe_struct_selectors(io_connect_t conn, uint32_t max_sel) {
    printf("\n[*] Re-probing with struct input (selectors 0-%u)...\n", max_sel - 1);

    for (uint32_t sel = 0; sel < max_sel; sel++) {
        /* First check if scalar returned BadArgument */
        uint64_t scalar_out[4] = {0};
        uint32_t scalar_cnt = 4;
        kern_return_t kr_scalar = IOConnectCallScalarMethod(conn, sel, NULL, 0, scalar_out, &scalar_cnt);

        if (kr_scalar != 0xe00002ed) continue; /* Only test BadArgument selectors */

        /* Try with struct input */
        char input_buf[256] = {0};
        char output_buf[4096] = {0};
        size_t output_size = sizeof(output_buf);

        kern_return_t kr = IOConnectCallStructMethod(conn, sel, input_buf, sizeof(input_buf),
                                                      output_buf, &output_size);

        if (kr != kr_scalar) {
            printf("  [!] sel %3u: scalar=BadArgument → struct=0x%x (%s) outsize=%zu\n",
                   sel, kr, kern_return_name(kr), output_size);
        }
    }
}

/* Phase 3: Test shared memory mapping */
static void probe_shared_memory(io_connect_t conn) {
    printf("\n[*] Probing clientMemoryForType (types 0-15)...\n");

    for (uint32_t type = 0; type < 16; type++) {
        mach_vm_address_t addr = 0;
        mach_vm_size_t size = 0;

        kern_return_t kr = IOConnectMapMemory64(conn, type, mach_task_self(),
                                                 &addr, &size, kIOMapAnywhere);
        if (kr == KERN_SUCCESS) {
            printf("  [+] type %2u: MAPPED at 0x%llx, size %llu bytes (%.1f MB)\n",
                   type, addr, size, (double)size / (1024*1024));
            /* Don't unmap yet — just document */
            IOConnectUnmapMemory64(conn, type, mach_task_self(), addr);
        } else if (kr != 0xe00002be && kr != 0xe00002ed) {
            printf("  [?] type %2u: 0x%x (%s)\n", type, kr, kern_return_name(kr));
        }
    }
}

/* Phase 4: Test notification registration */
static void probe_notifications(io_connect_t conn) {
    printf("\n[*] Probing notification port registration (types 0-7)...\n");

    mach_port_t notify_port;
    mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &notify_port);

    for (uint32_t type = 0; type < 8; type++) {
        kern_return_t kr = IOConnectSetNotificationPort(conn, type, notify_port, 0);
        printf("  [*] notification type %u: 0x%x (%s)\n", type, kr, kern_return_name(kr));
    }

    mach_port_deallocate(mach_task_self(), notify_port);
}

int main(int argc, char *argv[]) {
    printf("=== AGX GPU Deep Probe — Air M5 Phase 8.9 ===\n");
    printf("uid=%d, pid=%d\n\n", getuid(), getpid());

    uint32_t max_sel = 64;
    if (argc > 1) max_sel = atoi(argv[1]);

    /* Try all connection types */
    io_connect_t conn = 0;
    for (int type = 0; type < 4; type++) {
        io_connect_t c = try_open_agx(type);
        if (c && !conn) conn = c;
        else if (c) IOServiceClose(c);
    }

    if (!conn) {
        printf("\n[-] Could not open AGXDeviceUserClient from unprivileged.\n");
        printf("    This is expected — GPU access normally requires IOAccelerator entitlement\n");
        printf("    or goes through IOGPUDevice framework path.\n");

        /* Try alternative matching */
        printf("\n[*] Trying alternative GPU service matches...\n");

        const char *alt_classes[] = {
            "IOGPUDevice", "IOAccelerator", "AGXAccelerator",
            "AGXSharedUserClient", "AGXCommandQueue", NULL
        };

        for (int i = 0; alt_classes[i]; i++) {
            CFMutableDictionaryRef m = IOServiceMatching(alt_classes[i]);
            if (!m) continue;
            io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, m);
            if (svc) {
                io_connect_t c = 0;
                kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &c);
                printf("  [*] IOServiceOpen(%s, type=0) = 0x%x (%s)\n",
                       alt_classes[i], kr, kern_return_name(kr));
                if (kr == KERN_SUCCESS && !conn) conn = c;
                else if (c) IOServiceClose(c);
                IOObjectRelease(svc);
            }
        }

        /* Try via IOGPUFamily — the normal userspace path */
        printf("\n[*] Trying IOGPUDevice (the Metal/framework path)...\n");
        io_iterator_t iter;
        CFMutableDictionaryRef m = IOServiceMatching("IOGPUDevice");
        if (m && IOServiceGetMatchingServices(kIOMainPortDefault, m, &iter) == KERN_SUCCESS) {
            io_service_t svc;
            while ((svc = IOIteratorNext(iter))) {
                io_connect_t c = 0;
                kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &c);
                io_name_t name;
                IORegistryEntryGetName(svc, name);
                printf("  [*] IOServiceOpen(%s, type=0) = 0x%x (%s)\n",
                       name, kr, kern_return_name(kr));
                if (kr == KERN_SUCCESS && !conn) conn = c;
                else if (c) IOServiceClose(c);
                IOObjectRelease(svc);
            }
            IOObjectRelease(iter);
        }
    }

    if (!conn) {
        printf("\n[-] No GPU UserClient accessible from unprivileged. Exiting.\n");
        return 1;
    }

    printf("\n[+] Got AGX connection: 0x%x\n", conn);

    /* Probe selectors */
    probe_selectors(conn, max_sel);

    /* Re-probe BadArgument selectors with struct input */
    probe_struct_selectors(conn, max_sel > 64 ? 64 : max_sel);

    /* Test shared memory */
    probe_shared_memory(conn);

    /* Test notifications */
    probe_notifications(conn);

    IOServiceClose(conn);
    printf("\n[*] Done.\n");
    return 0;
}
