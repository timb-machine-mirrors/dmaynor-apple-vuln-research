/*
 * iokit_fuzz_harness.c — Structure-aware IOKit UserClient fuzzer
 *
 * Uses libFuzzer's mutation engine to fuzz IOKit UserClients from userspace.
 * Targets the high-value services identified in Phase 5.4/5.6:
 *   - AppleKeyStore (424 reachable selectors)
 *   - IOSurfaceRoot (512 selectors, framework API)
 *   - AppleAPFSContainer (73 reachable selectors)
 *
 * BLOCKLIST: AppleSunriseBluetooth, AppleMobileFileIntegrity (kernel panic)
 *
 * Build: clang -g -fsanitize=fuzzer -framework IOKit -framework CoreFoundation \
 *        -o iokit_fuzz iokit_fuzz_harness.c
 *
 * Run:   ./iokit_fuzz -max_len=4096 -jobs=4 corpus/
 *
 * Based on Trail of Bits Testing Handbook harness-writing patterns.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>

/* ========== BLOCKLIST — DO NOT FUZZ THESE ========== */
static const char *BLOCKLIST[] = {
    "AppleSunriseBluetooth",
    "AppleBluetoothModule",
    "AppleMobileFileIntegrity",
    "AppleSunriseWLAN",
    NULL
};

static int is_blocked(const char *name) {
    for (int i = 0; BLOCKLIST[i]; i++) {
        if (strstr(name, BLOCKLIST[i])) return 1;
    }
    return 0;
}

/* ========== TARGET SERVICES ========== */
typedef struct {
    const char *class_name;
    uint32_t max_selector;
    uint32_t client_type;
    io_connect_t conn;
} target_t;

static target_t targets[] = {
    {"AppleKeyStore",       200, 0, 0},
    {"AppleAPFSContainer",   82, 0, 0},
    {"IOTimeSyncUserClient",  8, 0, 0},
    {"AppleCredentialManager", 8, 0, 0},
    {NULL, 0, 0, 0}
};

static int targets_initialized = 0;

/* Open all target services (once, persistent across iterations) */
static void init_targets(void) {
    if (targets_initialized) return;
    targets_initialized = 1;

    for (int i = 0; targets[i].class_name; i++) {
        if (is_blocked(targets[i].class_name)) {
            fprintf(stderr, "BLOCKED: %s\n", targets[i].class_name);
            continue;
        }

        io_service_t service = IOServiceGetMatchingService(
            kIOMainPortDefault,
            IOServiceMatching(targets[i].class_name));
        if (!service) {
            fprintf(stderr, "Service not found: %s\n", targets[i].class_name);
            continue;
        }

        io_connect_t conn;
        kern_return_t kr = IOServiceOpen(service, mach_task_self(),
                                          targets[i].client_type, &conn);
        IOObjectRelease(service);

        if (kr == KERN_SUCCESS) {
            targets[i].conn = conn;
            fprintf(stderr, "Opened: %s (conn=0x%x)\n",
                    targets[i].class_name, conn);
        } else {
            fprintf(stderr, "Failed to open %s: 0x%x\n",
                    targets[i].class_name, kr);
        }
    }
}

/*
 * Input format (structure-aware):
 *
 * Byte 0:       target index (which service)
 * Byte 1-2:     selector (little-endian uint16)
 * Byte 3:       call type:
 *                 0 = no args
 *                 1 = scalar input only
 *                 2 = struct input only
 *                 3 = scalar + struct input
 *                 4 = scalar output query
 *                 5 = struct output query
 * Byte 4:       scalar count (1-8, for types 1,3)
 * Byte 5+:      payload (scalars as uint64_t LE, then struct data)
 */

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 5) return 0;

    init_targets();

    /* Parse header */
    uint8_t target_idx = data[0] % 4; /* 4 targets */
    uint16_t selector = (uint16_t)data[1] | ((uint16_t)data[2] << 8);
    uint8_t call_type = data[3] % 6;
    uint8_t scalar_count = (data[4] % 8) + 1; /* 1-8 */

    const uint8_t *payload = data + 5;
    size_t payload_size = size - 5;

    /* Validate target */
    if (!targets[target_idx].conn) return 0;

    io_connect_t conn = targets[target_idx].conn;

    /* Clamp selector to target's range */
    selector = selector % (targets[target_idx].max_selector + 1);

    /* Prepare call arguments */
    uint64_t scalar_in[8] = {0};
    uint32_t scalar_in_count = 0;
    const void *struct_in = NULL;
    size_t struct_in_size = 0;
    uint64_t scalar_out[8] = {0};
    uint32_t scalar_out_count = 0;
    uint8_t struct_out[4096] = {0};
    size_t struct_out_size = 0;

    switch (call_type) {
    case 0: /* no args */
        break;

    case 1: /* scalar input only */
        scalar_in_count = scalar_count;
        for (uint32_t i = 0; i < scalar_in_count && (i * 8) < payload_size; i++) {
            memcpy(&scalar_in[i], payload + (i * 8),
                   (payload_size - i * 8) >= 8 ? 8 : (payload_size - i * 8));
        }
        break;

    case 2: /* struct input only */
        if (payload_size > 0) {
            struct_in = payload;
            struct_in_size = payload_size > 4096 ? 4096 : payload_size;
        }
        break;

    case 3: /* scalar + struct input */
        scalar_in_count = scalar_count;
        for (uint32_t i = 0; i < scalar_in_count && (i * 8) < payload_size; i++) {
            memcpy(&scalar_in[i], payload + (i * 8),
                   (payload_size - i * 8) >= 8 ? 8 : (payload_size - i * 8));
        }
        {
            size_t scalar_bytes = scalar_in_count * 8;
            if (payload_size > scalar_bytes) {
                struct_in = payload + scalar_bytes;
                struct_in_size = payload_size - scalar_bytes;
                if (struct_in_size > 4096) struct_in_size = 4096;
            }
        }
        break;

    case 4: /* scalar output query */
        scalar_out_count = scalar_count;
        break;

    case 5: /* struct output query */
        struct_out_size = sizeof(struct_out);
        break;
    }

    /* Make the IOKit call */
    IOConnectCallMethod(
        conn,
        selector,
        scalar_in_count > 0 ? scalar_in : NULL,
        scalar_in_count,
        struct_in_size > 0 ? struct_in : NULL,
        struct_in_size,
        scalar_out_count > 0 ? scalar_out : NULL,
        scalar_out_count > 0 ? &scalar_out_count : NULL,
        struct_out_size > 0 ? struct_out : NULL,
        struct_out_size > 0 ? &struct_out_size : NULL
    );

    /* We don't check return values — the fuzzer is looking for:
     * - Kernel panics (machine crashes)
     * - DEXT crashes (crash reports in /Library/Logs/DiagnosticReports/)
     * - Timing anomalies (detected by external monitoring)
     * - Unexpected behavior visible in system logs
     *
     * The kernel itself is the "sanitizer" here — any memory corruption
     * in kernel space will be caught by KASAN (if enabled) or manifest
     * as a panic.
     */

    return 0;
}
