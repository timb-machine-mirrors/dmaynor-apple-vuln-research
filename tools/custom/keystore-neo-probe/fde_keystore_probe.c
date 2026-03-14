/*
 * fde_keystore_probe.c -- AppleFDEKeyStore selector probing
 *
 * AppleFDEKeyStore is listed as P0 target with ~30 methods.
 * This tool probes all selectors 0-127 to map the interface.
 *
 * Compile: clang -o fde_keystore_probe fde_keystore_probe.c -framework IOKit -framework CoreFoundation -O2
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <sys/time.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOReturn.h>
#include <CoreFoundation/CoreFoundation.h>

#define MAX_SEL 128
#define TIMING_ROUNDS 5

static const char *kr_name(kern_return_t kr) {
    switch (kr) {
        case kIOReturnSuccess: return "SUCCESS";
        case kIOReturnBadArgument: return "BadArg";
        case kIOReturnNotPermitted: return "NotPermitted";
        case kIOReturnUnsupported: return "Unsupported";
        case kIOReturnNotPrivileged: return "NotPrivileged";
        case kIOReturnNotReadable: return "NotReadable";
        case kIOReturnNoMemory: return "NoMemory";
        case kIOReturnError: return "Error";
        case kIOReturnExclusiveAccess: return "Exclusive";
        case kIOReturnInternalError: return "InternalErr";
        default: return NULL;
    }
}

static void print_kr(kern_return_t kr) {
    const char *name = kr_name(kr);
    if (name) printf("%s", name);
    else printf("0x%08x", kr);
}

static uint64_t time_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

int main(void) {
    setlinebuf(stdout);

    printf("================================================================\n");
    printf("  AppleFDEKeyStore Selector Analysis — Neo (A18 Pro)\n");
    printf("  Target: MacBook Neo (Mac17,5), t8140, macOS 26 Tahoe\n");
    printf("================================================================\n\n");

    /* Try to find the service */
    io_iterator_t iter;
    kern_return_t kr;

    /* Try AppleFDEKeyStore first */
    const char *service_names[] = {
        "AppleFDEKeyStore",
        "AppleCredentialManager",
        "AppleKeyStoreService",
    };

    io_connect_t conn = 0;
    const char *found_service = NULL;

    for (size_t i = 0; i < sizeof(service_names)/sizeof(service_names[0]); i++) {
        CFMutableDictionaryRef match = IOServiceMatching(service_names[i]);
        if (!match) continue;

        kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
        if (kr != KERN_SUCCESS) continue;

        io_service_t service = IOIteratorNext(iter);
        IOObjectRelease(iter);
        if (!service) continue;

        /* Try multiple client types */
        for (uint32_t type = 0; type < 4; type++) {
            kr = IOServiceOpen(service, mach_task_self(), type, &conn);
            if (kr == KERN_SUCCESS && conn) {
                printf("Opened %s type %u (conn=0x%x)\n", service_names[i], type, conn);
                found_service = service_names[i];
                IOObjectRelease(service);
                goto found;
            }
        }
        IOObjectRelease(service);
    }

    /* If no dedicated service, try AppleKeyStore with FDE-related types */
    printf("No dedicated FDE service found. Trying AppleKeyStore with higher types...\n\n");

    CFMutableDictionaryRef match = IOServiceMatching("AppleKeyStore");
    if (!match) { printf("IOServiceMatching failed\n"); return 1; }

    kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) { printf("GetMatchingServices failed: 0x%x\n", kr); return 1; }

    io_service_t service = IOIteratorNext(iter);
    IOObjectRelease(iter);
    if (!service) { printf("No AppleKeyStore service\n"); return 1; }

    printf("AppleKeyStore service found. Testing connection types 0-15:\n");
    for (uint32_t type = 0; type <= 15; type++) {
        kr = IOServiceOpen(service, mach_task_self(), type, &conn);
        printf("  type %2u: ", type);
        if (kr == KERN_SUCCESS && conn) {
            printf("OPENED (conn=0x%x)\n", conn);
            if (!found_service) {
                found_service = "AppleKeyStore";
                /* Don't break — enumerate all openable types */
            }
            IOServiceClose(conn);
            conn = 0;
        } else {
            print_kr(kr);
            printf("\n");
        }
    }

    /* Re-open type 0 for probing */
    kr = IOServiceOpen(service, mach_task_self(), 0, &conn);
    IOObjectRelease(service);
    if (kr != KERN_SUCCESS || !conn) {
        printf("Cannot re-open for probing\n");
        return 1;
    }

    found_service = "AppleKeyStore";
    printf("\nUsing AppleKeyStore type 0 for FDE selector analysis\n");

found:
    printf("\n=== Scanning %s selectors 0-%d ===\n\n", found_service, MAX_SEL - 1);
    printf("%-5s %-16s %8s  %-6s  Notes\n", "Sel", "Result", "Avg(us)", "Jitter");

    int active = 0, success = 0, badarg = 0, notperm = 0, notpriv = 0, notread = 0, other = 0;

    for (uint32_t sel = 0; sel < MAX_SEL; sel++) {
        uint64_t total = 0, min_t = UINT64_MAX, max_t = 0;
        kern_return_t last = 0;

        for (int r = 0; r < TIMING_ROUNDS; r++) {
            uint64_t t0 = time_us();
            last = IOConnectCallScalarMethod(conn, sel, NULL, 0, NULL, NULL);
            uint64_t t1 = time_us();
            uint64_t d = t1 - t0;
            total += d;
            if (d < min_t) min_t = d;
            if (d > max_t) max_t = d;
        }

        if (last == kIOReturnUnsupported || last == (kern_return_t)0xe00002bc) continue;

        active++;
        uint64_t avg = total / TIMING_ROUNDS;
        printf("%-5u ", sel);
        print_kr(last);
        const char *name = kr_name(last);
        int len = name ? (int)strlen(name) : 10;
        for (int p = len; p < 16; p++) printf(" ");
        printf("%8llu  %6llu", avg, max_t - min_t);

        if (last == kIOReturnSuccess) { printf("  ** SUCCESS **"); success++; }
        else if (last == kIOReturnBadArgument) { badarg++; }
        else if (last == kIOReturnNotPermitted) { printf("  [permission-gated]"); notperm++; }
        else if (last == kIOReturnNotPrivileged) { printf("  [privilege-gated]"); notpriv++; }
        else if (last == (kern_return_t)0xe00002f0) { printf("  [SEP interaction]"); notread++; }
        else { other++; }

        if (avg > 50) printf("  [SLOW]");
        printf("\n");

        /* For interesting selectors, do scalar count sweep */
        if (last == kIOReturnSuccess || last == kIOReturnNotPermitted ||
            last == (kern_return_t)0xe00002f0) {
            uint64_t scalars[8] = {0};
            printf("        scalar sweep: ");
            for (uint32_t cnt = 1; cnt <= 4; cnt++) {
                scalars[0] = 1;
                kern_return_t kr2 = IOConnectCallScalarMethod(conn, sel, scalars, cnt, NULL, NULL);
                printf("%u:", cnt);
                print_kr(kr2);
                if (kr2 != last) printf("*");
                printf(" ");
            }
            printf("\n");
        }
    }

    printf("\n=== SUMMARY ===\n");
    printf("Active: %d / %d\n", active, MAX_SEL);
    printf("  SUCCESS:      %d\n", success);
    printf("  BadArg:       %d\n", badarg);
    printf("  NotPermitted: %d\n", notperm);
    printf("  NotPrivileged:%d\n", notpriv);
    printf("  NotReadable:  %d\n", notread);
    printf("  Other:        %d\n", other);

    /* Also check for AppleFDEKeyStore in ioreg */
    printf("\n=== IORegistry FDE-related entries ===\n");

    /* Search for FDE-related services */
    const char *fde_names[] = {
        "AppleFDEKeyStore", "AppleCredentialStore", "AppleSEPKeyStore",
        "AppleKeyStoreUserClient", "AppleFDEKeyStoreUserClient"
    };
    for (size_t i = 0; i < sizeof(fde_names)/sizeof(fde_names[0]); i++) {
        CFMutableDictionaryRef m = IOServiceMatching(fde_names[i]);
        if (!m) continue;
        io_iterator_t it;
        if (IOServiceGetMatchingServices(kIOMainPortDefault, m, &it) == KERN_SUCCESS) {
            io_service_t s = IOIteratorNext(it);
            if (s) {
                io_name_t name;
                IORegistryEntryGetName(s, name);
                printf("  Found: %s (%s)\n", fde_names[i], name);
                IOObjectRelease(s);
            }
            IOObjectRelease(it);
        }
    }

    IOServiceClose(conn);
    printf("\nDone.\n");
    return 0;
}
