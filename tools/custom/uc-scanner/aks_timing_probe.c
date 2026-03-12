/*
 * aks_timing_probe.c — AppleKeyStore selector 1 timing oracle investigation
 *
 * Sel 1 (getKeyBagInfo) showed a 5828us outlier (40x normal) during fuzzing.
 * This tool systematically sweeps scalar values to identify which inputs
 * trigger slow paths (potential SEP communication / timing oracle).
 *
 * Authorized security research tool for MacBook Neo (A18 Pro).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <IOKit/IOKitLib.h>

static mach_timebase_info_data_t g_timebase;

static uint64_t ns_elapsed(uint64_t start, uint64_t end) {
    return (end - start) * g_timebase.numer / g_timebase.denom;
}

static io_connect_t open_aks(void) {
    CFMutableDictionaryRef match = IOServiceMatching("AppleKeyStore");
    if (!match) return 0;
    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) return 0;
    io_service_t service = IOIteratorNext(iter);
    IOObjectRelease(iter);
    if (!service) return 0;
    io_connect_t conn = 0;
    kr = IOServiceOpen(service, mach_task_self(), 0, &conn);
    IOObjectRelease(service);
    return (kr == KERN_SUCCESS) ? conn : 0;
}

/* Call sel with given scalars and measure time in nanoseconds */
static uint64_t timed_call(io_connect_t conn, uint32_t sel,
                           uint64_t *scalars, uint32_t sc_count,
                           void *struct_in, size_t struct_in_size,
                           kern_return_t *ret) {
    uint64_t sout[16];
    uint32_t sout_cnt = 16;
    uint8_t struct_out[4096];
    size_t struct_out_size = 4096;

    uint64_t start = mach_absolute_time();
    *ret = IOConnectCallMethod(conn, sel,
        scalars, sc_count, struct_in, struct_in_size,
        sout, &sout_cnt, struct_out, &struct_out_size);
    uint64_t end = mach_absolute_time();

    return ns_elapsed(start, end);
}

/* Test 1: Sweep scalar[0] for sel 1 to find slow values */
static void sweep_sel1_scalar0(io_connect_t conn) {
    printf("=== Sweep sel 1, scalar[0] = 0..1000 ===\n");

    uint64_t threshold_ns = 500000; /* 500us = report if >500us (normal is ~200us) */
    int slow_count = 0;

    for (uint64_t val = 0; val <= 1000 && slow_count < 50; val++) {
        uint64_t scalars[1] = { val };
        kern_return_t ret;
        uint64_t ns = timed_call(conn, 1, scalars, 1, NULL, 0, &ret);

        if (ns > threshold_ns) {
            printf("  SLOW: scalar[0]=%llu  time=%llu us  ret=0x%08x\n",
                   val, ns / 1000, ret);
            slow_count++;
        }
    }
    printf("  Found %d slow calls (>%llu us) in range 0-1000\n",
           slow_count, threshold_ns / 1000);
}

/* Test 2: Sweep sel 1 with 4 scalars (matches the fuzzing outlier config) */
static void sweep_sel1_4scalars(io_connect_t conn) {
    printf("\n=== Sweep sel 1, 4 scalars ===\n");

    uint64_t threshold_ns = 500000;
    int slow_count = 0;

    /* Test specific patterns */
    struct {
        uint64_t s[4];
        const char *desc;
    } tests[] = {
        { {0, 0, 0, 0}, "all-zero" },
        { {1, 0, 0, 0}, "s0=1" },
        { {0, 1, 0, 0}, "s1=1" },
        { {0, 0, 1, 0}, "s2=1" },
        { {0, 0, 0, 1}, "s3=1" },
        { {0xFFFFFFFF, 0, 0, 0}, "s0=max32" },
        { {0xFFFFFFFFFFFFFFFF, 0, 0, 0}, "s0=max64" },
        { {1, 1, 1, 1}, "all-ones" },
        { {2, 0, 0, 0}, "s0=2 (system keybag?)" },
        { {3, 0, 0, 0}, "s0=3" },
        { {0xFF, 0, 0, 0}, "s0=0xFF" },
        { {0x100, 0, 0, 0}, "s0=0x100" },
        { {0x1000, 0, 0, 0}, "s0=0x1000" },
        /* Keybag handle candidates */
        { {0x12345678, 0, 0, 0}, "s0=fake_handle" },
        /* Try UID-like values */
        { {501, 0, 0, 0}, "s0=501 (user UID)" },
        { {0, 501, 0, 0}, "s1=501 (user UID)" },
        { {0, 0, 501, 0}, "s2=501 (user UID)" },
    };

    for (size_t i = 0; i < sizeof(tests)/sizeof(tests[0]); i++) {
        kern_return_t ret;
        /* Run 3 times to get stable measurement */
        uint64_t total_ns = 0;
        uint64_t max_ns = 0;
        for (int r = 0; r < 3; r++) {
            uint64_t ns = timed_call(conn, 1, tests[i].s, 4, NULL, 0, &ret);
            total_ns += ns;
            if (ns > max_ns) max_ns = ns;
        }
        uint64_t avg_ns = total_ns / 3;

        if (max_ns > threshold_ns) {
            printf("  SLOW: [%s] avg=%llu us max=%llu us ret=0x%08x\n",
                   tests[i].desc, avg_ns / 1000, max_ns / 1000, ret);
            slow_count++;
        } else {
            printf("  norm: [%s] avg=%llu us max=%llu us ret=0x%08x\n",
                   tests[i].desc, avg_ns / 1000, max_ns / 1000, ret);
        }
    }
}

/* Test 3: Sweep sel 1 with struct input (the outlier had 256-byte struct) */
static void sweep_sel1_with_struct(io_connect_t conn) {
    printf("\n=== Sweep sel 1, 4 scalars + struct ===\n");

    uint64_t threshold_ns = 500000;
    int slow_count = 0;
    uint8_t buf[256];

    /* Test various struct contents */
    struct {
        uint8_t fill;
        size_t size;
        const char *desc;
    } struct_tests[] = {
        { 0x00, 256, "zeros-256" },
        { 0xFF, 256, "0xFF-256" },
        { 0x41, 256, "0x41-256" },
        { 0x00, 128, "zeros-128" },
        { 0x00, 64, "zeros-64" },
        { 0x00, 32, "zeros-32" },
        { 0x00, 16, "zeros-16" },
        { 0x00, 8, "zeros-8" },
        { 0x00, 4, "zeros-4" },
    };

    for (size_t i = 0; i < sizeof(struct_tests)/sizeof(struct_tests[0]); i++) {
        memset(buf, struct_tests[i].fill, sizeof(buf));
        uint64_t scalars[4] = {0, 0, 0, 0};
        kern_return_t ret;

        uint64_t total_ns = 0;
        uint64_t max_ns = 0;
        for (int r = 0; r < 5; r++) {
            uint64_t ns = timed_call(conn, 1, scalars, 4,
                                     buf, struct_tests[i].size, &ret);
            total_ns += ns;
            if (ns > max_ns) max_ns = ns;
        }
        uint64_t avg_ns = total_ns / 5;

        const char *tag = (max_ns > threshold_ns) ? "SLOW" : "norm";
        printf("  %s: [%s] avg=%llu us max=%llu us ret=0x%08x\n",
               tag, struct_tests[i].desc, avg_ns / 1000, max_ns / 1000, ret);
        if (max_ns > threshold_ns) slow_count++;
    }

    /* Now try with random data, many iterations */
    printf("\n  Random struct sweep (100 iterations):\n");
    uint64_t min_ns = UINT64_MAX, max_ns_all = 0, total = 0;
    for (int i = 0; i < 100; i++) {
        arc4random_buf(buf, 256);
        uint64_t scalars[4];
        arc4random_buf(scalars, sizeof(scalars));
        kern_return_t ret;
        uint64_t ns = timed_call(conn, 1, scalars, 4, buf, 256, &ret);
        total += ns;
        if (ns < min_ns) min_ns = ns;
        if (ns > max_ns_all) {
            max_ns_all = ns;
            if (ns > threshold_ns) {
                printf("    OUTLIER iter=%d time=%llu us s0=0x%llx s1=0x%llx s2=0x%llx s3=0x%llx ret=0x%08x\n",
                       i, ns / 1000, scalars[0], scalars[1], scalars[2], scalars[3], ret);
            }
        }
    }
    printf("  Random sweep: min=%llu us avg=%llu us max=%llu us\n",
           min_ns / 1000, (total / 100) / 1000, max_ns_all / 1000);
}

/* Test 4: Baseline timing for sel 0, 1, 16 comparison */
static void baseline_timing(io_connect_t conn) {
    printf("\n=== Baseline Timing (10 calls each, no args) ===\n");

    uint32_t sels[] = {0, 1, 16};
    for (size_t s = 0; s < sizeof(sels)/sizeof(sels[0]); s++) {
        uint64_t min_ns = UINT64_MAX, max_ns = 0, total = 0;
        kern_return_t last_ret;
        for (int i = 0; i < 10; i++) {
            uint64_t ns = timed_call(conn, sels[s], NULL, 0, NULL, 0, &last_ret);
            total += ns;
            if (ns < min_ns) min_ns = ns;
            if (ns > max_ns) max_ns = ns;
        }
        printf("  sel %2u: min=%5llu us avg=%5llu us max=%5llu us ret=0x%08x\n",
               sels[s], min_ns / 1000, (total / 10) / 1000, max_ns / 1000, last_ret);
    }
}

int main(void) {
    mach_timebase_info(&g_timebase);

    printf("=== AppleKeyStore Timing Oracle Probe ===\n");
    printf("PID: %d, UID: %d\n\n", getpid(), getuid());

    io_connect_t conn = open_aks();
    if (!conn) {
        printf("FATAL: Cannot open AppleKeyStore\n");
        return 1;
    }
    printf("Opened AppleKeyStore connection: 0x%x\n\n", conn);

    baseline_timing(conn);
    sweep_sel1_scalar0(conn);
    sweep_sel1_4scalars(conn);
    sweep_sel1_with_struct(conn);

    IOServiceClose(conn);
    printf("\n=== Done ===\n");
    return 0;
}
