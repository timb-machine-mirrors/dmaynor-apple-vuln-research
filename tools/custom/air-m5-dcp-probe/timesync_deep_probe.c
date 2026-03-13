/*
 * IOTimeSync Deep Probe — Phase 8.10.2
 * Target: MacBook Air M5 (T8142), macOS 26.3.1 (25D2128)
 *
 * Goals:
 * 1. Extract data from ALL working selectors on IOTimeSync services
 * 2. Test write operations for gPTP manipulation
 * 3. Enumerate all IOTimeSync service instances and their properties
 * 4. Assess timing attack implications
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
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
        default: return "Other";
    }
}

static void hex_dump(const unsigned char *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        printf("%02x", data[i]);
        if (i % 4 == 3) printf(" ");
    }
}

static void print_props(io_service_t svc) {
    CFMutableDictionaryRef props = NULL;
    if (IORegistryEntryCreateCFProperties(svc, &props, kCFAllocatorDefault, 0) != KERN_SUCCESS)
        return;

    CFIndex count = CFDictionaryGetCount(props);
    const void **keys = malloc(count * sizeof(void *));
    const void **vals = malloc(count * sizeof(void *));
    CFDictionaryGetKeysAndValues(props, keys, vals);

    for (CFIndex i = 0; i < count; i++) {
        char kbuf[256] = {0};
        if (CFGetTypeID(keys[i]) == CFStringGetTypeID())
            CFStringGetCString(keys[i], kbuf, sizeof(kbuf), kCFStringEncodingUTF8);
        else continue;

        /* Filter for interesting properties */
        if (strstr(kbuf, "Time") || strstr(kbuf, "time") || strstr(kbuf, "Clock") ||
            strstr(kbuf, "clock") || strstr(kbuf, "PTP") || strstr(kbuf, "ptp") ||
            strstr(kbuf, "gPTP") || strstr(kbuf, "domain") || strstr(kbuf, "port") ||
            strstr(kbuf, "sync") || strstr(kbuf, "rate") || strstr(kbuf, "offset") ||
            strstr(kbuf, "granule") || strstr(kbuf, "frequency") ||
            strstr(kbuf, "selector") || strstr(kbuf, "IOClass")) {
            printf("    %s = ", kbuf);
            CFTypeID tid = CFGetTypeID(vals[i]);
            if (tid == CFNumberGetTypeID()) {
                long long num = 0;
                CFNumberGetValue(vals[i], kCFNumberLongLongType, &num);
                printf("%lld (0x%llx)\n", num, num);
            } else if (tid == CFStringGetTypeID()) {
                char vbuf[512] = {0};
                CFStringGetCString(vals[i], vbuf, sizeof(vbuf), kCFStringEncodingUTF8);
                printf("\"%s\"\n", vbuf);
            } else if (tid == CFBooleanGetTypeID()) {
                printf("%s\n", CFBooleanGetValue(vals[i]) ? "true" : "false");
            } else if (tid == CFDataGetTypeID()) {
                CFIndex len = CFDataGetLength(vals[i]);
                printf("<data %ld bytes>", (long)len);
                if (len <= 64) {
                    printf(" [");
                    hex_dump(CFDataGetBytePtr(vals[i]), len);
                    printf("]");
                }
                printf("\n");
            } else {
                printf("<cftype %lu>\n", (unsigned long)tid);
            }
        }
    }
    free(keys);
    free(vals);
    CFRelease(props);
}

/*
 * Full selector sweep: test every calling convention for each selector.
 * Returns which selectors are active and what data they return.
 */
static void full_selector_sweep(io_connect_t conn, const char *name, uint32_t max_sel) {
    printf("\n  [Selector sweep 0-%u]\n", max_sel - 1);

    for (uint32_t sel = 0; sel < max_sel; sel++) {
        kern_return_t kr;

        /* Try 1: scalar (0 in, 16 out) */
        uint64_t sout[16] = {0};
        uint32_t sout_cnt = 16;
        kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, sout, &sout_cnt);

        if (kr == 0xe00002c9) continue; /* Unsupported — no handler */

        printf("    sel %3u:", sel);

        if (kr == KERN_SUCCESS) {
            printf(" SUCCESS scalar_out=%u", sout_cnt);
            if (sout_cnt > 0) {
                printf(" [");
                int nonzero = 0;
                for (uint32_t j = 0; j < sout_cnt; j++) {
                    if (sout[j]) nonzero = 1;
                    printf("0x%llx%s", sout[j], j < sout_cnt - 1 ? "," : "");
                }
                printf("]");
                if (!nonzero) printf(" (all-zero)");
            }
            printf("\n");
        } else {
            printf(" 0x%08x (%s)", kr, err_name(kr));

            /* Try 2: struct (0 in, 4096 out) */
            char out[4096] = {0};
            size_t out_sz = sizeof(out);
            kern_return_t kr2 = IOConnectCallStructMethod(conn, sel, NULL, 0, out, &out_sz);
            if (kr2 == KERN_SUCCESS && out_sz > 0) {
                printf(" | struct_out=%zu [", out_sz);
                hex_dump((unsigned char *)out, out_sz < 64 ? out_sz : 64);
                printf("]");
            } else if (kr2 != kr) {
                printf(" | struct: 0x%08x (%s)", kr2, err_name(kr2));
            }

            /* Try 3: struct input of various sizes */
            if (kr == 0xe00002c7) { /* BadArgument — needs input */
                size_t sizes[] = {4, 8, 16, 32, 64, 128};
                for (int s = 0; s < 6; s++) {
                    char in[128] = {0};
                    out_sz = sizeof(out);
                    kern_return_t kr3 = IOConnectCallStructMethod(conn, sel,
                        in, sizes[s], out, &out_sz);
                    if (kr3 != 0xe00002c7) {
                        printf("\n           struct(%zu): 0x%08x (%s)", sizes[s], kr3, err_name(kr3));
                        if (kr3 == KERN_SUCCESS && out_sz > 0) {
                            printf(" out=%zu [", out_sz);
                            hex_dump((unsigned char *)out, out_sz < 64 ? out_sz : 64);
                            printf("]");
                        }
                    }
                }
            }
            printf("\n");
        }
    }
}

/*
 * Test if we can write data (potential manipulation)
 */
static void test_write_ops(io_connect_t conn, const char *name) {
    printf("\n  [Write operation tests]\n");

    /* Try scalar write patterns on active selectors */
    uint32_t write_sels[] = {0, 1, 2, 3, 4, 7, 8, 10, 11, 12};
    for (int i = 0; i < 10; i++) {
        uint32_t sel = write_sels[i];

        /* Try with 1 scalar input */
        uint64_t in1[1] = {42};
        kern_return_t kr = IOConnectCallScalarMethod(conn, sel, in1, 1, NULL, NULL);
        if (kr != 0xe00002c9 && kr != 0xe00002c7) {
            printf("    sel %u scalar(1): 0x%08x (%s)\n", sel, kr, err_name(kr));
        }

        /* Try with 2 scalar inputs */
        uint64_t in2[2] = {0, 1};
        kr = IOConnectCallScalarMethod(conn, sel, in2, 2, NULL, NULL);
        if (kr != 0xe00002c9 && kr != 0xe00002c7) {
            printf("    sel %u scalar(2): 0x%08x (%s)\n", sel, kr, err_name(kr));
        }
    }
}

/*
 * Test repeated reads for timing information
 */
static void test_timing_reads(io_connect_t conn, const char *name, uint32_t sel) {
    printf("\n  [Timing analysis sel %u — 10 reads]\n", sel);

    for (int i = 0; i < 10; i++) {
        uint64_t sout[16] = {0};
        uint32_t sout_cnt = 16;
        uint64_t t1 = mach_absolute_time();
        kern_return_t kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, sout, &sout_cnt);
        uint64_t t2 = mach_absolute_time();

        mach_timebase_info_data_t info;
        mach_timebase_info(&info);
        uint64_t ns = (t2 - t1) * info.numer / info.denom;

        printf("    read %d: %lluus", i, ns / 1000);
        if (kr == KERN_SUCCESS && sout_cnt > 0) {
            int nonzero = 0;
            for (uint32_t j = 0; j < sout_cnt; j++)
                if (sout[j]) nonzero = 1;
            if (nonzero) {
                printf(" data=[");
                for (uint32_t j = 0; j < sout_cnt && j < 4; j++)
                    printf("0x%llx%s", sout[j], j < sout_cnt - 1 && j < 3 ? "," : "");
                printf("]");
            }
        }
        printf("\n");
        usleep(100000); /* 100ms between reads */
    }
}

int main(int argc, char **argv) {
    printf("=== IOTimeSync Deep Probe — Phase 8.10.2 ===\n");
    printf("PID: %d, UID: %d\n\n", getpid(), getuid());

    /* Enumerate ALL IOTimeSync-related services */
    const char *targets[] = {
        "IOTimeSyncClockManager",
        "IOTimeSyncgPTPManager",
        "IOTimeSyncTranslationMach",
        "IOTimeSyncDomain",
        "IOTimeSyncEthernetPort",
        "IOTimeSyncLocalClockPort",
        "IOTimeSyncUnicastUDPv4EtEPort",
        "IOTimeSyncClockDeviceControl",
    };
    int num_targets = sizeof(targets) / sizeof(targets[0]);

    for (int t = 0; t < num_targets; t++) {
        io_iterator_t iter;
        kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault,
            IOServiceMatching(targets[t]), &iter);
        if (kr != KERN_SUCCESS) {
            printf("[%s] NOT MATCHABLE\n\n", targets[t]);
            continue;
        }

        int idx = 0;
        io_service_t svc;
        while ((svc = IOIteratorNext(iter)) != 0) {
            printf("=== [%s #%d] ===\n", targets[t], idx);
            print_props(svc);

            /* Try to open */
            io_connect_t conn = 0;
            for (uint32_t type = 0; type <= 3; type++) {
                kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
                if (kr == KERN_SUCCESS) {
                    printf("  OPEN (type %u)\n", type);

                    full_selector_sweep(conn, targets[t], 32);
                    test_write_ops(conn, targets[t]);

                    /* If sel 5 or 6 succeed, do timing analysis */
                    {
                        uint64_t tmp[16] = {0};
                        uint32_t cnt = 16;
                        if (IOConnectCallScalarMethod(conn, 5, NULL, 0, tmp, &cnt) == KERN_SUCCESS)
                            test_timing_reads(conn, targets[t], 5);
                        cnt = 16;
                        if (IOConnectCallScalarMethod(conn, 6, NULL, 0, tmp, &cnt) == KERN_SUCCESS)
                            test_timing_reads(conn, targets[t], 6);
                    }

                    IOServiceClose(conn);
                    break; /* Only need one successful type */
                }
            }
            if (!conn) printf("  ALL TYPES BLOCKED\n");

            IOObjectRelease(svc);
            idx++;
        }
        IOObjectRelease(iter);
        if (idx == 0) printf("[%s] 0 instances\n", targets[t]);
        printf("\n");
    }

    printf("=== IOTimeSync Deep Probe Complete ===\n");
    return 0;
}
