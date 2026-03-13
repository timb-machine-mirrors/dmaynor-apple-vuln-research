/*
 * DCP Deep Probe — Phase 8.10.1 continued
 * Target: MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
 *
 * Goals:
 * 1. Binary search for exact struct sizes on DCP proxy selectors
 * 2. Test dcpext1 (Air-only third pipeline) accessibility
 * 3. Probe DCPAVControllerProxy display config manipulation
 * 4. Test IOMobileFramebufferShim with known IOMFB selector patterns
 *
 * SAFETY: No notification port registration (caused WindowServer panic last time)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>

static const char *err_name(kern_return_t kr) {
    switch (kr) {
        case 0: return "SUCCESS";
        case 0xe00002c2: return "NotReady";
        case 0xe00002c1: return "NotPrivileged";
        case 0xe00002e2: return "NotPermitted";
        case 0xe00002bc: return "Error";
        case 0xe00002c7: return "BadArgument";
        case 0xe00002c9: return "Unsupported";
        case 0xe00002ed: return "InternalError";
        case 0xe00002d8: return "NoMemory";
        case 0xe0000001: return "IOMFB_NotOwner";
        default: return "Other";
    }
}

static void hex_dump(const unsigned char *data, size_t len, size_t max) {
    size_t n = len < max ? len : max;
    for (size_t i = 0; i < n; i++) printf("%02x", data[i]);
    if (len > max) printf("...");
}

/*
 * Binary search for exact struct input size that changes error code.
 * Most DCP EPIC selectors return BadArgument for wrong sizes.
 * A size that changes to a DIFFERENT error (or success) reveals the expected format.
 */
static int find_struct_size(io_connect_t conn, uint32_t sel, size_t *found_size) {
    char out_buf[4096];
    size_t out_size;
    kern_return_t baseline_kr, kr;

    /* Get baseline with 0 size */
    out_size = sizeof(out_buf);
    baseline_kr = IOConnectCallStructMethod(conn, sel, NULL, 0, out_buf, &out_size);

    /* Test common EPIC/IOMFB sizes */
    size_t sizes[] = {
        4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64,
        72, 80, 88, 96, 104, 112, 120, 128,
        144, 160, 176, 192, 208, 224, 240, 256,
        288, 320, 384, 448, 512, 640, 768, 896, 1024,
        1536, 2048, 3072, 4096
    };
    int num_sizes = sizeof(sizes) / sizeof(sizes[0]);

    for (int i = 0; i < num_sizes; i++) {
        char *in_buf = calloc(1, sizes[i]);
        if (!in_buf) continue;

        out_size = sizeof(out_buf);
        memset(out_buf, 0, sizeof(out_buf));
        kr = IOConnectCallStructMethod(conn, sel, in_buf, sizes[i], out_buf, &out_size);
        free(in_buf);

        if (kr != baseline_kr) {
            *found_size = sizes[i];
            return 1;
        }
    }
    return 0;
}

/*
 * Test all calling conventions for a selector at a specific struct size.
 */
static void test_selector_full(io_connect_t conn, uint32_t sel, size_t in_size) {
    char *in_buf = calloc(1, in_size);
    char out_buf[4096] = {0};
    size_t out_size;
    kern_return_t kr;

    /* Pure struct */
    out_size = sizeof(out_buf);
    kr = IOConnectCallStructMethod(conn, sel, in_buf, in_size, out_buf, &out_size);
    printf("    struct(%zu→4096): 0x%08x (%s)", in_size, kr, err_name(kr));
    if (kr == KERN_SUCCESS && out_size > 0) {
        printf(" out=%zu [", out_size);
        hex_dump((unsigned char *)out_buf, out_size, 32);
        printf("]");
    }
    printf("\n");

    /* Struct in, no output */
    kr = IOConnectCallStructMethod(conn, sel, in_buf, in_size, NULL, NULL);
    if (kr != 0xe00002c7)
        printf("    struct(%zu→NULL): 0x%08x (%s)\n", in_size, kr, err_name(kr));

    /* Mixed: scalar(1) + struct */
    {
        uint64_t scalar_in[1] = {0};
        out_size = sizeof(out_buf);
        kr = IOConnectCallMethod(conn, sel, scalar_in, 1, in_buf, in_size,
                                 NULL, NULL, out_buf, &out_size);
        if (kr != 0xe00002c7 && kr != 0xe00002c9)
            printf("    mixed(s1+struct%zu→struct): 0x%08x (%s)\n", in_size, kr, err_name(kr));
    }

    /* Try with first 4 bytes = selector ID (some EPIC protocols echo the command) */
    memset(in_buf, 0, in_size);
    *(uint32_t *)in_buf = sel;
    out_size = sizeof(out_buf);
    kr = IOConnectCallStructMethod(conn, sel, in_buf, in_size, out_buf, &out_size);
    if (kr == KERN_SUCCESS && out_size > 0) {
        printf("    struct(%zu,cmd=%u): SUCCESS out=%zu [", in_size, sel, out_size);
        hex_dump((unsigned char *)out_buf, out_size, 32);
        printf("]\n");
    }

    free(in_buf);
}

/*
 * === Section 1: DCP Proxy EPIC struct size discovery ===
 */
static void probe_dcp_proxy_struct_sizes(void) {
    printf("\n========================================\n");
    printf("=== DCP Proxy EPIC Struct Size Discovery ===\n");
    printf("========================================\n\n");

    const char *targets[] = {
        "DCPAVControllerProxy",
        "DCPAVDeviceProxy",
        "DCPAVServiceProxy",
        "DCPAVVideoInterfaceProxy",
        "DCPDPControllerProxy",
        "DCPDPDeviceProxy",
        "DCPDPServiceProxy",
    };
    int num_targets = sizeof(targets) / sizeof(targets[0]);

    for (int t = 0; t < num_targets; t++) {
        io_iterator_t iter;
        kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault,
            IOServiceMatching(targets[t]), &iter);
        if (kr != KERN_SUCCESS) continue;

        io_service_t svc = IOIteratorNext(iter);
        if (!svc) { IOObjectRelease(iter); continue; }

        io_connect_t conn = 0;
        kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
        if (kr != KERN_SUCCESS || !conn) {
            IOObjectRelease(svc); IOObjectRelease(iter);
            continue;
        }

        printf("[%s]\n", targets[t]);

        int found_any = 0;
        for (uint32_t sel = 0; sel < 32; sel++) {
            size_t found_size = 0;
            if (find_struct_size(conn, sel, &found_size)) {
                printf("  sel %2u: SIZE TRANSITION at %zu bytes\n", sel, found_size);
                test_selector_full(conn, sel, found_size);
                found_any++;
            }
        }
        /* Also check sel 5 (returned different on DCPAVControllerProxy) */
        if (!found_any)
            printf("  All selectors 0-31: no size transitions found (all BadArgument regardless of size)\n");

        IOServiceClose(conn);
        IOObjectRelease(svc);
        IOObjectRelease(iter);
    }
}

/*
 * === Section 2: dcpext1 (Air-only third display pipeline) ===
 */
static void probe_dcpext1(void) {
    printf("\n========================================\n");
    printf("=== dcpext1 (Air-only Third Display Pipeline) ===\n");
    printf("========================================\n\n");

    /* dcpext1 services should be accessible through DCP proxy instances.
     * The 3 IOMobileFramebufferShim instances correspond to disp0, dispext0, dispext1.
     * Let's identify and test each one. */

    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault,
        IOServiceMatching("IOMobileFramebufferShim"), &iter);
    if (kr != KERN_SUCCESS) {
        printf("  ERROR: Cannot enumerate IOMobileFramebufferShim\n");
        return;
    }

    int idx = 0;
    io_service_t svc;
    while ((svc = IOIteratorNext(iter)) != 0) {
        /* Get registry entry ID and parent info */
        uint64_t entry_id = 0;
        IORegistryEntryGetRegistryEntryID(svc, &entry_id);

        /* Get the location/name from parent */
        io_name_t name, location;
        IORegistryEntryGetName(svc, name);
        IORegistryEntryGetLocationInPlane(svc, kIOServicePlane, location);

        printf("[IOMobileFramebufferShim #%d] name=%s loc=%s entryID=0x%llx\n",
               idx, name, location, entry_id);

        /* Open with all client types (0-5) */
        for (uint32_t type = 0; type <= 5; type++) {
            io_connect_t conn = 0;
            kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
            if (kr != KERN_SUCCESS) {
                printf("  type %u: BLOCKED (0x%08x)\n", type, kr);
                continue;
            }

            printf("  type %u: OPEN\n", type);

            if (type == 0) {
                /* Test IOMFB-specific selectors with known patterns.
                 * Based on public iOS research, IOMFB selectors use:
                 * - sel 0: getDisplayStatus (scalar out)
                 * - sel 1: setDisplayStatus (struct in)
                 * - sel 2: getDisplayAttributes (struct out)
                 * - sel 70+: display config operations
                 * - sel 93-255: ownership-gated operations
                 */

                /* Test sel 0-2 with various struct sizes */
                for (uint32_t sel = 0; sel <= 2; sel++) {
                    /* Try scalar only */
                    uint64_t scalar_out[16] = {0};
                    uint32_t scalar_cnt = 16;
                    kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, scalar_out, &scalar_cnt);
                    printf("    sel %u scalar(0→16): 0x%08x (%s)", sel, kr, err_name(kr));
                    if (kr == KERN_SUCCESS && scalar_cnt > 0) {
                        printf(" out=[");
                        for (uint32_t j = 0; j < scalar_cnt; j++)
                            printf("0x%llx%s", scalar_out[j], j < scalar_cnt-1 ? "," : "");
                        printf("]");
                    }
                    printf("\n");

                    /* Try struct sizes */
                    size_t try_sizes[] = {4, 8, 16, 32, 64, 128, 256, 512};
                    for (int s = 0; s < 8; s++) {
                        char *in = calloc(1, try_sizes[s]);
                        char out[4096] = {0};
                        size_t out_sz = sizeof(out);
                        kr = IOConnectCallStructMethod(conn, sel, in, try_sizes[s], out, &out_sz);
                        if (kr != 0xe00002c7 && kr != 0xe00002c9 && kr != 0xe00002c2) {
                            printf("    sel %u struct(%zu): 0x%08x (%s)", sel, try_sizes[s], kr, err_name(kr));
                            if (kr == KERN_SUCCESS && out_sz > 0) {
                                printf(" out=%zu [", out_sz);
                                hex_dump((unsigned char *)out, out_sz, 32);
                                printf("]");
                            }
                            printf("\n");
                        }
                        free(in);
                    }
                }

                /* Test ownership-gated selectors (93-100) - try to find which need ownership */
                printf("    Ownership-gated selectors (93-100):\n");
                for (uint32_t sel = 93; sel <= 100; sel++) {
                    /* Test with various input modes */
                    kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, NULL, NULL);
                    printf("      sel %u no-input: 0x%08x (%s)\n", sel, kr, err_name(kr));

                    /* Try with struct input */
                    char in[64] = {0};
                    char out[4096] = {0};
                    size_t out_sz = sizeof(out);
                    kr = IOConnectCallStructMethod(conn, sel, in, 64, out, &out_sz);
                    if (kr != 0xe00002c7 && kr != 0xe0000001)
                        printf("      sel %u struct(64): 0x%08x (%s)\n", sel, kr, err_name(kr));
                }

                /* High-value IOMFB selectors for display config */
                printf("    Display config selectors (50-92):\n");
                int found_mid = 0;
                for (uint32_t sel = 50; sel <= 92; sel++) {
                    kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, NULL, NULL);
                    if (kr != 0xe00002c9 && kr != 0xe00002c2) {
                        printf("      sel %u: 0x%08x (%s)\n", sel, kr, err_name(kr));
                        found_mid++;
                    }
                }
                if (!found_mid)
                    printf("      All Unsupported/NotReady\n");
            }

            IOServiceClose(conn);
        }

        IOObjectRelease(svc);
        idx++;
    }
    IOObjectRelease(iter);

    printf("\n  Total IOMobileFramebufferShim instances: %d\n", idx);
    printf("  (disp0=internal, dispext0=external TB4 #1, dispext1=external TB4 #2)\n");
}

/*
 * === Section 3: DCPAVControllerProxy display config manipulation ===
 */
static void probe_dcpav_controller(void) {
    printf("\n========================================\n");
    printf("=== DCPAVControllerProxy Display Config Probe ===\n");
    printf("========================================\n\n");

    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault,
        IOServiceMatching("DCPAVControllerProxy"), &iter);
    if (kr != KERN_SUCCESS) return;

    int idx = 0;
    io_service_t svc;
    while ((svc = IOIteratorNext(iter)) != 0) {
        io_connect_t conn = 0;
        kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
        if (kr != KERN_SUCCESS) { IOObjectRelease(svc); continue; }

        printf("[DCPAVControllerProxy #%d]\n", idx);

        /* Test sel 5 which returned differently in initial probe */
        printf("  Selector 5 (previously interesting):\n");
        for (int sc = 0; sc <= 3; sc++) {
            uint64_t in[6] = {0};
            uint64_t out[16] = {0};
            uint32_t out_cnt = 16;
            kr = IOConnectCallScalarMethod(conn, 5, in, sc, out, &out_cnt);
            printf("    scalars(%d→16): 0x%08x (%s)", sc, kr, err_name(kr));
            if (kr == KERN_SUCCESS) {
                printf(" out_cnt=%u [", out_cnt);
                for (uint32_t j = 0; j < out_cnt; j++)
                    printf("0x%llx%s", out[j], j < out_cnt-1 ? "," : "");
                printf("]");
            }
            printf("\n");
        }

        /* Test EPIC message format:
         * EPIC typically uses a header: {tag:u32, version:u16, seq:u16, payload_size:u32, ...}
         * Try known EPIC patterns */
        printf("  EPIC message format probe (sel 13-20):\n");
        for (uint32_t sel = 13; sel <= 20; sel++) {
            /* Pattern 1: EPIC header {tag=sel, version=1, seq=0, size=0} */
            struct {
                uint32_t tag;
                uint16_t version;
                uint16_t seq;
                uint32_t payload_size;
                uint32_t flags;
            } __attribute__((packed)) epic_hdr;
            memset(&epic_hdr, 0, sizeof(epic_hdr));
            epic_hdr.tag = sel;
            epic_hdr.version = 1;

            char out[4096] = {0};
            size_t out_sz = sizeof(out);
            kr = IOConnectCallStructMethod(conn, sel, &epic_hdr, sizeof(epic_hdr),
                                           out, &out_sz);
            if (kr != 0xe00002c7) {
                printf("    sel %u epic_hdr(16): 0x%08x (%s)\n", sel, kr, err_name(kr));
            }

            /* Pattern 2: Simple 8-byte command {cmd:u32, param:u32} */
            uint32_t cmd[2] = {sel, 0};
            out_sz = sizeof(out);
            kr = IOConnectCallStructMethod(conn, sel, cmd, 8, out, &out_sz);
            if (kr != 0xe00002c7) {
                printf("    sel %u cmd8: 0x%08x (%s)\n", sel, kr, err_name(kr));
            }

            /* Pattern 3: IOExternalMethodArguments inline struct (varies) */
            /* Try exact powers of 2 that might match IOExternalMethodDispatch */
            size_t exact_sizes[] = {8, 16, 24, 32, 48, 64};
            for (int es = 0; es < 6; es++) {
                char *buf = calloc(1, exact_sizes[es]);
                out_sz = sizeof(out);
                kr = IOConnectCallStructMethod(conn, sel, buf, exact_sizes[es],
                                               out, &out_sz);
                if (kr != 0xe00002c7) {
                    printf("    sel %u struct(%zu): 0x%08x (%s)", sel, exact_sizes[es], kr, err_name(kr));
                    if (kr == KERN_SUCCESS && out_sz > 0) {
                        printf(" out=%zu [", out_sz);
                        hex_dump((unsigned char *)out, out_sz, 32);
                        printf("]");
                    }
                    printf("\n");
                }
                free(buf);
            }
        }

        IOServiceClose(conn);
        IOObjectRelease(svc);
        idx++;
    }
    IOObjectRelease(iter);
}

/*
 * === Section 4: RTBuddy DCP firmware path mapping ===
 */
static void probe_rtbuddy_dcp(void) {
    printf("\n========================================\n");
    printf("=== DCP RTBuddy/DART/Firmware Path Mapping ===\n");
    printf("========================================\n\n");

    /* Enumerate RTBuddy DCP instances */
    const char *rtbuddy_names[] = {"RTBuddy(DCP)", "RTBuddy(DCPEXT0)", "RTBuddy(DCPEXT1)"};

    for (int i = 0; i < 3; i++) {
        CFMutableDictionaryRef match = IOServiceNameMatching(rtbuddy_names[i]);
        io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
        if (!svc) {
            printf("[%s] NOT FOUND\n", rtbuddy_names[i]);
            continue;
        }

        printf("[%s] Found (entry 0x%x)\n", rtbuddy_names[i], svc);

        /* Get properties */
        CFMutableDictionaryRef props = NULL;
        if (IORegistryEntryCreateCFProperties(svc, &props, kCFAllocatorDefault, 0) == KERN_SUCCESS) {
            /* Extract key firmware properties */
            CFStringRef keys[] = {
                CFSTR("fw-mach-channel-count"),
                CFSTR("fw-version"),
                CFSTR("iop-nub-boot-state"),
                CFSTR("mailbox-count"),
                CFSTR("segment-names"),
                CFSTR("protocol-version"),
            };
            for (int k = 0; k < 6; k++) {
                CFTypeRef val = CFDictionaryGetValue(props, keys[k]);
                if (val) {
                    char buf[256] = {0};
                    CFStringGetCString(keys[k], buf, sizeof(buf), kCFStringEncodingUTF8);
                    printf("  %s = ", buf);

                    CFTypeID tid = CFGetTypeID(val);
                    if (tid == CFNumberGetTypeID()) {
                        long long num = 0;
                        CFNumberGetValue(val, kCFNumberLongLongType, &num);
                        printf("%lld\n", num);
                    } else if (tid == CFStringGetTypeID()) {
                        char vbuf[512] = {0};
                        CFStringGetCString(val, vbuf, sizeof(vbuf), kCFStringEncodingUTF8);
                        printf("%s\n", vbuf);
                    } else if (tid == CFDataGetTypeID()) {
                        CFIndex len = CFDataGetLength(val);
                        printf("<data %ld bytes>\n", (long)len);
                    } else {
                        printf("<type %lu>\n", (unsigned long)tid);
                    }
                }
            }
            CFRelease(props);
        }

        IOObjectRelease(svc);
    }

    /* Enumerate DART mappers for DCP */
    printf("\n[DART Mappers for Display]\n");
    const char *dart_names[] = {
        "mapper-dcp@17", "mapper-disp0@0", "mapper-disp0-piodma@10", "mapper-disp0-dpa@1E",
        "mapper-dcpext0@17", "mapper-dispext0@0", "mapper-dispext0-piodma@10", "mapper-dispext0-dpa@1E",
        "mapper-dcpext1@17", "mapper-dispext1@0", "mapper-dispext1-piodma@10", "mapper-dispext1-dpa@1E",
    };

    for (int i = 0; i < 12; i++) {
        CFMutableDictionaryRef match = IOServiceNameMatching(dart_names[i]);
        io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
        if (svc) {
            /* Check for bypass SIDs */
            CFMutableDictionaryRef props = NULL;
            if (IORegistryEntryCreateCFProperties(svc, &props, kCFAllocatorDefault, 0) == KERN_SUCCESS) {
                CFTypeRef bypass = CFDictionaryGetValue(props, CFSTR("bypass"));
                CFTypeRef vm_size = CFDictionaryGetValue(props, CFSTR("vm-size"));
                printf("  %-30s ", dart_names[i]);
                if (bypass) {
                    CFTypeID tid = CFGetTypeID(bypass);
                    if (tid == CFNumberGetTypeID()) {
                        long long num = 0;
                        CFNumberGetValue(bypass, kCFNumberLongLongType, &num);
                        printf("bypass=%lld ", num);
                    } else if (tid == CFDataGetTypeID()) {
                        printf("bypass=<data %ld> ", (long)CFDataGetLength(bypass));
                    }
                }
                if (vm_size) {
                    long long num = 0;
                    CFNumberGetValue(vm_size, kCFNumberLongLongType, &num);
                    printf("vm_size=0x%llx", num);
                }
                printf("\n");
                CFRelease(props);
            }
            IOObjectRelease(svc);
        }
    }

    /* Enumerate AFK endpoints */
    printf("\n[AFK Endpoints per Pipeline]\n");
    const char *pipelines[] = {"disp0", "dispext0", "dispext1"};
    for (int p = 0; p < 3; p++) {
        io_iterator_t iter;
        char pattern[256];
        snprintf(pattern, sizeof(pattern), "%s:", pipelines[p]);

        /* Search by iterating all AFKEPInterfaceKextV2 */
        kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault,
            IOServiceMatching("AFKEPInterfaceKextV2"), &iter);
        if (kr != KERN_SUCCESS) continue;

        int count = 0;
        io_service_t ep;
        while ((ep = IOIteratorNext(iter)) != 0) {
            io_name_t ep_name;
            IORegistryEntryGetName(ep, ep_name);
            if (strstr(ep_name, pipelines[p])) {
                if (count == 0) printf("  [%s]\n", pipelines[p]);
                printf("    %s\n", ep_name);
                count++;
            }
            IOObjectRelease(ep);
        }
        IOObjectRelease(iter);
        if (count > 0) printf("    Total: %d endpoints\n", count);
    }
}

/*
 * === Section 5: DCPAVPowerControllerProxy and DCPAVRemoteSACControllerProxy ===
 * (New classes discovered in ioreg that weren't tested before)
 */
static void probe_new_dcp_classes(void) {
    printf("\n========================================\n");
    printf("=== Newly Discovered DCP Proxy Classes ===\n");
    printf("========================================\n\n");

    const char *targets[] = {
        "DCPAVPowerControllerProxy",
        "DCPAVRemoteSACControllerProxy",
        "AppleDCPDPTXRemotePortProxy",
    };
    int num_targets = sizeof(targets) / sizeof(targets[0]);

    for (int t = 0; t < num_targets; t++) {
        io_iterator_t iter;
        kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault,
            IOServiceMatching(targets[t]), &iter);
        if (kr != KERN_SUCCESS) {
            printf("[%s] NOT MATCHABLE\n", targets[t]);
            continue;
        }

        int count = 0;
        io_service_t svc;
        while ((svc = IOIteratorNext(iter)) != 0) {
            count++;
            io_connect_t conn = 0;
            kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
            if (kr != KERN_SUCCESS) {
                printf("[%s #%d] BLOCKED: 0x%08x (%s)\n", targets[t], count-1, kr, err_name(kr));
                IOObjectRelease(svc);
                continue;
            }

            printf("[%s #%d] OPEN from unprivileged\n", targets[t], count-1);

            /* Scan selectors 0-31 */
            for (uint32_t sel = 0; sel < 32; sel++) {
                kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, NULL, NULL);
                if (kr != 0xe00002c9 && kr != 0xe00002c2) {
                    printf("  sel %2u: 0x%08x (%s)\n", sel, kr, err_name(kr));
                }
            }

            /* Test memory mapping */
            for (uint32_t type = 0; type < 4; type++) {
                mach_vm_address_t addr = 0;
                mach_vm_size_t size = 0;
                kr = IOConnectMapMemory64(conn, type, mach_task_self(),
                    &addr, &size, kIOMapAnywhere | kIOMapReadOnly);
                if (kr == KERN_SUCCESS) {
                    printf("  *** MAPPED *** type=%u addr=0x%llx size=0x%llx\n",
                           type, (uint64_t)addr, (uint64_t)size);
                }
            }

            IOServiceClose(conn);
            IOObjectRelease(svc);
        }
        IOObjectRelease(iter);
        if (count == 0) printf("[%s] 0 instances\n", targets[t]);
    }
}

int main(int argc, char **argv) {
    printf("=== DCP Deep Probe — Phase 8.10.1 ===\n");
    printf("PID: %d, UID: %d\n", getpid(), getuid());
    printf("NOTE: Notification ports DISABLED (caused WindowServer panic)\n\n");

    probe_dcp_proxy_struct_sizes();
    probe_dcpext1();
    probe_dcpav_controller();
    probe_new_dcp_classes();
    probe_rtbuddy_dcp();

    printf("\n=== DCP Deep Probe Complete ===\n");
    return 0;
}
