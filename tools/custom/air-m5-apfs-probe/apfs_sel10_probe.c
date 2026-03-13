/*
 * apfs_sel10_probe.c — Deep probe of APFS selector 10 and connection types
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>
#include <sys/time.h>
#include <unistd.h>

static io_connect_t open_apfs_type(int type) {
    CFMutableDictionaryRef match = IOServiceMatching("AppleAPFSContainer");
    if (!match) return 0;
    io_iterator_t iter;
    IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    io_service_t svc = IOIteratorNext(iter);
    IOObjectRelease(iter);
    if (!svc) return 0;
    io_connect_t conn = 0;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
    IOObjectRelease(svc);
    return kr == 0 ? conn : 0;
}

int main(void) {
    printf("=== APFS Selector 10 & Connection Type Deep Probe ===\n");
    printf("UID: %d, PID: %d\n\n", getuid(), getpid());

    // Test all 3 connection types × all selectors 0-31 with struct-16
    printf("=== All types × selectors with struct-16 ===\n");
    for (int type = 0; type <= 2; type++) {
        io_connect_t conn = open_apfs_type(type);
        if (!conn) { printf("  type %d: FAILED to open\n", type); continue; }
        printf("  --- type %d ---\n", type);

        for (uint32_t sel = 0; sel < 32; sel++) {
            char inbuf[16] = {0};
            char outbuf[4096] = {0};
            size_t outsize = sizeof(outbuf);

            kern_return_t kr = IOConnectCallStructMethod(conn, sel, inbuf, 16, outbuf, &outsize);
            if (kr != 0xe00002c2) { // Not Unsupported
                printf("    sel %2d: 0x%08x %-15s outsize=%zu", sel, kr,
                       kr == 0 ? "SUCCESS" :
                       kr == 0xe00002bc ? "BadArg" :
                       kr == 0xe00002c1 ? "NotPrivileged" :
                       kr == 0xe00002be ? "NotPermitted" :
                       kr == 0xe00002cd ? "NotReady" :
                       kr == 0xe00002eb ? "NotFound" :
                       "Other", outsize);
                if (outsize > 0 && kr == 0) {
                    printf(" data=[");
                    for (size_t j = 0; j < outsize && j < 64; j++)
                        printf("%02x", (unsigned char)outbuf[j]);
                    if (outsize > 64) printf("...");
                    printf("]");
                }
                printf("\n");
            }
        }
        IOServiceClose(conn);
    }

    // Deep probe selector 10 on type 0 — vary struct format
    printf("\n=== Selector 10 struct format exploration (type 0) ===\n");
    io_connect_t conn = open_apfs_type(0);
    if (!conn) { printf("FAILED\n"); return 1; }

    // Different input patterns
    struct { const char *desc; uint8_t data[64]; size_t len; } patterns[] = {
        {"zeros-16", {0}, 16},
        {"zeros-32", {0}, 32},
        {"zeros-64", {0}, 64},
        {"ones-16", {[0 ... 15] = 0xFF}, 16},
        {"cmd=0x01-16", {0x01, 0}, 16},
        {"cmd=0x02-16", {0x02, 0}, 16},
        {"cmd=0x03-16", {0x03, 0}, 16},
        {"cmd=0x0A-16", {0x0A, 0}, 16},
        {"cmd=0x10-16", {0x10, 0}, 16},
        {"cmd=0x20-16", {0x20, 0}, 16},
        {"magic-APFS", {'A','P','F','S', 0,0,0,0, 0,0,0,0, 0,0,0,0}, 16},
        {"magic-BTRX", {'B','T','R','X', 0,0,0,0, 0,0,0,0, 0,0,0,0}, 16},
        {"le32-1", {0x01,0x00,0x00,0x00, 0,0,0,0, 0,0,0,0, 0,0,0,0}, 16},
        {"le32-2", {0x02,0x00,0x00,0x00, 0,0,0,0, 0,0,0,0, 0,0,0,0}, 16},
        {"le64-1", {0x01,0x00,0x00,0x00, 0x00,0x00,0x00,0x00, 0,0,0,0, 0,0,0,0}, 16},
    };

    for (int i = 0; i < sizeof(patterns)/sizeof(patterns[0]); i++) {
        char outbuf[4096] = {0};
        size_t outsize = sizeof(outbuf);
        kern_return_t kr = IOConnectCallStructMethod(conn, 10,
            patterns[i].data, patterns[i].len, outbuf, &outsize);
        printf("  %-12s → 0x%08x outsize=%zu", patterns[i].desc, kr, outsize);

        // Check if output has non-zero data
        if (outsize > 0) {
            int nonzero = 0;
            for (size_t j = 0; j < outsize; j++) if (outbuf[j]) nonzero++;
            if (nonzero > 0) {
                printf(" [%d non-zero bytes] data=[", nonzero);
                for (size_t j = 0; j < outsize && j < 32; j++)
                    printf("%02x", (unsigned char)outbuf[j]);
                if (outsize > 32) printf("...");
                printf("]");
            }
        }
        printf("\n");
    }

    // Test selector 10 with scalar inputs
    printf("\n=== Selector 10 with scalar inputs ===\n");
    for (int n = 0; n <= 6; n++) {
        uint64_t input[6] = {0};
        uint64_t output[8] = {0};
        uint32_t out_cnt = 8;
        kern_return_t kr = IOConnectCallScalarMethod(conn, 10, input, n, output, &out_cnt);
        printf("  %d scalars: 0x%08x out_cnt=%d\n", n, kr, out_cnt);
    }

    // Test all selectors with struct-4096 output only (no input)
    printf("\n=== All selectors with large output buffer, no input ===\n");
    for (uint32_t sel = 0; sel < 32; sel++) {
        char outbuf[8192] = {0};
        size_t outsize = sizeof(outbuf);
        kern_return_t kr = IOConnectCallStructMethod(conn, sel, NULL, 0, outbuf, &outsize);
        if (kr != 0xe00002c2) {
            int nonzero = 0;
            for (size_t j = 0; j < outsize; j++) if (outbuf[j]) nonzero++;
            printf("  sel %2d: 0x%08x outsize=%zu nonzero=%d\n", sel, kr, outsize, nonzero);
        }
    }

    // APFS volume enumeration via IOKit
    printf("\n=== APFS Volume Enumeration ===\n");
    CFMutableDictionaryRef match2 = IOServiceMatching("AppleAPFSVolume");
    if (match2) {
        io_iterator_t iter;
        IOServiceGetMatchingServices(kIOMainPortDefault, match2, &iter);
        io_service_t vol;
        int count = 0;
        while ((vol = IOIteratorNext(iter))) {
            io_name_t name;
            IORegistryEntryGetName(vol, name);

            CFTypeRef uuid = IORegistryEntryCreateCFProperty(vol, CFSTR("UUID"), kCFAllocatorDefault, 0);
            CFTypeRef role = IORegistryEntryCreateCFProperty(vol, CFSTR("Role"), kCFAllocatorDefault, 0);

            printf("  Volume %d: %s", count, name);
            if (uuid) {
                char buf[64]; CFStringGetCString(uuid, buf, sizeof(buf), kCFStringEncodingUTF8);
                printf(" UUID=%s", buf);
                CFRelease(uuid);
            }
            if (role) {
                char buf[64]; CFStringGetCString(role, buf, sizeof(buf), kCFStringEncodingUTF8);
                printf(" Role=%s", buf);
                CFRelease(role);
            }

            // Try opening volume UserClient
            io_connect_t vc = 0;
            kern_return_t vkr = IOServiceOpen(vol, mach_task_self(), 0, &vc);
            printf(" open=%s", vkr == 0 ? "YES" : "no");
            if (vc) IOServiceClose(vc);

            printf("\n");
            IOObjectRelease(vol);
            count++;
        }
        IOObjectRelease(iter);
        printf("  Total: %d volumes\n", count);
    }

    IOServiceClose(conn);
    printf("\n=== DONE ===\n");
    return 0;
}
