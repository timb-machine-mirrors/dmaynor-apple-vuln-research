/*
 * iosurface_probe.c — IOSurface framework attack surface probe
 *
 * IOSurfaceRoot has 512 catch-all selectors but requires structured input
 * via the IOSurface framework API rather than raw IOConnectCallMethod.
 * This tool exercises the framework API to understand the attack surface.
 *
 * Authorized security research tool for MacBook Neo (A18 Pro).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <IOSurface/IOSurface.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOReturn.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>

static void print_surface_info(IOSurfaceRef surf, const char *label) {
    printf("  [%s] IOSurface ID=%u\n", label, IOSurfaceGetID(surf));
    printf("    Size: %zux%zu, BytesPerRow: %zu\n",
           IOSurfaceGetWidth(surf), IOSurfaceGetHeight(surf),
           IOSurfaceGetBytesPerRow(surf));
    printf("    AllocSize: %zu, PixelFormat: 0x%x\n",
           IOSurfaceGetAllocSize(surf), IOSurfaceGetPixelFormat(surf));
    printf("    PlaneCount: %zu, ElementWidth: %zu, ElementHeight: %zu\n",
           IOSurfaceGetPlaneCount(surf),
           IOSurfaceGetElementWidth(surf), IOSurfaceGetElementHeight(surf));
    printf("    IsInUse: %d, Seed: %u\n",
           IOSurfaceIsInUse(surf), IOSurfaceGetSeed(surf));
}

/* Test 1: Create surfaces with various properties */
static void test_surface_creation(void) {
    printf("=== Test 1: Surface Creation ===\n");

    /* Minimal surface */
    CFMutableDictionaryRef props = CFDictionaryCreateMutable(NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

    int width = 64, height = 64, bpr = 256, alloc = 16384;
    int format = 'BGRA';  /* kCVPixelFormatType_32BGRA */

    CFNumberRef wRef = CFNumberCreate(NULL, kCFNumberIntType, &width);
    CFNumberRef hRef = CFNumberCreate(NULL, kCFNumberIntType, &height);
    CFNumberRef bprRef = CFNumberCreate(NULL, kCFNumberIntType, &bpr);
    CFNumberRef allocRef = CFNumberCreate(NULL, kCFNumberIntType, &alloc);
    CFNumberRef fmtRef = CFNumberCreate(NULL, kCFNumberIntType, &format);

    CFDictionarySetValue(props, kIOSurfaceWidth, wRef);
    CFDictionarySetValue(props, kIOSurfaceHeight, hRef);
    CFDictionarySetValue(props, kIOSurfaceBytesPerRow, bprRef);
    CFDictionarySetValue(props, kIOSurfaceAllocSize, allocRef);
    CFDictionarySetValue(props, kIOSurfacePixelFormat, fmtRef);

    IOSurfaceRef surf = IOSurfaceCreate(props);
    if (surf) {
        print_surface_info(surf, "minimal");

        /* Test locking */
        kern_return_t kr = IOSurfaceLock(surf, 0, NULL);
        printf("    Lock: 0x%08x\n", kr);

        /* Write to surface memory */
        void *base = IOSurfaceGetBaseAddress(surf);
        if (base) {
            printf("    BaseAddress: %p (accessible)\n", base);
            /* Write a pattern */
            memset(base, 0x41, 64);
        } else {
            printf("    BaseAddress: NULL (not mapped)\n");
        }

        IOSurfaceUnlock(surf, 0, NULL);

        /* Get Mach port for cross-process sharing */
        mach_port_t port = IOSurfaceCreateMachPort(surf);
        printf("    MachPort: 0x%x\n", port);
        if (port != MACH_PORT_NULL)
            mach_port_deallocate(mach_task_self(), port);

        CFRelease(surf);
    } else {
        printf("  Failed to create minimal surface\n");
    }

    CFRelease(wRef); CFRelease(hRef); CFRelease(bprRef);
    CFRelease(allocRef); CFRelease(fmtRef); CFRelease(props);
}

/* Test 2: Surface with extreme sizes */
static void test_extreme_sizes(void) {
    printf("\n=== Test 2: Extreme Size Surfaces ===\n");

    struct {
        int width, height, bpr;
        const char *desc;
    } tests[] = {
        { 1, 1, 4, "1x1 pixel" },
        { 4096, 4096, 16384, "4Kx4K" },
        { 16384, 16384, 65536, "16Kx16K (huge)" },
        { 0, 0, 0, "0x0 (zero)" },
        { -1, -1, -1, "negative" },
        { 1, 1, 0x7FFFFFFF, "huge BytesPerRow" },
    };

    for (size_t i = 0; i < sizeof(tests)/sizeof(tests[0]); i++) {
        CFMutableDictionaryRef props = CFDictionaryCreateMutable(NULL, 0,
            &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

        CFNumberRef w = CFNumberCreate(NULL, kCFNumberIntType, &tests[i].width);
        CFNumberRef h = CFNumberCreate(NULL, kCFNumberIntType, &tests[i].height);
        CFNumberRef b = CFNumberCreate(NULL, kCFNumberIntType, &tests[i].bpr);
        int format = 'BGRA';
        CFNumberRef f = CFNumberCreate(NULL, kCFNumberIntType, &format);

        CFDictionarySetValue(props, kIOSurfaceWidth, w);
        CFDictionarySetValue(props, kIOSurfaceHeight, h);
        CFDictionarySetValue(props, kIOSurfaceBytesPerRow, b);
        CFDictionarySetValue(props, kIOSurfacePixelFormat, f);

        IOSurfaceRef surf = IOSurfaceCreate(props);
        if (surf) {
            printf("  [%s] Created: ID=%u size=%zux%zu alloc=%zu\n",
                   tests[i].desc, IOSurfaceGetID(surf),
                   IOSurfaceGetWidth(surf), IOSurfaceGetHeight(surf),
                   IOSurfaceGetAllocSize(surf));
            CFRelease(surf);
        } else {
            printf("  [%s] FAILED to create\n", tests[i].desc);
        }

        CFRelease(w); CFRelease(h); CFRelease(b); CFRelease(f);
        CFRelease(props);
    }
}

/* Test 3: Surface property manipulation */
static void test_property_manipulation(void) {
    printf("\n=== Test 3: Property Manipulation ===\n");

    CFMutableDictionaryRef props = CFDictionaryCreateMutable(NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    int width = 32, height = 32, bpr = 128;
    int format = 'BGRA';
    CFNumberRef w = CFNumberCreate(NULL, kCFNumberIntType, &width);
    CFNumberRef h = CFNumberCreate(NULL, kCFNumberIntType, &height);
    CFNumberRef b = CFNumberCreate(NULL, kCFNumberIntType, &bpr);
    CFNumberRef f = CFNumberCreate(NULL, kCFNumberIntType, &format);
    CFDictionarySetValue(props, kIOSurfaceWidth, w);
    CFDictionarySetValue(props, kIOSurfaceHeight, h);
    CFDictionarySetValue(props, kIOSurfaceBytesPerRow, b);
    CFDictionarySetValue(props, kIOSurfacePixelFormat, f);

    IOSurfaceRef surf = IOSurfaceCreate(props);
    if (!surf) {
        printf("  Failed to create test surface\n");
        CFRelease(w); CFRelease(h); CFRelease(b); CFRelease(f); CFRelease(props);
        return;
    }

    uint32_t surf_id = IOSurfaceGetID(surf);
    printf("  Surface ID: %u\n", surf_id);

    /* Set custom properties via IOSurfaceSetValue */
    CFStringRef key1 = CFSTR("TestProperty");
    CFNumberRef val1 = CFNumberCreate(NULL, kCFNumberIntType, &width);
    IOSurfaceSetValue(surf, key1, val1);
    CFTypeRef got = IOSurfaceCopyValue(surf, key1);
    printf("  Set/Get custom property: %s\n", got ? "OK" : "FAILED");
    if (got) CFRelease(got);
    CFRelease(val1);

    /* Remove property */
    IOSurfaceRemoveValue(surf, key1);
    got = IOSurfaceCopyValue(surf, key1);
    printf("  Remove property: %s\n", got ? "STILL PRESENT" : "OK (removed)");
    if (got) CFRelease(got);

    /* Increment use count */
    IOSurfaceIncrementUseCount(surf);
    printf("  After IncrementUseCount: IsInUse=%d\n", IOSurfaceIsInUse(surf));
    IOSurfaceDecrementUseCount(surf);
    printf("  After DecrementUseCount: IsInUse=%d\n", IOSurfaceIsInUse(surf));

    /* Lookup by ID (cross-process surface access) */
    IOSurfaceRef found = IOSurfaceLookup(surf_id);
    if (found) {
        printf("  Lookup by ID %u: FOUND (same process)\n", surf_id);
        CFRelease(found);
    } else {
        printf("  Lookup by ID %u: NOT FOUND\n", surf_id);
    }

    /* Try lookup of non-existent IDs */
    IOSurfaceRef fake = IOSurfaceLookup(0);
    printf("  Lookup ID=0: %s\n", fake ? "FOUND(!)" : "NOT FOUND");
    if (fake) CFRelease(fake);

    fake = IOSurfaceLookup(0xFFFFFFFF);
    printf("  Lookup ID=0xFFFFFFFF: %s\n", fake ? "FOUND(!)" : "NOT FOUND");
    if (fake) CFRelease(fake);

    CFRelease(surf);
    CFRelease(w); CFRelease(h); CFRelease(b); CFRelease(f); CFRelease(props);
}

/* Test 4: IOSurfaceRoot UserClient via raw IOKit */
static void test_raw_userclient(void) {
    printf("\n=== Test 4: Raw IOSurfaceRoot UserClient ===\n");

    io_service_t service;
    io_connect_t conn = 0;
    io_iterator_t iter;

    CFMutableDictionaryRef match = IOServiceMatching("IOSurfaceRoot");
    if (!match) { printf("  No match dict\n"); return; }

    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) { printf("  No matching services\n"); return; }

    service = IOIteratorNext(iter);
    IOObjectRelease(iter);
    if (!service) { printf("  No service\n"); return; }

    kr = IOServiceOpen(service, mach_task_self(), 0, &conn);
    IOObjectRelease(service);
    if (kr != KERN_SUCCESS) {
        printf("  Failed to open: 0x%08x\n", kr);
        return;
    }
    printf("  Opened IOSurfaceRoot UserClient: conn=0x%x\n", conn);

    /* Test specific selectors that showed sensitivity in Phase 5.4 */
    uint32_t test_sels[] = {0, 1, 2, 6, 8, 9, 10, 15, 19, 20, 25, 33};
    for (size_t i = 0; i < sizeof(test_sels)/sizeof(test_sels[0]); i++) {
        uint64_t sout[16];
        uint32_t sout_cnt = 16;
        uint8_t struct_out[4096];
        size_t struct_out_size = 4096;

        kr = IOConnectCallMethod(conn, test_sels[i],
            NULL, 0, NULL, 0,
            sout, &sout_cnt, struct_out, &struct_out_size);
        printf("  sel=%3u: 0x%08x", test_sels[i], kr);
        if (kr == kIOReturnSuccess)
            printf(" sout_cnt=%u struct_out=%zu", sout_cnt, struct_out_size);
        printf("\n");
    }

    IOServiceClose(conn);
}

int main(void) {
    printf("=== IOSurface Framework Attack Surface Probe ===\n");
    printf("PID: %d, UID: %d\n\n", getpid(), getuid());

    test_surface_creation();
    test_extreme_sizes();
    test_property_manipulation();
    test_raw_userclient();

    printf("\n=== Done ===\n");
    return 0;
}
