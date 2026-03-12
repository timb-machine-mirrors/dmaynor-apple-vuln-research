/*
 * uc_scanner.c — Unprivileged IOKit UserClient method enumerator
 *
 * Opens each of the 21 unprivileged UserClient services on A18 Pro
 * and systematically probes external methods to determine:
 * - Which selectors are active (vs unimplemented)
 * - Which succeed with no arguments
 * - Which require scalar vs struct input
 * - Approximate input/output sizes
 *
 * Usage: ./uc_scanner [service_name]    # specific service
 *        ./uc_scanner --all             # all 21 services
 *        ./uc_scanner --json            # JSON output
 *
 * Authorized security research tool for MacBook Neo (A18 Pro).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>

#define MAX_SELECTOR 512
#define MAX_SCALAR_IN 16
#define MAX_SCALAR_OUT 16
#define STRUCT_BUF_SIZE 4096

/* Use SDK definitions — IOKit/IOReturn.h provides all of these */
#include <IOKit/IOReturn.h>

static const char *err_name(kern_return_t kr) {
    switch (kr) {
        case kIOReturnSuccess:        return "SUCCESS";
        case kIOReturnBadArgument:    return "BadArg";
        case kIOReturnNotPermitted:   return "NotPermitted";
        case kIOReturnUnsupported:    return "Unsupported";
        case kIOReturnNotPrivileged:  return "NotPrivileged";
        case kIOReturnNotReadable:    return "NotReadable";
        case kIOReturnNoMemory:       return "NoMemory";
        case kIOReturnNotOpen:        return "NotOpen";
        case kIOReturnError:          return "Error";
        case kIOReturnExclusiveAccess: return "Exclusive";
        case kIOReturnNoFrames:       return "NoFrames";
        default:                      return "Other";
    }
}

typedef struct {
    const char *class_name;
    const char *match_key;    /* IOServiceMatching key, NULL = use class_name */
    uint32_t type;            /* IOServiceOpen type argument */
    int priority;             /* P0-P3 */
} uc_target_t;

/* All 21 unprivileged UserClient targets from Phase 3.3 findings */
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

typedef struct {
    uint32_t selector;
    kern_return_t no_args_result;       /* Result with 0 scalar in, 0 scalar out */
    kern_return_t scalar_1_result;      /* Result with 1 scalar in */
    kern_return_t scalar_out_result;    /* Result with 0 in, max scalar out */
    kern_return_t struct_in_result;     /* Result with struct input */
    kern_return_t struct_out_result;    /* Result with struct output */
    kern_return_t struct_inout_result;  /* Result with struct in+out */
    bool is_active;                     /* Selector is implemented */
    bool succeeds_no_args;              /* Returns SUCCESS with no args */
    bool needs_scalar_in;               /* Suggests scalar input needed */
    bool needs_struct_in;               /* Suggests struct input needed */
    bool provides_scalar_out;           /* Returns scalar output */
    bool provides_struct_out;           /* Returns struct output */
} selector_info_t;

typedef struct {
    const char *service_name;
    io_connect_t connection;
    bool opened;
    kern_return_t open_result;
    int active_count;
    int success_count;
    selector_info_t selectors[MAX_SELECTOR];
} scan_result_t;

static bool json_output = false;

static io_connect_t open_service(const char *match_name, uint32_t type, kern_return_t *out_kr) {
    io_service_t service;
    io_connect_t conn = 0;
    io_iterator_t iter;
    kern_return_t kr;

    CFMutableDictionaryRef match = IOServiceMatching(match_name);
    if (!match) {
        *out_kr = KERN_FAILURE;
        return 0;
    }

    kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) {
        *out_kr = kr;
        return 0;
    }

    service = IOIteratorNext(iter);
    IOObjectRelease(iter);

    if (!service) {
        *out_kr = KERN_FAILURE;
        return 0;
    }

    kr = IOServiceOpen(service, mach_task_self(), type, &conn);
    IOObjectRelease(service);
    *out_kr = kr;
    return conn;
}

static void probe_selector(io_connect_t conn, uint32_t sel, selector_info_t *info) {
    uint64_t scalar_in[1] = {0};
    uint64_t scalar_out[MAX_SCALAR_OUT];
    uint32_t scalar_out_cnt;
    uint8_t struct_in[STRUCT_BUF_SIZE];
    uint8_t struct_out[STRUCT_BUF_SIZE];
    size_t struct_out_size;

    memset(info, 0, sizeof(*info));
    info->selector = sel;
    memset(struct_in, 0, sizeof(struct_in));

    /* Test 1: No arguments at all */
    info->no_args_result = IOConnectCallScalarMethod(conn, sel, NULL, 0, NULL, NULL);

    /* Quick classification */
    if (info->no_args_result == kIOReturnUnsupported ||
        info->no_args_result == (kern_return_t)0xe00002bc) { /* MIG_BAD_ID */
        info->is_active = false;
        return;
    }
    info->is_active = true;

    if (info->no_args_result == kIOReturnSuccess) {
        info->succeeds_no_args = true;
    }

    /* Test 2: 1 scalar input */
    info->scalar_1_result = IOConnectCallScalarMethod(conn, sel, scalar_in, 1, NULL, NULL);
    if (info->scalar_1_result != info->no_args_result) {
        info->needs_scalar_in = true;
    }

    /* Test 3: Scalar output (request up to 16 outputs) */
    scalar_out_cnt = MAX_SCALAR_OUT;
    info->scalar_out_result = IOConnectCallScalarMethod(conn, sel, NULL, 0, scalar_out, &scalar_out_cnt);
    if (info->scalar_out_result == kIOReturnSuccess && scalar_out_cnt > 0) {
        info->provides_scalar_out = true;
    }

    /* Test 4: Struct input (small buffer) */
    info->struct_in_result = IOConnectCallStructMethod(conn, sel, struct_in, 64, NULL, NULL);
    if (info->struct_in_result != info->no_args_result) {
        info->needs_struct_in = true;
    }

    /* Test 5: Struct output */
    struct_out_size = STRUCT_BUF_SIZE;
    info->struct_out_result = IOConnectCallStructMethod(conn, sel, NULL, 0, struct_out, &struct_out_size);
    if (info->struct_out_result == kIOReturnSuccess && struct_out_size > 0) {
        info->provides_struct_out = true;
    }

    /* Test 6: Struct in+out */
    struct_out_size = STRUCT_BUF_SIZE;
    info->struct_inout_result = IOConnectCallStructMethod(conn, sel, struct_in, 64, struct_out, &struct_out_size);
}

static void scan_service(uc_target_t *target, scan_result_t *result) {
    result->service_name = target->match_key;
    result->active_count = 0;
    result->success_count = 0;

    result->connection = open_service(target->match_key, target->type, &result->open_result);
    if (result->open_result != KERN_SUCCESS) {
        result->opened = false;
        return;
    }
    result->opened = true;

    for (uint32_t sel = 0; sel < MAX_SELECTOR; sel++) {
        probe_selector(result->connection, sel, &result->selectors[sel]);
        if (result->selectors[sel].is_active) {
            result->active_count++;
        }
        if (result->selectors[sel].succeeds_no_args) {
            result->success_count++;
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
    printf("Active selectors: %d / %d\n", result->active_count, MAX_SELECTOR);
    printf("Succeed with no args: %d\n", result->success_count);
    printf("\n");

    /* Print active selectors */
    printf("%-6s %-12s %-12s %-10s %-10s %-10s %-10s\n",
           "Sel", "NoArgs", "Scalar1", "ScalarOut", "StructIn", "StructOut", "InOut");
    printf("%-6s %-12s %-12s %-10s %-10s %-10s %-10s\n",
           "---", "------", "-------", "---------", "--------", "---------", "-----");

    for (uint32_t sel = 0; sel < MAX_SELECTOR; sel++) {
        selector_info_t *si = &result->selectors[sel];
        if (!si->is_active) continue;

        printf("%-6u %-12s %-12s %-10s %-10s %-10s %-10s",
               sel,
               err_name(si->no_args_result),
               err_name(si->scalar_1_result),
               err_name(si->scalar_out_result),
               err_name(si->struct_in_result),
               err_name(si->struct_out_result),
               err_name(si->struct_inout_result));

        /* Annotations */
        if (si->succeeds_no_args) printf(" [SUCCEEDS]");
        if (si->needs_scalar_in) printf(" [wants-scalar]");
        if (si->needs_struct_in) printf(" [wants-struct]");
        if (si->provides_scalar_out) printf(" [has-scalar-out]");
        if (si->provides_struct_out) printf(" [has-struct-out]");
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
    printf("    \"succeeding_selectors\": %d,\n", result->success_count);
    printf("    \"methods\": [\n");

    bool first = true;
    for (uint32_t sel = 0; sel < MAX_SELECTOR; sel++) {
        selector_info_t *si = &result->selectors[sel];
        if (!si->is_active) continue;
        if (!first) printf(",\n");
        first = false;
        printf("      {\"selector\": %u, \"no_args\": \"0x%08x\", \"scalar1\": \"0x%08x\", "
               "\"scalar_out\": \"0x%08x\", \"struct_in\": \"0x%08x\", \"struct_out\": \"0x%08x\", "
               "\"inout\": \"0x%08x\", \"succeeds\": %s, \"wants_scalar\": %s, \"wants_struct\": %s, "
               "\"has_scalar_out\": %s, \"has_struct_out\": %s}",
               sel,
               si->no_args_result, si->scalar_1_result, si->scalar_out_result,
               si->struct_in_result, si->struct_out_result, si->struct_inout_result,
               si->succeeds_no_args ? "true" : "false",
               si->needs_scalar_in ? "true" : "false",
               si->needs_struct_in ? "true" : "false",
               si->provides_scalar_out ? "true" : "false",
               si->provides_struct_out ? "true" : "false");
    }
    printf("\n    ]\n  }");
}

int main(int argc, char **argv) {
    bool scan_all = false;
    const char *specific = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--all") == 0) scan_all = true;
        else if (strcmp(argv[i], "--json") == 0) json_output = true;
        else specific = argv[i];
    }

    if (!scan_all && !specific) {
        fprintf(stderr, "Usage: %s [--all] [--json] [service_name]\n", argv[0]);
        fprintf(stderr, "\nAvailable services:\n");
        for (size_t i = 0; i < NUM_TARGETS; i++) {
            fprintf(stderr, "  P%d  %s\n", targets[i].priority, targets[i].match_key);
        }
        return 1;
    }

    if (json_output) printf("[\n");

    bool first_json = true;
    int scanned = 0;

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
            fprintf(stderr, "[%zu/%zu] Scanning %s...\n", i + 1, NUM_TARGETS, targets[i].match_key);
        }

        scan_service(&targets[i], &result);
        scanned++;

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
        printf("Scanned %d services\n", scanned);
    }

    return 0;
}
