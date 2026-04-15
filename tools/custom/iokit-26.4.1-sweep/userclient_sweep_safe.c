/*
 * userclient_sweep_safe.c — IOKit UserClient sweep with mandatory safety blocklist
 *
 * Safe version that skips known-dangerous services:
 *   - AppleSunriseBluetooth (kernel panic risk)
 *   - AppleMobileFileIntegrity (TXM panic risk)
 *
 * Build: clang -o userclient_sweep_safe userclient_sweep_safe.c -framework IOKit -framework CoreFoundation
 * Usage: ./userclient_sweep_safe [--selectors]
 */

#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mach/mach.h>

#define MAX_TYPES 4
#define MAX_SELECTORS 16

/* MANDATORY BLOCKLIST — services that cause kernel panics */
static const char *BLOCKLIST[] = {
    "AppleSunriseBluetooth",
    "AppleBluetoothModule",
    "AppleMobileFileIntegrity",
    "IOBluetoothHCIController",
    NULL
};

static int is_blocked(const char *name) {
    for (int i = 0; BLOCKLIST[i]; i++) {
        if (strstr(name, BLOCKLIST[i]) != NULL) return 1;
        if (strstr(name, "Sunrise") != NULL) return 1;
        if (strstr(name, "HCI_IPC") != NULL) return 1;
        if (strstr(name, "AMFI") != NULL) return 1;
    }
    return 0;
}

static const char *ioreturn_name(kern_return_t kr) {
    switch (kr) {
        case KERN_SUCCESS:           return "SUCCESS";
        case 0xe00002bc:             return "kIOReturnError";
        case 0xe00002bd:             return "kIOReturnNoMemory";
        case 0xe00002be:             return "kIOReturnNoResources";
        case 0xe00002c1:             return "kIOReturnNotPrivileged";
        case 0xe00002c2:             return "kIOReturnNoDevice";
        case 0xe00002c5:             return "kIOReturnExclusiveAccess";
        case 0xe00002c7:             return "kIOReturnBadArgument";
        case 0xe00002cd:             return "kIOReturnUnsupported";
        case 0xe00002d2:             return "kIOReturnNotFound";
        case 0xe00002e2:             return "kIOReturnNotPermitted";
        case 0xe00002f0:             return "kIOReturnInternalError";
        default:                     return "UNKNOWN";
    }
}

int main(int argc, char **argv) {
    int do_selectors = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--selectors") == 0) do_selectors = 1;
    }

    printf("=== IOKit UserClient Sweep (26.4.1 Safe) ===\n");
    printf("UID: %d, EUID: %d\n", getuid(), geteuid());
    printf("Blocklist: AppleSunriseBluetooth, AMFI, HCI_IPC, Sunrise\n");
    printf("Selector probing: %s\n\n", do_selectors ? "ENABLED (0-15)" : "DISABLED");

    mach_port_t masterPort;
    kern_return_t kr = IOMainPort(kIOMainPortDefault, &masterPort);
    if (kr != KERN_SUCCESS) {
        fprintf(stderr, "IOMainPort failed: 0x%x\n", kr);
        return 1;
    }

    CFMutableDictionaryRef matchDict = IOServiceMatching("IOService");
    io_iterator_t iter;
    kr = IOServiceGetMatchingServices(masterPort, matchDict, &iter);
    if (kr != KERN_SUCCESS) {
        fprintf(stderr, "IOServiceGetMatchingServices failed: 0x%x\n", kr);
        return 1;
    }

    int total = 0, with_uc = 0, opened = 0, denied = 0, blocked = 0;
    char tested[2048][512];
    int tested_count = 0;

    /* Track opened services for output */
    char opened_names[512][256];
    int opened_count = 0;

    io_service_t service;
    while ((service = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
        total++;

        io_name_t className;
        IOObjectGetClass(service, className);

        CFTypeRef ucRef = IORegistryEntryCreateCFProperty(service,
            CFSTR("IOUserClientClass"), kCFAllocatorDefault, 0);
        if (!ucRef) { IOObjectRelease(service); continue; }
        with_uc++;

        char ucName[256] = {0};
        if (CFGetTypeID(ucRef) == CFStringGetTypeID())
            CFStringGetCString(ucRef, ucName, sizeof(ucName), kCFStringEncodingUTF8);
        CFRelease(ucRef);

        /* Dedup */
        char key[512];
        snprintf(key, sizeof(key), "%s|%s", className, ucName);
        int dup = 0;
        for (int i = 0; i < tested_count; i++) {
            if (strcmp(tested[i], key) == 0) { dup = 1; break; }
        }
        if (dup) { IOObjectRelease(service); continue; }
        if (tested_count < 2048) strncpy(tested[tested_count++], key, 511);

        /* BLOCKLIST CHECK */
        if (is_blocked(className) || is_blocked(ucName)) {
            printf("[BLOCK] %s (UC: %s) — SKIPPED (safety blocklist)\n", className, ucName);
            blocked++;
            IOObjectRelease(service);
            continue;
        }

        /* Try type 0 only first */
        io_connect_t conn = IO_OBJECT_NULL;
        kr = IOServiceOpen(service, mach_task_self(), 0, &conn);

        if (kr == KERN_SUCCESS && conn != IO_OBJECT_NULL) {
            opened++;
            printf("[OPEN] %s (UC: %s) type=0 → SUCCESS\n", className, ucName);

            if (opened_count < 512)
                strncpy(opened_names[opened_count++], className, 255);

            if (do_selectors) {
                for (uint32_t sel = 0; sel < MAX_SELECTORS; sel++) {
                    uint64_t out[4] = {0};
                    uint32_t outCnt = 4;
                    kern_return_t skr = IOConnectCallScalarMethod(conn, sel, NULL, 0, out, &outCnt);
                    if (skr != 0xe00002cd && skr != 0xe00002c7) {
                        printf("  sel %2u: 0x%08x (%s)", sel, skr, ioreturn_name(skr));
                        if (skr == KERN_SUCCESS && outCnt > 0)
                            printf(" out[0]=0x%llx", out[0]);
                        printf("\n");
                    }
                }
            }

            IOServiceClose(conn);
        } else {
            denied++;
            printf("[DENY] %s (UC: %s) type=0 → 0x%08x (%s)\n",
                className, ucName, kr, ioreturn_name(kr));
        }

        IOObjectRelease(service);
    }
    IOObjectRelease(iter);

    printf("\n=== Summary ===\n");
    printf("Total services: %d\n", total);
    printf("With UserClient: %d unique\n", tested_count);
    printf("Blocked (safety): %d\n", blocked);
    printf("Opened (type=0): %d\n", opened);
    printf("Denied: %d\n", denied);
    printf("\n=== Opened Services List ===\n");
    for (int i = 0; i < opened_count; i++)
        printf("  %d. %s\n", i + 1, opened_names[i]);

    return 0;
}
