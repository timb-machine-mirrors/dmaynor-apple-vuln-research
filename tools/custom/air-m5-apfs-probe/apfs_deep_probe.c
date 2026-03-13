/*
 * apfs_deep_probe.c — Deep probe of AppleAPFSContainer UserClient selectors
 * Tests all selectors with various struct formats to find exploitable handlers
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>
#include <sys/time.h>
#include <unistd.h>

static io_connect_t open_apfs(void) {
    CFMutableDictionaryRef match = IOServiceMatching("AppleAPFSContainer");
    if (!match) return 0;

    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) return 0;

    io_service_t svc = IOIteratorNext(iter);
    IOObjectRelease(iter);
    if (!svc) return 0;

    io_connect_t conn = 0;
    kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);

    if (kr != KERN_SUCCESS) {
        printf("IOServiceOpen failed: 0x%x\n", kr);
        return 0;
    }
    return conn;
}

static const char* kr_name(kern_return_t kr) {
    switch (kr) {
        case 0: return "SUCCESS";
        case 0xe00002bc: return "BadArg";
        case 0xe00002c2: return "Unsupported";
        case 0xe00002c1: return "NotPrivileged";
        case 0xe00002cd: return "NotReady";
        case 0xe00002be: return "NotPermitted";
        case 0xe00002c7: return "InternalError";
        case 0xe00002d8: return "NoResources";
        case 0xe00002eb: return "NotFound";
        default: return "Other";
    }
}

static long long now_usecs(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000000LL + tv.tv_usec;
}

int main(void) {
    printf("=== AppleAPFSContainer Deep Probe ===\n");
    printf("UID: %d, PID: %d\n\n", getuid(), getpid());

    io_connect_t conn = open_apfs();
    if (!conn) {
        printf("FAILED to open AppleAPFSContainer\n");
        return 1;
    }
    printf("Connection opened: 0x%x\n\n", conn);

    // Phase 1: All selectors with scalar only (0-63)
    printf("=== Phase 1: Scalar probe (selectors 0-63) ===\n");
    for (uint32_t sel = 0; sel < 64; sel++) {
        uint64_t input[] = {0, 0, 0, 0};
        uint64_t output[8] = {0};
        uint32_t out_cnt = 8;

        long long t0 = now_usecs();
        kern_return_t kr = IOConnectCallScalarMethod(conn, sel, input, 0, output, &out_cnt);
        long long dt = now_usecs() - t0;

        if (kr == 0xe00002c2) continue; // Unsupported — skip
        printf("  sel %2d: %-15s (%4lldμs) out_cnt=%d", sel, kr_name(kr), dt, out_cnt);
        if (out_cnt > 0 && kr == 0) {
            printf(" data=[");
            for (uint32_t j = 0; j < out_cnt; j++) printf("0x%llx%s", output[j], j+1<out_cnt?",":"");
            printf("]");
        }
        printf("\n");
    }

    // Phase 2: Struct probe on interesting selectors
    printf("\n=== Phase 2: Struct probe (sizes 4-1024) ===\n");
    uint32_t interesting_sels[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 15, 20, 22, 25, 30};
    size_t struct_sizes[] = {4, 8, 16, 32, 64, 128, 256, 512, 1024};

    for (int s = 0; s < sizeof(interesting_sels)/sizeof(interesting_sels[0]); s++) {
        uint32_t sel = interesting_sels[s];
        printf("  sel %d:\n", sel);

        for (int sz = 0; sz < sizeof(struct_sizes)/sizeof(struct_sizes[0]); sz++) {
            size_t size = struct_sizes[sz];
            char *buf = calloc(1, size);
            char outbuf[4096] = {0};
            size_t outsize = sizeof(outbuf);

            long long t0 = now_usecs();
            kern_return_t kr = IOConnectCallStructMethod(conn, sel, buf, size, outbuf, &outsize);
            long long dt = now_usecs() - t0;

            if (kr != 0xe00002c2) { // Skip Unsupported
                printf("    size %4zu: %-15s (%4lldμs) outsize=%zu",
                       size, kr_name(kr), dt, outsize);
                if (kr == 0 && outsize > 0) {
                    printf(" data=[");
                    for (size_t j = 0; j < outsize && j < 32; j++)
                        printf("%02x", (unsigned char)outbuf[j]);
                    if (outsize > 32) printf("...");
                    printf("]");
                }
                printf("\n");
            }
            free(buf);
        }
    }

    // Phase 3: Scalar with arguments
    printf("\n=== Phase 3: Scalar with input arguments ===\n");
    for (uint32_t sel = 0; sel < 32; sel++) {
        // Test with 1-4 scalar inputs
        for (int n_in = 1; n_in <= 4; n_in++) {
            uint64_t input[4] = {0};
            uint64_t output[8] = {0};
            uint32_t out_cnt = 8;

            kern_return_t kr = IOConnectCallScalarMethod(conn, sel, input, n_in, output, &out_cnt);
            if (kr != 0xe00002c2 && kr != 0xe00002bc) {
                printf("  sel %2d × %d args: %-15s out_cnt=%d", sel, n_in, kr_name(kr), out_cnt);
                if (out_cnt > 0 && kr == 0) {
                    printf(" data=[");
                    for (uint32_t j = 0; j < out_cnt; j++) printf("0x%llx%s", output[j], j+1<out_cnt?",":"");
                    printf("]");
                }
                printf("\n");
            }
        }
    }

    // Phase 4: Mixed method (scalar in + struct out)
    printf("\n=== Phase 4: Mixed method (scalar in + struct out) ===\n");
    for (uint32_t sel = 0; sel < 32; sel++) {
        uint64_t input[4] = {0};
        char outbuf[4096] = {0};
        size_t outsize = sizeof(outbuf);

        kern_return_t kr = IOConnectCallMethod(conn, sel, input, 1, NULL, 0,
                                                NULL, NULL, outbuf, &outsize);
        if (kr != 0xe00002c2 && kr != 0xe00002bc) {
            printf("  sel %2d: %-15s outsize=%zu", sel, kr_name(kr), outsize);
            if (kr == 0 && outsize > 0) {
                printf(" data=[");
                for (size_t j = 0; j < outsize && j < 32; j++)
                    printf("%02x", (unsigned char)outbuf[j]);
                printf("]");
            }
            printf("\n");
        }
    }

    // Phase 5: APFS-specific struct formats
    printf("\n=== Phase 5: APFS-specific struct formats ===\n");

    // APFS volume UUID format (16 bytes)
    {
        uint8_t uuid_buf[16] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                                 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10};
        char outbuf[4096] = {0};
        size_t outsize = sizeof(outbuf);

        for (uint32_t sel = 0; sel < 32; sel++) {
            kern_return_t kr = IOConnectCallStructMethod(conn, sel, uuid_buf, 16, outbuf, &outsize);
            if (kr != 0xe00002c2 && kr != 0xe00002bc) {
                printf("  sel %2d UUID-16: %-15s outsize=%zu\n", sel, kr_name(kr), outsize);
            }
            outsize = sizeof(outbuf);
        }
    }

    // Test selector 3 (timing anomaly) with timing
    printf("\n=== Phase 6: Selector 3 timing analysis (10 iterations) ===\n");
    for (int i = 0; i < 10; i++) {
        uint64_t output[8] = {0};
        uint32_t out_cnt = 8;

        long long t0 = now_usecs();
        kern_return_t kr = IOConnectCallScalarMethod(conn, 3, NULL, 0, output, &out_cnt);
        long long dt = now_usecs() - t0;
        printf("  iter %d: %-15s %5lldμs out_cnt=%d\n", i, kr_name(kr), dt, out_cnt);
    }

    // Phase 7: Test multiple connections
    printf("\n=== Phase 7: Multiple connections ===\n");
    io_connect_t conns[10];
    int opened = 0;
    CFMutableDictionaryRef match = IOServiceMatching("AppleAPFSContainer");
    io_iterator_t iter;
    IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    io_service_t svc = IOIteratorNext(iter);
    IOObjectRelease(iter);

    if (svc) {
        for (int i = 0; i < 10; i++) {
            kern_return_t kr = IOServiceOpen(svc, mach_task_self(), i % 3, &conns[i]);
            if (kr == 0) {
                opened++;
                printf("  type %d conn %d: OK (0x%x)\n", i % 3, i, conns[i]);
            } else {
                printf("  type %d conn %d: FAILED (0x%x)\n", i % 3, i, kr);
            }
        }
        for (int i = 0; i < opened; i++) IOServiceClose(conns[i]);
        IOObjectRelease(svc);
    }
    printf("  Opened %d/10 connections\n", opened);

    IOServiceClose(conn);
    printf("\n=== DONE ===\n");
    return 0;
}
