/*
 * iosurface_probe.c -- IOSurface memory and property injection testing
 *
 * Replicates Neo Phase 5.8 analysis on M5 Air:
 * 1. Create IOSurfaces with various sizes
 * 2. Test custom property storage and retrieval
 * 3. Test cross-process property survival via Mach port
 * 4. Test memory pressure behavior
 * 5. Check if process name leaks via properties
 *
 * Usage: ./iosurface_probe
 *
 * Authorized security research tool.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <IOSurface/IOSurface.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>

static void test_basic_creation(void) {
    printf("\n=== Test 1: Basic IOSurface Creation ===\n");

    int sizes[] = {1, 64, 256, 1024, 4096, 65536, 1048576, 16777216, 67108864};
    int nsizes = sizeof(sizes) / sizeof(sizes[0]);

    for (int i = 0; i < nsizes; i++) {
        int w = sizes[i];
        int h = 1;
        int bpp = 4;

        CFMutableDictionaryRef props = CFDictionaryCreateMutable(
            kCFAllocatorDefault, 0,
            &kCFTypeDictionaryKeyCallBacks,
            &kCFTypeDictionaryValueCallBacks
        );

        int width = w;
        int height = h;
        int bytesPerElement = bpp;
        int bytesPerRow = width * bpp;
        int allocSize = bytesPerRow * height;

        CFNumberRef wRef = CFNumberCreate(NULL, kCFNumberIntType, &width);
        CFNumberRef hRef = CFNumberCreate(NULL, kCFNumberIntType, &height);
        CFNumberRef bpeRef = CFNumberCreate(NULL, kCFNumberIntType, &bytesPerElement);
        CFNumberRef bprRef = CFNumberCreate(NULL, kCFNumberIntType, &bytesPerRow);
        CFNumberRef asRef = CFNumberCreate(NULL, kCFNumberIntType, &allocSize);
        int pixFmt = 0x42475241; /* BGRA */
        CFNumberRef pfRef = CFNumberCreate(NULL, kCFNumberIntType, &pixFmt);

        CFDictionarySetValue(props, kIOSurfaceWidth, wRef);
        CFDictionarySetValue(props, kIOSurfaceHeight, hRef);
        CFDictionarySetValue(props, kIOSurfaceBytesPerElement, bpeRef);
        CFDictionarySetValue(props, kIOSurfaceBytesPerRow, bprRef);
        CFDictionarySetValue(props, kIOSurfaceAllocSize, asRef);
        CFDictionarySetValue(props, kIOSurfacePixelFormat, pfRef);

        IOSurfaceRef surf = IOSurfaceCreate(props);
        if (surf) {
            printf("  %dx%d (%d bytes): CREATED  id=%u  alloc=%zu  seed=%u\n",
                   width, height, allocSize,
                   IOSurfaceGetID(surf),
                   IOSurfaceGetAllocSize(surf),
                   IOSurfaceGetSeed(surf));
            CFRelease(surf);
        } else {
            printf("  %dx%d (%d bytes): FAILED\n", width, height, allocSize);
        }

        CFRelease(wRef); CFRelease(hRef); CFRelease(bpeRef);
        CFRelease(bprRef); CFRelease(asRef); CFRelease(pfRef);
        CFRelease(props);
    }
}

static void test_custom_properties(void) {
    printf("\n=== Test 2: Custom Property Storage ===\n");

    /* Create a surface */
    CFMutableDictionaryRef props = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0,
        &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks
    );
    int w = 64, h = 64, bpp = 4;
    int bpr = w * bpp, alloc = bpr * h;
    int pf = 0x42475241;
    CFNumberRef wRef = CFNumberCreate(NULL, kCFNumberIntType, &w);
    CFNumberRef hRef = CFNumberCreate(NULL, kCFNumberIntType, &h);
    CFNumberRef bpeRef = CFNumberCreate(NULL, kCFNumberIntType, &bpp);
    CFNumberRef bprRef = CFNumberCreate(NULL, kCFNumberIntType, &bpr);
    CFNumberRef asRef = CFNumberCreate(NULL, kCFNumberIntType, &alloc);
    CFNumberRef pfRef = CFNumberCreate(NULL, kCFNumberIntType, &pf);
    CFDictionarySetValue(props, kIOSurfaceWidth, wRef);
    CFDictionarySetValue(props, kIOSurfaceHeight, hRef);
    CFDictionarySetValue(props, kIOSurfaceBytesPerElement, bpeRef);
    CFDictionarySetValue(props, kIOSurfaceBytesPerRow, bprRef);
    CFDictionarySetValue(props, kIOSurfaceAllocSize, asRef);
    CFDictionarySetValue(props, kIOSurfacePixelFormat, pfRef);

    IOSurfaceRef surf = IOSurfaceCreate(props);
    if (!surf) {
        printf("  FAILED to create surface\n");
        CFRelease(props);
        return;
    }

    printf("  Surface created: id=%u\n", IOSurfaceGetID(surf));

    /* Set custom properties */
    CFStringRef testKey = CFSTR("com.test.custom_property");
    CFStringRef testVal = CFSTR("INJECTED_VALUE_12345");
    IOSurfaceSetValue(surf, testKey, testVal);

    /* Read it back */
    CFTypeRef readback = IOSurfaceCopyValue(surf, testKey);
    if (readback) {
        if (CFGetTypeID(readback) == CFStringGetTypeID()) {
            char buf[256];
            CFStringGetCString(readback, buf, sizeof(buf), kCFStringEncodingUTF8);
            printf("  Custom property readback: '%s'\n", buf);
        }
        CFRelease(readback);
    } else {
        printf("  Custom property readback: NULL (not stored)\n");
    }

    /* Try to set protected properties */
    const char *protected_keys[] = {
        "IOSurfaceWidth", "IOSurfaceHeight", "IOSurfaceAllocSize",
        "IOSurfaceBytesPerRow", "IOSurfacePixelFormat",
        "IOSurfaceBytesPerElement", "IOSurfacePlaneInfo",
    };

    printf("\n  Protected property overwrite attempts:\n");
    for (int i = 0; i < 7; i++) {
        CFStringRef key = CFStringCreateWithCString(NULL, protected_keys[i], kCFStringEncodingUTF8);
        int newval = 99999;
        CFNumberRef val = CFNumberCreate(NULL, kCFNumberIntType, &newval);
        IOSurfaceSetValue(surf, key, val);

        /* Check if it took effect */
        if (strcmp(protected_keys[i], "IOSurfaceWidth") == 0) {
            size_t actual_w = IOSurfaceGetWidth(surf);
            printf("    %s: set to 99999, actual=%zu %s\n",
                   protected_keys[i], actual_w,
                   actual_w == 99999 ? "OVERWRITTEN!" : "(protected)");
        } else if (strcmp(protected_keys[i], "IOSurfaceAllocSize") == 0) {
            size_t actual_a = IOSurfaceGetAllocSize(surf);
            printf("    %s: set to 99999, actual=%zu %s\n",
                   protected_keys[i], actual_a,
                   actual_a == 99999 ? "OVERWRITTEN!" : "(protected)");
        } else {
            /* Check if value stored in properties dict */
            CFTypeRef check = IOSurfaceCopyValue(surf, key);
            if (check) {
                printf("    %s: stored in properties (but typed API may ignore)\n", protected_keys[i]);
                CFRelease(check);
            } else {
                printf("    %s: NOT stored\n", protected_keys[i]);
            }
        }
        CFRelease(key);
        CFRelease(val);
    }

    /* Check for process name leak */
    printf("\n  Checking for process info leak:\n");
    CFStringRef creatorKey = CFSTR("IOSurfaceCreatorPID");
    CFTypeRef creator = IOSurfaceCopyValue(surf, creatorKey);
    if (creator) {
        if (CFGetTypeID(creator) == CFNumberGetTypeID()) {
            int pid;
            CFNumberGetValue(creator, kCFNumberIntType, &pid);
            printf("    CreatorPID: %d\n", pid);
        }
        CFRelease(creator);
    }

    /* Try IOSurfaceLookup by ID (cross-process) */
    uint32_t sid = IOSurfaceGetID(surf);
    printf("\n  IOSurfaceLookup test (id=%u):\n", sid);
    IOSurfaceRef looked_up = IOSurfaceLookup(sid);
    if (looked_up) {
        printf("    Lookup succeeded: same surface=%s\n",
               looked_up == surf ? "YES" : "NO (different ref)");

        /* Check if custom property survives lookup */
        CFTypeRef looked_val = IOSurfaceCopyValue(looked_up, testKey);
        if (looked_val) {
            char buf[256];
            CFStringGetCString(looked_val, buf, sizeof(buf), kCFStringEncodingUTF8);
            printf("    Custom property after lookup: '%s'\n", buf);
            CFRelease(looked_val);
        } else {
            printf("    Custom property after lookup: GONE\n");
        }
        CFRelease(looked_up);
    } else {
        printf("    Lookup FAILED (expected — IOSurface is global namespace)\n");
    }

    /* Try Mach port transfer */
    printf("\n  Mach port surface transfer test:\n");
    mach_port_t port = IOSurfaceCreateMachPort(surf);
    if (port != MACH_PORT_NULL) {
        printf("    Mach port created: 0x%x\n", port);

        IOSurfaceRef from_port = IOSurfaceLookupFromMachPort(port);
        if (from_port) {
            printf("    Reconstructed from port: id=%u alloc=%zu\n",
                   IOSurfaceGetID(from_port),
                   IOSurfaceGetAllocSize(from_port));

            /* Check custom property survives Mach port transfer */
            CFTypeRef port_val = IOSurfaceCopyValue(from_port, testKey);
            if (port_val) {
                char buf[256];
                CFStringGetCString(port_val, buf, sizeof(buf), kCFStringEncodingUTF8);
                printf("    Custom property survived port transfer: '%s'\n", buf);
                printf("    ** INFO LEAK: Properties survive Mach port transfer **\n");
                CFRelease(port_val);
            } else {
                printf("    Custom property stripped during port transfer\n");
            }
            CFRelease(from_port);
        }
        mach_port_deallocate(mach_task_self(), port);
    } else {
        printf("    Mach port creation failed\n");
    }

    CFRelease(surf);
    CFRelease(wRef); CFRelease(hRef); CFRelease(bpeRef);
    CFRelease(bprRef); CFRelease(asRef); CFRelease(pfRef);
    CFRelease(props);
}

static void test_large_alloc(void) {
    printf("\n=== Test 3: Large IOSurface Allocations ===\n");

    /* Test increasingly large surfaces to find limits */
    size_t sizes_mb[] = {64, 128, 256, 512, 1024, 2048};
    int nsizes = sizeof(sizes_mb) / sizeof(sizes_mb[0]);

    for (int i = 0; i < nsizes; i++) {
        size_t target_bytes = sizes_mb[i] * 1024 * 1024;
        int w = (int)(target_bytes / 4); /* 1 row, 4 bpp */
        int h = 1;
        int bpp = 4;
        int bpr = w * bpp;

        CFMutableDictionaryRef props = CFDictionaryCreateMutable(
            kCFAllocatorDefault, 0,
            &kCFTypeDictionaryKeyCallBacks,
            &kCFTypeDictionaryValueCallBacks
        );

        CFNumberRef wRef = CFNumberCreate(NULL, kCFNumberIntType, &w);
        CFNumberRef hRef = CFNumberCreate(NULL, kCFNumberIntType, &h);
        CFNumberRef bpeRef = CFNumberCreate(NULL, kCFNumberIntType, &bpp);
        CFNumberRef bprRef = CFNumberCreate(NULL, kCFNumberIntType, &bpr);
        int allocSize = (int)target_bytes;
        CFNumberRef asRef = CFNumberCreate(NULL, kCFNumberIntType, &allocSize);
        int pf = 0x42475241;
        CFNumberRef pfRef = CFNumberCreate(NULL, kCFNumberIntType, &pf);

        CFDictionarySetValue(props, kIOSurfaceWidth, wRef);
        CFDictionarySetValue(props, kIOSurfaceHeight, hRef);
        CFDictionarySetValue(props, kIOSurfaceBytesPerElement, bpeRef);
        CFDictionarySetValue(props, kIOSurfaceBytesPerRow, bprRef);
        CFDictionarySetValue(props, kIOSurfaceAllocSize, asRef);
        CFDictionarySetValue(props, kIOSurfacePixelFormat, pfRef);

        IOSurfaceRef surf = IOSurfaceCreate(props);
        if (surf) {
            printf("  %4zu MB: CREATED  id=%u  actual_alloc=%zu\n",
                   sizes_mb[i], IOSurfaceGetID(surf), IOSurfaceGetAllocSize(surf));
            CFRelease(surf);
        } else {
            printf("  %4zu MB: FAILED (limit reached)\n", sizes_mb[i]);
        }

        CFRelease(wRef); CFRelease(hRef); CFRelease(bpeRef);
        CFRelease(bprRef); CFRelease(asRef); CFRelease(pfRef);
        CFRelease(props);
    }
}

static void test_seed_tracking(void) {
    printf("\n=== Test 4: IOSurface Seed/Modification Tracking ===\n");

    CFMutableDictionaryRef props = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0,
        &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks
    );
    int w = 64, h = 64, bpp = 4, bpr = 256, alloc = 16384, pf = 0x42475241;
    CFNumberRef wRef = CFNumberCreate(NULL, kCFNumberIntType, &w);
    CFNumberRef hRef = CFNumberCreate(NULL, kCFNumberIntType, &h);
    CFNumberRef bpeRef = CFNumberCreate(NULL, kCFNumberIntType, &bpp);
    CFNumberRef bprRef = CFNumberCreate(NULL, kCFNumberIntType, &bpr);
    CFNumberRef asRef = CFNumberCreate(NULL, kCFNumberIntType, &alloc);
    CFNumberRef pfRef = CFNumberCreate(NULL, kCFNumberIntType, &pf);
    CFDictionarySetValue(props, kIOSurfaceWidth, wRef);
    CFDictionarySetValue(props, kIOSurfaceHeight, hRef);
    CFDictionarySetValue(props, kIOSurfaceBytesPerElement, bpeRef);
    CFDictionarySetValue(props, kIOSurfaceBytesPerRow, bprRef);
    CFDictionarySetValue(props, kIOSurfaceAllocSize, asRef);
    CFDictionarySetValue(props, kIOSurfacePixelFormat, pfRef);

    IOSurfaceRef surf = IOSurfaceCreate(props);
    if (!surf) {
        printf("  Failed to create surface\n");
        CFRelease(props);
        return;
    }

    uint32_t seed0 = IOSurfaceGetSeed(surf);
    printf("  Initial seed: %u\n", seed0);

    /* Lock and modify */
    IOSurfaceLock(surf, 0, NULL);
    void *base = IOSurfaceGetBaseAddress(surf);
    if (base) {
        memset(base, 0xAA, 64);
        printf("  Wrote 64 bytes to surface\n");
    }
    IOSurfaceUnlock(surf, 0, NULL);

    uint32_t seed1 = IOSurfaceGetSeed(surf);
    printf("  Seed after write: %u (changed=%s)\n", seed1, seed1 != seed0 ? "YES" : "NO");

    /* Set property */
    IOSurfaceSetValue(surf, CFSTR("test.prop"), CFSTR("val"));
    uint32_t seed2 = IOSurfaceGetSeed(surf);
    printf("  Seed after property set: %u (changed=%s)\n", seed2, seed2 != seed1 ? "YES" : "NO");

    /* Get use count */
    int32_t use_count = IOSurfaceGetUseCount(surf);
    printf("  Use count: %d\n", use_count);

    IOSurfaceIncrementUseCount(surf);
    printf("  Use count after increment: %d\n", IOSurfaceGetUseCount(surf));
    IOSurfaceDecrementUseCount(surf);

    CFRelease(surf);
    CFRelease(wRef); CFRelease(hRef); CFRelease(bpeRef);
    CFRelease(bprRef); CFRelease(asRef); CFRelease(pfRef);
    CFRelease(props);
}

int main(void) {
    printf("=== IOSurface Memory & Property Probe (M5/T8142) ===\n");
    printf("Platform: MacBook Air M5 (Mac17,3)\n");
    printf("macOS 26.3.1 (25D2128)\n");

    test_basic_creation();
    test_custom_properties();
    test_large_alloc();
    test_seed_tracking();

    printf("\n=== Done ===\n");
    return 0;
}
