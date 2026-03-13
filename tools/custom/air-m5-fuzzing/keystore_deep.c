/*
 * keystore_deep.c -- Deep AppleKeyStore selector analysis (Phase 5.7)
 *
 * Builds on uc_scanner results to perform deep analysis of each active
 * AppleKeyStore selector. For each active selector (0-50), probes with
 * structured inputs to map expected argument counts, output shapes,
 * timing characteristics, and permission gates.
 *
 * MacBook Air M5 (T8142, Mac17,3), macOS 26.3.1
 * Authorized security research tool.
 *
 * Compile: clang -o keystore_deep keystore_deep.c -framework IOKit -framework CoreFoundation -O2
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/time.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOReturn.h>
#include <CoreFoundation/CoreFoundation.h>

#define MAX_SEL         51
#define MAX_SCALAR_IN   16
#define MAX_SCALAR_OUT  16
#define STRUCT_BUF_SIZE 4096
#define TIMING_ROUNDS   5

/* ---- Helpers ---- */

static const char *kr_name(kern_return_t kr) {
    switch (kr) {
        case kIOReturnSuccess:         return "SUCCESS";
        case kIOReturnBadArgument:     return "BadArg";
        case kIOReturnNotPermitted:    return "NotPermitted";
        case kIOReturnUnsupported:     return "Unsupported";
        case kIOReturnNotPrivileged:   return "NotPrivileged";
        case kIOReturnNotReadable:     return "NotReadable";
        case kIOReturnNoMemory:        return "NoMemory";
        case kIOReturnNotOpen:         return "NotOpen";
        case kIOReturnError:           return "Error";
        case kIOReturnExclusiveAccess: return "Exclusive";
        case kIOReturnInternalError:   return "InternalErr";
        case kIOReturnAborted:         return "Aborted";
        case kIOReturnBusy:            return "Busy";
        case kIOReturnOffline:         return "Offline";
        case kIOReturnNoResources:     return "NoResources";
        default:                       return NULL;
    }
}

static void print_kr(kern_return_t kr) {
    const char *name = kr_name(kr);
    if (name)
        printf("%s", name);
    else
        printf("0x%08x", kr);
}

static uint64_t time_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

/* ---- Open AppleKeyStore UserClient ---- */

static io_connect_t open_keystore(void) {
    io_service_t service;
    io_connect_t conn = 0;
    io_iterator_t iter;
    kern_return_t kr;

    CFMutableDictionaryRef match = IOServiceMatching("AppleKeyStore");
    if (!match) { fprintf(stderr, "IOServiceMatching failed\n"); return 0; }

    kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) {
        fprintf(stderr, "IOServiceGetMatchingServices: 0x%08x\n", kr);
        return 0;
    }

    service = IOIteratorNext(iter);
    IOObjectRelease(iter);
    if (!service) { fprintf(stderr, "No AppleKeyStore service found\n"); return 0; }

    kr = IOServiceOpen(service, mach_task_self(), 0, &conn);
    IOObjectRelease(service);
    if (kr != KERN_SUCCESS) {
        fprintf(stderr, "IOServiceOpen failed: 0x%08x\n", kr);
        return 0;
    }

    return conn;
}

/* ---- Phase 1: Active selector scan ---- */

typedef struct {
    uint32_t sel;
    bool active;
    kern_return_t base_kr;  /* no-args result */
    uint64_t base_us;
} sel_status_t;

static void phase1_scan_active(io_connect_t conn, sel_status_t status[MAX_SEL]) {
    printf("=== PHASE 1: Active Selector Discovery (0-%d) ===\n\n", MAX_SEL - 1);
    printf("%-5s %-16s %8s  Notes\n", "Sel", "Result", "Time(us)");
    printf("%-5s %-16s %8s  -----\n", "---", "------", "--------");

    int active_count = 0;
    for (uint32_t sel = 0; sel < MAX_SEL; sel++) {
        status[sel].sel = sel;
        uint64_t t0 = time_us();
        kern_return_t kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, NULL, NULL);
        uint64_t t1 = time_us();

        status[sel].base_kr = kr;
        status[sel].base_us = t1 - t0;

        if (kr == kIOReturnUnsupported || kr == (kern_return_t)0xe00002bc) {
            status[sel].active = false;
            continue;
        }

        status[sel].active = true;
        active_count++;

        printf("%-5u ", sel);
        print_kr(kr);
        /* pad to 16 chars */
        const char *name = kr_name(kr);
        int len = name ? (int)strlen(name) : 10;
        for (int p = len; p < 16; p++) printf(" ");
        printf("%8llu", status[sel].base_us);

        if (kr == kIOReturnSuccess) printf("  ** SUCCESS **");
        if (kr == kIOReturnNotPermitted) printf("  [permission-gated]");
        if (kr == kIOReturnNotReadable) printf("  [expects specific input]");
        if (status[sel].base_us > 1000) printf("  [SLOW >1ms]");

        printf("\n");
    }

    printf("\nActive selectors: %d / %d\n\n", active_count, MAX_SEL);
}

/* ---- Phase 2: Scalar count probing for SUCCESS selectors ---- */

static void phase2_scalar_probe(io_connect_t conn, sel_status_t status[MAX_SEL]) {
    printf("=== PHASE 2: Scalar Input Count Mapping (SUCCESS selectors) ===\n\n");

    for (uint32_t sel = 0; sel < MAX_SEL; sel++) {
        if (!status[sel].active) continue;
        if (status[sel].base_kr != kIOReturnSuccess &&
            status[sel].base_kr != kIOReturnNotReadable &&
            status[sel].base_kr != kIOReturnBadArgument) continue;

        printf("--- Selector %u (base: ", sel);
        print_kr(status[sel].base_kr);
        printf(") ---\n");

        printf("  Scalar input count sweep (0-16):\n");
        printf("  %-6s %-16s %8s\n", "Count", "Result", "Time(us)");

        uint64_t scalar_in[MAX_SCALAR_IN];
        memset(scalar_in, 0, sizeof(scalar_in));

        for (uint32_t cnt = 0; cnt <= MAX_SCALAR_IN; cnt++) {
            uint64_t t0 = time_us();
            kern_return_t kr = IOConnectCallScalarMethod(conn, sel, scalar_in, cnt, NULL, NULL);
            uint64_t t1 = time_us();

            printf("  %-6u ", cnt);
            print_kr(kr);
            const char *name = kr_name(kr);
            int len = name ? (int)strlen(name) : 10;
            for (int p = len; p < 16; p++) printf(" ");
            printf("%8llu", t1 - t0);

            /* Transition detection */
            if (cnt > 0) {
                uint64_t prev_scalar[MAX_SCALAR_IN];
                memset(prev_scalar, 0, sizeof(prev_scalar));
                kern_return_t prev_kr = IOConnectCallScalarMethod(conn, sel, prev_scalar, cnt - 1, NULL, NULL);
                if (prev_kr != kr) {
                    printf("  <-- TRANSITION from ");
                    print_kr(prev_kr);
                }
            }

            printf("\n");
        }

        /* Also try with struct input */
        printf("  Struct input sweep:\n");
        printf("  %-12s %-16s %8s\n", "Size", "Result", "Time(us)");

        static const size_t struct_sizes[] = {0, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096};
        uint8_t struct_buf[STRUCT_BUF_SIZE];
        memset(struct_buf, 0, sizeof(struct_buf));

        for (size_t si = 0; si < sizeof(struct_sizes)/sizeof(struct_sizes[0]); si++) {
            size_t sz = struct_sizes[si];
            uint64_t t0 = time_us();
            kern_return_t kr = IOConnectCallStructMethod(conn, sel,
                sz > 0 ? struct_buf : NULL, sz, NULL, NULL);
            uint64_t t1 = time_us();

            printf("  %-12zu ", sz);
            print_kr(kr);
            const char *name = kr_name(kr);
            int len = name ? (int)strlen(name) : 10;
            for (int p = len; p < 16; p++) printf(" ");
            printf("%8llu\n", t1 - t0);
        }
        printf("\n");
    }
}

/* ---- Phase 3: Output probing for SUCCESS selectors ---- */

static void hexdump(const uint8_t *buf, size_t len, const char *prefix) {
    for (size_t i = 0; i < len; i += 16) {
        printf("%s%04zx: ", prefix, i);
        for (size_t j = 0; j < 16 && (i + j) < len; j++)
            printf("%02x ", buf[i + j]);
        printf("\n");
    }
}

static void phase3_output_probe(io_connect_t conn, sel_status_t status[MAX_SEL]) {
    printf("=== PHASE 3: Output Shape Analysis (SUCCESS selectors) ===\n\n");

    for (uint32_t sel = 0; sel < MAX_SEL; sel++) {
        if (!status[sel].active) continue;
        if (status[sel].base_kr != kIOReturnSuccess) continue;

        printf("--- Selector %u ---\n", sel);

        /* Scalar output probe */
        printf("  Scalar output (request 16 outputs, 0 inputs):\n");
        uint64_t scalar_out[MAX_SCALAR_OUT];
        uint32_t scalar_out_cnt = MAX_SCALAR_OUT;
        memset(scalar_out, 0xAA, sizeof(scalar_out));

        kern_return_t kr = IOConnectCallScalarMethod(conn, sel, NULL, 0,
                                                      scalar_out, &scalar_out_cnt);
        printf("    Result: ");
        print_kr(kr);
        printf(", output count: %u\n", scalar_out_cnt);
        if (kr == kIOReturnSuccess && scalar_out_cnt > 0) {
            printf("    Values:");
            for (uint32_t i = 0; i < scalar_out_cnt; i++)
                printf(" [%u]=0x%llx", i, scalar_out[i]);
            printf("\n");
        }

        /* Struct output probe */
        printf("  Struct output (request 4096 bytes, 0 input):\n");
        uint8_t struct_out[STRUCT_BUF_SIZE];
        size_t struct_out_size = STRUCT_BUF_SIZE;
        memset(struct_out, 0xBB, sizeof(struct_out));

        kr = IOConnectCallStructMethod(conn, sel, NULL, 0,
                                       struct_out, &struct_out_size);
        printf("    Result: ");
        print_kr(kr);
        printf(", output size: %zu\n", struct_out_size);
        if (kr == kIOReturnSuccess && struct_out_size > 0) {
            size_t dump_len = struct_out_size > 256 ? 256 : struct_out_size;
            printf("    First %zu bytes:\n", dump_len);
            hexdump(struct_out, dump_len, "      ");
        }

        /* Combined output probe: 0 scalar in, 0 struct in, both outputs */
        printf("  Combined output (scalar + struct):\n");
        scalar_out_cnt = MAX_SCALAR_OUT;
        struct_out_size = STRUCT_BUF_SIZE;
        memset(scalar_out, 0xCC, sizeof(scalar_out));
        memset(struct_out, 0xDD, sizeof(struct_out));

        kr = IOConnectCallMethod(conn, sel,
            NULL, 0, NULL, 0,
            scalar_out, &scalar_out_cnt,
            struct_out, &struct_out_size);
        printf("    Result: ");
        print_kr(kr);
        printf(", scalar_out=%u, struct_out=%zu\n", scalar_out_cnt, struct_out_size);
        if (kr == kIOReturnSuccess) {
            if (scalar_out_cnt > 0) {
                printf("    Scalar values:");
                for (uint32_t i = 0; i < scalar_out_cnt; i++)
                    printf(" [%u]=0x%llx", i, scalar_out[i]);
                printf("\n");
            }
            if (struct_out_size > 0) {
                size_t dump_len = struct_out_size > 256 ? 256 : struct_out_size;
                printf("    Struct (%zu bytes):\n", struct_out_size);
                hexdump(struct_out, dump_len, "      ");
            }
        }
        printf("\n");
    }
}

/* ---- Phase 4: Permission-gated selector probing ---- */

static void phase4_permission_probe(io_connect_t conn, sel_status_t status[MAX_SEL]) {
    printf("=== PHASE 4: Permission-Gated Selector Analysis ===\n\n");

    for (uint32_t sel = 0; sel < MAX_SEL; sel++) {
        if (!status[sel].active) continue;
        kern_return_t base = status[sel].base_kr;
        if (base != kIOReturnNotPermitted &&
            base != kIOReturnNotPrivileged &&
            base != kIOReturnNotReadable) continue;

        printf("--- Selector %u (base: ", sel);
        print_kr(base);
        printf(") ---\n");

        /* Try different input shapes to see if any bypass the gate */
        printf("  Input shape sweep:\n");

        uint64_t scalar_in[MAX_SCALAR_IN];
        uint8_t struct_buf[STRUCT_BUF_SIZE];
        memset(scalar_in, 0, sizeof(scalar_in));
        memset(struct_buf, 0, sizeof(struct_buf));

        /* Scalar counts */
        printf("  %-20s %-16s %8s\n", "Shape", "Result", "Time(us)");
        for (uint32_t cnt = 0; cnt <= 8; cnt++) {
            char label[32];
            snprintf(label, sizeof(label), "scalar(%u)", cnt);
            uint64_t t0 = time_us();
            kern_return_t kr = IOConnectCallScalarMethod(conn, sel, scalar_in, cnt, NULL, NULL);
            uint64_t t1 = time_us();
            printf("  %-20s ", label);
            print_kr(kr);
            const char *name = kr_name(kr);
            int len = name ? (int)strlen(name) : 10;
            for (int p = len; p < 16; p++) printf(" ");
            printf("%8llu", t1 - t0);
            if (kr != base) printf("  <-- DIFFERENT");
            printf("\n");
        }

        /* Struct sizes */
        static const size_t ssizes[] = {8, 32, 64, 128, 256, 1024};
        for (size_t si = 0; si < sizeof(ssizes)/sizeof(ssizes[0]); si++) {
            char label[32];
            snprintf(label, sizeof(label), "struct(%zu)", ssizes[si]);
            uint64_t t0 = time_us();
            kern_return_t kr = IOConnectCallStructMethod(conn, sel,
                struct_buf, ssizes[si], NULL, NULL);
            uint64_t t1 = time_us();
            printf("  %-20s ", label);
            print_kr(kr);
            const char *name = kr_name(kr);
            int len = name ? (int)strlen(name) : 10;
            for (int p = len; p < 16; p++) printf(" ");
            printf("%8llu", t1 - t0);
            if (kr != base) printf("  <-- DIFFERENT");
            printf("\n");
        }

        /* Non-zero scalar values (some gates check argument values) */
        printf("  Non-zero scalar probes:\n");
        uint64_t test_values[] = {1, 0xFF, 0xFFFF, 0xFFFFFFFF, 0x100, 0x200};
        for (size_t vi = 0; vi < sizeof(test_values)/sizeof(test_values[0]); vi++) {
            scalar_in[0] = test_values[vi];
            char label[32];
            snprintf(label, sizeof(label), "s[0]=0x%llx", test_values[vi]);
            uint64_t t0 = time_us();
            kern_return_t kr = IOConnectCallScalarMethod(conn, sel, scalar_in, 1, NULL, NULL);
            uint64_t t1 = time_us();
            printf("  %-20s ", label);
            print_kr(kr);
            const char *name = kr_name(kr);
            int len = name ? (int)strlen(name) : 10;
            for (int p = len; p < 16; p++) printf(" ");
            printf("%8llu", t1 - t0);
            if (kr != base) printf("  <-- DIFFERENT");
            printf("\n");
        }
        scalar_in[0] = 0;

        printf("\n");
    }
}

/* ---- Phase 5: Timing fingerprinting ---- */

static void phase5_timing(io_connect_t conn, sel_status_t status[MAX_SEL]) {
    printf("=== PHASE 5: Timing Fingerprinting (%d rounds per selector) ===\n\n", TIMING_ROUNDS);
    printf("%-5s %-16s  %8s %8s %8s %8s  Notes\n",
           "Sel", "Result", "Min(us)", "Max(us)", "Avg(us)", "Jitter");
    printf("%-5s %-16s  %8s %8s %8s %8s  -----\n",
           "---", "------", "-------", "-------", "-------", "------");

    uint64_t all_avgs[MAX_SEL];
    int avg_count = 0;
    uint64_t global_total = 0;

    for (uint32_t sel = 0; sel < MAX_SEL; sel++) {
        if (!status[sel].active) continue;

        uint64_t min_us = UINT64_MAX, max_us = 0, total_us = 0;
        kern_return_t last_kr = 0;

        for (int r = 0; r < TIMING_ROUNDS; r++) {
            uint64_t t0 = time_us();
            last_kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, NULL, NULL);
            uint64_t t1 = time_us();
            uint64_t dur = t1 - t0;
            if (dur < min_us) min_us = dur;
            if (dur > max_us) max_us = dur;
            total_us += dur;
        }

        uint64_t avg = total_us / TIMING_ROUNDS;
        all_avgs[avg_count++] = avg;
        global_total += avg;

        printf("%-5u ", sel);
        print_kr(last_kr);
        const char *name = kr_name(last_kr);
        int len = name ? (int)strlen(name) : 10;
        for (int p = len; p < 16; p++) printf(" ");

        printf("  %8llu %8llu %8llu %8llu",
               min_us, max_us, avg, max_us - min_us);

        /* Flag significant timing anomalies */
        if (avg > 1000) printf("  [SLOW: real work or blocking]");
        else if (avg > 100) printf("  [MEDIUM: likely processes input]");

        printf("\n");
    }

    if (avg_count > 0) {
        uint64_t global_avg = global_total / avg_count;
        printf("\nGlobal average: %llu us across %d active selectors\n", global_avg, avg_count);

        printf("\nTiming outliers (>3x global avg = %llu us):\n", global_avg * 3);
        for (uint32_t sel = 0; sel < MAX_SEL; sel++) {
            if (!status[sel].active) continue;
            /* Re-measure for the report */
            uint64_t total = 0;
            for (int r = 0; r < TIMING_ROUNDS; r++) {
                uint64_t t0 = time_us();
                IOConnectCallScalarMethod(conn, sel, NULL, 0, NULL, NULL);
                uint64_t t1 = time_us();
                total += (t1 - t0);
            }
            uint64_t avg = total / TIMING_ROUNDS;
            if (avg > global_avg * 3) {
                printf("  Selector %u: avg %llu us (%.1fx global avg)\n",
                       sel, avg, (double)avg / global_avg);
            }
        }
    }
    printf("\n");
}

/* ---- Phase 6: Neo comparison analysis ---- */

static void phase6_neo_comparison(sel_status_t status[MAX_SEL]) {
    printf("=== PHASE 6: Neo (A18 Pro / T8140) vs M5 (T8142) Comparison ===\n\n");

    /* Neo reference data from prior research */
    printf("Neo reference: 424 reachable selectors (much higher range)\n");
    printf("Neo sel 19: unique NotPermitted\n");
    printf("Neo sel 1: timing anomaly (init overhead)\n\n");

    printf("M5 observations:\n");

    /* Check sel 19 */
    if (status[19].active && status[19].base_kr == kIOReturnNotPermitted) {
        printf("  [MATCH] Sel 19: NotPermitted on M5 -- same as Neo\n");
    } else if (status[19].active) {
        printf("  [DIFF]  Sel 19: ");
        print_kr(status[19].base_kr);
        printf(" on M5 (Neo had NotPermitted)\n");
    } else {
        printf("  [DIFF]  Sel 19: not active on M5 (Neo had NotPermitted)\n");
    }

    /* Check sel 1 timing */
    if (status[1].active) {
        printf("  [CHECK] Sel 1: %llu us on M5 (Neo had timing anomaly)\n",
               status[1].base_us);
        if (status[1].base_us > 1000) {
            printf("          -> CONFIRMED: timing anomaly present on M5 too\n");
        } else if (status[1].base_us > 100) {
            printf("          -> PARTIAL: measurably slower but <1ms\n");
        } else {
            printf("          -> NO anomaly detected on M5\n");
        }
    }

    /* Active count comparison */
    int m5_active = 0;
    for (uint32_t sel = 0; sel < MAX_SEL; sel++) {
        if (status[sel].active) m5_active++;
    }
    printf("  M5 active selectors (0-50): %d\n", m5_active);
    printf("  Neo had 424 reachable -- M5 may differ due to T8142 vs T8140\n");

    /* Categorize by response */
    int success_count = 0, notperm_count = 0, badarg_count = 0;
    int notread_count = 0, other_count = 0;
    for (uint32_t sel = 0; sel < MAX_SEL; sel++) {
        if (!status[sel].active) continue;
        switch (status[sel].base_kr) {
            case kIOReturnSuccess: success_count++; break;
            case kIOReturnNotPermitted: notperm_count++; break;
            case kIOReturnBadArgument: badarg_count++; break;
            case kIOReturnNotReadable: notread_count++; break;
            default: other_count++; break;
        }
    }
    printf("\n  Response distribution (no-args baseline):\n");
    printf("    SUCCESS:      %d\n", success_count);
    printf("    NotPermitted: %d\n", notperm_count);
    printf("    BadArg:       %d\n", badarg_count);
    printf("    NotReadable:  %d\n", notread_count);
    printf("    Other:        %d\n", other_count);

    printf("\n");
}

/* ---- Main ---- */

int main(int argc, char **argv) {
    (void)argc; (void)argv;

    setlinebuf(stdout);
    setlinebuf(stderr);

    printf("================================================================\n");
    printf("  AppleKeyStore Deep Selector Analysis -- Phase 5.7\n");
    printf("  Target: MacBook Air M5 (T8142, Mac17,3), macOS 26.3.1\n");
    printf("  UserClient type: 0\n");
    printf("  Selector range: 0-%d\n", MAX_SEL - 1);
    printf("================================================================\n\n");

    io_connect_t conn = open_keystore();
    if (!conn) {
        fprintf(stderr, "FATAL: Cannot open AppleKeyStore UserClient\n");
        return 1;
    }
    printf("AppleKeyStore UserClient opened successfully (conn=0x%x)\n\n", conn);

    sel_status_t status[MAX_SEL];
    memset(status, 0, sizeof(status));

    /* Phase 1: Discover active selectors */
    phase1_scan_active(conn, status);

    /* Phase 2: Map scalar/struct input expectations */
    phase2_scalar_probe(conn, status);

    /* Phase 3: Probe outputs for SUCCESS selectors */
    phase3_output_probe(conn, status);

    /* Phase 4: Analyze permission-gated selectors */
    phase4_permission_probe(conn, status);

    /* Phase 5: Timing fingerprinting */
    phase5_timing(conn, status);

    /* Phase 6: Neo comparison */
    phase6_neo_comparison(status);

    IOServiceClose(conn);
    printf("Connection closed. Analysis complete.\n");
    return 0;
}
