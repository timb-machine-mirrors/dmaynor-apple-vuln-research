/*
 * centauri_control_probe.c — CentauriControl UserClient IOServiceOpen probe
 *
 * Tests whether unprivileged userspace can open CentauriControl-related
 * IOKit UserClients on MacBook Air M5 (Centauri N1 tri-function chip).
 *
 * Targets:
 *   1. CentauriControl (IOUserService) → CentauriControlUserClient
 *   2. AirshipDriverDKControl (IOUserService) → Boot/Interface/Memregion/Timesync
 *   3. CentauriControlRemoteInterface (IOUserService) → entitlement-gated
 *   4. CoreCapture services (CCPipe, CCFaultReporter, CCLogStream, CCDataStream)
 *   5. CoProcBinaryLogger, CentauriDebug, CentauriControlSystemEvents
 *
 * Build: clang -framework IOKit -framework CoreFoundation -o centauri_control_probe centauri_control_probe.c
 * Run:   ./centauri_control_probe
 *
 * Authorized security research — see CLAUDE.md
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>

static const char *kern_err_str(kern_return_t kr) {
    switch (kr) {
        case KERN_SUCCESS:            return "SUCCESS";
        case 0xe00002c2:              return "kIOReturnNotPermitted";
        case 0xe00002bc:              return "kIOReturnNotPrivileged";
        case 0xe00002cd:              return "kIOReturnNotFound";
        case 0xe00002be:              return "kIOReturnBadArgument";
        case 0xe00002c7:              return "kIOReturnExclusiveAccess";
        case 0xe00002d8:              return "kIOReturnUnsupported";
        case 0xe00002c9:              return "kIOReturnNotReady";
        case 0xe00002eb:              return "kIOReturnNotAttached";
        case 0xe00002ed:              return "kIOReturnNoDevice";
        case 0xe00002f0:              return "kIOReturnInternalError";
        case 0xe00002c1:              return "kIOReturnNoResources";
        default:                      return "unknown";
    }
}

static int g_total_tested = 0;
static int g_total_opened = 0;
static int g_total_blocked = 0;

/*
 * Try IOServiceOpen on a service with types 0..max_type, print results.
 * Returns 1 if any type succeeded.
 */
static int try_open(io_service_t service, const char *label, uint32_t max_type) {
    kern_return_t kr;
    io_connect_t conn;
    int any_opened = 0;

    for (uint32_t type = 0; type <= max_type; type++) {
        conn = 0;
        kr = IOServiceOpen(service, mach_task_self(), type, &conn);
        g_total_tested++;
        printf("    IOServiceOpen(type=%u): 0x%08x (%s)", type, kr, kern_err_str(kr));
        if (kr == KERN_SUCCESS) {
            printf(" ** CONNECTION OPENED (port=%u) **", conn);
            IOServiceClose(conn);
            any_opened = 1;
            g_total_opened++;
        } else {
            g_total_blocked++;
        }
        printf("\n");
    }
    return any_opened;
}

/*
 * Get a string property from a service.
 */
static void get_string_prop(io_service_t service, const char *key, char *buf, size_t bufsz) {
    buf[0] = 0;
    CFStringRef cfkey = CFStringCreateWithCString(kCFAllocatorDefault, key, kCFStringEncodingUTF8);
    CFTypeRef prop = IORegistryEntryCreateCFProperty(service, cfkey, kCFAllocatorDefault, 0);
    if (prop && CFGetTypeID(prop) == CFStringGetTypeID()) {
        CFStringGetCString(prop, buf, bufsz, kCFStringEncodingUTF8);
    }
    if (prop) CFRelease(prop);
    CFRelease(cfkey);
}

/*
 * Probe a specific IOKit class by matching dictionary.
 */
static void probe_by_class(const char *class_name, const char *description, uint32_t max_type) {
    io_iterator_t iter;
    io_service_t service;
    kern_return_t kr;
    int count = 0;

    printf("\n=== %s (class: %s) ===\n", description, class_name);

    CFMutableDictionaryRef match = IOServiceMatching(class_name);
    if (!match) {
        printf("  [!] Failed to create matching dict for %s\n", class_name);
        return;
    }

    kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) {
        printf("  [!] IOServiceGetMatchingServices failed: 0x%08x\n", kr);
        return;
    }

    while ((service = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
        char user_class[256] = {0};
        char user_server[256] = {0};
        io_name_t name;

        IORegistryEntryGetName(service, name);
        get_string_prop(service, "IOUserClass", user_class, sizeof(user_class));
        get_string_prop(service, "IOUserServerName", user_server, sizeof(user_server));

        printf("\n  [%d] %s", count, name);
        if (user_class[0]) printf(" (IOUserClass=%s)", user_class);
        if (user_server[0]) printf(" server=%s", user_server);
        printf("\n");

        try_open(service, name, max_type);
        IOObjectRelease(service);
        count++;
    }
    IOObjectRelease(iter);

    if (count == 0) {
        printf("  (no instances found)\n");
    }
    printf("  --- %d instance(s) tested ---\n", count);
}

/*
 * Probe by IOUserClass property (matches DriverKit services).
 */
static void probe_by_user_class(const char *user_class, const char *description, uint32_t max_type) {
    io_iterator_t iter;
    io_service_t service;
    kern_return_t kr;
    int count = 0;

    printf("\n=== %s (IOUserClass: %s) ===\n", description, user_class);

    CFMutableDictionaryRef match = IOServiceMatching("IOUserService");
    if (!match) {
        printf("  [!] Failed to create matching dict\n");
        return;
    }

    CFStringRef cfval = CFStringCreateWithCString(kCFAllocatorDefault, user_class, kCFStringEncodingUTF8);
    CFDictionarySetValue(match, CFSTR("IOUserClass"), cfval);
    CFRelease(cfval);

    kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) {
        printf("  [!] IOServiceGetMatchingServices failed: 0x%08x\n", kr);
        return;
    }

    while ((service = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
        io_name_t name;
        IORegistryEntryGetName(service, name);
        printf("\n  [%d] %s\n", count, name);
        try_open(service, name, max_type);
        IOObjectRelease(service);
        count++;
    }
    IOObjectRelease(iter);

    if (count == 0) {
        printf("  (no instances found)\n");
    }
    printf("  --- %d instance(s) tested ---\n", count);
}

/*
 * Probe all IOUserUserClient instances in the CentauriControl subtree.
 */
static void probe_iouser_userclients(void) {
    io_iterator_t iter;
    io_service_t service;
    kern_return_t kr;
    int count = 0;

    printf("\n=== All IOUserUserClient instances (potential UserClient dispatch targets) ===\n");

    CFMutableDictionaryRef match = IOServiceMatching("IOUserUserClient");
    if (!match) {
        printf("  [!] Failed to create matching dict\n");
        return;
    }

    kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) {
        printf("  [!] IOServiceGetMatchingServices failed: 0x%08x\n", kr);
        return;
    }

    while ((service = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
        char user_class[256] = {0};
        char user_server[256] = {0};
        io_name_t name;

        IORegistryEntryGetName(service, name);
        get_string_prop(service, "IOUserClass", user_class, sizeof(user_class));
        get_string_prop(service, "IOUserServerName", user_server, sizeof(user_server));

        /* Only probe Centauri-related UserClients */
        if (strstr(user_server, "Centauri") || strstr(user_class, "Centauri") ||
            strstr(user_class, "Airship") || strstr(user_server, "Centauri")) {
            printf("\n  [%d] %s (IOUserClass=%s, server=%s)\n",
                   count, name, user_class, user_server);
            try_open(service, name, 3);
            count++;
        }
        IOObjectRelease(service);
    }
    IOObjectRelease(iter);

    printf("  --- %d Centauri-related IOUserUserClient instance(s) tested ---\n", count);
}

/*
 * Probe CoreCapture services (CCIOService class).
 */
static void probe_corecapture(void) {
    io_iterator_t iter;
    io_service_t service;
    kern_return_t kr;
    int count = 0;

    printf("\n=== CoreCapture Services (CCIOService/CCLogPipe/CCDataPipe/CCFaultReporter) ===\n");

    /* Try matching each CC class */
    const char *cc_classes[] = {
        "CCIOService", "CCLogPipe", "CCDataPipe",
        "CCLogStream", "CCDataStream", "CCFaultReporter",
        NULL
    };

    for (int i = 0; cc_classes[i]; i++) {
        CFMutableDictionaryRef match = IOServiceMatching(cc_classes[i]);
        if (!match) continue;

        kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
        if (kr != KERN_SUCCESS) continue;

        while ((service = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
            char user_server[256] = {0};
            io_name_t name;

            IORegistryEntryGetName(service, name);
            get_string_prop(service, "IOUserServerName", user_server, sizeof(user_server));

            /* Only Centauri-owned CC services */
            if (strstr(user_server, "Centauri")) {
                printf("\n  [%d] %s (class=%s, server=%s)\n",
                       count, name, cc_classes[i], user_server);
                try_open(service, name, 1);
                count++;
            }
            IOObjectRelease(service);
        }
        IOObjectRelease(iter);
    }
    printf("  --- %d Centauri CoreCapture instance(s) tested ---\n", count);
}

int main(int argc, char **argv) {
    printf("======================================================================\n");
    printf("CentauriControl IOServiceOpen Probe — MacBook Air M5\n");
    printf("======================================================================\n");
    printf("UID: %d  EUID: %d  PID: %d\n", getuid(), geteuid(), getpid());
    printf("Purpose: Test unprivileged access to CentauriControl UserClients\n");
    printf("Target: Centauri N1 Control (PCI 0x1901106b) UserClients\n");
    printf("----------------------------------------------------------------------\n");

    /* Phase 1: Direct IOUserService matching for primary targets */
    printf("\n\n### PHASE 1: Primary CentauriControl Services ###\n");

    probe_by_user_class("CentauriControl",
        "CentauriControl (main control service)", 3);

    probe_by_user_class("AirshipDriverDK",
        "AirshipDriverDKControl (Boot/Interface/Memregion/Timesync host)", 7);

    probe_by_user_class("CentauriControlRemoteInterface",
        "CentauriControlRemoteInterface (inter-driver, entitlement-gated)", 3);

    /* Phase 2: Probe for the actual UserClient classes */
    printf("\n\n### PHASE 2: Specific UserClient Classes ###\n");

    probe_by_user_class("CentauriControlUserClient",
        "CentauriControlUserClient (direct control dispatch)", 3);

    probe_by_user_class("AirshipCentauriHelperBootUserClient",
        "BootUserClient (sendImage/readRegister/writeRegister)", 7);

    probe_by_user_class("AirshipCentauriHelperInterfaceUserClient",
        "InterfaceUserClient (startRx/startTx/flushTx)", 3);

    probe_by_user_class("AirshipCentauriHelperMemregionUserClient",
        "MemregionUserClient (memregion_map/unmap/activate)", 3);

    probe_by_user_class("AirshipCentauriHelperTimesyncUserClient",
        "TimesyncUserClient (time sync)", 3);

    /* Phase 3: IOUserUserClient instances in Centauri namespace */
    printf("\n\n### PHASE 3: IOUserUserClient Instances ###\n");
    probe_iouser_userclients();

    /* Phase 4: CoreCapture services */
    printf("\n\n### PHASE 4: CoreCapture Services ###\n");
    probe_corecapture();

    /* Phase 5: Supplementary services */
    printf("\n\n### PHASE 5: Supplementary Services ###\n");

    probe_by_user_class("CoProcBinaryLogger",
        "CoProcBinaryLogger (firmware log extraction)", 1);

    probe_by_user_class("CentauriDebug",
        "CentauriDebug (debug subsystem)", 3);

    probe_by_user_class("CentauriControlSystemEvents",
        "CentauriControlSystemEvents (system event handler)", 1);

    /* Summary */
    printf("\n======================================================================\n");
    printf("SUMMARY\n");
    printf("======================================================================\n");
    printf("Total IOServiceOpen attempts: %d\n", g_total_tested);
    printf("Connections opened:           %d\n", g_total_opened);
    printf("Connections blocked:          %d\n", g_total_blocked);
    printf("\n");

    if (g_total_opened > 0) {
        printf("*** CRITICAL: %d UserClient(s) accessible from unprivileged! ***\n", g_total_opened);
        printf("*** readRegister/writeRegister/sendImage may be reachable! ***\n");
    } else {
        printf("All CentauriControl UserClients blocked from unprivileged.\n");
        printf("DriverKit IOUserService gating is effective.\n");
    }

    printf("======================================================================\n");
    return g_total_opened > 0 ? 0 : 1;
}
