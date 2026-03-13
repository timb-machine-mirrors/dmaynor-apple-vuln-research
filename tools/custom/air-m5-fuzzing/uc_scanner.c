/*
 * uc_scanner.c -- Unprivileged IOKit UserClient method enumerator
 *
 * Enhanced scanner for MacBook Air M5 (T8142, Mac17,3).
 * Opens each unprivileged UserClient and probes selectors 0-20 with
 * 6 input variations, recording return codes and microsecond timing.
 *
 * Usage: ./uc_scanner [--all] [--json] [--max-sel N] [service_name]
 *
 * Authorized security research tool.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/time.h>
#include <signal.h>
#include <setjmp.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOReturn.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>

#define MAX_SELECTOR 512
#define MAX_SCALAR_IN 16
#define MAX_SCALAR_OUT 16
#define STRUCT_BUF_SIZE 4096

static const char *err_name(kern_return_t kr) {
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
        case kIOReturnNoFrames:        return "NoFrames";
        case kIOReturnInternalError:   return "InternalErr";
        case kIOReturnAborted:         return "Aborted";
        case kIOReturnBusy:            return "Busy";
        case kIOReturnOffline:         return "Offline";
        case kIOReturnNoResources:     return "NoResources";
        default:                       return "Other";
    }
}

typedef struct {
    const char *class_name;
    const char *match_key;
    uint32_t type;
    int priority;
} uc_target_t;

/* Targets: standard unprivileged services across Apple Silicon Macs */
static uc_target_t targets[] = {
    {"AppleKeyStoreUserClient",     "AppleKeyStore",           0, 0},
    {"AppleFDEKeyStoreUserClient",  "AppleFDEKeyStore",        0, 0},
    {"AppleMobileFileIntegrity",    "AppleMobileFileIntegrity", 0, 0},
    {"IOAESAcceleratorUserClient",  "IOAESAccelerator",        0, 1},
    {"AppleBiometricServicesUserClient", "AppleBiometricServices", 0, 1},
    {"AppleAPFSUserClient",         "AppleAPFSContainer",      0, 1},
    {"AppleAuthCPUserClient",       "AppleAuthCP",             0, 1},
    {"RTBuddyUserClient",          "RTBuddyService",          0, 1},
    {"AppleMobileApNonceUserClient","AppleMobileApNonce",      0, 1},
    {"AppleHIDTransportDeviceUserClient", "AppleHIDTransportDevice", 0, 1},
    {"IOSurfaceRootUserClient",    "IOSurfaceRoot",            0, 1},
    {"DCPAVControllerProxy",       "DCPAVDevice",              0, 2},
    {"AppleSMCClient",             "AppleSMC",                 0, 2},
    {"IOReportUserClient",         "IOReportHub",              0, 2},
    {"AppleCLPCUserClient",        "AppleCLPC",               0, 2},
    {"AppleMultitouchDeviceUserClient", "AppleMultitouchDevice", 0, 2},
    {"EXBrightKextUserClient",     "EXBrightKext",            0, 2},
    {"AppleStockholmControlUserClient", "AppleStockholmControl", 0, 2},
    {"AppleDockChannelUserClient", "AppleDockChannelSerial",   0, 2},
    {"AppleNVMeUserClient",        "AppleNVMeController",     0, 3},
    {"DCPDPControllerProxy",       "DCPDPDevice",             0, 3},
};
#define NUM_TARGETS (sizeof(targets) / sizeof(targets[0]))

/* 6 input variations */
typedef enum {
    VAR_NO_ARGS,          /* No inputs at all */
    VAR_SCALAR_1,         /* 1 scalar input (0) */
    VAR_SCALAR_4,         /* 4 scalar inputs (0) */
    VAR_STRUCT_64_ZERO,   /* 64 bytes struct, zeroed */
    VAR_STRUCT_256_RAND,  /* 256 bytes struct, random */
    VAR_COMBINED,         /* 2 scalars + 64 byte struct */
    VAR_COUNT
} variation_t;

static const char *var_names[] = {
    "no-args", "scalar-1", "scalar-4", "struct-64z", "struct-256r", "combined"
};

typedef struct {
    kern_return_t result;
    uint64_t duration_us;
} probe_result_t;

typedef struct {
    uint32_t selector;
    probe_result_t probes[VAR_COUNT];
    bool is_active;
    bool has_nonstandard;   /* Not BadArg/NotPrivileged/Unsupported */
} selector_info_t;

typedef struct {
    const char *service_name;
    io_connect_t connection;
    bool opened;
    kern_return_t open_result;
    int active_count;
    int nonstandard_count;
    uint32_t max_sel_probed;
    selector_info_t selectors[MAX_SELECTOR];
} scan_result_t;

static bool json_output = false;

static uint64_t time_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

/* Simple PRNG for random struct fill */
static uint32_t rand_state = 0xDEADBEEF;
static uint32_t fast_rand(void) {
    rand_state ^= rand_state << 13;
    rand_state ^= rand_state >> 17;
    rand_state ^= rand_state << 5;
    return rand_state;
}

static io_connect_t open_service(const char *match_name, uint32_t type, kern_return_t *out_kr) {
    io_service_t service;
    io_connect_t conn = 0;
    io_iterator_t iter;
    kern_return_t kr;

    CFMutableDictionaryRef match = IOServiceMatching(match_name);
    if (!match) { *out_kr = KERN_FAILURE; return 0; }

    kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) { *out_kr = kr; return 0; }

    service = IOIteratorNext(iter);
    IOObjectRelease(iter);
    if (!service) { *out_kr = KERN_FAILURE; return 0; }

    kr = IOServiceOpen(service, mach_task_self(), type, &conn);
    IOObjectRelease(service);
    *out_kr = kr;
    return conn;
}

static bool is_standard_error(kern_return_t kr) {
    return (kr == kIOReturnBadArgument ||
            kr == kIOReturnNotPrivileged ||
            kr == kIOReturnUnsupported ||
            kr == (kern_return_t)0xe00002bc ||  /* MIG_BAD_ID */
            kr == kIOReturnError);
}

static void probe_selector(io_connect_t conn, uint32_t sel, selector_info_t *info) {
    uint64_t scalar_in[16];
    uint64_t scalar_out[MAX_SCALAR_OUT];
    uint32_t scalar_out_cnt;
    uint8_t struct_in_64[64];
    uint8_t struct_in_256[256];
    uint8_t struct_out[STRUCT_BUF_SIZE];
    size_t struct_out_size;
    uint64_t t0, t1;

    memset(info, 0, sizeof(*info));
    info->selector = sel;
    memset(struct_in_64, 0, sizeof(struct_in_64));

    /* Fill 256-byte buffer with pseudo-random */
    for (int i = 0; i < 256; i += 4) {
        uint32_t r = fast_rand();
        memcpy(struct_in_256 + i, &r, 4);
    }

    /* Variation 0: No arguments */
    t0 = time_us();
    info->probes[VAR_NO_ARGS].result = IOConnectCallScalarMethod(conn, sel, NULL, 0, NULL, NULL);
    t1 = time_us();
    info->probes[VAR_NO_ARGS].duration_us = t1 - t0;

    /* Quick check: if Unsupported or MIG_BAD_ID, selector is not implemented */
    kern_return_t kr0 = info->probes[VAR_NO_ARGS].result;
    if (kr0 == kIOReturnUnsupported || kr0 == (kern_return_t)0xe00002bc) {
        info->is_active = false;
        return;
    }
    info->is_active = true;

    /* Variation 1: 1 scalar input */
    memset(scalar_in, 0, sizeof(scalar_in));
    t0 = time_us();
    info->probes[VAR_SCALAR_1].result = IOConnectCallScalarMethod(conn, sel, scalar_in, 1, NULL, NULL);
    t1 = time_us();
    info->probes[VAR_SCALAR_1].duration_us = t1 - t0;

    /* Variation 2: 4 scalar inputs */
    t0 = time_us();
    info->probes[VAR_SCALAR_4].result = IOConnectCallScalarMethod(conn, sel, scalar_in, 4, NULL, NULL);
    t1 = time_us();
    info->probes[VAR_SCALAR_4].duration_us = t1 - t0;

    /* Variation 3: 64 bytes struct, zeroed */
    t0 = time_us();
    info->probes[VAR_STRUCT_64_ZERO].result = IOConnectCallStructMethod(conn, sel, struct_in_64, 64, NULL, NULL);
    t1 = time_us();
    info->probes[VAR_STRUCT_64_ZERO].duration_us = t1 - t0;

    /* Variation 4: 256 bytes struct, random */
    struct_out_size = STRUCT_BUF_SIZE;
    t0 = time_us();
    info->probes[VAR_STRUCT_256_RAND].result = IOConnectCallStructMethod(conn, sel, struct_in_256, 256, struct_out, &struct_out_size);
    t1 = time_us();
    info->probes[VAR_STRUCT_256_RAND].duration_us = t1 - t0;

    /* Variation 5: Combined (2 scalars + 64 byte struct) */
    struct_out_size = STRUCT_BUF_SIZE;
    scalar_out_cnt = MAX_SCALAR_OUT;
    t0 = time_us();
    info->probes[VAR_COMBINED].result = IOConnectCallMethod(
        conn, sel,
        scalar_in, 2,
        struct_in_64, 64,
        scalar_out, &scalar_out_cnt,
        struct_out, &struct_out_size
    );
    t1 = time_us();
    info->probes[VAR_COMBINED].duration_us = t1 - t0;

    /* Check for non-standard responses */
    info->has_nonstandard = false;
    for (int v = 0; v < VAR_COUNT; v++) {
        kern_return_t kr = info->probes[v].result;
        if (kr != kIOReturnSuccess && !is_standard_error(kr)) {
            info->has_nonstandard = true;
            break;
        }
    }
}

static void scan_service(uc_target_t *target, scan_result_t *result, uint32_t max_sel) {
    result->service_name = target->match_key;
    result->active_count = 0;
    result->nonstandard_count = 0;
    result->max_sel_probed = max_sel;

    result->connection = open_service(target->match_key, target->type, &result->open_result);
    if (result->open_result != KERN_SUCCESS) {
        result->opened = false;
        return;
    }
    result->opened = true;

    for (uint32_t sel = 0; sel < max_sel; sel++) {
        probe_selector(result->connection, sel, &result->selectors[sel]);
        if (result->selectors[sel].is_active) {
            result->active_count++;
        }
        if (result->selectors[sel].has_nonstandard) {
            result->nonstandard_count++;
        }
    }

    IOServiceClose(result->connection);
}

static void print_result_text(uc_target_t *target, scan_result_t *result) {
    printf("\n========================================\n");
    printf("Service: %s (UserClient: %s)\n", target->match_key, target->class_name);
    printf("Priority: P%d\n", target->priority);

    if (!result->opened) {
        printf("OPEN FAILED: 0x%08x (%s)\n", result->open_result, err_name(result->open_result));
        return;
    }

    printf("OPENED successfully\n");
    printf("Active selectors: %d / %u probed\n", result->active_count, result->max_sel_probed);
    printf("Non-standard responses: %d\n", result->nonstandard_count);
    printf("\n");

    /* Header */
    printf("%-5s", "Sel");
    for (int v = 0; v < VAR_COUNT; v++) {
        printf("  %-14s %6s", var_names[v], "us");
    }
    printf("  Flags\n");

    for (uint32_t sel = 0; sel < result->max_sel_probed; sel++) {
        selector_info_t *si = &result->selectors[sel];
        if (!si->is_active) continue;

        printf("%-5u", sel);
        for (int v = 0; v < VAR_COUNT; v++) {
            printf("  %-14s %6llu",
                   err_name(si->probes[v].result),
                   si->probes[v].duration_us);
        }

        /* Flags */
        if (si->has_nonstandard) printf("  [NON-STANDARD]");

        /* Check for timing anomalies: compute average, flag >10x */
        uint64_t total_us = 0;
        int count = 0;
        for (int v = 0; v < VAR_COUNT; v++) {
            total_us += si->probes[v].duration_us;
            count++;
        }
        uint64_t avg = total_us / count;
        for (int v = 0; v < VAR_COUNT; v++) {
            if (avg > 0 && si->probes[v].duration_us > avg * 10) {
                printf("  [TIMING:%s=%lluus]", var_names[v], si->probes[v].duration_us);
            }
        }

        /* Flag NotPermitted specifically (Neo found this on sel 19) */
        for (int v = 0; v < VAR_COUNT; v++) {
            if (si->probes[v].result == kIOReturnNotPermitted) {
                printf("  [NotPermitted:%s]", var_names[v]);
            }
        }

        printf("\n");
    }
}

static void print_result_json(uc_target_t *target, scan_result_t *result) {
    printf("  {\n");
    printf("    \"service\": \"%s\",\n", target->match_key);
    printf("    \"userclient_class\": \"%s\",\n", target->class_name);
    printf("    \"priority\": %d,\n", target->priority);
    printf("    \"opened\": %s,\n", result->opened ? "true" : "false");
    printf("    \"open_result\": \"0x%08x\",\n", result->open_result);
    printf("    \"active_selectors\": %d,\n", result->active_count);
    printf("    \"nonstandard_count\": %d,\n", result->nonstandard_count);
    printf("    \"methods\": [\n");

    bool first = true;
    for (uint32_t sel = 0; sel < result->max_sel_probed; sel++) {
        selector_info_t *si = &result->selectors[sel];
        if (!si->is_active) continue;
        if (!first) printf(",\n");
        first = false;
        printf("      {\"selector\": %u, \"nonstandard\": %s, \"probes\": {",
               sel, si->has_nonstandard ? "true" : "false");
        for (int v = 0; v < VAR_COUNT; v++) {
            if (v > 0) printf(", ");
            printf("\"%s\": {\"result\": \"0x%08x\", \"us\": %llu}",
                   var_names[v], si->probes[v].result, si->probes[v].duration_us);
        }
        printf("}}");
    }
    printf("\n    ]\n  }");
}

int main(int argc, char **argv) {
    bool scan_all = false;
    const char *specific = NULL;
    uint32_t max_sel = 21;  /* Default: probe selectors 0-20 */

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--all") == 0) scan_all = true;
        else if (strcmp(argv[i], "--json") == 0) json_output = true;
        else if (strcmp(argv[i], "--max-sel") == 0 && i + 1 < argc) {
            max_sel = (uint32_t)atoi(argv[++i]);
            if (max_sel > MAX_SELECTOR) max_sel = MAX_SELECTOR;
        }
        else specific = argv[i];
    }

    setlinebuf(stdout);
    setlinebuf(stderr);

    if (!scan_all && !specific) {
        fprintf(stderr, "Usage: %s [--all] [--json] [--max-sel N] [service_name]\n", argv[0]);
        fprintf(stderr, "\nProbes selectors 0-%u with 6 input variations:\n", max_sel - 1);
        fprintf(stderr, "  no-args, scalar-1, scalar-4, struct-64z, struct-256r, combined\n");
        fprintf(stderr, "\nAvailable services:\n");
        for (size_t i = 0; i < NUM_TARGETS; i++) {
            fprintf(stderr, "  P%d  %s\n", targets[i].priority, targets[i].match_key);
        }
        return 1;
    }

    printf("=== IOKit UserClient Scanner (M5/T8142) ===\n");
    printf("Platform: MacBook Air M5 (Mac17,3)\n");
    printf("Max selector: %u, Variations: %d\n\n", max_sel - 1, VAR_COUNT);

    if (json_output) printf("[\n");

    bool first_json = true;
    int scanned = 0, opened = 0, total_active = 0;

    for (size_t i = 0; i < NUM_TARGETS; i++) {
        if (!scan_all && specific) {
            if (strcasecmp(targets[i].match_key, specific) != 0 &&
                strcasecmp(targets[i].class_name, specific) != 0) {
                continue;
            }
        }

        scan_result_t result;
        memset(&result, 0, sizeof(result));

        if (!json_output) {
            fprintf(stderr, "[%zu/%zu] Scanning %s (sel 0-%u)...\n",
                    i + 1, NUM_TARGETS, targets[i].match_key, max_sel - 1);
        }

        scan_service(&targets[i], &result, max_sel);
        scanned++;
        if (result.opened) opened++;
        total_active += result.active_count;

        if (json_output) {
            if (!first_json) printf(",\n");
            first_json = false;
            print_result_json(&targets[i], &result);
        } else {
            print_result_text(&targets[i], &result);
        }
    }

    if (json_output) printf("\n]\n");

    if (!json_output) {
        printf("\n========================================\n");
        printf("SUMMARY: Scanned %d services, %d opened, %d total active selectors\n",
               scanned, opened, total_active);
    }

    return 0;
}
