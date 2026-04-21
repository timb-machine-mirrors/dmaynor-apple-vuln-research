/*
 * xdci_switch - Attempt to enable USB device mode on MacBook Neo (A18 Pro)
 *
 * Talks to IOAccessoryManagerUserClient to probe USB-C port role switching
 * and attempt to enable the XDCI (USB Device Controller Interface).
 *
 * Security research tool - use at your own risk.
 *
 * Usage: sudo ./xdci_switch [--probe | --switch | --dump]
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOCFPlugIn.h>
#include <CoreFoundation/CoreFoundation.h>

#define ACCESSORY_MANAGER_CLASS "IOAccessoryManager"
#define UVDM_ENDPOINT_CLASS    "AppleUVDMEndpoint"
#define XDCI_CLASS             "AppleUSBXDCIARM"

static void dump_properties(io_service_t service, const char *name)
{
    CFMutableDictionaryRef props = NULL;
    kern_return_t kr = IORegistryEntryCreateCFProperties(service, &props,
        kCFAllocatorDefault, kNilOptions);
    if (kr != KERN_SUCCESS || !props) {
        printf("[%s] Failed to get properties: 0x%x\n", name, kr);
        return;
    }

    printf("\n=== %s properties ===\n", name);
    CFIndex count = CFDictionaryGetCount(props);
    const void **keys = malloc(sizeof(void *) * count);
    const void **values = malloc(sizeof(void *) * count);
    CFDictionaryGetKeysAndValues(props, keys, values);

    for (CFIndex i = 0; i < count; i++) {
        char keyStr[256] = {0};
        if (CFGetTypeID(keys[i]) == CFStringGetTypeID()) {
            CFStringGetCString(keys[i], keyStr, sizeof(keyStr), kCFStringEncodingUTF8);

            /* Filter for interesting properties */
            if (strstr(keyStr, "USB") || strstr(keyStr, "Mode") ||
                strstr(keyStr, "Role") || strstr(keyStr, "Type") ||
                strstr(keyStr, "Connect") || strstr(keyStr, "Active") ||
                strstr(keyStr, "Power") || strstr(keyStr, "match") ||
                strstr(keyStr, "Match") || strstr(keyStr, "device") ||
                strstr(keyStr, "Device") || strstr(keyStr, "Transport") ||
                strstr(keyStr, "Port") || strstr(keyStr, "Feature") ||
                strstr(keyStr, "Pin") || strstr(keyStr, "HPD") ||
                strstr(keyStr, "LDCM") || strstr(keyStr, "Description")) {

                char valStr[512] = {0};
                CFTypeID tid = CFGetTypeID(values[i]);
                if (tid == CFStringGetTypeID()) {
                    CFStringGetCString(values[i], valStr, sizeof(valStr), kCFStringEncodingUTF8);
                    printf("  %-45s = \"%s\"\n", keyStr, valStr);
                } else if (tid == CFNumberGetTypeID()) {
                    long long num = 0;
                    CFNumberGetValue(values[i], kCFNumberLongLongType, &num);
                    printf("  %-45s = %lld\n", keyStr, num);
                } else if (tid == CFBooleanGetTypeID()) {
                    printf("  %-45s = %s\n", keyStr,
                        CFBooleanGetValue(values[i]) ? "Yes" : "No");
                } else {
                    CFStringRef desc = CFCopyDescription(values[i]);
                    if (desc) {
                        CFStringGetCString(desc, valStr, sizeof(valStr), kCFStringEncodingUTF8);
                        printf("  %-45s = %s\n", keyStr, valStr);
                        CFRelease(desc);
                    }
                }
            }
        }
    }

    free(keys);
    free(values);
    CFRelease(props);
}

static io_service_t find_service(const char *className)
{
    CFMutableDictionaryRef match = IOServiceMatching(className);
    if (!match) return 0;
    return IOServiceGetMatchingService(kIOMainPortDefault, match);
}

static io_service_t find_service_by_name(const char *name)
{
    io_iterator_t iter;
    io_service_t service;
    kern_return_t kr;

    kr = IOServiceGetMatchingServices(kIOMainPortDefault,
        IOServiceNameMatching(name), &iter);
    if (kr != KERN_SUCCESS) return 0;

    service = IOIteratorNext(iter);
    IOObjectRelease(iter);
    return service;
}

static void probe_accessory_manager(void)
{
    io_iterator_t iter;
    io_service_t service;
    kern_return_t kr;

    printf("=== Probing IOAccessoryManager instances ===\n");

    CFMutableDictionaryRef match = IOServiceMatching(ACCESSORY_MANAGER_CLASS);
    kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) {
        printf("Failed to find IOAccessoryManager: 0x%x\n", kr);
        return;
    }

    int idx = 0;
    while ((service = IOIteratorNext(iter)) != 0) {
        char name[128];
        IORegistryEntryGetName(service, name);
        printf("\n--- IOAccessoryManager #%d: %s ---\n", idx, name);
        dump_properties(service, name);
        IOObjectRelease(service);
        idx++;
    }
    IOObjectRelease(iter);
}

static void probe_xdci(void)
{
    printf("\n=== Probing XDCI ===\n");

    /* Try to find XDCI in the registry */
    io_iterator_t iter;
    kern_return_t kr;
    io_service_t service;

    CFMutableDictionaryRef match = IOServiceMatching("AppleUSBXDCIARM");
    kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) {
        printf("AppleUSBXDCIARM not found via matching\n");
    } else {
        while ((service = IOIteratorNext(iter)) != 0) {
            dump_properties(service, "AppleUSBXDCIARM");
            IOObjectRelease(service);
        }
        IOObjectRelease(iter);
    }

    /* Also try the base class */
    match = IOServiceMatching("AppleUSBXDCI");
    kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) {
        printf("AppleUSBXDCI not found via matching\n");
    } else {
        while ((service = IOIteratorNext(iter)) != 0) {
            dump_properties(service, "AppleUSBXDCI");
            IOObjectRelease(service);
        }
        IOObjectRelease(iter);
    }
}

static void probe_uvdm(void)
{
    printf("\n=== Probing AppleUVDM ===\n");

    io_iterator_t iter;
    kern_return_t kr;
    io_service_t service;

    CFMutableDictionaryRef match = IOServiceMatching("AppleUVDMEndpoint");
    kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) {
        printf("AppleUVDMEndpoint not found\n");
        return;
    }

    while ((service = IOIteratorNext(iter)) != 0) {
        dump_properties(service, "AppleUVDMEndpoint");
        IOObjectRelease(service);
    }
    IOObjectRelease(iter);
}

static void try_open_user_client(const char *className, const char *label)
{
    printf("\n=== Attempting to open %s user client ===\n", label);

    io_service_t service;
    io_connect_t connect = 0;
    kern_return_t kr;

    CFMutableDictionaryRef match = IOServiceMatching(className);
    io_iterator_t iter;
    kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) {
        printf("Service %s not found\n", className);
        return;
    }

    service = IOIteratorNext(iter);
    IOObjectRelease(iter);
    if (!service) {
        printf("No matching service\n");
        return;
    }

    /* Try different user client types */
    for (uint32_t type = 0; type < 5; type++) {
        kr = IOServiceOpen(service, mach_task_self(), type, &connect);
        if (kr == KERN_SUCCESS) {
            printf("  Opened user client type %u -> connect=0x%x\n", type, connect);

            /* Probe external methods */
            for (uint32_t sel = 0; sel < 32; sel++) {
                uint64_t output[16] = {0};
                uint32_t outputCnt = 16;

                kr = IOConnectCallScalarMethod(connect, sel, NULL, 0,
                    output, &outputCnt);
                if (kr != KERN_NOT_SUPPORTED && kr != 0xe00002c2) {
                    printf("    selector %2u: kr=0x%x outputCnt=%u",
                        sel, kr, outputCnt);
                    if (outputCnt > 0 && kr == KERN_SUCCESS) {
                        printf(" output=[");
                        for (uint32_t j = 0; j < outputCnt && j < 4; j++)
                            printf("0x%llx ", output[j]);
                        printf("]");
                    }
                    printf("\n");
                }
            }

            IOServiceClose(connect);
        } else if (kr != 0xe00002c2 && kr != 0xe00002be) {
            /* Not "unsupported" or "not permitted" */
            printf("  Type %u: open failed kr=0x%x\n", type, kr);
        }
    }

    IOObjectRelease(service);
}

static void try_switch_role(void)
{
    printf("\n=== Attempting USB role switch ===\n");

    io_service_t service;
    io_connect_t connect = 0;
    kern_return_t kr;

    /* Find the AccessoryManager for the USB-C port */
    CFMutableDictionaryRef match = IOServiceMatching("AppleHPMInterfaceType18");
    io_iterator_t iter;
    kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) {
        printf("AppleHPMInterfaceType18 not found\n");
        return;
    }

    service = IOIteratorNext(iter);
    IOObjectRelease(iter);
    if (!service) {
        printf("No HPM service\n");
        return;
    }

    printf("Found AppleHPMInterfaceType18, attempting open...\n");

    kr = IOServiceOpen(service, mach_task_self(), 0, &connect);
    if (kr != KERN_SUCCESS) {
        printf("Failed to open: 0x%x\n", kr);
        IOObjectRelease(service);
        return;
    }

    printf("Opened connection: 0x%x\n", connect);
    printf("Probing selectors...\n");

    /* Probe all selectors to find role-switch related methods */
    for (uint32_t sel = 0; sel < 64; sel++) {
        uint64_t input[4] = {0};
        uint64_t output[16] = {0};
        uint32_t outputCnt = 16;

        /* Try with no args first */
        kr = IOConnectCallScalarMethod(connect, sel, NULL, 0,
            output, &outputCnt);
        if (kr == KERN_SUCCESS) {
            printf("  selector %2u: SUCCESS outputCnt=%u", sel, outputCnt);
            if (outputCnt > 0) {
                printf(" output=[");
                for (uint32_t j = 0; j < outputCnt && j < 4; j++)
                    printf("0x%llx ", output[j]);
                printf("]");
            }
            printf("\n");
        } else if (kr != 0xe00002c2 && kr != 0xe00002be &&
                   kr != KERN_NOT_SUPPORTED) {
            printf("  selector %2u: kr=0x%x\n", sel, kr);
        }
    }

    IOServiceClose(connect);
    IOObjectRelease(service);
}

int main(int argc, char *argv[])
{
    int do_probe = 0;
    int do_switch = 0;
    int do_dump = 0;
    int do_clients = 0;

    if (argc < 2) {
        do_probe = 1;
        do_dump = 1;
    }

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--probe") == 0)
            do_probe = 1;
        else if (strcmp(argv[i], "--switch") == 0)
            do_switch = 1;
        else if (strcmp(argv[i], "--dump") == 0)
            do_dump = 1;
        else if (strcmp(argv[i], "--clients") == 0)
            do_clients = 1;
        else if (strcmp(argv[i], "--all") == 0) {
            do_probe = do_switch = do_dump = do_clients = 1;
        } else {
            fprintf(stderr, "Usage: %s [--probe] [--switch] [--dump] [--clients] [--all]\n", argv[0]);
            return 1;
        }
    }

    if (do_dump) {
        probe_accessory_manager();
        probe_xdci();
        probe_uvdm();
    }

    if (do_clients) {
        try_open_user_client("AppleHPMInterfaceType18", "IOAccessoryManager (HPM)");
        try_open_user_client("AppleUVDMEndpoint", "AppleUVDM");
    }

    if (do_probe || do_switch) {
        try_switch_role();
    }

    return 0;
}
