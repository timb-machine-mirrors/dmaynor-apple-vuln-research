/*
 * iokit_fuzz.c — Structure-aware IOKit UserClient fuzzer (standalone)
 *
 * No libFuzzer dependency — uses arc4random for mutation.
 * Targets high-value services from Phase 5.4/5.6.
 *
 * BLOCKLIST: AppleSunriseBluetooth, AppleMobileFileIntegrity
 *
 * Build: clang -g -O2 -framework IOKit -framework CoreFoundation \
 *        -o iokit_fuzz iokit_fuzz.c
 *
 * Run:   ./iokit_fuzz [iterations] [target_index]
 *        ./iokit_fuzz 100000        # 100K iterations, all targets
 *        ./iokit_fuzz 50000 0       # 50K iterations, AppleKeyStore only
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <signal.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>

/* ========== BLOCKLIST ========== */
static const char *BLOCKLIST[] = {
    "AppleSunriseBluetooth", "AppleBluetoothModule",
    "AppleMobileFileIntegrity", "AppleSunriseWLAN",
    NULL
};
static int is_blocked(const char *n) {
    for (int i = 0; BLOCKLIST[i]; i++)
        if (strstr(n, BLOCKLIST[i])) return 1;
    return 0;
}

/* ========== TARGETS ========== */
typedef struct {
    const char *class_name;
    uint32_t max_sel;
    uint32_t type;
    io_connect_t conn;
    uint64_t calls;
    uint64_t interesting; /* non-standard returns */
} target_t;

static target_t targets[] = {
    {"AppleKeyStore",          200, 0, 0, 0, 0},
    {"AppleAPFSContainer",      82, 0, 0, 0, 0},
    {"IOTimeSyncUserClient",     8, 0, 0, 0, 0},
    {"AppleCredentialManager",   8, 0, 0, 0, 0},
    {NULL, 0, 0, 0, 0, 0}
};
static int num_targets = 4;

/* ========== STATS ========== */
static volatile int running = 1;
static uint64_t total_calls = 0;
static uint64_t total_interesting = 0;
static time_t start_time;

static void handle_sigint(int sig) {
    (void)sig;
    running = 0;
}

/* ========== MUTATION STRATEGIES ========== */

static void mutate_zero(uint8_t *buf, size_t size) {
    memset(buf, 0, size);
}

static void mutate_max(uint8_t *buf, size_t size) {
    memset(buf, 0xFF, size);
}

static void mutate_random(uint8_t *buf, size_t size) {
    arc4random_buf(buf, size);
}

static void mutate_boundary(uint8_t *buf, size_t size) {
    /* Fill with boundary values at uint32/uint64 positions */
    uint64_t boundaries[] = {0, 1, 0x7F, 0x80, 0xFF, 0x7FFF, 0x8000, 0xFFFF,
                             0x7FFFFFFF, 0x80000000, 0xFFFFFFFF,
                             0x7FFFFFFFFFFFFFFFULL, 0x8000000000000000ULL,
                             0xFFFFFFFFFFFFFFFFULL};
    int idx = arc4random() % (sizeof(boundaries)/sizeof(boundaries[0]));
    memset(buf, 0, size);
    if (size >= 8) {
        memcpy(buf, &boundaries[idx], 8);
    } else if (size >= 4) {
        uint32_t v = (uint32_t)boundaries[idx];
        memcpy(buf, &v, 4);
    }
}

static void mutate_bitflip(uint8_t *buf, size_t size) {
    arc4random_buf(buf, size);
    /* Flip a few random bits */
    int flips = (arc4random() % 8) + 1;
    for (int i = 0; i < flips; i++) {
        uint32_t pos = arc4random() % size;
        uint32_t bit = arc4random() % 8;
        buf[pos] ^= (1 << bit);
    }
}

typedef void (*mutator_fn)(uint8_t*, size_t);
static mutator_fn mutators[] = {
    mutate_zero, mutate_max, mutate_random,
    mutate_boundary, mutate_bitflip
};
static int num_mutators = 5;

/* ========== MAIN FUZZ LOOP ========== */

static void fuzz_one(target_t *t) {
    uint32_t sel = arc4random() % (t->max_sel + 1);
    uint32_t call_type = arc4random() % 6;
    int mut_idx = arc4random() % num_mutators;

    uint64_t scalar_in[8] = {0};
    uint32_t scalar_in_cnt = 0;
    uint8_t struct_buf[512];
    size_t struct_size = 0;
    uint64_t scalar_out[8] = {0};
    uint32_t scalar_out_cnt = 0;
    uint8_t struct_out[4096] = {0};
    size_t struct_out_size = 0;

    switch (call_type) {
    case 0: /* no args */
        break;
    case 1: /* scalar in */
        scalar_in_cnt = (arc4random() % 8) + 1;
        for (uint32_t i = 0; i < scalar_in_cnt; i++)
            scalar_in[i] = ((uint64_t)arc4random() << 32) | arc4random();
        break;
    case 2: /* struct in */
        struct_size = (arc4random() % 512) + 1;
        mutators[mut_idx](struct_buf, struct_size);
        break;
    case 3: /* scalar + struct */
        scalar_in_cnt = (arc4random() % 4) + 1;
        for (uint32_t i = 0; i < scalar_in_cnt; i++)
            scalar_in[i] = ((uint64_t)arc4random() << 32) | arc4random();
        struct_size = (arc4random() % 256) + 1;
        mutators[mut_idx](struct_buf, struct_size);
        break;
    case 4: /* scalar out */
        scalar_out_cnt = (arc4random() % 8) + 1;
        break;
    case 5: /* struct out */
        struct_out_size = sizeof(struct_out);
        break;
    }

    kern_return_t kr = IOConnectCallMethod(
        t->conn, sel,
        scalar_in_cnt > 0 ? scalar_in : NULL, scalar_in_cnt,
        struct_size > 0 ? struct_buf : NULL, struct_size,
        scalar_out_cnt > 0 ? scalar_out : NULL,
        scalar_out_cnt > 0 ? &scalar_out_cnt : NULL,
        struct_out_size > 0 ? struct_out : NULL,
        struct_out_size > 0 ? &struct_out_size : NULL
    );

    t->calls++;
    total_calls++;

    /* Track interesting (non-standard) results */
    if (kr != 0xe00002c1 && /* BadArgument */
        kr != 0xe00002d8 && /* NotPrivileged */
        kr != 0xe00002cd && /* Unsupported */
        kr != 0xe00002bc && /* Error */
        kr != 0xe00002be)   /* ExclusiveAccess */
    {
        t->interesting++;
        total_interesting++;
        if (kr == KERN_SUCCESS) {
            printf("[!] SUCCESS: %s sel=%u type=%u mut=%d scalar_in=%u struct_sz=%zu\n",
                   t->class_name, sel, call_type, mut_idx, scalar_in_cnt, struct_size);
        } else {
            printf("[?] UNUSUAL: %s sel=%u kr=0x%08x type=%u\n",
                   t->class_name, sel, kr, call_type);
        }
    }
}

int main(int argc, char **argv) {
    uint64_t max_iters = 100000;
    int target_filter = -1; /* -1 = all */

    if (argc > 1) max_iters = strtoull(argv[1], NULL, 10);
    if (argc > 2) target_filter = atoi(argv[2]);

    printf("IOKit UserClient Fuzzer\n");
    printf("=======================\n");
    printf("PID: %d, UID: %d\n", getpid(), getuid());
    printf("Iterations: %llu\n", max_iters);
    printf("Target: %s\n\n", target_filter >= 0 ?
           targets[target_filter].class_name : "ALL");

    signal(SIGINT, handle_sigint);
    start_time = time(NULL);

    /* Open targets */
    for (int i = 0; i < num_targets; i++) {
        if (is_blocked(targets[i].class_name)) {
            printf("BLOCKED: %s\n", targets[i].class_name);
            continue;
        }
        io_service_t svc = IOServiceGetMatchingService(
            kIOMainPortDefault,
            IOServiceMatching(targets[i].class_name));
        if (!svc) {
            printf("Not found: %s\n", targets[i].class_name);
            continue;
        }
        io_connect_t conn;
        kern_return_t kr = IOServiceOpen(svc, mach_task_self(), targets[i].type, &conn);
        IOObjectRelease(svc);
        if (kr == KERN_SUCCESS) {
            targets[i].conn = conn;
            printf("Opened: %s (conn=0x%x)\n", targets[i].class_name, conn);
        } else {
            printf("Open failed: %s (0x%x)\n", targets[i].class_name, kr);
        }
    }

    printf("\nFuzzing...\n\n");

    /* Main loop */
    for (uint64_t i = 0; i < max_iters && running; i++) {
        int tidx;
        if (target_filter >= 0) {
            tidx = target_filter;
        } else {
            tidx = arc4random() % num_targets;
        }

        if (!targets[tidx].conn) continue;
        fuzz_one(&targets[tidx]);

        /* Progress every 10K */
        if (i > 0 && (i % 10000) == 0) {
            time_t elapsed = time(NULL) - start_time;
            if (elapsed == 0) elapsed = 1;
            printf("[%llu] %llu calls, %llu interesting, %llu/sec\n",
                   i, total_calls, total_interesting,
                   total_calls / (uint64_t)elapsed);
        }
    }

    /* Summary */
    time_t elapsed = time(NULL) - start_time;
    if (elapsed == 0) elapsed = 1;

    printf("\n=== RESULTS ===\n");
    printf("Total calls:      %llu\n", total_calls);
    printf("Total interesting: %llu\n", total_interesting);
    printf("Duration:         %lds\n", elapsed);
    printf("Rate:             %llu/sec\n\n", total_calls / (uint64_t)elapsed);

    for (int i = 0; i < num_targets; i++) {
        if (targets[i].calls > 0) {
            printf("  %-25s  calls=%8llu  interesting=%llu\n",
                   targets[i].class_name, targets[i].calls, targets[i].interesting);
        }
    }

    /* Cleanup */
    for (int i = 0; i < num_targets; i++) {
        if (targets[i].conn) IOServiceClose(targets[i].conn);
    }

    return 0;
}
