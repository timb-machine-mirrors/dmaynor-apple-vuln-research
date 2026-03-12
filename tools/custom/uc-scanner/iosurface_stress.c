/*
 * iosurface_stress.c — IOSurface memory exhaustion and property injection probe
 *
 * Tests:
 * 1. Memory exhaustion: repeated large IOSurface allocations until failure/OOM
 * 2. Property injection: crafted properties on surfaces consumed by GPU/WindowServer
 * 3. Cross-process surface enumeration: brute-force IOSurfaceLookup by ID
 * 4. Use-count underflow: decrement use count below zero
 *
 * Authorized security research tool for MacBook Neo (A18 Pro).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <signal.h>
#include <sys/sysctl.h>
#include <mach/mach.h>
#include <IOSurface/IOSurface.h>
#include <CoreFoundation/CoreFoundation.h>

static volatile int g_stop = 0;

static void sighandler(int sig) {
    (void)sig;
    g_stop = 1;
}

static uint64_t get_free_memory(void) {
    vm_statistics64_data_t vm_stat;
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    if (host_statistics64(mach_host_self(), HOST_VM_INFO64,
                          (host_info64_t)&vm_stat, &count) != KERN_SUCCESS)
        return 0;
    return (uint64_t)vm_stat.free_count * vm_page_size;
}

static IOSurfaceRef create_surface(int width, int height, int bpr) {
    CFMutableDictionaryRef props = CFDictionaryCreateMutable(NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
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
    CFRelease(w); CFRelease(h); CFRelease(b); CFRelease(f); CFRelease(props);
    return surf;
}

/* Test 1: Memory exhaustion via repeated large IOSurface allocations */
static void test_memory_exhaustion(int max_surfaces) {
    printf("=== Test 1: Memory Exhaustion (max %d surfaces) ===\n", max_surfaces);

    uint64_t free_before = get_free_memory();
    printf("  Free memory before: %llu MB\n", free_before / (1024*1024));

    /* Use 256MB surfaces — large enough to matter, small enough to track */
    int width = 8192, height = 8192, bpr = 32768; /* ~256MB each */

    IOSurfaceRef *surfaces = calloc(max_surfaces, sizeof(IOSurfaceRef));
    if (!surfaces) { printf("  malloc failed\n"); return; }

    int created = 0;
    for (int i = 0; i < max_surfaces && !g_stop; i++) {
        surfaces[i] = create_surface(width, height, bpr);
        if (!surfaces[i]) {
            printf("  Surface %d FAILED to create\n", i);
            break;
        }
        created++;
        size_t alloc = IOSurfaceGetAllocSize(surfaces[i]);
        uint64_t free_now = get_free_memory();

        if (created % 2 == 0 || created <= 3) {
            printf("  [%3d] ID=%u alloc=%zu MB  free=%llu MB\n",
                   created, IOSurfaceGetID(surfaces[i]),
                   alloc / (1024*1024), free_now / (1024*1024));
        }

        /* Safety: stop at 4GB total or <512MB free */
        if (created * (alloc / (1024*1024)) > 4096) {
            printf("  SAFETY STOP: 4GB total allocated\n");
            break;
        }
        if (free_now < 512 * 1024 * 1024) {
            printf("  SAFETY STOP: <512MB free memory\n");
            break;
        }
    }

    uint64_t free_after = get_free_memory();
    printf("  Created %d surfaces\n", created);
    printf("  Free memory after: %llu MB (delta: %lld MB)\n",
           free_after / (1024*1024),
           (int64_t)(free_before - free_after) / (1024*1024));

    /* Check if jetsam killed us or other processes */
    printf("  PID still alive: %d (we survived)\n", getpid());

    /* Release all */
    for (int i = 0; i < created; i++) {
        if (surfaces[i]) CFRelease(surfaces[i]);
    }
    free(surfaces);

    uint64_t free_released = get_free_memory();
    printf("  Free memory after release: %llu MB (recovered: %lld MB)\n",
           free_released / (1024*1024),
           (int64_t)(free_released - free_after) / (1024*1024));
}

/* Test 2: Property injection — set crafted properties that GPU/WindowServer may read */
static void test_property_injection(void) {
    printf("\n=== Test 2: Property Injection ===\n");

    IOSurfaceRef surf = create_surface(64, 64, 256);
    if (!surf) { printf("  Failed to create surface\n"); return; }

    printf("  Surface ID=%u\n", IOSurfaceGetID(surf));

    /* Test setting properties that WindowServer/GPU might read */
    struct {
        const char *key;
        int value;
        const char *desc;
    } props[] = {
        { "IOSurfaceColorSpace", 0xDEADBEEF, "crafted color space" },
        { "IOSurfacePlaneWidth", -1, "negative plane width" },
        { "IOSurfacePlaneHeight", -1, "negative plane height" },
        { "IOSurfacePlaneBytesPerRow", 0x7FFFFFFF, "huge plane BPR" },
        { "IOSurfacePlaneOffset", 0xFFFFFFFF, "huge plane offset" },
        { "IOSurfacePlaneSize", 0, "zero plane size" },
        { "IOSurfaceElementWidth", 0, "zero element width" },
        { "IOSurfaceElementHeight", 0, "zero element height" },
        { "IOSurfacePlaneBase", 0x41414141, "crafted plane base" },
        { "IOSurfaceCacheMode", 0xFF, "invalid cache mode" },
        { "IOSurfaceIsGlobal", 1, "force global flag" },
    };

    for (size_t i = 0; i < sizeof(props)/sizeof(props[0]); i++) {
        CFStringRef key = CFStringCreateWithCString(NULL, props[i].key,
            kCFStringEncodingUTF8);
        CFNumberRef val = CFNumberCreate(NULL, kCFNumberIntType, &props[i].value);
        IOSurfaceSetValue(surf, key, val);

        /* Read back */
        CFTypeRef got = IOSurfaceCopyValue(surf, key);
        if (got) {
            int readback = 0;
            if (CFGetTypeID(got) == CFNumberGetTypeID())
                CFNumberGetValue(got, kCFNumberIntType, &readback);
            printf("  [%s] set=0x%x readback=0x%x (%s)\n",
                   props[i].key, (uint32_t)props[i].value,
                   (uint32_t)readback, props[i].desc);
            CFRelease(got);
        } else {
            printf("  [%s] set=0x%x readback=REJECTED\n",
                   props[i].key, (uint32_t)props[i].value);
        }
        CFRelease(key); CFRelease(val);
    }

    /* Test type confusion: set a string where number expected */
    CFStringRef tk = CFSTR("IOSurfacePlaneWidth");
    CFStringRef sv = CFSTR("AAAA_TYPE_CONFUSION_TEST");
    IOSurfaceSetValue(surf, tk, sv);
    CFTypeRef got = IOSurfaceCopyValue(surf, tk);
    if (got) {
        CFTypeID tid = CFGetTypeID(got);
        printf("  [TypeConfusion] PlaneWidth set as string: typeID=%lu (%s)\n",
               tid, tid == CFStringGetTypeID() ? "CFString" :
               tid == CFNumberGetTypeID() ? "CFNumber" : "other");
        CFRelease(got);
    }

    /* Test setting a huge data blob as property */
    uint8_t blob[4096];
    memset(blob, 0x42, sizeof(blob));
    CFDataRef data = CFDataCreate(NULL, blob, sizeof(blob));
    CFStringRef dk = CFSTR("IOSurfaceCustomData");
    IOSurfaceSetValue(surf, dk, data);
    CFTypeRef dgot = IOSurfaceCopyValue(surf, dk);
    printf("  [LargeBlob] 4KB data property: %s\n", dgot ? "STORED" : "REJECTED");
    if (dgot) CFRelease(dgot);
    CFRelease(data);

    CFRelease(surf);
}

/* Test 3: Cross-process surface enumeration via IOSurfaceLookup */
static void test_surface_enumeration(void) {
    printf("\n=== Test 3: Cross-Process Surface Enumeration ===\n");

    /* Create our own surface to get a baseline ID */
    IOSurfaceRef ours = create_surface(32, 32, 128);
    if (!ours) { printf("  Failed to create reference surface\n"); return; }

    uint32_t our_id = IOSurfaceGetID(ours);
    printf("  Our surface ID: %u\n", our_id);

    /* Scan IDs around ours to find surfaces from other processes */
    int found_other = 0;
    uint32_t scan_start = (our_id > 100) ? our_id - 100 : 1;
    uint32_t scan_end = our_id + 100;

    for (uint32_t id = scan_start; id <= scan_end && !g_stop; id++) {
        if (id == our_id) continue; /* skip our own */
        IOSurfaceRef found = IOSurfaceLookup(id);
        if (found) {
            found_other++;
            printf("  FOUND ID=%u: %zux%zu alloc=%zu bpr=%zu fmt=0x%x inuse=%d\n",
                   id, IOSurfaceGetWidth(found), IOSurfaceGetHeight(found),
                   IOSurfaceGetAllocSize(found), IOSurfaceGetBytesPerRow(found),
                   IOSurfaceGetPixelFormat(found), IOSurfaceIsInUse(found));

            /* Can we read its memory? */
            kern_return_t kr = IOSurfaceLock(found, 0x01, NULL); /* read-only */
            if (kr == kIOReturnSuccess) {
                void *base = IOSurfaceGetBaseAddress(found);
                if (base) {
                    /* Read first 16 bytes */
                    uint8_t sample[16];
                    memcpy(sample, base, 16);
                    printf("    READABLE! first 16 bytes: ");
                    for (int j = 0; j < 16; j++) printf("%02x", sample[j]);
                    printf("\n");
                }
                IOSurfaceUnlock(found, 0x01, NULL);
            } else {
                printf("    Lock failed: 0x%08x\n", kr);
            }

            /* Can we read its properties? */
            CFStringRef pk = CFSTR("IOSurfaceAllocSize");
            CFTypeRef pv = IOSurfaceCopyValue(found, pk);
            printf("    Property read: %s\n", pv ? "YES" : "NO");
            if (pv) CFRelease(pv);

            if (found_other >= 20) {
                printf("  (stopping after 20 found)\n");
                CFRelease(found);
                break;
            }
            CFRelease(found);
        }
    }

    printf("  Scanned IDs %u-%u: found %d surfaces from other processes\n",
           scan_start, scan_end, found_other);

    CFRelease(ours);
}

/* Test 4: Use-count underflow — decrement below zero */
static void test_usecount_underflow(void) {
    printf("\n=== Test 4: Use-Count Underflow ===\n");

    IOSurfaceRef surf = create_surface(32, 32, 128);
    if (!surf) { printf("  Failed to create surface\n"); return; }

    printf("  Surface ID=%u\n", IOSurfaceGetID(surf));
    printf("  Initial: IsInUse=%d, Seed=%u\n",
           IOSurfaceIsInUse(surf), IOSurfaceGetSeed(surf));

    /* Increment once, then decrement twice */
    IOSurfaceIncrementUseCount(surf);
    printf("  After +1: IsInUse=%d, Seed=%u\n",
           IOSurfaceIsInUse(surf), IOSurfaceGetSeed(surf));

    IOSurfaceDecrementUseCount(surf);
    printf("  After -1: IsInUse=%d, Seed=%u\n",
           IOSurfaceIsInUse(surf), IOSurfaceGetSeed(surf));

    /* This goes below zero — potential underflow */
    IOSurfaceDecrementUseCount(surf);
    printf("  After -1 (underflow?): IsInUse=%d, Seed=%u\n",
           IOSurfaceIsInUse(surf), IOSurfaceGetSeed(surf));

    /* Try multiple decrements */
    for (int i = 0; i < 5; i++) {
        IOSurfaceDecrementUseCount(surf);
    }
    printf("  After 5 more decrements: IsInUse=%d, Seed=%u\n",
           IOSurfaceIsInUse(surf), IOSurfaceGetSeed(surf));

    /* Now increment — does it come back from negative? */
    IOSurfaceIncrementUseCount(surf);
    printf("  After +1 from underflow: IsInUse=%d, Seed=%u\n",
           IOSurfaceIsInUse(surf), IOSurfaceGetSeed(surf));

    /* Increment a lot to see if we can overflow back */
    for (int i = 0; i < 10; i++) {
        IOSurfaceIncrementUseCount(surf);
    }
    printf("  After 10 increments: IsInUse=%d, Seed=%u\n",
           IOSurfaceIsInUse(surf), IOSurfaceGetSeed(surf));

    CFRelease(surf);
}

static void usage(const char *prog) {
    fprintf(stderr, "Usage: %s [test_number]\n", prog);
    fprintf(stderr, "  1 = Memory exhaustion (default max 20 surfaces)\n");
    fprintf(stderr, "  2 = Property injection\n");
    fprintf(stderr, "  3 = Cross-process surface enumeration\n");
    fprintf(stderr, "  4 = Use-count underflow\n");
    fprintf(stderr, "  0 = All tests\n");
}

int main(int argc, char **argv) {
    signal(SIGINT, sighandler);
    signal(SIGTERM, sighandler);

    printf("=== IOSurface Stress & Security Probe ===\n");
    printf("PID: %d, UID: %d\n\n", getpid(), getuid());

    int test = 0; /* default: all */
    if (argc > 1) test = atoi(argv[1]);

    switch (test) {
        case 1: test_memory_exhaustion(20); break;
        case 2: test_property_injection(); break;
        case 3: test_surface_enumeration(); break;
        case 4: test_usecount_underflow(); break;
        case 0:
            test_memory_exhaustion(20);
            if (!g_stop) test_property_injection();
            if (!g_stop) test_surface_enumeration();
            if (!g_stop) test_usecount_underflow();
            break;
        default: usage(argv[0]); return 1;
    }

    printf("\n=== Done ===\n");
    return 0;
}
