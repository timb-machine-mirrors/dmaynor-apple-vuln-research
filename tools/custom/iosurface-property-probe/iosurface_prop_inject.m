/*
 * iosurface_prop_inject.m -- IOSurface cross-process property injection probe
 *
 * Tests whether custom properties set on IOSurface propagate cross-process
 * and whether they can influence WindowServer/GPU compositor behavior.
 *
 * IOSurface properties are stored in two locations:
 *   1. Kernel-side dictionary (IOSurfaceRootUserClient properties)
 *   2. Userspace-side cache (per-process IOSurfaceRef)
 *
 * Attack vector: Set a malicious property on an IOSurface, then share it
 * with WindowServer or another process. If the property is read without
 * validation, it could influence rendering, memory mapping, or security.
 *
 * Compile: clang -o iosurface_prop_inject iosurface_prop_inject.m \
 *          -framework IOSurface -framework CoreFoundation -framework IOKit \
 *          -framework CoreGraphics -fobjc-arc -O2
 */

#import <Foundation/Foundation.h>
#import <stdio.h>
#import <stdlib.h>
#import <string.h>
#import <stdint.h>
#import <sys/time.h>
#import <IOSurface/IOSurface.h>
#import <CoreFoundation/CoreFoundation.h>
#import <IOKit/IOKitLib.h>
#import <mach/mach.h>

static uint64_t time_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

static void test_property_storage(void) {
    printf("=== Test 1: Property Storage & Retrieval ===\n\n");

    /* Create an IOSurface */
    NSDictionary *props = @{
        (id)kIOSurfaceWidth: @(64),
        (id)kIOSurfaceHeight: @(64),
        (id)kIOSurfaceBytesPerElement: @(4),
        (id)kIOSurfacePixelFormat: @(0x42475241), /* BGRA */
    };

    IOSurfaceRef surface = IOSurfaceCreate((__bridge CFDictionaryRef)props);
    if (!surface) {
        printf("Failed to create IOSurface\n");
        return;
    }

    IOSurfaceID surfaceID = IOSurfaceGetID(surface);
    printf("Created IOSurface ID: %u, size: %zu bytes\n", surfaceID, IOSurfaceGetAllocSize(surface));

    /* Set custom properties */
    printf("\nSetting custom properties...\n");

    struct {
        const char *key;
        CFTypeRef value;
        const char *desc;
    } test_props[] = {
        {"IOSurfacePropertyTestString", (__bridge CFTypeRef)@"INJECTED_VALUE", "string"},
        {"IOSurfacePropertyTestInt", (__bridge CFTypeRef)@(0xDEADBEEF), "integer"},
        {"IOSurfacePropertyTestBool", (__bridge CFTypeRef)@YES, "boolean"},
        {"IOSurfacePropertyTestData", (__bridge CFTypeRef)[@"AAAA" dataUsingEncoding:NSUTF8StringEncoding], "data"},
        /* Known IOSurface internal property names */
        {"IOSurfaceAllocSize", (__bridge CFTypeRef)@(999999), "override alloc size"},
        {"IOSurfacePurgeWhenNotInUse", (__bridge CFTypeRef)@YES, "purgeable hint"},
        {"IOSurfaceCacheMode", (__bridge CFTypeRef)@(3), "cache mode"},
        {"IOSurfaceIsGlobal", (__bridge CFTypeRef)@YES, "global flag"},
        {"IOSurfaceName", (__bridge CFTypeRef)@"INJECTED_NAME", "surface name"},
        {"IOSurfaceOffset", (__bridge CFTypeRef)@(0xFFFF), "offset override"},
        {"IOSurfacePlaneOffset", (__bridge CFTypeRef)@(0xFFFF), "plane offset"},
        /* Properties WindowServer might read */
        {"com.apple.iosurface.protected", (__bridge CFTypeRef)@YES, "protected flag"},
        {"com.apple.iosurface.trust-level", (__bridge CFTypeRef)@(0xFF), "trust level"},
        {"CGSRegion", (__bridge CFTypeRef)@{@"x": @0, @"y": @0, @"w": @9999, @"h": @9999}, "CG region"},
    };

    for (size_t i = 0; i < sizeof(test_props)/sizeof(test_props[0]); i++) {
        CFStringRef key = CFStringCreateWithCString(NULL, test_props[i].key, kCFStringEncodingUTF8);
        IOSurfaceSetValue(surface, key, test_props[i].value);

        /* Read it back */
        CFTypeRef readback = IOSurfaceCopyValue(surface, key);
        bool persisted = (readback != NULL);

        printf("  %-40s (%s): set=%s",
               test_props[i].key, test_props[i].desc,
               persisted ? "PERSISTED" : "REJECTED");

        if (persisted) {
            /* Check if the value we set matches what we get back */
            if (CFEqual(readback, test_props[i].value)) {
                printf(" (exact match)");
            } else {
                printf(" (MODIFIED by kernel)");
            }
            CFRelease(readback);
        }
        printf("\n");
        CFRelease(key);
    }

    /* Check if IOSurfaceAllocSize override took effect */
    printf("\n  AllocSize after override attempt: %zu (original: %zu)\n",
           IOSurfaceGetAllocSize(surface), 64 * 64 * 4);

    CFRelease(surface);
    printf("\n");
}

static void test_cross_process_propagation(void) {
    printf("=== Test 2: Cross-Process Property Propagation ===\n\n");

    /* Create surface with custom properties */
    NSDictionary *props = @{
        (id)kIOSurfaceWidth: @(32),
        (id)kIOSurfaceHeight: @(32),
        (id)kIOSurfaceBytesPerElement: @(4),
        (id)kIOSurfacePixelFormat: @(0x42475241),
    };

    IOSurfaceRef surface = IOSurfaceCreate((__bridge CFDictionaryRef)props);
    if (!surface) { printf("Failed to create\n"); return; }

    IOSurfaceID surfaceID = IOSurfaceGetID(surface);
    printf("Created surface ID: %u\n", surfaceID);

    /* Set properties before lookup */
    IOSurfaceSetValue(surface, CFSTR("InjectedProp"), (__bridge CFTypeRef)@"EVIL_VALUE");
    IOSurfaceSetValue(surface, CFSTR("InjectedInt"), (__bridge CFTypeRef)@(0xCAFEBABE));

    /* Now look it up by ID (simulates cross-process access) */
    IOSurfaceRef lookup = IOSurfaceLookup(surfaceID);
    if (!lookup) {
        printf("IOSurfaceLookup failed for ID %u\n", surfaceID);
        CFRelease(surface);
        return;
    }

    printf("Looked up surface by ID. Same ref? %s\n",
           (lookup == surface) ? "YES (same process cache)" : "NO (different ref)");

    /* Check if properties survived the lookup */
    CFTypeRef val1 = IOSurfaceCopyValue(lookup, CFSTR("InjectedProp"));
    CFTypeRef val2 = IOSurfaceCopyValue(lookup, CFSTR("InjectedInt"));

    printf("  InjectedProp via lookup: %s\n",
           val1 ? [(id)CFBridgingRelease(val1) description].UTF8String : "NOT FOUND");
    printf("  InjectedInt via lookup:  %s\n",
           val2 ? [(id)CFBridgingRelease(val2) description].UTF8String : "NOT FOUND");

    /* Check Mach port for this surface */
    mach_port_t port = IOSurfaceCreateMachPort(surface);
    printf("  Mach port: 0x%x\n", port);

    if (port != MACH_PORT_NULL) {
        /* Recreate from mach port (simulates cross-process receive) */
        IOSurfaceRef fromPort = IOSurfaceLookupFromMachPort(port);
        if (fromPort) {
            CFTypeRef pval = IOSurfaceCopyValue(fromPort, CFSTR("InjectedProp"));
            printf("  InjectedProp via Mach port: %s\n",
                   pval ? [(id)CFBridgingRelease(pval) description].UTF8String : "NOT FOUND");
            CFRelease(fromPort);
        } else {
            printf("  IOSurfaceLookupFromMachPort failed\n");
        }
        mach_port_deallocate(mach_task_self(), port);
    }

    CFRelease(lookup);
    CFRelease(surface);
    printf("\n");
}

static void test_kernel_property_injection(void) {
    printf("=== Test 3: Kernel-Side Property Injection via IOKit ===\n\n");

    /* Open IOSurfaceRootUserClient directly */
    io_iterator_t iter;
    CFMutableDictionaryRef match = IOServiceMatching("IOSurfaceRoot");
    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) {
        printf("No IOSurfaceRoot service\n");
        return;
    }

    io_service_t service = IOIteratorNext(iter);
    IOObjectRelease(iter);
    if (!service) { printf("No IOSurfaceRoot\n"); return; }

    io_connect_t conn = 0;
    kr = IOServiceOpen(service, mach_task_self(), 0, &conn);
    IOObjectRelease(service);

    if (kr != KERN_SUCCESS) {
        printf("IOServiceOpen failed: 0x%x\n", kr);
        return;
    }

    printf("IOSurfaceRootUserClient opened (conn=0x%x)\n", conn);

    /* Probe selectors for property-related operations */
    printf("\nScanning IOSurfaceRoot selectors 0-31:\n");
    for (uint32_t sel = 0; sel < 32; sel++) {
        kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, NULL, NULL);
        if (kr != kIOReturnUnsupported && kr != (kern_return_t)0xe00002bc) {
            printf("  sel %-3u: 0x%08x", sel, kr);
            if (kr == KERN_SUCCESS) printf(" SUCCESS");
            else if (kr == kIOReturnBadArgument) printf(" BadArg");
            else if (kr == kIOReturnNotPrivileged) printf(" NotPriv");
            printf("\n");
        }
    }

    IOServiceClose(conn);
    printf("\n");
}

static void test_property_types_exhaustive(void) {
    printf("=== Test 4: Exhaustive Property Type Testing ===\n\n");

    NSDictionary *props = @{
        (id)kIOSurfaceWidth: @(16),
        (id)kIOSurfaceHeight: @(16),
        (id)kIOSurfaceBytesPerElement: @(4),
    };

    IOSurfaceRef surface = IOSurfaceCreate((__bridge CFDictionaryRef)props);
    if (!surface) { printf("Failed\n"); return; }

    /* Test setting various IOSurface-internal property keys */
    struct {
        const char *key;
        const char *desc;
    } internal_keys[] = {
        {"IOSurfaceAllocSize", "allocation size"},
        {"IOSurfaceWidth", "width"},
        {"IOSurfaceHeight", "height"},
        {"IOSurfaceBytesPerRow", "bytes per row"},
        {"IOSurfaceBytesPerElement", "bytes per element"},
        {"IOSurfaceElementWidth", "element width"},
        {"IOSurfaceElementHeight", "element height"},
        {"IOSurfacePixelFormat", "pixel format"},
        {"IOSurfacePlaneCount", "plane count"},
        {"IOSurfaceAddress", "base address"},
        {"IOSurfacePurgeWhenNotInUse", "purgeable"},
        {"IOSurfaceIsGlobal", "global"},
        {"IOSurfaceCacheMode", "cache mode"},
        {"IOSurfaceSubsampling", "subsampling"},
    };

    printf("Property key         Before set  After set   Actual value changed?\n");
    printf("---                  ----------  ---------   --------------------\n");

    for (size_t i = 0; i < sizeof(internal_keys)/sizeof(internal_keys[0]); i++) {
        CFStringRef key = CFStringCreateWithCString(NULL, internal_keys[i].key, kCFStringEncodingUTF8);

        /* Read before */
        CFTypeRef before = IOSurfaceCopyValue(surface, key);
        NSString *before_str = before ? [(id)CFBridgingRelease(before) description] : @"nil";

        /* Set to unusual value */
        IOSurfaceSetValue(surface, key, (__bridge CFTypeRef)@(0xDEAD));

        /* Read after */
        CFTypeRef after = IOSurfaceCopyValue(surface, key);
        NSString *after_str = after ? [(id)CFBridgingRelease(after) description] : @"nil";

        printf("  %-20s %-12s %-12s %s\n",
               internal_keys[i].key,
               before_str.UTF8String,
               after_str.UTF8String,
               [before_str isEqualToString:after_str] ? "NO (immutable)" : "YES (MUTABLE!)");

        CFRelease(key);
    }

    /* Check if actual dimensions changed */
    printf("\n  Actual width after Width=0xDEAD: %zu\n", IOSurfaceGetWidth(surface));
    printf("  Actual height after Height=0xDEAD: %zu\n", IOSurfaceGetHeight(surface));
    printf("  Actual alloc after AllocSize=0xDEAD: %zu\n", IOSurfaceGetAllocSize(surface));
    printf("  Actual BPR after BPR=0xDEAD: %zu\n", IOSurfaceGetBytesPerRow(surface));

    CFRelease(surface);
    printf("\n");
}

static void test_windowserver_surface(void) {
    printf("=== Test 5: WindowServer Surface Property Visibility ===\n\n");

    /* Create a surface that looks like a window backing store */
    NSDictionary *props = @{
        (id)kIOSurfaceWidth: @(800),
        (id)kIOSurfaceHeight: @(600),
        (id)kIOSurfaceBytesPerElement: @(4),
        (id)kIOSurfacePixelFormat: @(0x42475241), /* BGRA */
        (id)kIOSurfaceIsGlobal: @YES, /* Try to make it globally visible */
    };

    IOSurfaceRef surface = IOSurfaceCreate((__bridge CFDictionaryRef)props);
    if (!surface) { printf("Failed\n"); return; }

    IOSurfaceID sid = IOSurfaceGetID(surface);
    printf("Created 800x600 BGRA surface ID: %u\n", sid);

    /* Check if IsGlobal property was accepted */
    CFTypeRef isGlobal = IOSurfaceCopyValue(surface, CFSTR("IOSurfaceIsGlobal"));
    printf("  IOSurfaceIsGlobal: %s\n",
           isGlobal ? [(id)CFBridgingRelease(isGlobal) description].UTF8String : "NOT SET");

    /* Set properties that might influence WindowServer */
    IOSurfaceSetValue(surface, CFSTR("com.apple.iosurface.contentType"), (__bridge CFTypeRef)@"window");
    IOSurfaceSetValue(surface, CFSTR("com.apple.iosurface.layer"), (__bridge CFTypeRef)@(1));
    IOSurfaceSetValue(surface, CFSTR("com.apple.iosurface.protected-content"), (__bridge CFTypeRef)@YES);

    /* Lock and write known pattern */
    IOSurfaceLock(surface, 0, NULL);
    void *base = IOSurfaceGetBaseAddress(surface);
    if (base) {
        memset(base, 0xFF, IOSurfaceGetAllocSize(surface)); /* Fill white */
        printf("  Wrote pattern to surface base: %p\n", base);
    }
    IOSurfaceUnlock(surface, 0, NULL);

    /* Get Mach port */
    mach_port_t port = IOSurfaceCreateMachPort(surface);
    printf("  Mach port for sharing: 0x%x\n", port);

    /* Enumerate all IOSurface properties */
    printf("\n  All properties on this surface:\n");
    CFDictionaryRef allProps = IOSurfaceCopyAllValues(surface);
    if (allProps) {
        CFIndex count = CFDictionaryGetCount(allProps);
        CFStringRef *keys = malloc(sizeof(CFStringRef) * count);
        CFDictionaryGetKeysAndValues(allProps, (const void **)keys, NULL);

        for (CFIndex i = 0; i < count; i++) {
            char keyBuf[256];
            CFStringGetCString(keys[i], keyBuf, sizeof(keyBuf), kCFStringEncodingUTF8);
            CFTypeRef val = CFDictionaryGetValue(allProps, keys[i]);
            printf("    %s = %s\n", keyBuf, [(__bridge id)val description].UTF8String);
        }

        free(keys);
        CFRelease(allProps);
    }

    if (port != MACH_PORT_NULL) mach_port_deallocate(mach_task_self(), port);
    CFRelease(surface);
    printf("\n");
}

int main(void) {
    @autoreleasepool {
        setlinebuf(stdout);

        printf("================================================================\n");
        printf("  IOSurface Cross-Process Property Injection Probe\n");
        printf("  Target: MacBook Neo (Mac17,5), t8140, macOS 26 Tahoe\n");
        printf("================================================================\n\n");

        test_property_storage();
        test_cross_process_propagation();
        test_kernel_property_injection();
        test_property_types_exhaustive();
        test_windowserver_surface();

        printf("Analysis complete.\n");
    }
    return 0;
}
