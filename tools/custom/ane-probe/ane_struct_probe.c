/*
 * ane_struct_probe.c — Test VirtANEModel struct submissions to ANE DirectPath
 *
 * Uses the reverse-engineered 2640-byte VirtANEModel struct to test
 * various selectors on the H11ANEInDirectPathClient.
 *
 * Build:
 *   clang -o ane_struct_probe ane_struct_probe.c \
 *     -framework IOKit -framework CoreFoundation -framework IOSurface
 *
 * Usage:
 *   ./ane_struct_probe           # Test all known selectors
 *   ./ane_struct_probe <sel>     # Test specific selector
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <IOKit/IOKitLib.h>
#include <IOSurface/IOSurface.h>
#include "ane_structs.h"

/* Service names to try — BLOCKLIST enforced */
static const char *kANEServiceNames[] = {
    "H11ANEIn",
    "H1xANELoadBalancer",
    NULL
};

/* Services we must NEVER open */
static int is_blocked_service(const char *name) {
    if (!name) return 1;
    if (strstr(name, "Sunrise")) return 1;
    if (strstr(name, "HCI_IPC")) return 1;
    if (strstr(name, "AMFI")) return 1;
    if (strstr(name, "Bluetooth")) return 1;
    if (strstr(name, "AppleMobileFileIntegrity")) return 1;
    return 0;
}

static io_connect_t open_ane_directpath(const char *serviceName) {
    if (is_blocked_service(serviceName)) {
        fprintf(stderr, "BLOCKED: %s is on the blocklist\n", serviceName);
        return 0;
    }

    io_service_t service = IOServiceGetMatchingService(
        kIOMainPortDefault,
        IOServiceMatching(serviceName));

    if (!service) {
        fprintf(stderr, "Service %s not found\n", serviceName);
        return 0;
    }

    io_connect_t conn = 0;
    kern_return_t kr = IOServiceOpen(service, mach_task_self(), 1, &conn);
    IOObjectRelease(service);

    if (kr != KERN_SUCCESS) {
        fprintf(stderr, "IOServiceOpen(%s, type=1) failed: 0x%x\n", serviceName, kr);
        return 0;
    }

    printf("[+] Opened %s DirectPath client: connect=%u\n", serviceName, conn);
    return conn;
}

/* Create a small IOSurface for testing */
static IOSurfaceRef create_test_surface(uint32_t width, uint32_t height, uint32_t bpe) {
    CFMutableDictionaryRef props = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0,
        &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks);

    int w = width, h = height, b = bpe;
    CFNumberRef wn = CFNumberCreate(NULL, kCFNumberIntType, &w);
    CFNumberRef hn = CFNumberCreate(NULL, kCFNumberIntType, &h);
    CFNumberRef bn = CFNumberCreate(NULL, kCFNumberIntType, &b);

    CFDictionarySetValue(props, CFSTR("IOSurfaceWidth"), wn);
    CFDictionarySetValue(props, CFSTR("IOSurfaceHeight"), hn);
    CFDictionarySetValue(props, CFSTR("IOSurfaceBytesPerElement"), bn);

    IOSurfaceRef surf = IOSurfaceCreate(props);

    CFRelease(wn);
    CFRelease(hn);
    CFRelease(bn);
    CFRelease(props);

    return surf;
}

/* Test a selector with a zeroed VirtANEModel struct */
static void test_selector_zeroed(io_connect_t conn, uint32_t sel) {
    VirtANEModel inParams, outParams;
    memset(&inParams, 0, sizeof(inParams));
    memset(&outParams, 0, sizeof(outParams));

    size_t outSize = sizeof(outParams);
    kern_return_t kr = IOConnectCallMethod(
        conn, sel,
        NULL, 0,
        &inParams, sizeof(inParams),
        NULL, NULL,
        &outParams, &outSize);

    printf("  sel %3u zeroed:      kr=0x%08x outSize=%zu returnCode=%lld status=%u\n",
        sel, kr, outSize, (long long)outParams.returnCode, outParams.status);
}

/* Test a selector with a populated VirtANEModel (valid IOSurface IDs) */
static void test_selector_with_surface(io_connect_t conn, uint32_t sel,
                                        IOSurfaceRef inputSurf, IOSurfaceRef outputSurf) {
    VirtANEModel inParams, outParams;
    memset(&inParams, 0, sizeof(inParams));
    memset(&outParams, 0, sizeof(outParams));

    uint32_t inputID = IOSurfaceGetID(inputSurf);
    uint32_t outputID = IOSurfaceGetID(outputSurf);

    /* Populate with one input and one output IOSurface */
    inParams.inputIOSIDs[0] = inputID;
    inParams.numInputs = 1;
    inParams.outputIOSIDs[0] = outputID;
    inParams.numOutputs = 1;
    inParams.procedureIndex = 0;
    inParams.queueDepth = 1;

    size_t outSize = sizeof(outParams);
    kern_return_t kr = IOConnectCallMethod(
        conn, sel,
        NULL, 0,
        &inParams, sizeof(inParams),
        NULL, NULL,
        &outParams, &outSize);

    printf("  sel %3u surfaces:    kr=0x%08x outSize=%zu returnCode=%lld status=%u\n",
        sel, kr, outSize, (long long)outParams.returnCode, outParams.status);
}

/* Test with NULL input (some selectors like 1, 9, 10 may work without struct) */
static void test_selector_no_struct(io_connect_t conn, uint32_t sel) {
    size_t outSize = 0;
    kern_return_t kr = IOConnectCallMethod(
        conn, sel,
        NULL, 0,
        NULL, 0,
        NULL, NULL,
        NULL, &outSize);

    printf("  sel %3u no-struct:   kr=0x%08x\n", sel, kr);
}

/* Test with struct output only (no input) */
static void test_selector_output_only(io_connect_t conn, uint32_t sel) {
    VirtANEModel outParams;
    memset(&outParams, 0, sizeof(outParams));

    size_t outSize = sizeof(outParams);
    kern_return_t kr = IOConnectCallMethod(
        conn, sel,
        NULL, 0,
        NULL, 0,
        NULL, NULL,
        &outParams, &outSize);

    printf("  sel %3u out-only:    kr=0x%08x outSize=%zu returnCode=%lld\n",
        sel, kr, outSize, (long long)outParams.returnCode);
}

/* Test the BuildVersionInfo exchange pattern (sel 11 = echo) */
static void test_build_version_info(io_connect_t conn) {
    printf("\n--- BuildVersionInfo exchange (sel 11) ---\n");

    BuildVersionInfo bvi_in, bvi_out;
    memset(&bvi_in, 0, sizeof(bvi_in));
    memset(&bvi_out, 0, sizeof(bvi_out));

    size_t outSize = sizeof(bvi_out);
    kern_return_t kr = IOConnectCallMethod(
        conn, 11,
        NULL, 0,
        &bvi_in, sizeof(bvi_in),
        NULL, NULL,
        &bvi_out, &outSize);

    printf("  BuildVersionInfo: kr=0x%08x outSize=%zu\n", kr, outSize);
    if (kr == KERN_SUCCESS && outSize > 0) {
        printf("  version: %.32s\n", bvi_out.buildVersionStr);
        printf("  field_0=%u field_1=%u\n", bvi_out.field_0, bvi_out.field_1);
    }
}

/* Test with various struct sizes to find what the kernel accepts */
static void test_struct_sizes(io_connect_t conn, uint32_t sel) {
    printf("\n--- Struct size sensitivity (sel %u) ---\n", sel);

    uint32_t sizes[] = {0, 4, 8, 16, 32, 64, 128, 192, 256, 512, 1024,
                        2048, 2640, 2641, 3096, 4096, 5928, 6848, 8192};

    for (int i = 0; i < sizeof(sizes)/sizeof(sizes[0]); i++) {
        uint8_t *buf = calloc(1, sizes[i] > 0 ? sizes[i] : 1);
        uint8_t *outBuf = calloc(1, sizes[i] > 0 ? sizes[i] : 1);
        size_t outSize = sizes[i];

        kern_return_t kr = IOConnectCallMethod(
            conn, sel,
            NULL, 0,
            sizes[i] > 0 ? buf : NULL, sizes[i],
            NULL, NULL,
            sizes[i] > 0 ? outBuf : NULL, sizes[i] > 0 ? &outSize : NULL);

        printf("  size %5u: kr=0x%08x", sizes[i], kr);
        if (kr == KERN_SUCCESS && outSize > 0) {
            /* Check if any output bytes are non-zero */
            int nonzero = 0;
            for (size_t j = 0; j < outSize; j++) {
                if (outBuf[j]) { nonzero++; }
            }
            printf(" outSize=%zu nonzero=%d", outSize, nonzero);
        }
        printf("\n");

        free(buf);
        free(outBuf);
    }
}

int main(int argc, char **argv) {
    printf("=== ANE VirtANEModel Struct Probe ===\n");
    printf("sizeof(VirtANEModel) = %zu (expected 2640)\n\n", sizeof(VirtANEModel));

    /* Open DirectPath client */
    io_connect_t conn = 0;
    for (int i = 0; kANEServiceNames[i]; i++) {
        conn = open_ane_directpath(kANEServiceNames[i]);
        if (conn) break;
    }

    if (!conn) {
        fprintf(stderr, "Failed to open any ANE DirectPath client\n");
        return 1;
    }

    /* Create test IOSurfaces */
    IOSurfaceRef inputSurf = create_test_surface(224, 224, 2);
    IOSurfaceRef outputSurf = create_test_surface(1, 1000, 4);
    if (!inputSurf || !outputSurf) {
        fprintf(stderr, "Failed to create test IOSurfaces\n");
        IOServiceClose(conn);
        return 1;
    }
    printf("[+] Created input IOSurface ID=%u, output IOSurface ID=%u\n\n",
        IOSurfaceGetID(inputSurf), IOSurfaceGetID(outputSurf));

    int target_sel = -1;
    if (argc > 1) {
        target_sel = atoi(argv[1]);
    }

    if (target_sel >= 0) {
        /* Test specific selector */
        printf("--- Testing selector %d ---\n", target_sel);
        test_selector_no_struct(conn, target_sel);
        test_selector_zeroed(conn, target_sel);
        test_selector_with_surface(conn, target_sel, inputSurf, outputSurf);
        test_selector_output_only(conn, target_sel);
        test_struct_sizes(conn, target_sel);
    } else {
        /* Test all known selectors */
        uint32_t known_sels[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13,
                                 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25};

        printf("--- Phase 1: No-struct test (sel 0-25) ---\n");
        for (int i = 0; i < sizeof(known_sels)/sizeof(known_sels[0]); i++) {
            test_selector_no_struct(conn, known_sels[i]);
        }

        printf("\n--- Phase 2: Zeroed VirtANEModel (sel 0-25) ---\n");
        for (int i = 0; i < sizeof(known_sels)/sizeof(known_sels[0]); i++) {
            test_selector_zeroed(conn, known_sels[i]);
        }

        printf("\n--- Phase 3: VirtANEModel with IOSurface IDs (sel 0-25) ---\n");
        for (int i = 0; i < sizeof(known_sels)/sizeof(known_sels[0]); i++) {
            test_selector_with_surface(conn, known_sels[i], inputSurf, outputSurf);
        }

        printf("\n--- Phase 4: Output-only (sel 0-25) ---\n");
        for (int i = 0; i < sizeof(known_sels)/sizeof(known_sels[0]); i++) {
            test_selector_output_only(conn, known_sels[i]);
        }

        /* Special tests */
        test_build_version_info(conn);
        test_struct_sizes(conn, 0);
        test_struct_sizes(conn, 3);
        test_struct_sizes(conn, 11);
        test_struct_sizes(conn, 13);
    }

    /* Cleanup */
    CFRelease(inputSurf);
    CFRelease(outputSurf);
    IOServiceClose(conn);

    printf("\n[+] Done\n");
    return 0;
}
