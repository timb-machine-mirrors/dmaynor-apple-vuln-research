/*
 * video_codec_probe.c — AppleAVE2/AppleAVD IOKit access probe
 *
 * Tests:
 * 1. IOServiceOpen from unprivileged (types 0-10)
 * 2. If any opens succeed, probe external method selectors 0-31
 * 3. Enumerate DART assignments from device tree
 * 4. Check AppleAVEBridge if present
 *
 * Authorized security research — MacBook Air M5 (T8142)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>

static void probe_service(const char *class_name) {
    printf("\n=== Probing %s ===\n", class_name);

    CFMutableDictionaryRef match = IOServiceMatching(class_name);
    if (!match) {
        printf("  IOServiceMatching failed\n");
        return;
    }

    /* Use IOServiceGetMatchingService for single match */
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
    if (!svc) {
        printf("  No matching service found\n");
        return;
    }

    printf("  Service found: 0x%x\n", svc);

    /* Print some properties */
    CFMutableDictionaryRef props = NULL;
    kern_return_t kr = IORegistryEntryCreateCFProperties(svc, &props,
        kCFAllocatorDefault, 0);
    if (kr == KERN_SUCCESS && props) {
        /* Check for UserClient class */
        CFStringRef uc_class = CFDictionaryGetValue(props,
            CFSTR("IOUserClientClass"));
        if (uc_class) {
            char buf[256];
            CFStringGetCString(uc_class, buf, sizeof(buf), kCFStringEncodingUTF8);
            printf("  IOUserClientClass: %s\n", buf);
        } else {
            printf("  IOUserClientClass: (not set in properties)\n");
        }

        /* Check for DART/mapper info */
        CFTypeRef dart = CFDictionaryGetValue(props, CFSTR("dart-mapper"));
        if (dart) printf("  Has dart-mapper property\n");

        CFRelease(props);
    }

    /* Try IOServiceOpen with types 0-10 */
    printf("\n  IOServiceOpen attempts:\n");
    for (uint32_t type = 0; type <= 10; type++) {
        io_connect_t conn = 0;
        kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
        if (kr == KERN_SUCCESS) {
            printf("  *** Type %u: OPENED (conn=0x%x) ***\n", type, conn);

            /* Probe selectors 0-31 */
            printf("    Selector probe:\n");
            for (uint32_t sel = 0; sel < 32; sel++) {
                /* Try scalar call */
                uint64_t output[16] = {0};
                uint32_t outcnt = 16;
                kern_return_t skr = IOConnectCallScalarMethod(conn, sel,
                    NULL, 0, output, &outcnt);

                if (skr != 0xe00002c7 /* MIG_BAD_ID / Unsupported */) {
                    printf("    sel %2u (scalar): 0x%x", sel, skr);
                    if (skr == KERN_SUCCESS && outcnt > 0) {
                        printf(" out[%u]={", outcnt);
                        for (uint32_t i = 0; i < outcnt && i < 4; i++)
                            printf("0x%llx,", output[i]);
                        printf("}");
                    }
                    printf("\n");
                }

                /* Try struct call */
                char outbuf[4096] = {0};
                size_t outsize = sizeof(outbuf);
                skr = IOConnectCallStructMethod(conn, sel,
                    NULL, 0, outbuf, &outsize);

                if (skr != 0xe00002c7) {
                    printf("    sel %2u (struct): 0x%x", sel, skr);
                    if (skr == KERN_SUCCESS && outsize > 0) {
                        printf(" out=%zu bytes", outsize);
                    }
                    printf("\n");
                }
            }

            IOServiceClose(conn);
        } else {
            const char *err_name = "unknown";
            switch (kr) {
                case 0xe00002c2: err_name = "BadArg"; break;
                case 0xe00002cd: err_name = "NotPermitted"; break;
                case 0xe00002ce: err_name = "NotPrivileged"; break;
                case 0xe00002d8: err_name = "NotReady"; break;
                case 0xe00002be: err_name = "UnsupportedMode"; break;
                case 0xe00002bc: err_name = "Unsupported"; break;
            }
            if (type <= 3) /* Only print first few failures */
                printf("  Type %u: 0x%x (%s)\n", type, kr, err_name);
        }
    }

    IOObjectRelease(svc);
}

static void probe_all_matching(const char *class_name) {
    printf("\n=== All instances of %s ===\n", class_name);

    CFMutableDictionaryRef match = IOServiceMatching(class_name);
    if (!match) return;

    io_iterator_t iter = 0;
    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault,
        match, &iter);
    if (kr != KERN_SUCCESS) {
        printf("  No services found\n");
        return;
    }

    io_service_t svc;
    int count = 0;
    while ((svc = IOIteratorNext(iter)) != 0) {
        io_name_t name;
        IORegistryEntryGetName(svc, name);
        printf("  [%d] %s (id=0x%x)\n", count, name, svc);

        /* Try to open */
        io_connect_t conn = 0;
        kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
        printf("    IOServiceOpen type=0: 0x%x\n", kr);
        if (kr == KERN_SUCCESS) {
            printf("    *** OPEN FROM UNPRIVILEGED! ***\n");
            IOServiceClose(conn);
        }

        IOObjectRelease(svc);
        count++;
    }
    IOObjectRelease(iter);
    printf("  Total: %d instances\n", count);
}

static void enumerate_dart_info(void) {
    printf("\n=== DART Info for Video Codecs ===\n");

    /* Look for DART entries in the IORegistry */
    CFMutableDictionaryRef match = IOServiceMatching("AppleDARTMapper");
    if (!match) {
        printf("  IOServiceMatching failed for DART\n");
        return;
    }

    io_iterator_t iter = 0;
    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault,
        match, &iter);
    if (kr != KERN_SUCCESS) {
        printf("  No DART mappers found\n");
        return;
    }

    io_service_t svc;
    int count = 0;
    while ((svc = IOIteratorNext(iter)) != 0) {
        io_name_t name;
        IORegistryEntryGetName(svc, name);

        /* Check if this DART is related to video codecs */
        io_name_t loc;
        IORegistryEntryGetLocationInPlane(svc, kIOServicePlane, loc);

        /* Get parent to check if it's an AVE/AVD DART */
        io_registry_entry_t parent = 0;
        IORegistryEntryGetParentEntry(svc, kIOServicePlane, &parent);
        io_name_t pname = {0};
        if (parent) {
            IORegistryEntryGetName(parent, pname);
            IOObjectRelease(parent);
        }

        /* Only print if related to video or interesting */
        if (strstr(pname, "av") || strstr(pname, "AV") ||
            strstr(name, "av") || strstr(name, "AV") ||
            strstr(pname, "dart") || strstr(pname, "DART")) {
            printf("  [%d] %s (parent=%s, loc=%s)\n",
                count, name, pname, loc);
        }

        IOObjectRelease(svc);
        count++;
    }
    IOObjectRelease(iter);
    printf("  Total DART mappers: %d\n", count);
}

int main(void) {
    printf("=== Video Codec IOKit Probe ===\n");
    printf("MacBook Air M5 (T8142), macOS 26.3.1\n");
    printf("PID: %d\n\n", getpid());

    /* Probe main video codec services */
    probe_service("AppleAVE2Driver");
    probe_service("AppleAVD");

    /* Check for AppleAVEBridge */
    probe_service("AppleAVEBridge");

    /* Check for any child/related services */
    probe_all_matching("AppleAVE2Driver");
    probe_all_matching("AppleAVD");

    /* Also try generic video service matching */
    probe_service("IOVideoDevice");
    probe_service("AppleSPUProfileDriver");

    /* DART info */
    enumerate_dart_info();

    printf("\n=== Complete ===\n");
    return 0;
}
