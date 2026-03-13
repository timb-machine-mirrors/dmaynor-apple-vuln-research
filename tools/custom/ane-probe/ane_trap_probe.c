/*
 * ane_trap_probe.c — ANE DirectPath IOConnectTrap probe
 *
 * IOConnectTrap0-6 ALL return SUCCESS on H11ANEInDirectPathClient!
 * This is a separate fast-path interface distinct from externalMethod.
 * Traps pass raw integer arguments directly to kernel functions.
 *
 * This probe systematically tests:
 * 1. All trap indices 0-31 with IOConnectTrap0
 * 2. Traps with various argument patterns (IOConnectTrap1-6)
 * 3. Trap timing analysis for side-channel detection
 * 4. IOSurface handles as trap arguments
 *
 * WARNING: Traps are raw kernel calls with minimal validation.
 * Arguments are passed directly. Use caution.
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
        case kIOReturnNoResources:     return "NoResources";
        case kIOReturnBusy:            return "Busy";
        case kIOReturnInternalError:   return "InternalError";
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
    if (kr != KERN_SUCCESS) return IO_OBJECT_NULL;
    return conn;
}

/* IOConnectTrap wrappers — these use io_connect_method_t under the hood
 * Note: IOConnectTrap0-6 are declared in IOKitLib.h but may
 * not be in all SDK versions. Use direct mach trap calls as fallback. */

/* ===================================================================
 * 1. Scan trap indices 0-31 with IOConnectTrap0 (no extra args)
 * =================================================================== */
static void scan_traps_basic(io_connect_t conn, const char *name) {
    printf("\n=== IOConnectTrap0 Scan (indices 0-31): %s ===\n", name);

    for (uint32_t idx = 0; idx < 32; idx++) {
        struct timespec t0, t1;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        kern_return_t kr = IOConnectTrap0(conn, idx);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        double t = elapsed_us(&t0, &t1);

        printf("  trap[%2u]: %s (%.0fus)\n", idx, err_name(kr), t);
    }
}

/* ===================================================================
 * 2. Probe trap with 1 argument — various values
 * =================================================================== */
static void probe_trap_with_args(io_connect_t conn, const char *name) {
    printf("\n=== IOConnectTrap1-6 Probe: %s ===\n", name);

    /* IOConnectTrap1(conn, index, p1) */
    printf("\n  --- IOConnectTrap1 (1 arg) ---\n");
    for (uint32_t idx = 0; idx < 8; idx++) {
        uintptr_t test_args[] = {0, 1, 0xFFFFFFFF, 0xDEADBEEF, 0x41414141};
        for (int a = 0; a < 5; a++) {
            struct timespec t0, t1;
            clock_gettime(CLOCK_MONOTONIC, &t0);
            kern_return_t kr = IOConnectTrap1(conn, idx, test_args[a]);
            clock_gettime(CLOCK_MONOTONIC, &t1);

            if (kr != kIOReturnSuccess || test_args[a] == 0) {
                printf("  trap[%u](0x%lx): %s (%.0fus)\n",
                       idx, test_args[a], err_name(kr), elapsed_us(&t0, &t1));
            }
        }
    }

    /* IOConnectTrap2(conn, index, p1, p2) */
    printf("\n  --- IOConnectTrap2 (2 args) ---\n");
    for (uint32_t idx = 0; idx < 8; idx++) {
        struct timespec t0, t1;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        kern_return_t kr = IOConnectTrap2(conn, idx, 0, 0);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        printf("  trap[%u](0,0): %s (%.0fus)\n", idx, err_name(kr), elapsed_us(&t0, &t1));

        clock_gettime(CLOCK_MONOTONIC, &t0);
        kr = IOConnectTrap2(conn, idx, 1, 1);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        if (kr != kIOReturnSuccess) {
            printf("  trap[%u](1,1): %s (%.0fus)\n", idx, err_name(kr), elapsed_us(&t0, &t1));
        }
    }

    /* IOConnectTrap3-6 */
    printf("\n  --- IOConnectTrap3-6 (3-6 args, trap[0] only) ---\n");
    {
        struct timespec t0, t1;

        clock_gettime(CLOCK_MONOTONIC, &t0);
        kern_return_t kr = IOConnectTrap3(conn, 0, 0, 0, 0);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        printf("  trap3[0](0,0,0): %s (%.0fus)\n", err_name(kr), elapsed_us(&t0, &t1));

        clock_gettime(CLOCK_MONOTONIC, &t0);
        kr = IOConnectTrap4(conn, 0, 0, 0, 0, 0);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        printf("  trap4[0](0,0,0,0): %s (%.0fus)\n", err_name(kr), elapsed_us(&t0, &t1));

        clock_gettime(CLOCK_MONOTONIC, &t0);
        kr = IOConnectTrap5(conn, 0, 0, 0, 0, 0, 0);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        printf("  trap5[0](0,0,0,0,0): %s (%.0fus)\n", err_name(kr), elapsed_us(&t0, &t1));

        clock_gettime(CLOCK_MONOTONIC, &t0);
        kr = IOConnectTrap6(conn, 0, 0, 0, 0, 0, 0, 0);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        printf("  trap6[0](0,0,0,0,0,0): %s (%.0fus)\n", err_name(kr), elapsed_us(&t0, &t1));
    }
}

/* ===================================================================
 * 3. Timing analysis — repeated trap calls
 * =================================================================== */
static void trap_timing(io_connect_t conn, const char *name) {
    printf("\n=== Trap Timing Analysis: %s ===\n", name);
    printf("  10 iterations per trap, looking for timing variations\n\n");

    for (uint32_t idx = 0; idx < 8; idx++) {
        double times[10];
        for (int i = 0; i < 10; i++) {
            struct timespec t0, t1;
            clock_gettime(CLOCK_MONOTONIC, &t0);
            IOConnectTrap0(conn, idx);
            clock_gettime(CLOCK_MONOTONIC, &t1);
            times[i] = elapsed_us(&t0, &t1);
        }

        double min_t = 1e9, max_t = 0, avg_t = 0;
        for (int i = 0; i < 10; i++) {
            if (times[i] < min_t) min_t = times[i];
            if (times[i] > max_t) max_t = times[i];
            avg_t += times[i];
        }
        avg_t /= 10;

        printf("  trap[%u]: avg=%.1fus min=%.1fus max=%.1fus spread=%.1fx\n",
               idx, avg_t, min_t, max_t, max_t / (min_t > 0 ? min_t : 1));
    }
}

/* ===================================================================
 * 4. Test traps with IOSurface arguments
 * =================================================================== */
static void trap_with_iosurface(io_connect_t conn) {
    printf("\n=== Trap with IOSurface Args ===\n");

    /* Create a test IOSurface */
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
    printf("  IOSurface: id=%u port=0x%x\n", surf_id, port);

    /* Try IOSurface ID and mach port as trap arguments */
    printf("\n  trap with IOSurface ID:\n");
    for (uint32_t idx = 0; idx < 8; idx++) {
        kern_return_t kr = IOConnectTrap1(conn, idx, surf_id);
        if (kr != kIOReturnSuccess) {
            printf("    trap[%u](id=%u): %s\n", idx, surf_id, err_name(kr));
        } else {
            printf("    trap[%u](id=%u): SUCCESS\n", idx, surf_id);
        }
    }

    printf("  trap with mach port:\n");
    for (uint32_t idx = 0; idx < 8; idx++) {
        kern_return_t kr = IOConnectTrap1(conn, idx, port);
        if (kr != kIOReturnSuccess) {
            printf("    trap[%u](port=0x%x): %s\n", idx, port, err_name(kr));
        } else {
            printf("    trap[%u](port=0x%x): SUCCESS\n", idx, port);
        }
    }

    /* Two args: (surf_id, size) */
    printf("  trap2 with (id, size):\n");
    for (uint32_t idx = 0; idx < 4; idx++) {
        kern_return_t kr = IOConnectTrap2(conn, idx, surf_id, 16384);
        printf("    trap[%u](id=%u, size=16384): %s\n", idx, surf_id, err_name(kr));
    }

    mach_port_deallocate(mach_task_self(), port);
    CFRelease(surface);
}

/* ===================================================================
 * 5. High trap indices — how far do they go?
 * =================================================================== */
static void scan_high_traps(io_connect_t conn, const char *name) {
    printf("\n=== High Trap Index Scan: %s ===\n", name);

    kern_return_t last_kr = kIOReturnSuccess;
    uint32_t transition_idx = 0;

    for (uint32_t idx = 0; idx < 256; idx++) {
        kern_return_t kr = IOConnectTrap0(conn, idx);
        if (kr != last_kr) {
            printf("  trap[%u]: %s → %s (transition)\n", idx, err_name(last_kr), err_name(kr));
            last_kr = kr;
            transition_idx = idx;
        }
    }

    if (last_kr == kIOReturnSuccess) {
        printf("  All 256 trap indices return SUCCESS\n");
    } else {
        printf("  Traps return SUCCESS up to index %u\n", transition_idx - 1);
    }
}

int main(void) {
    printf("ANE IOConnectTrap Probe — A18 Pro (t8140)\n");
    printf("==========================================\n");

    io_connect_t h11 = open_ane_direct("H11ANEIn", 1);
    if (!h11) { printf("FATAL: Cannot open H11ANEInDirectPathClient\n"); return 1; }
    printf("✓ H11ANEInDirectPathClient opened\n");

    io_connect_t lb = open_ane_direct("H1xANELoadBalancer", 1);
    if (lb) printf("✓ H1xANELoadBalancerDirectPathClient opened\n");

    /* H11ANEIn tests */
    printf("\n========== H11ANEInDirectPathClient ==========\n");
    scan_traps_basic(h11, "H11ANEIn");
    scan_high_traps(h11, "H11ANEIn");
    probe_trap_with_args(h11, "H11ANEIn");
    trap_timing(h11, "H11ANEIn");
    trap_with_iosurface(h11);

    /* Load balancer tests */
    if (lb) {
        printf("\n========== H1xANELoadBalancerDirectPathClient ==========\n");
        scan_traps_basic(lb, "H1xANELoadBalancer");
        scan_high_traps(lb, "H1xANELoadBalancer");
        probe_trap_with_args(lb, "H1xANELoadBalancer");
        trap_timing(lb, "H1xANELoadBalancer");
    }

    IOServiceClose(h11);
    if (lb) IOServiceClose(lb);

    printf("\n=== Trap probe complete ===\n");
    return 0;
}
