/*
 * ks_scalar_probe.c — AppleKeyStore scalar-gated selector analysis
 *
 * Probes AppleKeyStore selectors that change behavior when given scalar input.
 * Specifically targets sel 3,4,13,23,27,31,42,43,55,57,58,68 which switch from
 * BadArg (no args) to NotPrivileged (1 scalar) — indicating a privilege value check.
 *
 * For each selector, sweeps scalar[0] through interesting values to find what
 * value the privilege check expects, and tests multiple scalar counts.
 *
 * Usage:
 *   ./ks_scalar_probe              # Probe all scalar-gated selectors
 *   ./ks_scalar_probe --sel 3      # Probe only selector 3
 *
 * Authorized security research tool for MacBook Neo (A18 Pro).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <unistd.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOReturn.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>

#define MAX_SCALAR_IN  16
#define MAX_SCALAR_OUT 16
#define MAX_STRUCT_OUT 4096

/* Selectors known to be scalar-gated (from uc_scanner Phase 5.4) */
static const uint32_t scalar_gated_sels[] = {
    3, 4, 13, 23, 27, 31, 42, 43, 55, 57, 58, 68
};
#define NUM_SCALAR_GATED (sizeof(scalar_gated_sels) / sizeof(scalar_gated_sels[0]))

/* Interesting scalar values to test as privilege/key IDs */
static const uint64_t test_values[] = {
    /* Small integers (common privilege IDs) */
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10,
    11, 12, 13, 14, 15, 16, 17, 18, 19, 20,
    /* Powers of 2 */
    32, 64, 128, 256, 512, 1024, 2048, 4096,
    /* Common magic values */
    0x100, 0x200, 0x400, 0x800,
    0x1000, 0x2000, 0x4000, 0x8000,
    0x10000, 0x20000, 0x40000,
    /* UID-like values */
    0, 501, 502, 0xFFFFFFFF,
    /* Keychain-related */
    0x636b, /* 'ck' */
    0x6b62, /* 'kb' */
    0x73657030, /* 'sep0' */
    /* Selector-like values (might be op-type codes) */
    0x01, 0x02, 0x03, 0x04, 0x10, 0x20, 0x30, 0x40,
    /* Boundary values */
    (uint64_t)-1, (uint64_t)-2,
    0x7FFFFFFF, 0x80000000, 0xFFFFFFFF,
    0x7FFFFFFFFFFFFFFFULL, 0x8000000000000000ULL,
};
#define NUM_TEST_VALUES (sizeof(test_values) / sizeof(test_values[0]))

static const char *ioreturn_name(kern_return_t kr) {
    switch (kr) {
        case kIOReturnSuccess: return "SUCCESS";
        case kIOReturnBadArgument: return "BadArg";
        case kIOReturnNotPrivileged: return "NotPriv";
        case kIOReturnUnsupported: return "Unsupported";
        case kIOReturnExclusiveAccess: return "ExclAccess";
        case kIOReturnNotOpen: return "NotOpen";
        case kIOReturnError: return "Error";
        case 0xe00002e2: return "NoResources";
        default: return "?";
    }
}

typedef struct {
    uint32_t sel;
    int scalar_count;
    uint64_t scalar0;
    kern_return_t result;
    uint32_t scalar_out_cnt;
    size_t struct_out_size;
    bool differs_from_noarg;
} probe_result_t;

static io_connect_t open_keystore(void) {
    io_service_t service;
    io_connect_t conn = 0;
    io_iterator_t iter;

    CFMutableDictionaryRef match = IOServiceMatching("AppleKeyStore");
    if (!match) return 0;

    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) return 0;

    service = IOIteratorNext(iter);
    IOObjectRelease(iter);
    if (!service) return 0;

    kr = IOServiceOpen(service, mach_task_self(), 0, &conn);
    IOObjectRelease(service);
    if (kr != KERN_SUCCESS) {
        fprintf(stderr, "Failed to open AppleKeyStore: 0x%08x\n", kr);
        return 0;
    }
    return conn;
}

static kern_return_t call_method(io_connect_t conn, uint32_t sel,
                                  uint64_t *scalar_in, uint32_t scalar_in_cnt,
                                  uint64_t *scalar_out, uint32_t *scalar_out_cnt,
                                  uint8_t *struct_out, size_t *struct_out_size) {
    return IOConnectCallMethod(
        conn, sel,
        scalar_in_cnt > 0 ? scalar_in : NULL, scalar_in_cnt,
        NULL, 0,  /* no struct input */
        scalar_out, scalar_out_cnt,
        struct_out, struct_out_size
    );
}

int main(int argc, char **argv) {
    int specific_sel = -1;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--sel") == 0 && i + 1 < argc)
            specific_sel = atoi(argv[++i]);
    }

    io_connect_t conn = open_keystore();
    if (!conn) {
        fprintf(stderr, "Cannot open AppleKeyStore\n");
        return 1;
    }

    printf("=== AppleKeyStore Scalar-Gated Selector Analysis ===\n");
    printf("PID: %d, UID: %d\n\n", getpid(), getuid());

    /* First: baseline each selector with no args */
    printf("--- Baseline (no arguments) ---\n");
    for (size_t i = 0; i < NUM_SCALAR_GATED; i++) {
        uint32_t sel = scalar_gated_sels[i];
        if (specific_sel >= 0 && sel != (uint32_t)specific_sel) continue;

        uint64_t sout[MAX_SCALAR_OUT];
        uint32_t sout_cnt = MAX_SCALAR_OUT;
        uint8_t struct_out[MAX_STRUCT_OUT];
        size_t struct_out_size = MAX_STRUCT_OUT;

        kern_return_t kr = call_method(conn, sel, NULL, 0, sout, &sout_cnt, struct_out, &struct_out_size);
        printf("  sel=%3u: 0x%08x (%s)\n", sel, kr, ioreturn_name(kr));
    }

    /* Second: test with 1 scalar, sweeping values */
    printf("\n--- Single Scalar Sweep ---\n");
    for (size_t i = 0; i < NUM_SCALAR_GATED; i++) {
        uint32_t sel = scalar_gated_sels[i];
        if (specific_sel >= 0 && sel != (uint32_t)specific_sel) continue;

        printf("\nsel=%u:\n", sel);

        /* Get baseline result for comparison */
        uint64_t sout[MAX_SCALAR_OUT];
        uint32_t sout_cnt = MAX_SCALAR_OUT;
        uint8_t struct_out[MAX_STRUCT_OUT];
        size_t struct_out_size = MAX_STRUCT_OUT;
        uint64_t sin_baseline[1] = {0};
        kern_return_t baseline = call_method(conn, sel, sin_baseline, 1, sout, &sout_cnt, struct_out, &struct_out_size);

        int unique_results = 0;
        kern_return_t last_kr = -1;

        for (size_t j = 0; j < NUM_TEST_VALUES; j++) {
            uint64_t sin[1] = { test_values[j] };
            sout_cnt = MAX_SCALAR_OUT;
            struct_out_size = MAX_STRUCT_OUT;

            kern_return_t kr = call_method(conn, sel, sin, 1, sout, &sout_cnt, struct_out, &struct_out_size);

            if (kr != baseline || kr == kIOReturnSuccess || j < 21) {
                /* Print if: different from baseline, succeeded, or first 21 values */
                if (kr != last_kr || kr == kIOReturnSuccess) {
                    printf("  scalar[0]=%5llu (0x%llx): 0x%08x (%s)",
                           test_values[j], test_values[j], kr, ioreturn_name(kr));
                    if (sout_cnt > 0 && kr == kIOReturnSuccess)
                        printf(" sout[0]=0x%llx", sout[0]);
                    if (struct_out_size > 0 && kr == kIOReturnSuccess)
                        printf(" struct_out=%zu bytes", struct_out_size);
                    printf("\n");
                    unique_results++;
                }
                last_kr = kr;
            }
        }

        /* Also test with 2, 4, 8 scalars using value 0 */
        int sc_counts[] = {2, 4, 8, 16};
        for (int k = 0; k < 4; k++) {
            uint64_t sin_multi[16] = {0};
            sout_cnt = MAX_SCALAR_OUT;
            struct_out_size = MAX_STRUCT_OUT;
            kern_return_t kr = call_method(conn, sel, sin_multi, sc_counts[k], sout, &sout_cnt, struct_out, &struct_out_size);
            printf("  scalar_count=%d (all zero): 0x%08x (%s)\n",
                   sc_counts[k], kr, ioreturn_name(kr));
        }
    }

    /* Third: test sel 19 specifically (returned 0xe00002e2 in fuzzing) */
    printf("\n--- Selector 19 Deep Probe (returned NoResources in fuzzing) ---\n");
    {
        uint64_t sout[MAX_SCALAR_OUT];
        uint32_t sout_cnt;
        uint8_t struct_out[MAX_STRUCT_OUT];
        size_t struct_out_size;

        /* No args */
        sout_cnt = MAX_SCALAR_OUT; struct_out_size = MAX_STRUCT_OUT;
        kern_return_t kr0 = call_method(conn, 19, NULL, 0, sout, &sout_cnt, struct_out, &struct_out_size);
        printf("  no args: 0x%08x (%s)\n", kr0, ioreturn_name(kr0));

        /* 1 scalar = 0 */
        uint64_t sin1[1] = {0};
        sout_cnt = MAX_SCALAR_OUT; struct_out_size = MAX_STRUCT_OUT;
        kern_return_t kr1 = call_method(conn, 19, sin1, 1, sout, &sout_cnt, struct_out, &struct_out_size);
        printf("  1 scalar=0: 0x%08x (%s)\n", kr1, ioreturn_name(kr1));

        /* With struct input */
        uint8_t struct_in[256];
        memset(struct_in, 0, sizeof(struct_in));
        sout_cnt = MAX_SCALAR_OUT; struct_out_size = MAX_STRUCT_OUT;
        kern_return_t kr2 = IOConnectCallMethod(conn, 19, NULL, 0, struct_in, 256, sout, &sout_cnt, struct_out, &struct_out_size);
        printf("  struct_in=256 bytes: 0x%08x (%s)\n", kr2, ioreturn_name(kr2));

        /* 1 scalar + struct */
        sout_cnt = MAX_SCALAR_OUT; struct_out_size = MAX_STRUCT_OUT;
        kern_return_t kr3 = IOConnectCallMethod(conn, 19, sin1, 1, struct_in, 256, sout, &sout_cnt, struct_out, &struct_out_size);
        printf("  1 scalar=0 + struct=256: 0x%08x (%s)\n", kr3, ioreturn_name(kr3));
    }

    IOServiceClose(conn);
    printf("\n=== Done ===\n");
    return 0;
}
