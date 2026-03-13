/*
 * ane_dict_probe.c — ANE DirectPath dictionary-based method probe
 *
 * Many IOKit UserClients (e.g., IOSurfaceRoot) use a serialized
 * OSDictionary/OSSerialize interface rather than plain scalar/struct.
 * This probe tests that approach for ANE DirectPath clients.
 *
 * Also tests IOConnectMapMemory and IOConnectSetNotificationPort.
 *
 * Authorized security research tool for MacBook Neo (A18 Pro / t8140).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <time.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOReturn.h>
#include <IOSurface/IOSurface.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>

static const char *err_name(kern_return_t kr) {
    switch (kr) {
        case kIOReturnSuccess:         return "SUCCESS";
        case kIOReturnError:           return "Error";
        case kIOReturnBadArgument:     return "BadArg";
        case kIOReturnNotPermitted:    return "NotPermitted";
        case kIOReturnUnsupported:     return "Unsupported";
        case kIOReturnNotPrivileged:   return "NotPrivileged";
        case kIOReturnNoMemory:        return "NoMemory";
        case kIOReturnNotOpen:         return "NotOpen";
        case kIOReturnExclusiveAccess: return "Exclusive";
        case kIOReturnNoResources:     return "NoResources";
        case kIOReturnBusy:            return "Busy";
        case kIOReturnNotReady:        return "NotReady";
        case kIOReturnInternalError:   return "InternalError";
        case kIOReturnNotFound:        return "NotFound";
        default: {
            static char buf[32];
            snprintf(buf, sizeof(buf), "0x%08x", kr);
            return buf;
        }
    }
}

static io_connect_t open_ane_direct(const char *class_name, uint32_t type) {
    CFMutableDictionaryRef match = IOServiceMatching(class_name);
    if (!match) return IO_OBJECT_NULL;
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
    if (!svc) return IO_OBJECT_NULL;
    io_connect_t conn = IO_OBJECT_NULL;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
    IOObjectRelease(svc);
    if (kr != KERN_SUCCESS) return IO_OBJECT_NULL;
    return conn;
}

/* ===================================================================
 * 1. IOConnectMapMemory — probe shared memory regions
 * =================================================================== */
static void test_map_memory(io_connect_t conn, const char *name) {
    printf("\n=== IOConnectMapMemory: %s ===\n", name);

    for (uint32_t type = 0; type < 16; type++) {
        mach_vm_address_t addr = 0;
        mach_vm_size_t size = 0;
        kern_return_t kr = IOConnectMapMemory64(conn, type,
            mach_task_self(), &addr, &size, kIOMapAnywhere);

        if (kr == kIOReturnSuccess) {
            printf("  type %2u: ✓ MAPPED addr=0x%llx size=0x%llx (%llu bytes)\n",
                   type, addr, size, size);

            /* Peek at mapped data */
            if (size > 0 && addr != 0) {
                uint8_t *p = (uint8_t *)(uintptr_t)addr;
                printf("           first 32 bytes:");
                for (int i = 0; i < 32 && i < (int)size; i++)
                    printf(" %02x", p[i]);
                printf("\n");
            }

            IOConnectUnmapMemory64(conn, type, mach_task_self(), addr);
        } else if (kr != kIOReturnBadArgument && kr != kIOReturnUnsupported) {
            printf("  type %2u: %s (0x%x)\n", type, err_name(kr), kr);
        }
    }
}

/* ===================================================================
 * 2. IOConnectSetNotificationPort — probe notification interface
 * =================================================================== */
static void test_notification_port(io_connect_t conn, const char *name) {
    printf("\n=== IOConnectSetNotificationPort: %s ===\n", name);

    mach_port_t notify_port;
    kern_return_t kr = mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &notify_port);
    if (kr != KERN_SUCCESS) {
        printf("  Failed to allocate notification port\n");
        return;
    }

    for (uint32_t type = 0; type < 8; type++) {
        kr = IOConnectSetNotificationPort(conn, type, notify_port, 0);
        if (kr == kIOReturnSuccess) {
            printf("  type %u: ✓ NOTIFICATION PORT SET\n", type);
        } else if (kr != kIOReturnUnsupported && kr != kIOReturnBadArgument) {
            printf("  type %u: %s (0x%x)\n", type, err_name(kr), kr);
        }
    }

    mach_port_destroy(mach_task_self(), notify_port);
}

/* ===================================================================
 * 3. IOKit Properties — read UserClient properties
 * =================================================================== */
static void read_properties(io_connect_t conn, const char *name) {
    printf("\n=== IOKit Properties: %s ===\n", name);

    CFMutableDictionaryRef props = NULL;
    kern_return_t kr = IORegistryEntryCreateCFProperties(conn, &props,
        kCFAllocatorDefault, 0);

    if (kr == kIOReturnSuccess && props) {
        CFIndex count = CFDictionaryGetCount(props);
        printf("  Properties: %ld\n", (long)count);

        CFStringRef *keys = calloc(count, sizeof(CFStringRef));
        CFDictionaryGetKeysAndValues(props, (const void **)keys, NULL);

        for (CFIndex i = 0; i < count; i++) {
            char key_buf[256];
            if (CFStringGetCString(keys[i], key_buf, sizeof(key_buf), kCFStringEncodingUTF8)) {
                CFTypeRef val = CFDictionaryGetValue(props, keys[i]);
                CFTypeID type_id = CFGetTypeID(val);

                if (type_id == CFNumberGetTypeID()) {
                    int64_t num;
                    CFNumberGetValue(val, kCFNumberSInt64Type, &num);
                    printf("  %s = %lld (0x%llx)\n", key_buf, num, (unsigned long long)num);
                } else if (type_id == CFStringGetTypeID()) {
                    char val_buf[256];
                    CFStringGetCString(val, val_buf, sizeof(val_buf), kCFStringEncodingUTF8);
                    printf("  %s = \"%s\"\n", key_buf, val_buf);
                } else if (type_id == CFBooleanGetTypeID()) {
                    printf("  %s = %s\n", key_buf, CFBooleanGetValue(val) ? "true" : "false");
                } else if (type_id == CFDataGetTypeID()) {
                    CFIndex len = CFDataGetLength(val);
                    printf("  %s = <data %ld bytes>\n", key_buf, (long)len);
                } else if (type_id == CFDictionaryGetTypeID()) {
                    printf("  %s = <dict %ld entries>\n", key_buf,
                           (long)CFDictionaryGetCount(val));
                } else {
                    printf("  %s = <type %lu>\n", key_buf, type_id);
                }
            }
        }
        free(keys);
        CFRelease(props);
    } else {
        printf("  Failed to get properties: %s\n", err_name(kr));
    }
}

/* ===================================================================
 * 4. Serialized dictionary approach (IOSurfaceRoot-style)
 * =================================================================== */
static void test_serialized_dict(io_connect_t conn, const char *name) {
    printf("\n=== Serialized Dictionary Probe: %s ===\n", name);

    /* IOSurfaceRoot and similar UserClients accept serialized XML plist
     * or OSSerialize'd dictionaries as struct input. The kernel
     * deserializes it into an OSDictionary via OSUnserializeXML.
     *
     * Let's try sending a serialized plist. */

    const char *test_plists[] = {
        /* Empty dict */
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
        "<plist version=\"1.0\"><dict></dict></plist>",

        /* Dict with selector key */
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
        "<plist version=\"1.0\"><dict><key>selector</key><integer>0</integer></dict></plist>",

        /* Dict with command key */
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
        "<plist version=\"1.0\"><dict><key>command</key><integer>0</integer></dict></plist>",

        /* OSSerialize format (compact) */
        "<dict><key>request</key><integer>1</integer></dict>",
    };
    const char *test_names[] = {
        "empty plist dict", "plist with selector=0",
        "plist with command=0", "OSSerialize dict",
    };
    int n = sizeof(test_plists) / sizeof(test_plists[0]);

    for (uint32_t sel = 0; sel < 8; sel++) {
        for (int i = 0; i < n; i++) {
            size_t len = strlen(test_plists[i]) + 1; /* include null term */
            uint8_t out_buf[4096] = {0};
            size_t out_size = sizeof(out_buf);

            kern_return_t kr = IOConnectCallMethod(conn, sel,
                NULL, 0,
                (void *)test_plists[i], len,
                NULL, NULL,
                out_buf, &out_size);

            if (kr != kIOReturnBadArgument) {
                printf("  sel %u + %-25s → %s", sel, test_names[i], err_name(kr));
                if (kr == kIOReturnSuccess && out_size > 0) {
                    printf(" (out=%zu bytes)", out_size);
                }
                printf("\n");
            }
        }
    }
}

/* ===================================================================
 * 5. IOConnectCallAsyncMethod — test async interface
 * =================================================================== */
static void test_async(io_connect_t conn, const char *name) {
    printf("\n=== Async Method Test: %s ===\n", name);

    mach_port_t wake_port;
    kern_return_t kr = mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &wake_port);
    if (kr != KERN_SUCCESS) {
        printf("  Failed to allocate wake port\n");
        return;
    }

    /* Insert send right */
    mach_port_insert_right(mach_task_self(), wake_port, wake_port, MACH_MSG_TYPE_MAKE_SEND);

    uint64_t ref[8] = {0x41414141, 0, 0, 0, 0, 0, 0, 0};

    for (uint32_t sel = 0; sel < 8; sel++) {
        kr = IOConnectCallAsyncMethod(conn, sel,
            wake_port, ref, 1,
            NULL, 0, NULL, 0,
            NULL, NULL, NULL, NULL);

        if (kr != kIOReturnBadArgument && kr != kIOReturnUnsupported) {
            printf("  sel %u async: %s (0x%x)\n", sel, err_name(kr), kr);
        }
    }

    /* Try sel 1 which succeeds synchronously */
    kr = IOConnectCallAsyncMethod(conn, 1,
        wake_port, ref, 1,
        NULL, 0, NULL, 0,
        NULL, NULL, NULL, NULL);
    printf("  sel 1 async: %s (0x%x)\n", err_name(kr), kr);

    mach_port_destroy(mach_task_self(), wake_port);
}

/* ===================================================================
 * 6. Test IOConnectTrap — alternate entry point
 * =================================================================== */
static void test_traps(io_connect_t conn, const char *name) {
    printf("\n=== IOConnectTrap Test: %s ===\n", name);

    for (uint32_t idx = 0; idx < 8; idx++) {
        kern_return_t kr = IOConnectTrap0(conn, idx);
        if (kr != kIOReturnUnsupported && kr != kIOReturnBadArgument) {
            printf("  trap %u: %s (0x%x)\n", idx, err_name(kr), kr);
        }
    }
}

/* ===================================================================
 * 7. Test with specific IOConnectCallStructMethod sizes
 * =================================================================== */
static void test_struct_method(io_connect_t conn, const char *name) {
    printf("\n=== IOConnectCallStructMethod probe: %s ===\n", name);
    printf("  (pure struct in/out, no scalars)\n");

    /* The _ANEVirtualClient uses callIOUserClient:inParams:outParams:
     * which likely maps to IOConnectCallStructMethod with specific sizes.
     * VirtANEModel struct layout (from framework analysis):
     * - 32 input IOSurface IDs (32 * 4 = 128 bytes)
     * - 32 output IOSurface IDs (32 * 4 = 128 bytes)
     * - programHandle (uint64)
     * - intermediateBufferHandle (uint64)
     * - various uint32/uint64 metadata
     * Estimated total: ~300-500 bytes
     */

    size_t sizes[] = {4, 8, 16, 32, 48, 64, 96, 128, 192, 256, 288,
                      320, 384, 448, 512, 640, 768, 1024};
    int n = sizeof(sizes) / sizeof(sizes[0]);

    for (uint32_t sel = 0; sel < 32; sel++) {
        bool any_diff = false;
        kern_return_t baseline;

        /* Get baseline with small struct */
        {
            uint8_t buf[4] = {0};
            baseline = IOConnectCallStructMethod(conn, sel, buf, 4, NULL, NULL);
        }

        for (int i = 0; i < n; i++) {
            uint8_t in_buf[1024];
            memset(in_buf, 0, sizes[i]);
            uint8_t out_buf[4096] = {0};
            size_t out_size = sizeof(out_buf);

            kern_return_t kr = IOConnectCallStructMethod(conn, sel,
                in_buf, sizes[i], out_buf, &out_size);

            if (kr != baseline) {
                if (!any_diff) {
                    printf("  sel %2u (baseline=%s):\n", sel, err_name(baseline));
                    any_diff = true;
                }
                printf("    in=%4zu → %s", sizes[i], err_name(kr));
                if (kr == kIOReturnSuccess && out_size > 0) {
                    printf(" out=%zu hex:", out_size);
                    for (size_t j = 0; j < (out_size > 32 ? 32 : out_size); j++)
                        printf(" %02x", out_buf[j]);
                }
                printf("\n");
            }
        }
    }
}

int main(void) {
    printf("ANE Dictionary/Advanced Probe — A18 Pro (t8140)\n");
    printf("================================================\n");

    io_connect_t h11 = open_ane_direct("H11ANEIn", 1);
    if (!h11) { printf("FATAL: Cannot open H11ANEInDirectPathClient\n"); return 1; }
    printf("✓ H11ANEInDirectPathClient opened\n");

    io_connect_t lb = open_ane_direct("H1xANELoadBalancer", 1);
    if (lb) printf("✓ H1xANELoadBalancerDirectPathClient opened\n");

    /* Run all tests on H11ANEIn */
    read_properties(h11, "H11ANEInDirectPathClient");
    test_map_memory(h11, "H11ANEInDirectPathClient");
    test_notification_port(h11, "H11ANEInDirectPathClient");
    test_serialized_dict(h11, "H11ANEInDirectPathClient");
    test_async(h11, "H11ANEInDirectPathClient");
    test_traps(h11, "H11ANEInDirectPathClient");
    test_struct_method(h11, "H11ANEInDirectPathClient");

    /* Brief tests on load balancer */
    if (lb) {
        read_properties(lb, "H1xANELoadBalancerDirectPathClient");
        test_map_memory(lb, "H1xANELoadBalancerDirectPathClient");
        test_struct_method(lb, "H1xANELoadBalancerDirectPathClient");
    }

    IOServiceClose(h11);
    if (lb) IOServiceClose(lb);

    printf("\n=== Advanced probe complete ===\n");
    return 0;
}
