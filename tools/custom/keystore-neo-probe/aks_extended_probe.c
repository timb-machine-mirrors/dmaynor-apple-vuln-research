/*
 * aks_extended_probe.c -- AppleKeyStore extended selector analysis for Neo (A18 Pro)
 *
 * Probes selectors in a configurable range (default 0-511) and categorizes:
 *   SUCCESS, BadArg, NotPermitted, NotPrivileged, NotReadable, Unsupported, other
 * For each active selector, performs:
 *   - No-args baseline (scalar call with 0 inputs)
 *   - Scalar count sweep (0-8 inputs) to detect argument count transitions
 *   - Timing measurement (5 rounds)
 *
 * MacBook Neo (Mac17,5) — Apple A18 Pro (t8140), macOS 26 Tahoe
 * Authorized security research tool.
 *
 * Compile: clang -o aks_extended_probe aks_extended_probe.c -framework IOKit -framework CoreFoundation -O2
 * Usage:   ./aks_extended_probe [start_sel] [end_sel]
 *          Default: 0 511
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

#define MAX_SEL         512
#define MAX_SCALAR_IN   8
#define TIMING_ROUNDS   5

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
    if (name) printf("%s", name);
    else printf("0x%08x", kr);
}

static uint64_t time_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

typedef struct {
    uint32_t sel;
    bool active;
    kern_return_t base_kr;
    uint64_t avg_us;
    uint64_t min_us;
    uint64_t max_us;
    int arg_transition_at;   /* scalar count where response changes, -1 if none */
    kern_return_t transition_from;
    kern_return_t transition_to;
} sel_info_t;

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

int main(int argc, char **argv) {
    uint32_t start_sel = 0, end_sel = 511;

    if (argc >= 3) {
        start_sel = (uint32_t)atoi(argv[1]);
        end_sel = (uint32_t)atoi(argv[2]);
    } else if (argc == 2) {
        start_sel = (uint32_t)atoi(argv[1]);
        end_sel = start_sel + 149;  /* 150 selectors from start */
    }

    if (end_sel >= MAX_SEL) end_sel = MAX_SEL - 1;
    uint32_t range = end_sel - start_sel + 1;

    setlinebuf(stdout);
    setlinebuf(stderr);

    printf("================================================================\n");
    printf("  AppleKeyStore Extended Selector Analysis — Neo (A18 Pro)\n");
    printf("  Target: MacBook Neo (Mac17,5), t8140, macOS 26 Tahoe\n");
    printf("  Selector range: %u-%u (%u selectors)\n", start_sel, end_sel, range);
    printf("================================================================\n\n");

    io_connect_t conn = open_keystore();
    if (!conn) {
        fprintf(stderr, "FATAL: Cannot open AppleKeyStore UserClient\n");
        return 1;
    }
    printf("AppleKeyStore UserClient opened (conn=0x%x)\n\n", conn);

    /* ---- Pass 1: Baseline scan ---- */
    printf("=== PASS 1: Baseline Scan (no-args) ===\n\n");
    printf("%-5s %-16s %8s  Notes\n", "Sel", "Result", "Avg(us)");
    printf("%-5s %-16s %8s  -----\n", "---", "------", "--------");

    sel_info_t *info = calloc(range, sizeof(sel_info_t));
    int active_count = 0;
    int cat_success = 0, cat_badarg = 0, cat_notperm = 0, cat_notpriv = 0;
    int cat_notread = 0, cat_other = 0;

    for (uint32_t i = 0; i < range; i++) {
        uint32_t sel = start_sel + i;
        info[i].sel = sel;
        info[i].arg_transition_at = -1;

        uint64_t total = 0, min_t = UINT64_MAX, max_t = 0;
        kern_return_t kr = 0;
        for (int r = 0; r < TIMING_ROUNDS; r++) {
            uint64_t t0 = time_us();
            kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, NULL, NULL);
            uint64_t t1 = time_us();
            uint64_t d = t1 - t0;
            total += d;
            if (d < min_t) min_t = d;
            if (d > max_t) max_t = d;
        }

        info[i].base_kr = kr;
        info[i].avg_us = total / TIMING_ROUNDS;
        info[i].min_us = min_t;
        info[i].max_us = max_t;

        if (kr == kIOReturnUnsupported || kr == (kern_return_t)0xe00002bc) {
            info[i].active = false;
            continue;
        }

        info[i].active = true;
        active_count++;

        printf("%-5u ", sel);
        print_kr(kr);
        const char *name = kr_name(kr);
        int len = name ? (int)strlen(name) : 10;
        for (int p = len; p < 16; p++) printf(" ");
        printf("%8llu", info[i].avg_us);

        if (kr == kIOReturnSuccess) { printf("  ** SUCCESS **"); cat_success++; }
        else if (kr == kIOReturnBadArgument) { cat_badarg++; }
        else if (kr == kIOReturnNotPermitted) { printf("  [permission-gated]"); cat_notperm++; }
        else if (kr == kIOReturnNotPrivileged) { printf("  [privilege-gated]"); cat_notpriv++; }
        else if (kr == kIOReturnNotReadable) { printf("  [input-sensitive]"); cat_notread++; }
        else { cat_other++; }

        if (info[i].avg_us > 100) printf("  [SLOW]");
        printf("\n");
    }

    printf("\n=== SUMMARY ===\n");
    printf("Active: %d / %u\n", active_count, range);
    printf("  SUCCESS:      %d\n", cat_success);
    printf("  BadArg:       %d\n", cat_badarg);
    printf("  NotPermitted: %d\n", cat_notperm);
    printf("  NotPrivileged:%d\n", cat_notpriv);
    printf("  NotReadable:  %d\n", cat_notread);
    printf("  Other:        %d\n", cat_other);

    /* ---- Pass 2: Argument count transitions for interesting selectors ---- */
    printf("\n=== PASS 2: Scalar Count Transitions (active selectors) ===\n\n");

    for (uint32_t i = 0; i < range; i++) {
        if (!info[i].active) continue;
        uint32_t sel = info[i].sel;

        uint64_t scalars[MAX_SCALAR_IN];
        memset(scalars, 0, sizeof(scalars));

        kern_return_t prev_kr = info[i].base_kr;
        bool has_transition = false;

        for (uint32_t cnt = 1; cnt <= MAX_SCALAR_IN; cnt++) {
            kern_return_t kr = IOConnectCallScalarMethod(conn, sel, scalars, cnt, NULL, NULL);
            if (kr != prev_kr && !has_transition) {
                info[i].arg_transition_at = cnt;
                info[i].transition_from = prev_kr;
                info[i].transition_to = kr;
                has_transition = true;
                printf("  Sel %-4u: transition at %u args: ", sel, cnt);
                print_kr(prev_kr);
                printf(" -> ");
                print_kr(kr);
                printf("\n");
            }
            prev_kr = kr;
        }
    }

    /* ---- Pass 3: Deep probe SUCCESS and NotReadable selectors ---- */
    printf("\n=== PASS 3: Deep Probe (SUCCESS + NotReadable selectors) ===\n\n");

    for (uint32_t i = 0; i < range; i++) {
        if (!info[i].active) continue;
        kern_return_t base = info[i].base_kr;
        if (base != kIOReturnSuccess && base != kIOReturnNotReadable) continue;

        uint32_t sel = info[i].sel;
        printf("--- Selector %u (", sel);
        print_kr(base);
        printf(", avg %llu us) ---\n", info[i].avg_us);

        /* Try scalar output */
        uint64_t scalar_out[16];
        uint32_t scalar_out_cnt = 16;
        memset(scalar_out, 0xAA, sizeof(scalar_out));
        kern_return_t kr = IOConnectCallScalarMethod(conn, sel, NULL, 0,
                                                      scalar_out, &scalar_out_cnt);
        printf("  scalar_out: ");
        print_kr(kr);
        printf(", count=%u", scalar_out_cnt);
        if (kr == kIOReturnSuccess && scalar_out_cnt > 0) {
            printf(" -> ");
            for (uint32_t j = 0; j < scalar_out_cnt && j < 8; j++)
                printf("[%u]=0x%llx ", j, scalar_out[j]);
        }
        printf("\n");

        /* Try struct output */
        uint8_t struct_out[4096];
        size_t struct_out_size = sizeof(struct_out);
        memset(struct_out, 0xBB, sizeof(struct_out));
        kr = IOConnectCallStructMethod(conn, sel, NULL, 0,
                                        struct_out, &struct_out_size);
        printf("  struct_out: ");
        print_kr(kr);
        printf(", size=%zu", struct_out_size);
        if (kr == kIOReturnSuccess && struct_out_size > 0) {
            printf(" -> first 32 bytes: ");
            for (size_t j = 0; j < 32 && j < struct_out_size; j++)
                printf("%02x", struct_out[j]);
        }
        printf("\n");

        /* Try struct input sizes */
        printf("  struct_in sweep: ");
        static const size_t sizes[] = {8, 16, 32, 64, 128, 256, 1024};
        uint8_t struct_in[1024];
        memset(struct_in, 0, sizeof(struct_in));
        for (size_t si = 0; si < sizeof(sizes)/sizeof(sizes[0]); si++) {
            kr = IOConnectCallStructMethod(conn, sel, struct_in, sizes[si], NULL, NULL);
            printf("%zu:", sizes[si]);
            print_kr(kr);
            printf(" ");
        }
        printf("\n\n");
    }

    /* ---- Pass 4: Permission-gated selector analysis ---- */
    printf("=== PASS 4: Permission-Gated Selectors (NotPermitted) ===\n\n");

    for (uint32_t i = 0; i < range; i++) {
        if (!info[i].active) continue;
        if (info[i].base_kr != kIOReturnNotPermitted) continue;

        uint32_t sel = info[i].sel;
        printf("  Sel %-4u: ", sel);

        /* Test if adding scalars changes from NotPermitted to something else */
        uint64_t scalars[MAX_SCALAR_IN];
        memset(scalars, 0, sizeof(scalars));

        bool found_bypass = false;
        for (uint32_t cnt = 1; cnt <= MAX_SCALAR_IN; cnt++) {
            kern_return_t kr = IOConnectCallScalarMethod(conn, sel, scalars, cnt, NULL, NULL);
            if (kr != kIOReturnNotPermitted) {
                printf("scalar(%u)=", cnt);
                print_kr(kr);
                printf(" ");
                found_bypass = true;
            }
        }

        /* Test non-zero scalar values */
        scalars[0] = 1;
        kern_return_t kr1 = IOConnectCallScalarMethod(conn, sel, scalars, 1, NULL, NULL);
        if (kr1 != kIOReturnNotPermitted) {
            printf("s[0]=1:");
            print_kr(kr1);
            printf(" ");
            found_bypass = true;
        }

        if (!found_bypass) printf("all shapes remain NotPermitted");
        printf("\n");
    }

    /* ---- JSON output ---- */
    printf("\n=== JSON SUMMARY ===\n");
    printf("{\n  \"target\": \"Neo A18 Pro (t8140)\",\n");
    printf("  \"range\": [%u, %u],\n", start_sel, end_sel);
    printf("  \"active_count\": %d,\n", active_count);
    printf("  \"categories\": {\"SUCCESS\": %d, \"BadArg\": %d, \"NotPermitted\": %d, \"NotPrivileged\": %d, \"NotReadable\": %d, \"Other\": %d},\n",
           cat_success, cat_badarg, cat_notperm, cat_notpriv, cat_notread, cat_other);
    printf("  \"selectors\": [\n");

    bool first = true;
    for (uint32_t i = 0; i < range; i++) {
        if (!info[i].active) continue;
        if (!first) printf(",\n");
        first = false;

        printf("    {\"sel\": %u, \"result\": \"", info[i].sel);
        print_kr(info[i].base_kr);
        printf("\", \"avg_us\": %llu, \"min_us\": %llu, \"max_us\": %llu",
               info[i].avg_us, info[i].min_us, info[i].max_us);
        if (info[i].arg_transition_at >= 0) {
            printf(", \"transition_at\": %d, \"transition_from\": \"", info[i].arg_transition_at);
            print_kr(info[i].transition_from);
            printf("\", \"transition_to\": \"");
            print_kr(info[i].transition_to);
            printf("\"");
        }
        printf("}");
    }

    printf("\n  ]\n}\n");

    free(info);
    IOServiceClose(conn);
    printf("\nConnection closed. Analysis complete.\n");
    return 0;
}
