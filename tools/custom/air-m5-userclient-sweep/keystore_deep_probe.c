/*
 * keystore_deep_probe.c — Extended AppleKeyStore selector enumeration
 *
 * Tests selectors 0-511 on AppleKeyStore (AppleKeyStoreUserClient) with:
 * - Scalar method (no input)
 * - Scalar method (4 zero scalars)
 * - Struct method (64-byte zero buffer)
 *
 * Build: clang -o keystore_deep_probe keystore_deep_probe.c -framework IOKit -framework CoreFoundation
 */

#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <mach/mach.h>
#include <sys/time.h>

static const char *ioreturn_name(kern_return_t kr) {
    switch (kr) {
        case KERN_SUCCESS:           return "SUCCESS";
        case 0xe00002bc:             return "Error";
        case 0xe00002c1:             return "NotPrivileged";
        case 0xe00002c2:             return "NotReady";
        case 0xe00002c5:             return "ExclusiveAccess";
        case 0xe00002c7:             return "BadArgument";
        case 0xe00002cd:             return "Unsupported";
        case 0xe00002d2:             return "NotFound";
        case 0xe00002e2:             return "NotPermitted";
        case 0xe00002f0:             return "InternalError";
        default:                     return NULL;
    }
}

int main(void) {
    printf("=== AppleKeyStore Extended Selector Probe ===\n");
    printf("UID: %d, EUID: %d\n", getuid(), geteuid());
    printf("Testing selectors 0-511 with scalar (no input), scalar (4 zeros), struct (64B)\n\n");

    mach_port_t masterPort;
    IOMainPort(kIOMainPortDefault, &masterPort);

    CFMutableDictionaryRef matchDict = IOServiceMatching("AppleKeyStore");
    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(masterPort, matchDict, &iter);
    if (kr != KERN_SUCCESS) {
        printf("Cannot find AppleKeyStore: 0x%08x\n", kr);
        return 1;
    }

    io_service_t service = IOIteratorNext(iter);
    if (service == IO_OBJECT_NULL) {
        printf("No AppleKeyStore instances\n");
        IOObjectRelease(iter);
        return 1;
    }

    io_connect_t conn = IO_OBJECT_NULL;
    kr = IOServiceOpen(service, mach_task_self(), 0, &conn);
    IOObjectRelease(service);
    IOObjectRelease(iter);

    if (kr != KERN_SUCCESS) {
        printf("Cannot open AppleKeyStore: 0x%08x\n", kr);
        return 1;
    }
    printf("AppleKeyStore opened (type=0)\n\n");

    int success_count = 0;
    int interesting_count = 0;
    int unsupported_count = 0;

    /* Error code frequency tracking */
    int error_freq[256] = {0};

    printf("%-6s %-14s %-14s %-14s %s\n",
        "Sel", "Scalar(none)", "Scalar(4x0)", "Struct(64B)", "Notes");
    printf("%-6s %-14s %-14s %-14s %s\n",
        "---", "------------", "-----------", "-----------", "-----");

    for (uint32_t sel = 0; sel < 512; sel++) {
        /* Method 1: Scalar with no input */
        uint64_t out1[4] = {0};
        uint32_t out1Cnt = 4;
        struct timeval tv1_start, tv1_end;
        gettimeofday(&tv1_start, NULL);
        kern_return_t kr1 = IOConnectCallScalarMethod(conn, sel, NULL, 0, out1, &out1Cnt);
        gettimeofday(&tv1_end, NULL);
        long us1 = (tv1_end.tv_sec - tv1_start.tv_sec) * 1000000 + (tv1_end.tv_usec - tv1_start.tv_usec);

        /* Method 2: Scalar with 4 zero scalars */
        uint64_t in2[4] = {0, 0, 0, 0};
        uint64_t out2[4] = {0};
        uint32_t out2Cnt = 4;
        kern_return_t kr2 = IOConnectCallScalarMethod(conn, sel, in2, 4, out2, &out2Cnt);

        /* Method 3: Struct with 64-byte zero buffer */
        char in3[64] = {0};
        char out3[64] = {0};
        size_t out3Cnt = 64;
        kern_return_t kr3 = IOConnectCallStructMethod(conn, sel, in3, 64, out3, &out3Cnt);

        /* Determine if this selector is interesting */
        int all_unsupported = (kr1 == 0xe00002cd && kr2 == 0xe00002cd && kr3 == 0xe00002cd);
        int any_success = (kr1 == 0 || kr2 == 0 || kr3 == 0);

        if (all_unsupported) {
            unsupported_count++;
            continue; /* Skip boring selectors */
        }

        /* Track error frequencies */
        error_freq[(kr1 >> 0) & 0xff]++;

        /* Print interesting selectors */
        const char *n1 = ioreturn_name(kr1);
        const char *n2 = ioreturn_name(kr2);
        const char *n3 = ioreturn_name(kr3);

        char s1[32], s2[32], s3[32];
        if (n1) snprintf(s1, sizeof(s1), "%s", n1);
        else snprintf(s1, sizeof(s1), "0x%08x", kr1);
        if (n2) snprintf(s2, sizeof(s2), "%s", n2);
        else snprintf(s2, sizeof(s2), "0x%08x", kr2);
        if (n3) snprintf(s3, sizeof(s3), "%s", n3);
        else snprintf(s3, sizeof(s3), "0x%08x", kr3);

        char notes[256] = "";
        if (any_success) {
            success_count++;
            strcat(notes, " *** SUCCESS ***");
        }
        if (us1 > 1000) {
            char timing[64];
            snprintf(timing, sizeof(timing), " [%ldus SLOW]", us1);
            strcat(notes, timing);
        }
        if (kr1 != kr2 || kr1 != kr3) {
            strcat(notes, " [DIFFERS]");
        }
        if (kr1 == 0xe00002e2) {
            strcat(notes, " [PERM-GATED]");
        }

        interesting_count++;
        printf("%-6d %-14s %-14s %-14s%s\n", sel, s1, s2, s3, notes);
    }

    IOServiceClose(conn);

    printf("\n=== SUMMARY ===\n");
    printf("Selectors tested: 512\n");
    printf("Unsupported (skipped): %d\n", unsupported_count);
    printf("Interesting (printed): %d\n", interesting_count);
    printf("Succeeding selectors: %d\n", success_count);

    return 0;
}
