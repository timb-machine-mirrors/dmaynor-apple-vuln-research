// iosurface_attack.m — IOSurface cross-process attack primitives
// Phase 14.3: Test alternate IOSurface sharing paths, global namespace, stale data
// Build: clang -framework IOSurface -framework Foundation -framework IOKit -o iosurface_attack iosurface_attack.m
// Run: ./iosurface_attack

#import <Foundation/Foundation.h>
#import <IOSurface/IOSurface.h>
#include <IOKit/IOKitLib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <mach/mach.h>
#include <servers/bootstrap.h>

static void hexdump(const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i += 16) {
        printf("  %04zx: ", i);
        for (size_t j = i; j < i + 16 && j < len; j++) printf("%02x ", data[j]);
        for (size_t j = i + (len < i + 16 ? len - i : 16); j < i + 16; j++) printf("   ");
        printf(" |");
        for (size_t j = i; j < i + 16 && j < len; j++)
            printf("%c", (data[j] >= 0x20 && data[j] < 0x7f) ? data[j] : '.');
        printf("|\n");
    }
}

// Test 1: IOSurface properties as cross-process data channel
static void test_property_injection(void) {
    printf("\n=== Test 1: IOSurface property injection ===\n");

    NSDictionary *props = @{
        (id)kIOSurfaceWidth: @256,
        (id)kIOSurfaceHeight: @256,
        (id)kIOSurfaceBytesPerElement: @4,
        (id)kIOSurfacePixelFormat: @(0x42475241),
    };
    IOSurfaceRef surface = IOSurfaceCreate((CFDictionaryRef)props);
    if (!surface) { printf("[SKIP] Create failed\n"); return; }

    // Set custom properties
    CFStringRef key1 = CFSTR("com.test.secret");
    CFStringRef val1 = CFSTR("This is secret data from process A");
    IOSurfaceSetValue(surface, key1, val1);

    CFStringRef key2 = CFSTR("com.test.binary");
    uint8_t bindata[] = {0xDE, 0xAD, 0xBE, 0xEF, 0xCA, 0xFE};
    CFDataRef val2 = CFDataCreate(NULL, bindata, sizeof(bindata));
    IOSurfaceSetValue(surface, key2, val2);
    CFRelease(val2);

    // Read back properties
    CFTypeRef readback = IOSurfaceCopyValue(surface, key1);
    if (readback) {
        printf("Property roundtrip: %s\n", [(NSString *)readback UTF8String]);
        CFRelease(readback);
    }

    // List all properties
    NSDictionary *allProps = (__bridge NSDictionary *)IOSurfaceCopyAllValues(surface);
    if (allProps) {
        printf("Surface properties (%lu total):\n", (unsigned long)[allProps count]);
        for (NSString *key in allProps) {
            id val = allProps[key];
            printf("  %s = %s (%s)\n", [key UTF8String],
                   [[val description] UTF8String],
                   [NSStringFromClass([val class]) UTF8String]);
        }
    }

    uint32_t sid = IOSurfaceGetID(surface);
    printf("Surface ID=%u with custom properties set\n", sid);

    CFRelease(surface);
}

// Test 2: IOSurface kernel-level properties (IOKit external method)
static void test_iokit_iosurface(void) {
    printf("\n=== Test 2: IOSurfaceRoot IOKit interface ===\n");

    io_service_t service = IOServiceGetMatchingService(kIOMainPortDefault,
        IOServiceMatching("IOSurfaceRoot"));
    if (!service) {
        printf("[SKIP] IOSurfaceRoot not found\n");
        return;
    }

    printf("IOSurfaceRoot service: %u\n", service);

    // Try to open with different types
    for (uint32_t type = 0; type <= 5; type++) {
        io_connect_t conn;
        kern_return_t kr = IOServiceOpen(service, mach_task_self(), type, &conn);
        if (kr == KERN_SUCCESS) {
            printf("  Type %u: OPEN (conn=%u)\n", type, conn);

            // Probe selectors
            for (uint32_t sel = 0; sel < 40; sel++) {
                uint64_t input[4] = {0};
                uint64_t output[4] = {0};
                uint32_t outputCnt = 4;
                kr = IOConnectCallScalarMethod(conn, sel, input, 0, output, &outputCnt);
                if (kr != 0xe00002c2 && kr != 0xe00002bc) { // Not Unsupported/BadArg
                    printf("    Sel %2u: kr=0x%x, out=[%llu,%llu,%llu,%llu]\n",
                           sel, kr, output[0], output[1], output[2], output[3]);
                }
            }

            // Try struct methods
            for (uint32_t sel = 0; sel < 40; sel++) {
                char inbuf[64] = {0};
                char outbuf[4096] = {0};
                size_t outsize = sizeof(outbuf);
                kr = IOConnectCallStructMethod(conn, sel, inbuf, sizeof(inbuf), outbuf, &outsize);
                if (kr != 0xe00002c2 && kr != 0xe00002bc && kr != 0xe00002c7) {
                    printf("    Sel %2u (struct): kr=0x%x, outsize=%zu\n", sel, kr, outsize);
                    if (outsize > 0 && outsize <= 256) {
                        hexdump((uint8_t *)outbuf, outsize < 64 ? outsize : 64);
                    }
                }
            }

            IOServiceClose(conn);
        } else if (kr != 0xe00002c7) { // Not NotReady
            printf("  Type %u: kr=0x%x\n", type, kr);
        }
    }

    IOObjectRelease(service);
}

// Test 3: IOSurface creation limits (resource exhaustion)
static void test_exhaustion(void) {
    printf("\n=== Test 3: IOSurface creation limits ===\n");

    // Create many small surfaces
    IOSurfaceRef surfaces[10000];
    int created = 0;

    NSDictionary *props = @{
        (id)kIOSurfaceWidth: @16,
        (id)kIOSurfaceHeight: @16,
        (id)kIOSurfaceBytesPerElement: @4,
        (id)kIOSurfacePixelFormat: @(0x42475241),
    };

    for (int i = 0; i < 10000; i++) {
        surfaces[i] = IOSurfaceCreate((CFDictionaryRef)props);
        if (!surfaces[i]) break;
        created++;
    }

    printf("Created %d small IOSurfaces (16x16x4)\n", created);

    // Check IDs — are they sequential?
    if (created >= 2) {
        uint32_t first = IOSurfaceGetID(surfaces[0]);
        uint32_t last = IOSurfaceGetID(surfaces[created - 1]);
        printf("ID range: %u - %u (sequential: %s)\n",
               first, last, (last - first == (uint32_t)(created - 1)) ? "YES" : "no");
    }

    // How much kernel memory?
    size_t total_alloc = 0;
    for (int i = 0; i < created; i++) {
        total_alloc += IOSurfaceGetAllocSize(surfaces[i]);
    }
    printf("Total IOSurface allocation: %zu MB (kernel-tracked)\n", total_alloc / 1048576);

    // Now try large surfaces
    for (int i = 0; i < created; i++) CFRelease(surfaces[i]);

    printf("\nLarge surface test:\n");
    size_t large_sizes[] = {256*1024*1024, 512*1024*1024, 1024*1024*1024UL, 2048*1024*1024UL};
    for (int i = 0; i < 4; i++) {
        size_t target = large_sizes[i];
        uint32_t dim = (uint32_t)sqrt(target / 4.0);
        NSDictionary *lprops = @{
            (id)kIOSurfaceWidth: @(dim),
            (id)kIOSurfaceHeight: @(dim),
            (id)kIOSurfaceBytesPerElement: @4,
            (id)kIOSurfacePixelFormat: @(0x42475241),
        };
        IOSurfaceRef large = IOSurfaceCreate((CFDictionaryRef)lprops);
        if (large) {
            printf("  %zuMB (%ux%u): OK, alloc=%zu bytes, ID=%u\n",
                   target / 1048576, dim, dim, IOSurfaceGetAllocSize(large), IOSurfaceGetID(large));
            CFRelease(large);
        } else {
            printf("  %zuMB: FAILED\n", target / 1048576);
        }
    }
}

// Test 4: IOSurface global ID prediction
static void test_id_prediction(void) {
    printf("\n=== Test 4: IOSurface ID prediction ===\n");

    NSDictionary *props = @{
        (id)kIOSurfaceWidth: @4,
        (id)kIOSurfaceHeight: @4,
        (id)kIOSurfaceBytesPerElement: @4,
        (id)kIOSurfacePixelFormat: @(0x42475241),
    };

    // Create 10 surfaces, check ID pattern
    uint32_t ids[10];
    IOSurfaceRef surfs[10];
    for (int i = 0; i < 10; i++) {
        surfs[i] = IOSurfaceCreate((CFDictionaryRef)props);
        if (surfs[i]) ids[i] = IOSurfaceGetID(surfs[i]);
        else ids[i] = 0;
    }

    printf("Sequential IDs: ");
    for (int i = 0; i < 10; i++) printf("%u ", ids[i]);
    printf("\n");

    int sequential = 1;
    for (int i = 1; i < 10; i++) {
        if (ids[i] != ids[i-1] + 1) { sequential = 0; break; }
    }
    printf("Pattern: %s (increment=%d)\n", sequential ? "SEQUENTIAL" : "non-sequential",
           ids[1] - ids[0]);

    if (sequential) {
        printf("[NOTE] Sequential IDs are predictable — attacker can guess what ID \n");
        printf("  a target surface will get based on their own recent surface creation.\n");
        printf("  Combined with a lookup bypass, this would enable targeted access.\n");
    }

    for (int i = 0; i < 10; i++) if (surfs[i]) CFRelease(surfs[i]);

    // Cross-process ID interleaving
    printf("\nCross-process ID test:\n");
    int pfd[2];
    pipe(pfd);

    pid_t child = fork();
    if (child == 0) {
        close(pfd[0]);
        IOSurfaceRef cs = IOSurfaceCreate((CFDictionaryRef)props);
        uint32_t cid = cs ? IOSurfaceGetID(cs) : 0;
        write(pfd[1], &cid, sizeof(cid));
        close(pfd[1]);
        if (cs) CFRelease(cs);
        _exit(0);
    }

    close(pfd[1]);
    // Parent creates one too
    IOSurfaceRef ps = IOSurfaceCreate((CFDictionaryRef)props);
    uint32_t pid_id = ps ? IOSurfaceGetID(ps) : 0;

    uint32_t child_id;
    read(pfd[0], &child_id, sizeof(child_id));
    close(pfd[0]);
    waitpid(child, NULL, 0);

    printf("  Parent surface ID: %u\n", pid_id);
    printf("  Child surface ID: %u\n", child_id);
    printf("  Shared global counter: %s\n",
           (child_id == pid_id + 1 || pid_id == child_id + 1) ? "YES (IDs interleave)" : "unclear");

    if (ps) CFRelease(ps);
}

// Test 5: IOSurface XPC sharing via IOSurfaceCreateXPCObject
static void test_xpc_sharing(void) {
    printf("\n=== Test 5: IOSurface XPC object creation ===\n");

    NSDictionary *props = @{
        (id)kIOSurfaceWidth: @64,
        (id)kIOSurfaceHeight: @64,
        (id)kIOSurfaceBytesPerElement: @4,
        (id)kIOSurfacePixelFormat: @(0x42475241),
    };
    IOSurfaceRef surface = IOSurfaceCreate((CFDictionaryRef)props);
    if (!surface) { printf("[SKIP] Create failed\n"); return; }

    // Write pattern
    IOSurfaceLock(surface, 0, NULL);
    memset(IOSurfaceGetBaseAddress(surface), 0x42, IOSurfaceGetAllocSize(surface));
    IOSurfaceUnlock(surface, 0, NULL);

    // Create XPC object
    xpc_object_t xpc_surface = IOSurfaceCreateXPCObject(surface);
    if (xpc_surface) {
        printf("IOSurfaceCreateXPCObject: SUCCESS (type=%s)\n", xpc_get_type(xpc_surface) == XPC_TYPE_DATA ? "data" : "other");
        printf("  XPC object type: %s\n", xpc_type_get_name(xpc_get_type(xpc_surface)));

        // Recreate from XPC
        IOSurfaceRef recreated = IOSurfaceLookupFromXPCObject(xpc_surface);
        if (recreated) {
            IOSurfaceLock(recreated, kIOSurfaceLockReadOnly, NULL);
            uint8_t *p = (uint8_t *)IOSurfaceGetBaseAddress(recreated);
            size_t count42 = 0;
            size_t sz = IOSurfaceGetAllocSize(recreated);
            for (size_t i = 0; i < sz && i < 1024; i++) if (p[i] == 0x42) count42++;
            printf("  Recreated: %zu bytes, pattern match: %zu/1024\n", sz, count42);
            IOSurfaceUnlock(recreated, kIOSurfaceLockReadOnly, NULL);
            printf("  Same surface: %s\n", (IOSurfaceGetID(recreated) == IOSurfaceGetID(surface)) ? "YES" : "NO");
            CFRelease(recreated);
        } else {
            printf("  IOSurfaceLookupFromXPCObject: FAILED\n");
        }
        xpc_release(xpc_surface);
    } else {
        printf("IOSurfaceCreateXPCObject: FAILED\n");
    }

    CFRelease(surface);
}

// Test 6: IOSurface via IOKit (IOSurfaceRootUserClient selectors for surface creation)
static void test_iokit_surface_create(void) {
    printf("\n=== Test 6: IOSurfaceRoot selector probing (create/lookup) ===\n");

    io_service_t service = IOServiceGetMatchingService(kIOMainPortDefault,
        IOServiceMatching("IOSurfaceRoot"));
    if (!service) { printf("[SKIP] IOSurfaceRoot not found\n"); return; }

    io_connect_t conn;
    kern_return_t kr = IOServiceOpen(service, mach_task_self(), 0, &conn);
    IOObjectRelease(service);
    if (kr != KERN_SUCCESS) {
        printf("[SKIP] IOServiceOpen failed: 0x%x\n", kr);
        return;
    }

    // Known IOSurfaceRootUserClient selectors from history:
    // sel 0: s_create_surface
    // sel 1: s_release_surface
    // sel 6: s_lookup_surface (by ID → mach port)
    // sel 9: s_get_value
    // sel 10: s_set_value
    // sel 11: s_remove_value
    // sel 33: s_increment_use_count
    // sel 34: s_decrement_use_count

    printf("Probing known IOSurfaceRoot selectors...\n");

    // Try sel 6 (lookup) with a known surface ID
    NSDictionary *props = @{
        (id)kIOSurfaceWidth: @32,
        (id)kIOSurfaceHeight: @32,
        (id)kIOSurfaceBytesPerElement: @4,
        (id)kIOSurfacePixelFormat: @(0x42475241),
    };
    IOSurfaceRef testSurf = IOSurfaceCreate((CFDictionaryRef)props);
    uint32_t testID = testSurf ? IOSurfaceGetID(testSurf) : 0;

    // Sel 6: lookup by ID (scalar: ID → port)
    {
        uint64_t input[1] = {testID};
        uint64_t output[1] = {0};
        uint32_t outputCnt = 1;
        kr = IOConnectCallScalarMethod(conn, 6, input, 1, output, &outputCnt);
        printf("  Sel 6 (lookup ID=%u): kr=0x%x, output=%llu\n", testID, kr, output[0]);
    }

    // Sel 6: lookup with ID=1 (system surface, if exists)
    {
        uint64_t input[1] = {1};
        uint64_t output[1] = {0};
        uint32_t outputCnt = 1;
        kr = IOConnectCallScalarMethod(conn, 6, input, 1, output, &outputCnt);
        printf("  Sel 6 (lookup ID=1): kr=0x%x, output=%llu\n", kr, output[0]);
    }

    // Try struct-based calls for create/lookup
    // IOSurfaceRoot typically uses XML/plist for create
    const char *create_plist =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
        "<plist version=\"1.0\">\n"
        "<dict>\n"
        "  <key>IOSurfaceWidth</key><integer>32</integer>\n"
        "  <key>IOSurfaceHeight</key><integer>32</integer>\n"
        "  <key>IOSurfaceBytesPerElement</key><integer>4</integer>\n"
        "  <key>IOSurfacePixelFormat</key><integer>1111970369</integer>\n"
        "</dict>\n"
        "</plist>\n";

    {
        char outbuf[4096] = {0};
        size_t outsize = sizeof(outbuf);
        kr = IOConnectCallStructMethod(conn, 0, create_plist, strlen(create_plist), outbuf, &outsize);
        printf("  Sel 0 (create via plist): kr=0x%x, outsize=%zu\n", kr, outsize);
        if (kr == KERN_SUCCESS && outsize > 0) {
            printf("  [FINDING] Surface created via IOKit! Response:\n");
            hexdump((uint8_t *)outbuf, outsize < 128 ? outsize : 128);
        }
    }

    if (testSurf) CFRelease(testSurf);
    IOServiceClose(conn);
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("IOSurface Attack Primitives — Phase 14.3\n");
        printf("PID: %d, UID: %d\n\n", getpid(), getuid());

        test_property_injection();
        test_iokit_iosurface();
        test_exhaustion();
        test_id_prediction();
        test_xpc_sharing();
        test_iokit_surface_create();

        printf("\n=== IOSurface Attack Primitives complete ===\n");
    }
    return 0;
}
