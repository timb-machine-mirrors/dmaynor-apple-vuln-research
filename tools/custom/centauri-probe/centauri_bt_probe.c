/*
 * centauri_bt_probe.c - AppleCentauriBeta Bluetooth DEXT IOKit Probe
 *
 * MacBook Air M5 (T8142) - N1/Proxima Silicon
 * Target: CentauriBeta (Apple's first in-house BT driver)
 *
 * SAFETY: Observational probing only. No crash-inducing inputs.
 *         Reports service accessibility and error codes.
 *
 * Build: clang -o centauri_bt_probe centauri_bt_probe.c \
 *        -framework IOKit -framework CoreFoundation
 *
 * 2026-03-12
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>

/* Error code to human-readable string */
static const char *kr_to_str(kern_return_t kr)
{
    switch (kr) {
        case KERN_SUCCESS:                return "KERN_SUCCESS (0x0)";
        case KERN_INVALID_ARGUMENT:       return "KERN_INVALID_ARGUMENT (0x4)";
        case KERN_PROTECTION_FAILURE:     return "KERN_PROTECTION_FAILURE (0x2)";
        case KERN_NO_ACCESS:              return "KERN_NO_ACCESS (0x8)";
        case KERN_FAILURE:                return "KERN_FAILURE (0x5)";
        case KERN_RESOURCE_SHORTAGE:      return "KERN_RESOURCE_SHORTAGE (0x6)";
        case KERN_NOT_SUPPORTED:          return "KERN_NOT_SUPPORTED (0x46)";
        case KERN_INVALID_VALUE:          return "KERN_INVALID_VALUE (0x1a)";
        default:                          return NULL;
    }
}

static void print_kr(const char *label, kern_return_t kr)
{
    const char *s = kr_to_str(kr);
    if (s) {
        printf("  [%s] %s\n", label, s);
    } else {
        printf("  [%s] 0x%08x\n", label, kr);
    }
}

/* Print a CFString property value */
static void print_cf_property(io_object_t obj, const char *key)
{
    CFStringRef cfkey = CFStringCreateWithCString(kCFAllocatorDefault, key, kCFStringEncodingUTF8);
    CFTypeRef val = IORegistryEntryCreateCFProperty(obj, cfkey, kCFAllocatorDefault, 0);
    CFRelease(cfkey);
    if (val) {
        if (CFGetTypeID(val) == CFStringGetTypeID()) {
            char buf[256];
            CFStringGetCString(val, buf, sizeof(buf), kCFStringEncodingUTF8);
            printf("    %s = %s\n", key, buf);
        } else if (CFGetTypeID(val) == CFNumberGetTypeID()) {
            long long n;
            CFNumberGetValue(val, kCFNumberLongLongType, &n);
            printf("    %s = %lld\n", key, n);
        } else {
            printf("    %s = <non-string type>\n", key);
        }
        CFRelease(val);
    }
}

/*
 * Try IOServiceOpen on a service with a given connection type.
 * Returns the connection if successful, else IO_OBJECT_NULL.
 */
static io_connect_t try_open(io_service_t service, uint32_t type, kern_return_t *out_kr)
{
    io_connect_t conn = IO_OBJECT_NULL;
    kern_return_t kr = IOServiceOpen(service, mach_task_self(), type, &conn);
    if (out_kr) *out_kr = kr;
    return conn;
}

/*
 * Probe selectors 0-15 with IOConnectCallScalarMethod (no arguments).
 * This is purely observational - reports error codes only.
 */
static void probe_selectors(io_connect_t conn, const char *svc_name)
{
    printf("\n  --- Selector probe for %s (conn=0x%x) ---\n", svc_name, conn);
    for (uint32_t sel = 0; sel <= 15; sel++) {
        uint64_t output[16];
        uint32_t outputCnt = 16;
        kern_return_t kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, output, &outputCnt);
        const char *s = kr_to_str(kr);
        if (s) {
            printf("    Selector %2u: %s", sel, s);
        } else {
            printf("    Selector %2u: 0x%08x", sel, kr);
        }
        if (kr == KERN_SUCCESS && outputCnt > 0) {
            printf(" (outputCnt=%u, out[0]=0x%llx)", outputCnt, output[0]);
        }
        printf("\n");
    }
}

/*
 * Scan for matching services using different matching strategies.
 */
static void probe_by_matching(const char *class_name, const char *description)
{
    printf("\n========================================\n");
    printf("Probing: %s\n", description);
    printf("  Matching class: %s\n", class_name);
    printf("========================================\n");

    CFMutableDictionaryRef matching = IOServiceMatching(class_name);
    if (!matching) {
        printf("  [!] IOServiceMatching returned NULL for '%s'\n", class_name);
        return;
    }

    io_iterator_t iter = IO_OBJECT_NULL;
    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault, matching, &iter);
    /* matching is consumed by the call */

    if (kr != KERN_SUCCESS) {
        print_kr("IOServiceGetMatchingServices", kr);
        return;
    }

    io_service_t service;
    int count = 0;
    while ((service = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
        count++;
        io_name_t name;
        IORegistryEntryGetName(service, name);
        printf("\n  Service #%d: %s (id=0x%x)\n", count, name, service);
        print_cf_property(service, "IOClass");
        print_cf_property(service, "IOUserClass");
        print_cf_property(service, "IOUserServerName");
        print_cf_property(service, "CFBundleIdentifier");

        /* Try opening with type 0 */
        kern_return_t open_kr;
        io_connect_t conn = try_open(service, 0, &open_kr);
        print_kr("IOServiceOpen(type=0)", open_kr);

        if (open_kr == KERN_SUCCESS && conn != IO_OBJECT_NULL) {
            printf("  [!!!] SERVICE OPENED SUCCESSFULLY\n");
            probe_selectors(conn, name);
            IOServiceClose(conn);
        } else {
            printf("  [i] Service blocked (expected for DEXT without entitlements)\n");
        }

        /* Also try type 1 - some drivers use different client types */
        conn = try_open(service, 1, &open_kr);
        print_kr("IOServiceOpen(type=1)", open_kr);
        if (open_kr == KERN_SUCCESS && conn != IO_OBJECT_NULL) {
            printf("  [!!!] SERVICE OPENED WITH TYPE 1\n");
            probe_selectors(conn, name);
            IOServiceClose(conn);
        }

        IOObjectRelease(service);
    }

    if (count == 0) {
        printf("  [i] No services found matching '%s'\n", class_name);
    } else {
        printf("\n  Total services found: %d\n", count);
    }

    IOObjectRelease(iter);
}

/*
 * Probe using IOUserClass property matching (for DEXT services)
 */
static void probe_by_userproperty(const char *user_class, const char *description)
{
    printf("\n========================================\n");
    printf("Probing: %s\n", description);
    printf("  IOUserClass: %s\n", user_class);
    printf("========================================\n");

    CFMutableDictionaryRef matching = IOServiceMatching("IOUserService");
    if (!matching) {
        printf("  [!] IOServiceMatching returned NULL\n");
        return;
    }

    CFStringRef val = CFStringCreateWithCString(kCFAllocatorDefault, user_class, kCFStringEncodingUTF8);
    CFDictionarySetValue(matching, CFSTR("IOUserClass"), val);
    CFRelease(val);

    io_iterator_t iter = IO_OBJECT_NULL;
    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault, matching, &iter);

    if (kr != KERN_SUCCESS) {
        print_kr("IOServiceGetMatchingServices", kr);
        return;
    }

    io_service_t service;
    int count = 0;
    while ((service = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
        count++;
        io_name_t name;
        IORegistryEntryGetName(service, name);
        printf("\n  Service #%d: %s (id=0x%x)\n", count, name, service);
        print_cf_property(service, "IOClass");
        print_cf_property(service, "IOUserClass");
        print_cf_property(service, "IOUserServerName");

        kern_return_t open_kr;
        io_connect_t conn = try_open(service, 0, &open_kr);
        print_kr("IOServiceOpen(type=0)", open_kr);

        if (open_kr == KERN_SUCCESS && conn != IO_OBJECT_NULL) {
            printf("  [!!!] SERVICE OPENED SUCCESSFULLY via IOUserClass match\n");
            probe_selectors(conn, name);
            IOServiceClose(conn);
        } else {
            printf("  [i] Service blocked\n");
        }

        IOObjectRelease(service);
    }

    if (count == 0) {
        printf("  [i] No services found with IOUserClass='%s'\n", user_class);
    }

    IOObjectRelease(iter);
}

/*
 * Probe IOUserUserClient instances directly (the user client objects themselves)
 */
static void probe_userclient_class(const char *uc_class, const char *description)
{
    printf("\n========================================\n");
    printf("Probing UserClient: %s\n", description);
    printf("  Class: %s\n", uc_class);
    printf("========================================\n");

    CFMutableDictionaryRef matching = IOServiceMatching(uc_class);
    if (!matching) {
        printf("  [!] IOServiceMatching returned NULL for '%s'\n", uc_class);
        return;
    }

    io_iterator_t iter = IO_OBJECT_NULL;
    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault, matching, &iter);

    if (kr != KERN_SUCCESS) {
        print_kr("IOServiceGetMatchingServices", kr);
        return;
    }

    io_service_t service;
    int count = 0;
    while ((service = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
        count++;
        io_name_t name;
        IORegistryEntryGetName(service, name);
        printf("\n  Instance #%d: %s (id=0x%x)\n", count, name, service);
        print_cf_property(service, "IOClass");
        print_cf_property(service, "IOUserClass");

        kern_return_t open_kr;
        io_connect_t conn = try_open(service, 0, &open_kr);
        print_kr("IOServiceOpen(type=0)", open_kr);

        if (open_kr == KERN_SUCCESS && conn != IO_OBJECT_NULL) {
            printf("  [!!!] USER CLIENT OPENED\n");
            probe_selectors(conn, name);
            IOServiceClose(conn);
        } else {
            printf("  [i] Blocked\n");
        }

        IOObjectRelease(service);
    }

    if (count == 0) {
        printf("  [i] No instances found for '%s'\n", uc_class);
    } else {
        printf("  Total instances: %d\n", count);
    }

    IOObjectRelease(iter);
}

int main(int argc __attribute__((unused)), char *argv[] __attribute__((unused)))
{
    printf("=== CentauriBeta Bluetooth DEXT IOKit Probe ===\n");
    printf("Target: MacBook Air M5 (T8142) - AppleCentauriBeta\n");
    printf("Mode: Observational only (no crash-inducing inputs)\n");
    printf("Date: 2026-03-12\n\n");

    /* ---- Phase 1: Service Discovery ---- */
    printf("############################################\n");
    printf("# PHASE 1: Service Discovery               #\n");
    printf("############################################\n");

    /* Try matching the main CentauriBeta service */
    probe_by_matching("IOUserService", "All IOUserService instances");

    /* ---- Phase 2: Direct class matching ---- */
    printf("\n\n############################################\n");
    printf("# PHASE 2: Direct Class Matching            #\n");
    printf("############################################\n");

    probe_by_userproperty("CentauriBeta", "CentauriBeta main service");
    probe_by_userproperty("AirshipDriverDK", "AirshipDriverDK services (Alpha/Beta/Control)");

    /* ---- Phase 3: UserClient probing ---- */
    printf("\n\n############################################\n");
    printf("# PHASE 3: IOUserUserClient Probing         #\n");
    printf("############################################\n");

    /* These are the high-value targets */
    probe_userclient_class("IOUserUserClient",
        "All IOUserUserClient instances (includes Centauri helpers)");

    /* ---- Phase 4: Specific named service probing ---- */
    printf("\n\n############################################\n");
    printf("# PHASE 4: Named Service Probing            #\n");
    printf("############################################\n");

    /* Try matching by IONameMatch-style names */
    const char *target_names[] = {
        "CentauriBeta",
        "CentauriAlpha",
        "CentauriControl",
        "AirshipDriverDKBeta",
        "AirshipDriverDKAlpha",
        "AirshipDriverDKControl",
        NULL
    };

    for (int i = 0; target_names[i]; i++) {
        CFMutableDictionaryRef matching = IOServiceNameMatching(target_names[i]);
        if (!matching) continue;

        io_iterator_t iter = IO_OBJECT_NULL;
        kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault, matching, &iter);
        if (kr != KERN_SUCCESS) {
            printf("\n  IOServiceNameMatching('%s'): no match\n", target_names[i]);
            continue;
        }

        io_service_t service;
        while ((service = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
            io_name_t name;
            IORegistryEntryGetName(service, name);
            printf("\n  Named match '%s' -> %s (id=0x%x)\n", target_names[i], name, service);

            kern_return_t open_kr;
            io_connect_t conn = try_open(service, 0, &open_kr);
            print_kr("IOServiceOpen(type=0)", open_kr);

            if (open_kr == KERN_SUCCESS && conn != IO_OBJECT_NULL) {
                printf("  [!!!] OPENED via name match!\n");
                probe_selectors(conn, name);
                IOServiceClose(conn);
            } else {
                printf("  [i] Blocked\n");
            }

            IOObjectRelease(service);
        }
        IOObjectRelease(iter);
    }

    /* ---- Phase 5: Summary ---- */
    printf("\n\n############################################\n");
    printf("# PHASE 5: Entitlement Analysis             #\n");
    printf("############################################\n");
    printf("\nKey observations:\n");
    printf("- IOUserService (DEXT) services require entitlements for IOServiceOpen\n");
    printf("- IOUserUserClient instances are pre-opened by the DEXT framework\n");
    printf("- Without 'com.apple.developer.driverkit.userclient-access' entitlement,\n");
    printf("  IOServiceOpen should return kIOReturnNotPermitted (0xe00002c1)\n");
    printf("- Check above results for any services that returned KERN_SUCCESS\n");
    printf("\nDone.\n");

    return 0;
}
