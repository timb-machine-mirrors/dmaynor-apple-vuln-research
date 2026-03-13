/*
 * tb_uc_probe.c -- Thunderbolt UserClient probe
 *
 * Tests IOThunderboltFamilyUserClient access from unprivileged process.
 * Maps available external methods and probes for DMA-related operations.
 *
 * Usage: ./tb_uc_probe
 *
 * Authorized security research tool.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOReturn.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>
#include <sys/time.h>

static const char *err_name(kern_return_t kr) {
    switch (kr) {
        case kIOReturnSuccess:         return "SUCCESS";
        case kIOReturnBadArgument:     return "BadArg";
        case kIOReturnNotPermitted:    return "NotPermitted";
        case kIOReturnUnsupported:     return "Unsupported";
        case kIOReturnNotPrivileged:   return "NotPrivileged";
        case kIOReturnError:           return "Error";
        case kIOReturnExclusiveAccess: return "Exclusive";
        case kIOReturnNotReadable:     return "NotReadable";
        case kIOReturnNoMemory:        return "NoMemory";
        default:                       return "Other";
    }
}

static uint64_t time_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

static void probe_service(const char *class_name) {
    io_service_t service;
    io_connect_t conn = 0;
    io_iterator_t iter;
    kern_return_t kr;

    printf("\n--- %s ---\n", class_name);

    CFMutableDictionaryRef match = IOServiceMatching(class_name);
    if (!match) {
        printf("  IOServiceMatching: NULL (class not in IOKit)\n");
        return;
    }

    kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) {
        printf("  IOServiceGetMatchingServices: 0x%08x (%s)\n", kr, err_name(kr));
        return;
    }

    int count = 0;
    while ((service = IOIteratorNext(iter)) != 0) {
        count++;
        io_name_t name;
        IORegistryEntryGetName(service, name);

        /* Try different user client types */
        for (uint32_t type = 0; type < 5; type++) {
            kr = IOServiceOpen(service, mach_task_self(), type, &conn);
            if (kr == KERN_SUCCESS) {
                printf("  [%d] %s: OPEN (type=%u, conn=0x%x)\n", count, name, type, conn);

                /* Probe selectors 0-20 */
                printf("  Probing selectors:\n");
                for (uint32_t sel = 0; sel < 20; sel++) {
                    uint64_t t0 = time_us();
                    kern_return_t probe_kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, NULL, NULL);
                    uint64_t dur = time_us() - t0;

                    if (probe_kr != kIOReturnUnsupported &&
                        probe_kr != (kern_return_t)0xe00002bc) {
                        printf("    sel %2u: 0x%08x (%s) [%llu us]\n",
                               sel, probe_kr, err_name(probe_kr), dur);
                    }
                }

                IOServiceClose(conn);
            } else if (type == 0) {
                printf("  [%d] %s: 0x%08x (%s) type=0\n", count, name, kr, err_name(kr));
            }
        }
        IOObjectRelease(service);
    }
    IOObjectRelease(iter);

    if (count == 0) {
        printf("  No instances found\n");
    }
}

int main(void) {
    printf("=== Thunderbolt UserClient Probe (M5/T8142) ===\n");
    printf("Platform: MacBook Air M5 (Mac17,3)\n\n");

    /* Thunderbolt-specific classes */
    const char *tb_classes[] = {
        "IOThunderboltController",
        "IOThunderboltControllerType7",
        "AppleThunderboltNHIType7",
        "IOThunderboltSwitch",
        "IOThunderboltSwitchType7",
        "IOThunderboltLocalNode",
        "AppleThunderboltIPService",
        "IOThunderboltPort",
        "AppleThunderboltPCIDownAdapter",
        "AppleThunderboltPCIDownAdapterType5",
        "AppleThunderboltDPInAdapter",
        "AppleThunderboltDPInAdapterOS2",
        "AppleThunderboltUSBDownAdapter",
        /* PCIe tunnel controllers */
        "AppleAPCIeController",
        /* Network user client via en1 */
        "IONetworkStack",
        NULL
    };

    for (int i = 0; tb_classes[i]; i++) {
        probe_service(tb_classes[i]);
    }

    /* Also try the generic IOThunderbolt* pattern via iterator */
    printf("\n=== IOThunderbolt* Registry Scan ===\n");
    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(
        kIOMainPortDefault,
        IOServiceMatching("IOThunderboltFamilyUserClient"),
        &iter
    );
    if (kr == KERN_SUCCESS) {
        io_service_t svc;
        while ((svc = IOIteratorNext(iter)) != 0) {
            io_name_t name;
            IORegistryEntryGetName(svc, name);
            printf("  IOThunderboltFamilyUserClient: %s\n", name);

            io_connect_t conn = 0;
            kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
            printf("    Open: 0x%08x (%s)\n", kr, err_name(kr));
            if (conn) IOServiceClose(conn);
            IOObjectRelease(svc);
        }
        IOObjectRelease(iter);
    } else {
        printf("  IOThunderboltFamilyUserClient: not found in registry\n");
    }

    printf("\n=== Done ===\n");
    return 0;
}
