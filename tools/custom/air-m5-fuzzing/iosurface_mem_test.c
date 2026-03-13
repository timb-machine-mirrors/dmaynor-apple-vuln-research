/*
 * iosurface_mem_test.c - IOSurface Memory & Property Injection Test
 * Equivalent to Neo Phase 5.8
 *
 * Tests:
 *   1. IOSurface creation at various sizes (4KB..2GB)
 *   2. Custom property survival across fork + mach port transfer
 *   3. Info leak via IOSurfaceCopyValue (process name, PID, etc.)
 *   4. Dual-storage model: typed APIs vs user properties
 *   5. Memory pressure / jetsam behavior with large IOSurfaces
 *
 * Build:
 *   clang -o iosurface_mem_test iosurface_mem_test.c \
 *     -framework IOKit -framework CoreFoundation -framework IOSurface -O2
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/sysctl.h>
#include <mach/mach.h>
#include <mach/mach_port.h>
#include <libproc.h>
#include <IOSurface/IOSurface.h>
#include <CoreFoundation/CoreFoundation.h>

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

static const char *human_size(size_t bytes)
{
    static char buf[64];
    if (bytes >= (1ULL << 30))
        snprintf(buf, sizeof(buf), "%zu GB", bytes >> 30);
    else if (bytes >= (1ULL << 20))
        snprintf(buf, sizeof(buf), "%zu MB", bytes >> 20);
    else if (bytes >= (1ULL << 10))
        snprintf(buf, sizeof(buf), "%zu KB", bytes >> 10);
    else
        snprintf(buf, sizeof(buf), "%zu B", bytes);
    return buf;
}

static uint64_t get_phys_mem(void)
{
    uint64_t mem = 0;
    size_t len = sizeof(mem);
    sysctlbyname("hw.memsize", &mem, &len, NULL, 0);
    return mem;
}

static void print_banner(const char *title)
{
    printf("\n");
    printf("================================================================\n");
    printf("  %s\n", title);
    printf("================================================================\n");
}

/* ------------------------------------------------------------------ */
/* Test 1: Size ladder                                                 */
/* ------------------------------------------------------------------ */

static void test_size_ladder(void)
{
    print_banner("TEST 1 - IOSurface Size Ladder");

    size_t sizes[] = {
        4ULL * 1024,            /* 4 KB   */
        64ULL * 1024,           /* 64 KB  */
        1ULL * 1024 * 1024,     /* 1 MB   */
        16ULL * 1024 * 1024,    /* 16 MB  */
        64ULL * 1024 * 1024,    /* 64 MB  */
        256ULL * 1024 * 1024,   /* 256 MB */
        1ULL * 1024 * 1024 * 1024,  /* 1 GB */
        2ULL * 1024 * 1024 * 1024,  /* 2 GB */
    };
    int n = sizeof(sizes) / sizeof(sizes[0]);

    uint64_t phys = get_phys_mem();
    printf("Physical memory: %s\n\n", human_size(phys));
    printf("%-12s  %-10s  %-12s  %-18s  %-10s\n",
           "Req Size", "Result", "AllocSize", "SurfaceID", "Seed");
    printf("------------- ----------  ------------  ------------------  ----------\n");

    for (int i = 0; i < n; i++) {
        size_t sz = sizes[i];

        /* width=1 pixel, height=sz, 1 byte/pixel => alloc_size ~= sz */
        int width = 1;
        int height = (int)(sz);
        if (height <= 0) height = (int)(sz / 4); /* fallback for >2GB row pitch */

        CFMutableDictionaryRef props = CFDictionaryCreateMutable(
            kCFAllocatorDefault, 0,
            &kCFTypeDictionaryKeyCallBacks,
            &kCFTypeDictionaryValueCallBacks);

        int bpe = 1;
        int bpr = width * bpe;
        CFNumberRef wRef = CFNumberCreate(NULL, kCFNumberIntType, &width);
        CFNumberRef hRef = CFNumberCreate(NULL, kCFNumberIntType, &height);
        CFNumberRef bpeRef = CFNumberCreate(NULL, kCFNumberIntType, &bpe);
        CFNumberRef bprRef = CFNumberCreate(NULL, kCFNumberIntType, &bpr);
        unsigned int pf = 0x00000000; /* kCVPixelFormatType_OneComponent8 = 'L008' */
        CFNumberRef pfRef = CFNumberCreate(NULL, kCFNumberIntType, &pf);

        CFDictionarySetValue(props, kIOSurfaceWidth, wRef);
        CFDictionarySetValue(props, kIOSurfaceHeight, hRef);
        CFDictionarySetValue(props, kIOSurfaceBytesPerElement, bpeRef);
        CFDictionarySetValue(props, kIOSurfaceBytesPerRow, bprRef);
        CFDictionarySetValue(props, kIOSurfacePixelFormat, pfRef);

        IOSurfaceRef surf = IOSurfaceCreate(props);

        if (surf) {
            size_t alloc = IOSurfaceGetAllocSize(surf);
            uint32_t sid = IOSurfaceGetID(surf);
            int seed = IOSurfaceGetSeed(surf);
            printf("%-12s  %-10s  %-12s  %-18u  %-10d\n",
                   human_size(sz), "OK", human_size(alloc), sid, seed);
            CFRelease(surf);
        } else {
            printf("%-12s  %-10s  %-12s  %-18s  %-10s\n",
                   human_size(sz), "FAILED", "-", "-", "-");
        }

        CFRelease(props);
        CFRelease(wRef); CFRelease(hRef);
        CFRelease(bpeRef); CFRelease(bprRef); CFRelease(pfRef);
    }
}

/* ------------------------------------------------------------------ */
/* Test 2: Custom property survival across fork                        */
/* ------------------------------------------------------------------ */

static IOSurfaceRef make_small_surface(void)
{
    CFMutableDictionaryRef p = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0,
        &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks);
    int w = 64, h = 64, bpe = 4, bpr = 256;
    unsigned int pf = 0x42475241; /* BGRA */
    CFNumberRef wR = CFNumberCreate(NULL, kCFNumberIntType, &w);
    CFNumberRef hR = CFNumberCreate(NULL, kCFNumberIntType, &h);
    CFNumberRef bpeR = CFNumberCreate(NULL, kCFNumberIntType, &bpe);
    CFNumberRef bprR = CFNumberCreate(NULL, kCFNumberIntType, &bpr);
    CFNumberRef pfR = CFNumberCreate(NULL, kCFNumberIntType, &pf);
    CFDictionarySetValue(p, kIOSurfaceWidth, wR);
    CFDictionarySetValue(p, kIOSurfaceHeight, hR);
    CFDictionarySetValue(p, kIOSurfaceBytesPerElement, bpeR);
    CFDictionarySetValue(p, kIOSurfaceBytesPerRow, bprR);
    CFDictionarySetValue(p, kIOSurfacePixelFormat, pfR);
    IOSurfaceRef s = IOSurfaceCreate(p);
    CFRelease(p); CFRelease(wR); CFRelease(hR);
    CFRelease(bpeR); CFRelease(bprR); CFRelease(pfR);
    return s;
}

static void test_property_cross_process(void)
{
    print_banner("TEST 2 - Custom Property Survival (fork + IOSurface lookup)");

    IOSurfaceRef surf = make_small_surface();
    if (!surf) { printf("  [!] Failed to create surface\n"); return; }

    uint32_t sid = IOSurfaceGetID(surf);
    printf("  Parent PID: %d, SurfaceID: %u\n", getpid(), sid);

    /* Set several custom properties */
    CFStringRef key1 = CFSTR("com.test.injectedString");
    CFStringRef val1 = CFSTR("PAYLOAD_DATA_HERE");
    IOSurfaceSetValue(surf, key1, val1);

    CFStringRef key2 = CFSTR("com.test.injectedInt");
    int ival = 0xDEADBEEF;
    CFNumberRef val2 = CFNumberCreate(NULL, kCFNumberIntType, &ival);
    IOSurfaceSetValue(surf, key2, val2);
    CFRelease(val2);

    CFStringRef key3 = CFSTR("com.test.injectedData");
    unsigned char blob[256];
    for (int i = 0; i < 256; i++) blob[i] = (unsigned char)i;
    CFDataRef val3 = CFDataCreate(NULL, blob, sizeof(blob));
    IOSurfaceSetValue(surf, key3, val3);
    CFRelease(val3);

    printf("  Parent set 3 custom properties.\n");

    /* Fork child to look up the surface by ID */
    int pipefd[2];
    pipe(pipefd);

    pid_t child = fork();
    if (child == 0) {
        /* Child */
        close(pipefd[0]);

        IOSurfaceRef child_surf = IOSurfaceLookup(sid);
        char result[2048];
        int off = 0;

        if (!child_surf) {
            off += snprintf(result + off, sizeof(result) - off,
                            "  [CHILD] IOSurfaceLookup FAILED for ID %u\n", sid);
        } else {
            off += snprintf(result + off, sizeof(result) - off,
                            "  [CHILD PID %d] IOSurfaceLookup OK, ID=%u\n", getpid(), sid);

            /* Read back properties */
            CFTypeRef r1 = IOSurfaceCopyValue(child_surf, key1);
            if (r1 && CFGetTypeID(r1) == CFStringGetTypeID()) {
                char tmp[256];
                CFStringGetCString((CFStringRef)r1, tmp, sizeof(tmp), kCFStringEncodingUTF8);
                off += snprintf(result + off, sizeof(result) - off,
                                "  [CHILD] key1 (string): \"%s\" => SURVIVED\n", tmp);
                CFRelease(r1);
            } else {
                off += snprintf(result + off, sizeof(result) - off,
                                "  [CHILD] key1: NOT FOUND or wrong type\n");
            }

            CFTypeRef r2 = IOSurfaceCopyValue(child_surf, key2);
            if (r2 && CFGetTypeID(r2) == CFNumberGetTypeID()) {
                int v = 0;
                CFNumberGetValue((CFNumberRef)r2, kCFNumberIntType, &v);
                off += snprintf(result + off, sizeof(result) - off,
                                "  [CHILD] key2 (int): 0x%X => SURVIVED\n", v);
                CFRelease(r2);
            } else {
                off += snprintf(result + off, sizeof(result) - off,
                                "  [CHILD] key2: NOT FOUND or wrong type\n");
            }

            CFTypeRef r3 = IOSurfaceCopyValue(child_surf, key3);
            if (r3 && CFGetTypeID(r3) == CFDataGetTypeID()) {
                CFIndex len = CFDataGetLength((CFDataRef)r3);
                off += snprintf(result + off, sizeof(result) - off,
                                "  [CHILD] key3 (data): %ld bytes => SURVIVED\n", (long)len);
                /* Check integrity */
                const UInt8 *ptr = CFDataGetBytePtr((CFDataRef)r3);
                int ok = 1;
                for (int i = 0; i < 256 && i < len; i++) {
                    if (ptr[i] != (unsigned char)i) { ok = 0; break; }
                }
                off += snprintf(result + off, sizeof(result) - off,
                                "  [CHILD] key3 integrity: %s\n",
                                ok ? "INTACT" : "CORRUPTED");
                CFRelease(r3);
            } else {
                off += snprintf(result + off, sizeof(result) - off,
                                "  [CHILD] key3: NOT FOUND or wrong type\n");
            }

            CFRelease(child_surf);
        }

        write(pipefd[1], result, off);
        close(pipefd[1]);
        _exit(0);
    }

    /* Parent: read child output */
    close(pipefd[1]);
    char buf[2048];
    ssize_t nr = read(pipefd[0], buf, sizeof(buf) - 1);
    close(pipefd[0]);
    if (nr > 0) { buf[nr] = 0; printf("%s", buf); }

    int status;
    waitpid(child, &status, 0);
    printf("  Child exit status: %d\n", WEXITSTATUS(status));

    CFRelease(surf);
}

/* ------------------------------------------------------------------ */
/* Test 3: Info leak - enumerate well-known keys                       */
/* ------------------------------------------------------------------ */

static void test_info_leak(void)
{
    print_banner("TEST 3 - Info Leak via IOSurfaceCopyValue");

    IOSurfaceRef surf = make_small_surface();
    if (!surf) { printf("  [!] Failed to create surface\n"); return; }

    /* Well-known IOSurface keys to probe */
    const char *keys[] = {
        "IOSurfaceAllocSize",
        "IOSurfaceWidth",
        "IOSurfaceHeight",
        "IOSurfaceBytesPerRow",
        "IOSurfaceBytesPerElement",
        "IOSurfacePixelFormat",
        "IOSurfaceOffset",
        "IOSurfacePlaneInfo",
        "IOSurfaceCacheMode",
        "IOSurfaceIsGlobal",
        "IOSurfaceName",
        "IOSurfaceCreatorPID",
        "IOSurfaceClientAddress",
        "IOSurfaceMapCacheMode",
        "IOSurfacePurgeWhenNotInUse",
        "IOSurfaceIsCompressed",
        "IOSurfaceBulkAttachments",
        "IOSurfaceAddress",
        "IOSurfaceMachPort",
        "IOSurfaceSubsampling",
        "IOSurfaceElementWidth",
        "IOSurfaceElementHeight",
        "IOSurfacePlaneBytesPerRow",
        "IOSurfacePlaneWidth",
        "IOSurfacePlaneHeight",
        "IOSurfacePlaneSize",
        "IOSurfaceUseCount",
        "IOSurfaceCreatorProcess",
        NULL
    };

    for (int i = 0; keys[i]; i++) {
        CFStringRef k = CFStringCreateWithCString(NULL, keys[i], kCFStringEncodingUTF8);
        CFTypeRef v = IOSurfaceCopyValue(surf, k);
        if (v) {
            CFTypeID tid = CFGetTypeID(v);
            if (tid == CFNumberGetTypeID()) {
                long long lv = 0;
                CFNumberGetValue((CFNumberRef)v, kCFNumberLongLongType, &lv);
                printf("  %-32s => Number: %lld (0x%llX)\n", keys[i], lv, lv);
            } else if (tid == CFStringGetTypeID()) {
                char tmp[256];
                CFStringGetCString((CFStringRef)v, tmp, sizeof(tmp), kCFStringEncodingUTF8);
                printf("  %-32s => String: \"%s\"\n", keys[i], tmp);
            } else if (tid == CFDataGetTypeID()) {
                CFIndex len = CFDataGetLength((CFDataRef)v);
                printf("  %-32s => Data: %ld bytes\n", keys[i], (long)len);
            } else if (tid == CFBooleanGetTypeID()) {
                printf("  %-32s => Bool: %s\n", keys[i],
                       CFBooleanGetValue((CFBooleanRef)v) ? "true" : "false");
            } else if (tid == CFDictionaryGetTypeID()) {
                CFIndex cnt = CFDictionaryGetCount((CFDictionaryRef)v);
                printf("  %-32s => Dict: %ld entries\n", keys[i], (long)cnt);
            } else if (tid == CFArrayGetTypeID()) {
                CFIndex cnt = CFArrayGetCount((CFArrayRef)v);
                printf("  %-32s => Array: %ld entries\n", keys[i], (long)cnt);
            } else {
                printf("  %-32s => <CFType %lu>\n", keys[i], tid);
            }
            CFRelease(v);
        } else {
            printf("  %-32s => (null)\n", keys[i]);
        }
        CFRelease(k);
    }

    /* Also try IOSurfaceGetPropertyMaximum / Alignment */
    printf("\n  --- Typed API queries ---\n");
    printf("  IOSurfaceGetID:            %u\n", IOSurfaceGetID(surf));
    printf("  IOSurfaceGetAllocSize:     %zu\n", IOSurfaceGetAllocSize(surf));
    printf("  IOSurfaceGetWidth:         %zu\n", IOSurfaceGetWidth(surf));
    printf("  IOSurfaceGetHeight:        %zu\n", IOSurfaceGetHeight(surf));
    printf("  IOSurfaceGetBytesPerRow:   %zu\n", IOSurfaceGetBytesPerRow(surf));
    printf("  IOSurfaceGetBytesPerElement: %zu\n", IOSurfaceGetBytesPerElement(surf));
    printf("  IOSurfaceGetPixelFormat:   0x%08X\n", IOSurfaceGetPixelFormat(surf));
    printf("  IOSurfaceGetSeed:          %u\n", IOSurfaceGetSeed(surf));
    printf("  IOSurfaceGetPlaneCount:    %zu\n", IOSurfaceGetPlaneCount(surf));
    printf("  IOSurfaceIsInUse:          %d\n", IOSurfaceIsInUse(surf));

    CFRelease(surf);
}

/* ------------------------------------------------------------------ */
/* Test 4: Dual-storage model - typed APIs vs user properties          */
/* ------------------------------------------------------------------ */

static void test_dual_storage(void)
{
    print_banner("TEST 4 - Dual-Storage Model: Typed APIs vs User Properties");

    IOSurfaceRef surf = make_small_surface();
    if (!surf) { printf("  [!] Failed to create surface\n"); return; }

    printf("  Created 64x64 BGRA surface, ID=%u\n\n", IOSurfaceGetID(surf));

    /* Try to overwrite typed properties via SetValue */
    printf("  --- Attempting to overwrite typed properties via IOSurfaceSetValue ---\n");

    size_t orig_w = IOSurfaceGetWidth(surf);
    size_t orig_h = IOSurfaceGetHeight(surf);
    size_t orig_bpr = IOSurfaceGetBytesPerRow(surf);
    size_t orig_alloc = IOSurfaceGetAllocSize(surf);

    /* Try overwriting width */
    int fake_w = 9999;
    CFNumberRef fakeWRef = CFNumberCreate(NULL, kCFNumberIntType, &fake_w);
    IOSurfaceSetValue(surf, kIOSurfaceWidth, fakeWRef);
    CFRelease(fakeWRef);

    size_t new_w = IOSurfaceGetWidth(surf);
    CFTypeRef readback_w = IOSurfaceCopyValue(surf, kIOSurfaceWidth);
    int readback_w_val = 0;
    if (readback_w && CFGetTypeID(readback_w) == CFNumberGetTypeID())
        CFNumberGetValue((CFNumberRef)readback_w, kCFNumberIntType, &readback_w_val);
    if (readback_w) CFRelease(readback_w);

    printf("  Width: orig=%zu, SetValue(9999), GetWidth()=%zu, CopyValue()=%d\n",
           orig_w, new_w, readback_w_val);
    if (new_w == orig_w && readback_w_val == 9999) {
        printf("    => CONFIRMED: SetValue writes to USER store, GetWidth reads TYPED store\n");
    } else if (new_w == 9999) {
        printf("    => WARNING: SetValue MODIFIED the typed descriptor!\n");
    } else {
        printf("    => SetValue result: typed=%zu, user=%d\n", new_w, readback_w_val);
    }

    /* Try overwriting height */
    int fake_h = 7777;
    CFNumberRef fakeHRef = CFNumberCreate(NULL, kCFNumberIntType, &fake_h);
    IOSurfaceSetValue(surf, kIOSurfaceHeight, fakeHRef);
    CFRelease(fakeHRef);

    size_t new_h = IOSurfaceGetHeight(surf);
    CFTypeRef readback_h = IOSurfaceCopyValue(surf, kIOSurfaceHeight);
    int readback_h_val = 0;
    if (readback_h && CFGetTypeID(readback_h) == CFNumberGetTypeID())
        CFNumberGetValue((CFNumberRef)readback_h, kCFNumberIntType, &readback_h_val);
    if (readback_h) CFRelease(readback_h);

    printf("  Height: orig=%zu, SetValue(7777), GetHeight()=%zu, CopyValue()=%d\n",
           orig_h, new_h, readback_h_val);

    /* Try overwriting AllocSize */
    int fake_alloc = 0x7FFFFFFF;
    CFNumberRef fakeARef = CFNumberCreate(NULL, kCFNumberIntType, &fake_alloc);
    IOSurfaceSetValue(surf, CFSTR("IOSurfaceAllocSize"), fakeARef);
    CFRelease(fakeARef);

    size_t new_alloc = IOSurfaceGetAllocSize(surf);
    printf("  AllocSize: orig=%zu, SetValue(0x7FFFFFFF), GetAllocSize()=%zu\n",
           orig_alloc, new_alloc);
    if (new_alloc == orig_alloc) {
        printf("    => CONFIRMED: AllocSize immutable via SetValue\n");
    } else {
        printf("    => WARNING: AllocSize was modified!\n");
    }

    /* Try overwriting BytesPerRow */
    int fake_bpr = 1;
    CFNumberRef fakeBRef = CFNumberCreate(NULL, kCFNumberIntType, &fake_bpr);
    IOSurfaceSetValue(surf, kIOSurfaceBytesPerRow, fakeBRef);
    CFRelease(fakeBRef);

    size_t new_bpr = IOSurfaceGetBytesPerRow(surf);
    printf("  BytesPerRow: orig=%zu, SetValue(1), GetBytesPerRow()=%zu\n",
           orig_bpr, new_bpr);

    printf("\n  --- Test: Remove user property ---\n");
    CFStringRef testKey = CFSTR("com.test.removable");
    CFStringRef testVal = CFSTR("should_be_removable");
    IOSurfaceSetValue(surf, testKey, testVal);
    CFTypeRef check1 = IOSurfaceCopyValue(surf, testKey);
    printf("  Set com.test.removable => %s\n", check1 ? "present" : "absent");
    if (check1) CFRelease(check1);

    IOSurfaceRemoveValue(surf, testKey);
    CFTypeRef check2 = IOSurfaceCopyValue(surf, testKey);
    printf("  After RemoveValue     => %s\n", check2 ? "STILL PRESENT" : "removed");
    if (check2) CFRelease(check2);

    /* Test: can we remove a typed key? */
    IOSurfaceRemoveValue(surf, kIOSurfaceWidth);
    size_t after_remove_w = IOSurfaceGetWidth(surf);
    printf("  RemoveValue(kIOSurfaceWidth) => GetWidth()=%zu (was %zu)\n",
           after_remove_w, orig_w);

    CFRelease(surf);
}

/* ------------------------------------------------------------------ */
/* Test 5: Memory pressure / jetsam behavior                           */
/* ------------------------------------------------------------------ */

static void test_memory_pressure(void)
{
    print_banner("TEST 5 - Memory Pressure / Jetsam Behavior");

    uint64_t phys = get_phys_mem();
    printf("  Physical memory: %s\n", human_size(phys));

    /* Create progressively larger surfaces until failure or we reach 80% phys */
    size_t step = 256ULL * 1024 * 1024; /* 256MB steps */
    size_t total = 0;
    int count = 0;
    IOSurfaceRef surfs[64];

    printf("  Allocating 256MB IOSurfaces until failure or 80%% phys...\n\n");

    /* Check initial memory pressure */
    int mp = 0;
    size_t mplen = sizeof(mp);
    sysctlbyname("kern.memorystatus_vm_pressure_level", &mp, &mplen, NULL, 0);
    printf("  Initial memory pressure level: %d\n", mp);

    while (total + step <= (phys * 80 / 100) && count < 64) {
        int width = 1;
        int height = (int)step;
        CFMutableDictionaryRef props = CFDictionaryCreateMutable(
            kCFAllocatorDefault, 0,
            &kCFTypeDictionaryKeyCallBacks,
            &kCFTypeDictionaryValueCallBacks);

        int bpe = 1, bpr = 1;
        unsigned int pf = 0;
        CFNumberRef wR = CFNumberCreate(NULL, kCFNumberIntType, &width);
        CFNumberRef hR = CFNumberCreate(NULL, kCFNumberIntType, &height);
        CFNumberRef bpeR = CFNumberCreate(NULL, kCFNumberIntType, &bpe);
        CFNumberRef bprR = CFNumberCreate(NULL, kCFNumberIntType, &bpr);
        CFNumberRef pfR = CFNumberCreate(NULL, kCFNumberIntType, &pf);
        CFDictionarySetValue(props, kIOSurfaceWidth, wR);
        CFDictionarySetValue(props, kIOSurfaceHeight, hR);
        CFDictionarySetValue(props, kIOSurfaceBytesPerElement, bpeR);
        CFDictionarySetValue(props, kIOSurfaceBytesPerRow, bprR);
        CFDictionarySetValue(props, kIOSurfacePixelFormat, pfR);

        IOSurfaceRef s = IOSurfaceCreate(props);
        CFRelease(props); CFRelease(wR); CFRelease(hR);
        CFRelease(bpeR); CFRelease(bprR); CFRelease(pfR);

        if (!s) {
            printf("  [%2d] %s allocation FAILED (total so far: %s)\n",
                   count, human_size(step), human_size(total));
            break;
        }

        /* Touch the memory to ensure it's wired */
        IOSurfaceLock(s, 0, NULL);
        void *base = IOSurfaceGetBaseAddress(s);
        if (base) {
            /* Touch first and last page */
            volatile char *p = (volatile char *)base;
            p[0] = 0x41;
            size_t alloc = IOSurfaceGetAllocSize(s);
            if (alloc > 4096) p[alloc - 1] = 0x42;
        }
        IOSurfaceUnlock(s, 0, NULL);

        surfs[count] = s;
        total += IOSurfaceGetAllocSize(s);
        count++;

        /* Check memory pressure after each alloc */
        mp = 0;
        sysctlbyname("kern.memorystatus_vm_pressure_level", &mp, &mplen, NULL, 0);

        printf("  [%2d] +%s  total=%s  pressure=%d  ID=%u\n",
               count, human_size(step), human_size(total), mp, IOSurfaceGetID(s));

        if (mp >= 2) {
            printf("  [!] Memory pressure CRITICAL (level %d) - stopping\n", mp);
            break;
        }
    }

    printf("\n  Summary: %d surfaces, %s total allocated\n", count, human_size(total));
    printf("  Final memory pressure level: %d (0=normal, 1=warn, 2=critical, 4=jetsam)\n", mp);

    /* Check if our process is still alive (obviously), but note the footprint */
    struct rusage_info_v4 ri;
    if (proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&ri) == 0) {
        printf("  Process phys_footprint: %s\n", human_size(ri.ri_phys_footprint));
        printf("  Process lifetime_max_phys: %s\n", human_size(ri.ri_lifetime_max_phys_footprint));
    }

    /* Purgeable test */
    printf("\n  --- Purgeable IOSurface test ---\n");
    {
        CFMutableDictionaryRef props = CFDictionaryCreateMutable(
            kCFAllocatorDefault, 0,
            &kCFTypeDictionaryKeyCallBacks,
            &kCFTypeDictionaryValueCallBacks);
        int w = 1024, h = 1024, bpe = 4, bpr = 4096;
        unsigned int pf = 0x42475241;
        CFNumberRef wR = CFNumberCreate(NULL, kCFNumberIntType, &w);
        CFNumberRef hR = CFNumberCreate(NULL, kCFNumberIntType, &h);
        CFNumberRef bpeR = CFNumberCreate(NULL, kCFNumberIntType, &bpe);
        CFNumberRef bprR = CFNumberCreate(NULL, kCFNumberIntType, &bpr);
        CFNumberRef pfR = CFNumberCreate(NULL, kCFNumberIntType, &pf);
        CFDictionarySetValue(props, kIOSurfaceWidth, wR);
        CFDictionarySetValue(props, kIOSurfaceHeight, hR);
        CFDictionarySetValue(props, kIOSurfaceBytesPerElement, bpeR);
        CFDictionarySetValue(props, kIOSurfaceBytesPerRow, bprR);
        CFDictionarySetValue(props, kIOSurfacePixelFormat, pfR);

        /* Try to set purgeable hint */
        int purge = 1;
        CFNumberRef purgeRef = CFNumberCreate(NULL, kCFNumberIntType, &purge);
        CFDictionarySetValue(props, CFSTR("IOSurfacePurgeWhenNotInUse"), purgeRef);

        IOSurfaceRef ps = IOSurfaceCreate(props);
        CFRelease(props); CFRelease(wR); CFRelease(hR);
        CFRelease(bpeR); CFRelease(bprR); CFRelease(pfR); CFRelease(purgeRef);

        if (ps) {
            CFTypeRef pval = IOSurfaceCopyValue(ps, CFSTR("IOSurfacePurgeWhenNotInUse"));
            printf("  Purgeable surface created, PurgeWhenNotInUse=%s\n",
                   pval ? "set" : "not readable");
            if (pval) CFRelease(pval);

            /* Test SetPurgeable */
            uint32_t old_state = 0;
            kern_return_t kr = IOSurfaceSetPurgeable(ps, kIOSurfacePurgeableVolatile, &old_state);
            printf("  SetPurgeable(Volatile): kr=%d, old_state=%u\n", kr, old_state);

            kr = IOSurfaceSetPurgeable(ps, kIOSurfacePurgeableNonVolatile, &old_state);
            printf("  SetPurgeable(NonVolatile): kr=%d, old_state=%u (0=empty if purged)\n", kr, old_state);

            CFRelease(ps);
        } else {
            printf("  Purgeable surface creation FAILED\n");
        }
    }

    /* Release all surfaces */
    printf("\n  Releasing %d surfaces...\n", count);
    for (int i = 0; i < count; i++) {
        CFRelease(surfs[i]);
    }

    mp = 0;
    sysctlbyname("kern.memorystatus_vm_pressure_level", &mp, &mplen, NULL, 0);
    printf("  Post-release memory pressure: %d\n", mp);
}

/* ------------------------------------------------------------------ */
/* Main                                                                */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    printf("IOSurface Memory & Property Injection Test\n");
    printf("Phase 5.8 Equivalent - Apple Silicon M5 (T8142)\n");
    printf("PID: %d\n", getpid());

    test_size_ladder();
    test_property_cross_process();
    test_info_leak();
    test_dual_storage();
    test_memory_pressure();

    print_banner("ALL TESTS COMPLETE");
    return 0;
}
