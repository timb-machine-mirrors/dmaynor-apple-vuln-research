/*
 * ane_deep_probe.c — Deep probing of ANE DirectPath UserClient selectors
 *
 * Focuses on:
 * 1. Selector 0 — what does it need? (BadArg with no args)
 * 2. Selector 1 — succeeds with no args, what does it return/do?
 * 3. Higher selectors — systematic struct probing with VirtANEModel sizes
 * 4. Timing analysis across all selectors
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
        case kIOReturnTimeout:         return "Timeout";
        case kIOReturnAborted:         return "Aborted";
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

static double elapsed_us(struct timespec *s, struct timespec *e) {
    return (e->tv_sec - s->tv_sec) * 1e6 + (e->tv_nsec - s->tv_nsec) / 1e3;
}

static io_connect_t open_ane_direct(const char *class_name, uint32_t type) {
    CFMutableDictionaryRef match = IOServiceMatching(class_name);
    if (!match) return IO_OBJECT_NULL;
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
    if (!svc) return IO_OBJECT_NULL;
    io_connect_t conn = IO_OBJECT_NULL;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
    IOObjectRelease(svc);
    if (kr != KERN_SUCCESS) {
        printf("  IOServiceOpen(%s, type=%u) failed: %s\n", class_name, type, err_name(kr));
        return IO_OBJECT_NULL;
    }
    return conn;
}

/* ===================================================================
 * 1. Deep probe selector 0 — try various input combinations
 * =================================================================== */
static void probe_sel0(io_connect_t conn) {
    printf("\n=== Deep Probe: Selector 0 ===\n");

    struct {
        const char *desc;
        uint32_t scalar_cnt;
        uint64_t scalars[16];
        size_t struct_size;
        uint32_t scalar_out_cnt;
        size_t struct_out_size;
    } combos[] = {
        {"no args",                    0, {0},    0,    0,   0},
        {"1 scalar(0)",                1, {0},    0,    0,   0},
        {"1 scalar(1)",                1, {1},    0,    0,   0},
        {"2 scalars(0,0)",             2, {0,0},  0,    0,   0},
        {"3 scalars(0,0,0)",           3, {0,0,0},0,    0,   0},
        {"16 scalars",                 16,{0},    0,    0,   0},
        {"struct 8B",                  0, {0},    8,    0,   0},
        {"struct 16B",                 0, {0},    16,   0,   0},
        {"struct 32B",                 0, {0},    32,   0,   0},
        {"struct 64B",                 0, {0},    64,   0,   0},
        {"struct 128B",                0, {0},    128,  0,   0},
        {"struct 256B",                0, {0},    256,  0,   0},
        {"struct 512B",                0, {0},    512,  0,   0},
        {"struct 1024B",               0, {0},    1024, 0,   0},
        {"struct 2048B",               0, {0},    2048, 0,   0},
        {"struct 4096B",               0, {0},    4096, 0,   0},
        {"1 scalar + struct 64B",      1, {0},    64,   0,   0},
        {"1 scalar + struct 128B",     1, {0},    128,  0,   0},
        {"1 scalar + struct 256B",     1, {0},    256,  0,   0},
        {"1 scalar(1) + struct 64B",   1, {1},    64,   0,   0},
        {"2 scalars + struct 128B",    2, {0,0},  128,  0,   0},
        {"out: 16 scalars",            0, {0},    0,    16,  0},
        {"out: struct 4096B",          0, {0},    0,    0,   4096},
        {"out: 1 scalar + struct",     0, {0},    0,    1,   256},
    };
    int n = sizeof(combos) / sizeof(combos[0]);

    uint8_t struct_buf[4096];
    memset(struct_buf, 0, sizeof(struct_buf));

    for (int i = 0; i < n; i++) {
        uint64_t out_scalars[16] = {0};
        uint8_t out_buf[4096] = {0};
        uint32_t sout = combos[i].scalar_out_cnt;
        size_t bout = combos[i].struct_out_size;

        struct timespec t0, t1;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        kern_return_t kr = IOConnectCallMethod(conn, 0,
            combos[i].scalar_cnt ? combos[i].scalars : NULL, combos[i].scalar_cnt,
            combos[i].struct_size ? struct_buf : NULL, combos[i].struct_size,
            sout ? out_scalars : NULL, sout ? &sout : NULL,
            bout ? out_buf : NULL, bout ? &bout : NULL);
        clock_gettime(CLOCK_MONOTONIC, &t1);

        printf("  sel 0 %-30s → %-14s (%.0fus)", combos[i].desc, err_name(kr), elapsed_us(&t0, &t1));

        /* Check if any output was returned */
        if (kr == kIOReturnSuccess) {
            if (sout > 0) {
                printf(" scalar_out[%u]:", sout);
                for (uint32_t j = 0; j < sout; j++) printf(" 0x%llx", out_scalars[j]);
            }
            if (bout > 0) printf(" struct_out_size=%zu", bout);
        }
        printf("\n");
    }
}

/* ===================================================================
 * 2. Deep probe selector 1 — what does SUCCESS do?
 * =================================================================== */
static void probe_sel1(io_connect_t conn) {
    printf("\n=== Deep Probe: Selector 1 (succeeds with no args) ===\n");

    /* Try getting output */
    uint64_t out_scalars[16] = {0};
    uint32_t out_cnt = 16;
    uint8_t out_buf[4096] = {0};
    size_t out_size = sizeof(out_buf);

    /* Test 1: no args, collect scalar output */
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    kern_return_t kr = IOConnectCallMethod(conn, 1,
        NULL, 0, NULL, 0,
        out_scalars, &out_cnt, NULL, NULL);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    printf("  scalar out:  %s (%.0fus) cnt=%u", err_name(kr), elapsed_us(&t0, &t1), out_cnt);
    if (kr == kIOReturnSuccess && out_cnt > 0) {
        printf(" values:");
        for (uint32_t i = 0; i < out_cnt; i++) printf(" 0x%llx", out_scalars[i]);
    }
    printf("\n");

    /* Test 2: no args, collect struct output */
    out_size = sizeof(out_buf);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    kr = IOConnectCallMethod(conn, 1,
        NULL, 0, NULL, 0,
        NULL, NULL, out_buf, &out_size);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    printf("  struct out:  %s (%.0fus) size=%zu", err_name(kr), elapsed_us(&t0, &t1), out_size);
    if (kr == kIOReturnSuccess && out_size > 0) {
        printf(" hex:");
        for (size_t i = 0; i < (out_size > 64 ? 64 : out_size); i++)
            printf(" %02x", out_buf[i]);
        if (out_size > 64) printf("...");
    }
    printf("\n");

    /* Test 3: both scalar and struct output */
    out_cnt = 16;
    out_size = sizeof(out_buf);
    memset(out_scalars, 0, sizeof(out_scalars));
    memset(out_buf, 0, sizeof(out_buf));
    clock_gettime(CLOCK_MONOTONIC, &t0);
    kr = IOConnectCallMethod(conn, 1,
        NULL, 0, NULL, 0,
        out_scalars, &out_cnt, out_buf, &out_size);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    printf("  both out:    %s (%.0fus) scalars=%u struct=%zu\n", err_name(kr), elapsed_us(&t0, &t1), out_cnt, out_size);

    /* Test 4: call it multiple times — does it do something stateful? */
    printf("  Repeated calls:\n");
    for (int i = 0; i < 5; i++) {
        clock_gettime(CLOCK_MONOTONIC, &t0);
        kr = IOConnectCallMethod(conn, 1, NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        printf("    call %d: %s (%.0fus)\n", i+1, err_name(kr), elapsed_us(&t0, &t1));
    }

    /* Test 5: with 1 scalar input */
    for (uint64_t v = 0; v < 5; v++) {
        clock_gettime(CLOCK_MONOTONIC, &t0);
        kr = IOConnectCallMethod(conn, 1, &v, 1, NULL, 0, NULL, NULL, NULL, NULL);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        printf("  scalar(%llu): %s (%.0fus)\n", v, err_name(kr), elapsed_us(&t0, &t1));
    }
}

/* ===================================================================
 * 3. Scan all selectors with IOSurface mach port in scalar[0]
 * =================================================================== */
static void probe_with_iosurface(io_connect_t conn) {
    printf("\n=== Probe: Selectors with IOSurface Mach Port ===\n");

    /* Create a small IOSurface */
    CFMutableDictionaryRef props = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    int w = 64, h = 64, bpe = 4, bpr = 256;
    CFNumberRef wn = CFNumberCreate(NULL, kCFNumberIntType, &w);
    CFNumberRef hn = CFNumberCreate(NULL, kCFNumberIntType, &h);
    CFNumberRef bn = CFNumberCreate(NULL, kCFNumberIntType, &bpe);
    CFNumberRef rn = CFNumberCreate(NULL, kCFNumberIntType, &bpr);
    CFDictionarySetValue(props, kIOSurfaceWidth, wn);
    CFDictionarySetValue(props, kIOSurfaceHeight, hn);
    CFDictionarySetValue(props, kIOSurfaceBytesPerElement, bn);
    CFDictionarySetValue(props, kIOSurfaceBytesPerRow, rn);

    IOSurfaceRef surface = IOSurfaceCreate(props);
    CFRelease(wn); CFRelease(hn); CFRelease(bn); CFRelease(rn); CFRelease(props);

    if (!surface) {
        printf("  Failed to create IOSurface\n");
        return;
    }

    mach_port_t port = IOSurfaceCreateMachPort(surface);
    uint32_t surf_id = IOSurfaceGetID(surface);
    printf("  IOSurface id=%u, mach_port=0x%x, alloc=%zu\n",
           surf_id, port, IOSurfaceGetAllocSize(surface));

    /* Try passing the mach port as scalar to various selectors */
    uint64_t scalar_vals[] = {port, surf_id, (uint64_t)surface};
    const char *scalar_names[] = {"mach_port", "surface_id", "surface_ptr"};

    for (int sv = 0; sv < 3; sv++) {
        printf("\n  --- %s=0x%llx ---\n", scalar_names[sv], scalar_vals[sv]);
        for (uint32_t sel = 0; sel < 32; sel++) {
            uint64_t s_in = scalar_vals[sv];
            kern_return_t kr = IOConnectCallMethod(conn, sel,
                &s_in, 1, NULL, 0, NULL, NULL, NULL, NULL);

            /* Only print non-BadArg results (i.e., something different happened) */
            if (kr != kIOReturnBadArgument) {
                printf("    sel %2u + %s → %s\n", sel, scalar_names[sv], err_name(kr));
            }
        }
    }

    /* Also try struct input with IOSurface ID embedded */
    printf("\n  --- struct with embedded IOSurface ID ---\n");
    for (uint32_t sel = 0; sel < 32; sel++) {
        /* Build a struct with the surface ID at various offsets */
        uint8_t buf[256];
        memset(buf, 0, sizeof(buf));
        *(uint32_t *)(buf + 0) = surf_id;
        *(uint32_t *)(buf + 4) = 1; /* count? */

        kern_return_t kr = IOConnectCallMethod(conn, sel,
            NULL, 0, buf, 256, NULL, NULL, NULL, NULL);

        if (kr != kIOReturnBadArgument) {
            printf("    sel %2u + struct256 → %s\n", sel, err_name(kr));
        }
    }

    mach_port_deallocate(mach_task_self(), port);
    CFRelease(surface);
}

/* ===================================================================
 * 4. Timing analysis — look for outliers
 * =================================================================== */
static void timing_analysis(io_connect_t conn, int max_sel) {
    printf("\n=== Timing Analysis (sel 0-%d, 3 calls each) ===\n", max_sel - 1);

    double *avg_times = calloc(max_sel, sizeof(double));
    double *max_times = calloc(max_sel, sizeof(double));
    int outlier_count = 0;

    for (int sel = 0; sel < max_sel; sel++) {
        double total = 0;
        double max_t = 0;
        for (int r = 0; r < 3; r++) {
            struct timespec t0, t1;
            clock_gettime(CLOCK_MONOTONIC, &t0);
            IOConnectCallMethod(conn, sel, NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
            clock_gettime(CLOCK_MONOTONIC, &t1);
            double t = elapsed_us(&t0, &t1);
            total += t;
            if (t > max_t) max_t = t;
        }
        avg_times[sel] = total / 3.0;
        max_times[sel] = max_t;
    }

    /* Calculate overall average */
    double grand_total = 0;
    for (int i = 0; i < max_sel; i++) grand_total += avg_times[i];
    double grand_avg = grand_total / max_sel;

    printf("  Grand average: %.1f us\n", grand_avg);
    printf("  Outliers (>5x average):\n");

    for (int i = 0; i < max_sel; i++) {
        if (avg_times[i] > grand_avg * 5) {
            printf("    sel %3d: avg=%.0fus max=%.0fus (%.1fx avg)\n",
                   i, avg_times[i], max_times[i], avg_times[i] / grand_avg);
            outlier_count++;
        }
    }
    if (outlier_count == 0) printf("    (none)\n");

    free(avg_times);
    free(max_times);
}

/* ===================================================================
 * 5. VirtANEModel struct sizes — probe with expected struct layouts
 * =================================================================== */
static void probe_virtane_structs(io_connect_t conn) {
    printf("\n=== Probe: VirtANEModel-sized structs ===\n");
    printf("  _ANEVirtualClient uses VirtANEModel struct with 32 in + 32 out IOSurfaces\n");
    printf("  Estimated struct size: ~1KB-2KB based on 64 IOSurface ptrs + metadata\n\n");

    /* Try various struct sizes that might match internal expectations */
    size_t sizes[] = {132, 256, 512, 768, 1024, 1280, 1536, 2048, 2560, 3072, 4096};
    int n = sizeof(sizes) / sizeof(sizes[0]);

    for (uint32_t sel = 0; sel < 20; sel++) {
        bool found_different = false;
        for (int i = 0; i < n; i++) {
            uint8_t buf[4096];
            memset(buf, 0, sizes[i]);

            kern_return_t kr = IOConnectCallMethod(conn, sel,
                NULL, 0, buf, sizes[i], NULL, NULL, NULL, NULL);

            /* Check if this size gives a different result than size=64 */
            kern_return_t ref_kr;
            {
                uint8_t ref[64] = {0};
                ref_kr = IOConnectCallMethod(conn, sel, NULL, 0, ref, 64, NULL, NULL, NULL, NULL);
            }

            if (kr != ref_kr) {
                if (!found_different) {
                    printf("  sel %2u: struct size matters!\n", sel);
                    found_different = true;
                }
                printf("    size=%4zu → %s (vs size=64 → %s)\n",
                       sizes[i], err_name(kr), err_name(ref_kr));
            }
        }
    }
}

int main(int argc, char **argv) {
    printf("ANE Deep Probe — A18 Pro (t8140)\n");
    printf("================================\n");

    /* Open H11ANEInDirectPathClient (type=1) */
    io_connect_t h11_conn = open_ane_direct("H11ANEIn", 1);
    if (!h11_conn) {
        printf("FATAL: Cannot open H11ANEInDirectPathClient\n");
        return 1;
    }
    printf("✓ H11ANEInDirectPathClient opened\n");

    /* Open H1xANELoadBalancerDirectPathClient (type=1) */
    io_connect_t lb_conn = open_ane_direct("H1xANELoadBalancer", 1);
    if (!lb_conn) {
        printf("WARNING: Cannot open H1xANELoadBalancerDirectPathClient\n");
    } else {
        printf("✓ H1xANELoadBalancerDirectPathClient opened\n");
    }

    printf("\n========== H11ANEInDirectPathClient ==========\n");

    /* 1. Deep probe sel 0 */
    probe_sel0(h11_conn);

    /* 2. Deep probe sel 1 */
    probe_sel1(h11_conn);

    /* 3. IOSurface-based probing */
    probe_with_iosurface(h11_conn);

    /* 4. Timing analysis */
    timing_analysis(h11_conn, 64);

    /* 5. VirtANEModel struct sizes */
    probe_virtane_structs(h11_conn);

    /* Also probe the load balancer sel 1 */
    if (lb_conn) {
        printf("\n========== H1xANELoadBalancerDirectPathClient ==========\n");
        probe_sel1(lb_conn);
        timing_analysis(lb_conn, 64);
    }

    /* Cleanup */
    IOServiceClose(h11_conn);
    if (lb_conn) IOServiceClose(lb_conn);

    printf("\n=== Deep probe complete ===\n");
    return 0;
}
