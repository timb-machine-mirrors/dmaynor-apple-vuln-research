/*
 * centauri_wifi_probe.c — CentauriAlpha WiFi UserClient IOServiceOpen probe
 *
 * Tests whether unprivileged userspace can open WiFi-related IOKit UserClients
 * on MacBook Air M5 (CentauriAlpha/Beta MediaTek WiFi stack).
 *
 * Build: clang -framework IOKit -framework CoreFoundation -o centauri_wifi_probe centauri_wifi_probe.c
 * Run:   ./centauri_wifi_probe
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

/* IOKit error code to human-readable string */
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

static mach_port_t g_master_port;

/*
 * Try IOServiceOpen on a service with types 0..3, print results.
 * Returns 1 if any type succeeded.
 */
static int try_open(io_service_t service, const char *label) {
    kern_return_t kr;
    io_connect_t conn;
    int any_opened = 0;

    for (uint32_t type = 0; type <= 3; type++) {
        conn = 0;
        kr = IOServiceOpen(service, mach_task_self(), type, &conn);
        printf("    IOServiceOpen(type=%u): 0x%08x (%s)", type, kr, kern_err_str(kr));
        if (kr == KERN_SUCCESS) {
            printf(" ** CONNECTION OPENED (port=%u) **", conn);
            IOServiceClose(conn);
            any_opened = 1;
        }
        printf("\n");
    }
    return any_opened;
}

/*
 * Get IOUserClass property from a service, store in buf.
 */
static void get_user_class(io_service_t service, char *buf, size_t bufsz) {
    buf[0] = 0;
    CFTypeRef prop = IORegistryEntryCreateCFProperty(
        service, CFSTR("IOUserClass"), kCFAllocatorDefault, 0);
    if (prop && CFGetTypeID(prop) == CFStringGetTypeID()) {
        CFStringGetCString(prop, buf, bufsz, kCFStringEncodingUTF8);
    }
    if (prop) CFRelease(prop);
}

/*
 * Phase 1: Match by IOKit class name (works for real kernel classes
 * like IOUserNetworkWLAN, IOUserUserClient, CCIOService, etc.)
 */
static void probe_by_class(const char *class_name, const char *desc) {
    kern_return_t kr;
    io_iterator_t iter = 0;
    io_service_t service;
    int found = 0;

    CFMutableDictionaryRef matching = IOServiceMatching(class_name);
    if (!matching) { printf("  %-48s NO DICT\n", desc); return; }

    kr = IOServiceGetMatchingServices(g_master_port, matching, &iter);
    if (kr != KERN_SUCCESS || !iter) {
        printf("  %-48s NOT FOUND\n", desc);
        return;
    }

    while ((service = IOIteratorNext(iter)) != 0) {
        found++;
        uint64_t eid = 0;
        IORegistryEntryGetRegistryEntryID(service, &eid);
        char uc[128];
        get_user_class(service, uc, sizeof(uc));
        printf("  %-48s FOUND id=0x%llx%s%s\n", desc, eid,
               uc[0] ? " IOUserClass=" : "", uc);
        try_open(service, desc);
        IOObjectRelease(service);
    }
    if (!found) printf("  %-48s NOT FOUND (empty iter)\n", desc);
    IOObjectRelease(iter);
}

/*
 * Phase 2: Match by IOService name (IONameMatching). DriverKit services
 * like CentauriAlpha register as IOUserService but with a name matching
 * their IOUserClass. IOServiceNameMatching matches on the "name" in the
 * IOService plane (the +-o line in ioreg).
 */
static void probe_by_name(const char *name, const char *desc) {
    kern_return_t kr;
    io_iterator_t iter = 0;
    io_service_t service;
    int found = 0;

    CFMutableDictionaryRef matching = IOServiceNameMatching(name);
    if (!matching) { printf("  %-48s NO DICT\n", desc); return; }

    kr = IOServiceGetMatchingServices(g_master_port, matching, &iter);
    if (kr != KERN_SUCCESS || !iter) {
        printf("  %-48s NOT FOUND (by name)\n", desc);
        return;
    }

    while ((service = IOIteratorNext(iter)) != 0) {
        found++;
        uint64_t eid = 0;
        IORegistryEntryGetRegistryEntryID(service, &eid);
        char uc[128];
        get_user_class(service, uc, sizeof(uc));

        io_name_t ioclass;
        IOObjectGetClass(service, ioclass);

        printf("  %-48s FOUND id=0x%llx class=%s%s%s\n", desc, eid, ioclass,
               uc[0] ? " IOUserClass=" : "", uc);
        try_open(service, desc);
        IOObjectRelease(service);
    }
    if (!found) printf("  %-48s NOT FOUND (empty iter)\n", desc);
    IOObjectRelease(iter);
}

/*
 * Phase 3: Match IOUserUserClient instances by IOUserClass property.
 * These are already-instantiated UserClient objects in the registry.
 */
static void probe_existing_uc(const char *user_class, const char *desc) {
    kern_return_t kr;
    io_iterator_t iter = 0;
    io_service_t service;
    int found = 0;

    CFMutableDictionaryRef matching = IOServiceMatching("IOUserUserClient");
    if (!matching) return;

    CFStringRef val = CFStringCreateWithCString(kCFAllocatorDefault, user_class, kCFStringEncodingUTF8);
    CFDictionarySetValue(matching, CFSTR("IOUserClass"), val);
    CFRelease(val);

    kr = IOServiceGetMatchingServices(g_master_port, matching, &iter);
    if (kr != KERN_SUCCESS || !iter) {
        printf("  %-48s NOT FOUND (no IOUserUserClient)\n", desc);
        return;
    }

    while ((service = IOIteratorNext(iter)) != 0) {
        found++;
        uint64_t eid = 0;
        IORegistryEntryGetRegistryEntryID(service, &eid);
        printf("  %-48s FOUND IOUserUserClient id=0x%llx\n", desc, eid);
        try_open(service, desc);
        IOObjectRelease(service);
    }
    if (!found) printf("  %-48s NOT FOUND (empty iter)\n", desc);
    IOObjectRelease(iter);
}

/*
 * Phase 4: Match IOUserService by IOUserClass property.
 * DriverKit provider services.
 */
static void probe_user_service(const char *user_class, const char *desc) {
    kern_return_t kr;
    io_iterator_t iter = 0;
    io_service_t service;
    int found = 0;

    CFMutableDictionaryRef matching = IOServiceMatching("IOUserService");
    if (!matching) return;

    CFStringRef val = CFStringCreateWithCString(kCFAllocatorDefault, user_class, kCFStringEncodingUTF8);
    CFDictionarySetValue(matching, CFSTR("IOUserClass"), val);
    CFRelease(val);

    kr = IOServiceGetMatchingServices(g_master_port, matching, &iter);
    if (kr != KERN_SUCCESS || !iter) {
        printf("  %-48s NOT FOUND (no IOUserService)\n", desc);
        return;
    }

    while ((service = IOIteratorNext(iter)) != 0) {
        found++;
        uint64_t eid = 0;
        IORegistryEntryGetRegistryEntryID(service, &eid);
        printf("  %-48s FOUND IOUserService id=0x%llx\n", desc, eid);
        try_open(service, desc);
        IOObjectRelease(service);
    }
    if (!found) printf("  %-48s NOT FOUND (empty iter)\n", desc);
    IOObjectRelease(iter);
}

int main(int argc, char **argv) {
    kern_return_t kr;

    printf("============================================================\n");
    printf("  CentauriAlpha WiFi UserClient Probe — MacBook Air M5\n");
    printf("============================================================\n");
    printf("UID: %d  EUID: %d  PID: %d\n", getuid(), geteuid(), getpid());
    printf("Task port: %u\n\n", mach_task_self());

    kr = IOMainPort(kIOMainPortDefault, &g_master_port);
    if (kr != KERN_SUCCESS) {
        fprintf(stderr, "IOMainPort failed: 0x%x\n", kr);
        return 1;
    }

    /* ============================================================
     * Phase 1: Match by IOKit class name
     * Works for kernel-resident classes (IOUserNetworkWLAN, CCIOService)
     * ============================================================ */
    printf("=== Phase 1: Match by IOKit class name ===\n\n");

    const char *class_targets[][2] = {
        {"IOUserNetworkWLAN",       "IOUserNetworkWLAN (network gate)"},
        {"IO80211Controller",       "IO80211Controller"},
        {"CCIOService",             "CCIOService (CoreCapture)"},
        {"IOUserUserClient",        "IOUserUserClient (all DriverKit UCs)"},
        {NULL, NULL}
    };
    for (int i = 0; class_targets[i][0]; i++) {
        probe_by_class(class_targets[i][0], class_targets[i][1]);
        printf("\n");
    }

    /* ============================================================
     * Phase 2: Match by IOService name (DriverKit services)
     * ============================================================ */
    printf("=== Phase 2: Match by IOService name ===\n\n");

    const char *name_targets[][2] = {
        {"CentauriAlpha",                           "CentauriAlpha (main WiFi radio)"},
        {"CentauriBeta",                            "CentauriBeta (secondary radio)"},
        {"CentauriControl",                         "CentauriControl (ctrl plane)"},
        {"CentauriControlRemoteInterface",          "CentauriControlRemoteInterface"},
        {"CentauriSubsystemPCI",                    "CentauriSubsystemPCI"},
        {"CentauriDebug",                           "CentauriDebug"},
        {"CentauriDebugPluginCC",                   "CentauriDebugPluginCC"},
        {"AirshipDriverDKAlpha",                    "AirshipDriverDKAlpha"},
        {"AirshipDriverDKControl",                  "AirshipDriverDKControl"},
        {"AppleWLANDriver",                         "AppleWLANDriver"},
        {"IO80211ReporterProxy",                    "IO80211ReporterProxy"},
        {NULL, NULL}
    };
    for (int i = 0; name_targets[i][0]; i++) {
        probe_by_name(name_targets[i][0], name_targets[i][1]);
        printf("\n");
    }

    /* ============================================================
     * Phase 3: Match existing IOUserUserClient by IOUserClass
     * These are already-instantiated UCs (opened by other processes)
     * ============================================================ */
    printf("=== Phase 3: Existing IOUserUserClient instances ===\n\n");

    const char *uc_targets[][2] = {
        {"CentauriAlphaUserClient",                 "CentauriAlphaUserClient"},
        {"CentauriBetaUserClient",                  "CentauriBetaUserClient"},
        {"CentauriControlUserClient",               "CentauriControlUserClient"},
        {"AppleWLANCLIUserClient",                  "AppleWLANCLIUserClient"},
        {"AppleWLANVendorUserClient",               "AppleWLANVendorUserClient"},
        {"AppleWLANWDUserClient",                   "AppleWLANWDUserClient"},
        {"IO80211APIUserClient",                    "IO80211APIUserClient"},
        {"AirshipCentauriHelperInterfaceUserClient","AirshipCentauriHelper Interface"},
        {"AirshipCentauriHelperMemregionUserClient","AirshipCentauriHelper Memregion"},
        {"AirshipCentauriHelperTimesyncUserClient", "AirshipCentauriHelper Timesync"},
        {"AirshipCentauriHelperBootUserClient",     "AirshipCentauriHelper Boot"},
        {"CCDataPipeUserClient",                    "CCDataPipeUserClient"},
        {"CCLogPipeUserClient",                     "CCLogPipeUserClient"},
        {NULL, NULL}
    };
    for (int i = 0; uc_targets[i][0]; i++) {
        probe_existing_uc(uc_targets[i][0], uc_targets[i][1]);
        printf("\n");
    }

    /* ============================================================
     * Phase 4: Match IOUserService by IOUserClass (providers)
     * ============================================================ */
    printf("=== Phase 4: IOUserService providers by IOUserClass ===\n\n");

    const char *provider_targets[][2] = {
        {"CentauriAlpha",           "CentauriAlpha (IOUserService)"},
        {"CentauriBeta",            "CentauriBeta (IOUserService)"},
        {"CentauriControl",         "CentauriControl (IOUserService)"},
        {"AppleWLANDriver",         "AppleWLANDriver (IOUserService)"},
        {"AppleWLANInterfaceSTA",   "AppleWLANInterfaceSTA"},
        {"AppleWLANInterfaceAWDL",  "AppleWLANInterfaceAWDL"},
        {"AppleWLANInterfaceHotspot","AppleWLANInterfaceHotspot"},
        {"AppleWLANInterfaceNAN",   "AppleWLANInterfaceNAN"},
        {"AppleWLANInterfaceNANData","AppleWLANInterfaceNANData"},
        {"AppleWLANLowLatencyInterface","AppleWLANLowLatencyInterface"},
        {"AirshipDriverDK",         "AirshipDriverDK (base)"},
        {"CentauriDebug",           "CentauriDebug (IOUserService)"},
        {"CentauriDebugNub",        "CentauriDebugNub"},
        {"CentauriDebugPluginCC",   "CentauriDebugPluginCC (IOUserService)"},
        {"CentauriSubsystemPCI",    "CentauriSubsystemPCI (IOUserService)"},
        {"CentauriControlRemoteInterface", "CentauriControlRemoteInterface"},
        {"CCIOService",             "CCIOService (IOUserService)"},
        {NULL, NULL}
    };
    for (int i = 0; provider_targets[i][0]; i++) {
        probe_user_service(provider_targets[i][0], provider_targets[i][1]);
        printf("\n");
    }

    /* ============================================================
     * Phase 5: Enumerate ALL WiFi-related IOUserUserClient instances
     * ============================================================ */
    printf("=== Phase 5: All WiFi-related IOUserUserClient sweep ===\n\n");
    {
        io_iterator_t iter = 0;
        io_service_t service;

        CFMutableDictionaryRef matching = IOServiceMatching("IOUserUserClient");
        kr = IOServiceGetMatchingServices(g_master_port, matching, &iter);

        if (kr == KERN_SUCCESS && iter) {
            int wifi_count = 0, total = 0;
            while ((service = IOIteratorNext(iter)) != 0) {
                total++;
                char uc[256];
                get_user_class(service, uc, sizeof(uc));

                if (strstr(uc, "Centauri") || strstr(uc, "WLAN") ||
                    strstr(uc, "80211") || strstr(uc, "Airship") ||
                    strstr(uc, "CCData") || strstr(uc, "CCLog")) {
                    wifi_count++;
                    uint64_t eid = 0;
                    IORegistryEntryGetRegistryEntryID(service, &eid);

                    io_connect_t conn = 0;
                    kr = IOServiceOpen(service, mach_task_self(), 0, &conn);
                    printf("  [%s] id=0x%llx  open(0): 0x%08x (%s)",
                           uc, eid, kr, kern_err_str(kr));
                    if (kr == KERN_SUCCESS) {
                        printf(" ** OPEN **");
                        IOServiceClose(conn);
                    }
                    printf("\n");
                }
                IOObjectRelease(service);
            }
            printf("\n  WiFi-related: %d / %d total IOUserUserClient instances\n",
                   wifi_count, total);
            IOObjectRelease(iter);
        }
    }

    printf("\n============================================================\n");
    printf("  Probe complete\n");
    printf("============================================================\n");
    return 0;
}
