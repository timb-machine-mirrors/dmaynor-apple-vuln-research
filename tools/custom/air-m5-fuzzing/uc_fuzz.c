/*
 * uc_fuzz.c -- IOKit UserClient fuzzing harness with timing anomaly detection
 *
 * Enhanced fuzzer for MacBook Air M5 (T8142, Mac17,3).
 * Mutation strategies: zero, max, random, boundary, bit-flip, byte-set, truncate, extend
 * Per-selector fuzzing with seed reproducibility.
 * Timing anomaly detection: >10x rolling average = flag.
 *
 * Usage:
 *   ./uc_fuzz <service> <selector-range> [--iterations N] [--seed N]
 *   ./uc_fuzz AppleKeyStore 0-50 --iterations 1000
 *   ./uc_fuzz IOSurfaceRoot 0-20 --iterations 500
 *
 * Authorized security research tool.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#include <signal.h>
#include <unistd.h>
#include <sys/time.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOReturn.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>

#define MAX_SCALAR_IN   16
#define MAX_SCALAR_OUT  16
#define MAX_STRUCT_SIZE 8192
#define DEFAULT_ITERATIONS 1000
#define MAX_SELECTORS 512

/* Mutation strategies */
typedef enum {
    MUT_ZERO,           /* All zeros */
    MUT_MAX,            /* All 0xFFFFFFFF / 0xFF */
    MUT_RANDOM,         /* Random bytes */
    MUT_BOUNDARY,       /* Boundary values */
    MUT_BIT_FLIP,       /* Flip random bits in random data */
    MUT_BYTE_SET,       /* Set random bytes to interesting vals */
    MUT_TRUNCATE,       /* Shorter than expected */
    MUT_EXTEND,         /* Max size */
    MUT_COUNT
} mutation_t;

static const char *mut_names[] = {
    "zero", "max", "random", "boundary", "bit-flip", "byte-set", "truncate", "extend"
};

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
        case kIOReturnInternalError:   return "InternalErr";
        case kIOReturnAborted:         return "Aborted";
        case kIOReturnBusy:            return "Busy";
        case kIOReturnOffline:         return "Offline";
        default:                       return "Other";
    }
}

/* Interesting scalar values for boundary testing */
static const uint64_t interesting_scalars[] = {
    0, 1, 2, 0x7F, 0x80, 0xFF, 0x100, 0x7FFF, 0x8000, 0xFFFF,
    0x10000, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF,
    0x100000000ULL, 0x7FFFFFFFFFFFFFFFULL, 0x8000000000000000ULL,
    0xFFFFFFFFFFFFFFFFULL,
    (uint64_t)-1, (uint64_t)-2,
};
#define NUM_INTERESTING (sizeof(interesting_scalars) / sizeof(interesting_scalars[0]))

/* xoshiro256** PRNG for reproducibility */
static uint64_t rng_state[4];

static uint64_t rotl(uint64_t x, int k) {
    return (x << k) | (x >> (64 - k));
}

static uint64_t rng_next(void) {
    uint64_t result = rotl(rng_state[1] * 5, 7) * 9;
    uint64_t t = rng_state[1] << 17;
    rng_state[2] ^= rng_state[0];
    rng_state[3] ^= rng_state[1];
    rng_state[1] ^= rng_state[2];
    rng_state[0] ^= rng_state[3];
    rng_state[2] ^= t;
    rng_state[3] = rotl(rng_state[3], 45);
    return result;
}

static void rng_seed(uint64_t seed) {
    for (int i = 0; i < 4; i++) {
        seed += 0x9E3779B97F4A7C15ULL;
        uint64_t z = seed;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        rng_state[i] = z ^ (z >> 31);
    }
}

static void fill_random(uint8_t *buf, size_t len) {
    for (size_t i = 0; i < len; i += 8) {
        uint64_t r = rng_next();
        size_t n = (len - i < 8) ? (len - i) : 8;
        memcpy(buf + i, &r, n);
    }
}

static uint64_t time_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

/* Per-selector timing stats for anomaly detection */
typedef struct {
    uint64_t total_us;
    uint64_t count;
    uint64_t max_us;
    uint64_t min_us;
    int anomaly_count;
} selector_stats_t;

static selector_stats_t sel_stats[MAX_SELECTORS];

/* Return code tracking per selector */
typedef struct {
    kern_return_t codes[64];
    int code_count;
} selector_codes_t;

static selector_codes_t sel_codes[MAX_SELECTORS];

static void record_code(uint32_t sel, kern_return_t kr) {
    if (sel >= MAX_SELECTORS) return;
    selector_codes_t *sc = &sel_codes[sel];
    for (int i = 0; i < sc->code_count; i++) {
        if (sc->codes[i] == kr) return;
    }
    if (sc->code_count < 64) {
        sc->codes[sc->code_count++] = kr;
    }
}

/* Generate mutated scalar inputs */
static void mutate_scalars(uint64_t *scalars, int count, mutation_t mut) {
    switch (mut) {
        case MUT_ZERO:
            memset(scalars, 0, count * sizeof(uint64_t));
            break;
        case MUT_MAX:
            memset(scalars, 0xFF, count * sizeof(uint64_t));
            break;
        case MUT_RANDOM:
            for (int i = 0; i < count; i++) scalars[i] = rng_next();
            break;
        case MUT_BOUNDARY:
            for (int i = 0; i < count; i++)
                scalars[i] = interesting_scalars[rng_next() % NUM_INTERESTING];
            break;
        case MUT_BIT_FLIP:
            for (int i = 0; i < count; i++) {
                scalars[i] = rng_next();
                scalars[i] ^= (1ULL << (rng_next() % 64));
            }
            break;
        case MUT_BYTE_SET:
            for (int i = 0; i < count; i++) {
                scalars[i] = rng_next();
                int byte_pos = rng_next() % 8;
                uint8_t *p = (uint8_t *)&scalars[i];
                uint8_t vals[] = {0, 1, 0x7F, 0x80, 0xFF};
                p[byte_pos] = vals[rng_next() % 5];
            }
            break;
        case MUT_TRUNCATE:
            /* Use fewer scalars worth of useful data */
            memset(scalars, 0, count * sizeof(uint64_t));
            if (count > 0) scalars[0] = rng_next();
            break;
        case MUT_EXTEND:
            for (int i = 0; i < count; i++) scalars[i] = rng_next();
            break;
        default:
            for (int i = 0; i < count; i++) scalars[i] = rng_next();
            break;
    }
}

/* Generate mutated struct input, return actual size */
static size_t mutate_struct(uint8_t *buf, size_t max_size, mutation_t mut) {
    size_t size = max_size;

    switch (mut) {
        case MUT_ZERO:
            memset(buf, 0, size);
            break;
        case MUT_MAX:
            memset(buf, 0xFF, size);
            break;
        case MUT_RANDOM:
            fill_random(buf, size);
            break;
        case MUT_BOUNDARY:
            memset(buf, 0, size);
            for (size_t off = 0; off + 8 <= size; off += 8) {
                uint64_t val = interesting_scalars[rng_next() % NUM_INTERESTING];
                memcpy(buf + off, &val, 8);
            }
            break;
        case MUT_BIT_FLIP:
            fill_random(buf, size);
            for (int i = 0; i < 8; i++) {
                size_t pos = rng_next() % size;
                buf[pos] ^= (1 << (rng_next() % 8));
            }
            break;
        case MUT_BYTE_SET:
            fill_random(buf, size);
            for (int i = 0; i < 16; i++) {
                size_t pos = rng_next() % size;
                uint8_t interesting[] = {0, 1, 0x7F, 0x80, 0xFF, 0x41, 0x00};
                buf[pos] = interesting[rng_next() % 7];
            }
            break;
        case MUT_TRUNCATE:
            size = (rng_next() % (max_size > 1 ? max_size : 1)) + 1;
            fill_random(buf, size);
            break;
        case MUT_EXTEND:
            size = max_size;
            fill_random(buf, size);
            break;
        default:
            fill_random(buf, size);
            break;
    }
    return size;
}

static io_connect_t open_target(const char *service_name) {
    io_service_t service;
    io_connect_t conn = 0;
    io_iterator_t iter;
    kern_return_t kr;

    CFMutableDictionaryRef match = IOServiceMatching(service_name);
    if (!match) return 0;

    kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) return 0;

    service = IOIteratorNext(iter);
    IOObjectRelease(iter);
    if (!service) return 0;

    kr = IOServiceOpen(service, mach_task_self(), 0, &conn);
    IOObjectRelease(service);
    if (kr != KERN_SUCCESS) {
        fprintf(stderr, "Failed to open %s: 0x%08x (%s)\n", service_name, kr, err_name(kr));
        return 0;
    }
    return conn;
}

static volatile bool running = true;

static void sigint_handler(int sig) {
    (void)sig;
    running = false;
}

static void parse_selector_range(const char *s, uint32_t *start, uint32_t *end) {
    char *dash = strchr(s, '-');
    if (dash) {
        *start = (uint32_t)atoi(s);
        *end = (uint32_t)atoi(dash + 1);
    } else {
        *start = *end = (uint32_t)atoi(s);
    }
}

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <service> <selector|start-end> [options]\n", argv[0]);
        fprintf(stderr, "Options:\n");
        fprintf(stderr, "  --iterations N  Fuzz iterations (default: %d)\n", DEFAULT_ITERATIONS);
        fprintf(stderr, "  --seed N        RNG seed for reproducibility\n");
        fprintf(stderr, "  --struct-size N Max struct size (default: 256)\n");
        fprintf(stderr, "\nMutation strategies: zero, max, random, boundary, bit-flip, byte-set, truncate, extend\n");
        fprintf(stderr, "Timing anomaly: >10x rolling average per selector\n");
        return 1;
    }

    const char *service_name = argv[1];
    uint32_t sel_start, sel_end;
    parse_selector_range(argv[2], &sel_start, &sel_end);

    int iterations = DEFAULT_ITERATIONS;
    uint64_t seed = (uint64_t)time(NULL) ^ (uint64_t)getpid();
    size_t struct_size = 256;

    for (int i = 3; i < argc; i++) {
        if (strcmp(argv[i], "--iterations") == 0 && i + 1 < argc)
            iterations = atoi(argv[++i]);
        else if (strcmp(argv[i], "--seed") == 0 && i + 1 < argc)
            seed = (uint64_t)atoll(argv[++i]);
        else if (strcmp(argv[i], "--struct-size") == 0 && i + 1 < argc)
            struct_size = (size_t)atoi(argv[++i]);
    }

    if (struct_size > MAX_STRUCT_SIZE) struct_size = MAX_STRUCT_SIZE;
    if (sel_end >= MAX_SELECTORS) sel_end = MAX_SELECTORS - 1;

    rng_seed(seed);
    signal(SIGINT, sigint_handler);

    /* Initialize stats */
    memset(sel_stats, 0, sizeof(sel_stats));
    memset(sel_codes, 0, sizeof(sel_codes));
    for (uint32_t s = sel_start; s <= sel_end; s++) {
        sel_stats[s].min_us = UINT64_MAX;
    }

    printf("=== IOKit UserClient Fuzzer (M5/T8142) ===\n");
    printf("Platform: MacBook Air M5 (Mac17,3)\n");
    printf("Target: %s sel %u-%u\n", service_name, sel_start, sel_end);
    printf("Iterations: %d, Struct size: %zu, Seed: %llu\n", iterations, struct_size, seed);
    printf("Mutations: zero, max, random, boundary, bit-flip, byte-set, truncate, extend\n");
    printf("Anomaly threshold: >10x average timing\n");
    printf("Press Ctrl-C to stop\n\n");

    io_connect_t conn = open_target(service_name);
    if (!conn) {
        fprintf(stderr, "FATAL: Cannot open %s\n", service_name);
        return 1;
    }

    int total = 0, interesting = 0, timing_anomalies = 0;
    int sel_count = sel_end - sel_start + 1;

    uint64_t scalar_in[MAX_SCALAR_IN];
    uint64_t scalar_out[MAX_SCALAR_OUT];
    uint32_t scalar_out_cnt;
    uint8_t struct_in[MAX_STRUCT_SIZE];
    uint8_t struct_out[MAX_STRUCT_SIZE];
    size_t struct_out_size;

    for (int iter = 0; iter < iterations && running; iter++) {
        uint32_t sel = sel_start + (rng_next() % sel_count);
        mutation_t mut = rng_next() % MUT_COUNT;

        /* Randomly choose calling convention */
        int modes[] = {0, 1, 2, 4, 8};
        int sc = modes[rng_next() % 5];
        size_t ss = (rng_next() % 3 == 0) ? 0 : struct_size;

        /* Generate mutated inputs */
        mutate_scalars(scalar_in, sc, mut);
        size_t actual_ss = 0;
        if (ss > 0) actual_ss = mutate_struct(struct_in, ss, mut);

        scalar_out_cnt = MAX_SCALAR_OUT;
        struct_out_size = MAX_STRUCT_SIZE;

        /* Time the call */
        uint64_t t0 = time_us();
        kern_return_t kr = IOConnectCallMethod(
            conn, sel,
            sc > 0 ? scalar_in : NULL, sc,
            actual_ss > 0 ? struct_in : NULL, actual_ss,
            scalar_out, &scalar_out_cnt,
            struct_out, &struct_out_size
        );
        uint64_t t1 = time_us();
        uint64_t dur = t1 - t0;

        total++;
        record_code(sel, kr);

        /* Update stats */
        selector_stats_t *st = &sel_stats[sel];
        st->total_us += dur;
        st->count++;
        if (dur > st->max_us) st->max_us = dur;
        if (dur < st->min_us) st->min_us = dur;

        /* Check for timing anomaly: >10x rolling average */
        bool timing_anomaly = false;
        if (st->count > 5) {
            uint64_t avg = st->total_us / st->count;
            if (avg > 0 && dur > avg * 10) {
                timing_anomaly = true;
                timing_anomalies++;
                st->anomaly_count++;
            }
        }

        /* Flag interesting results */
        bool is_interesting = false;
        const char *note = "";

        if (kr == kIOReturnSuccess) {
            is_interesting = true;
            note = "SUCCESS-with-fuzz";
        } else if (kr == kIOReturnNotPermitted) {
            is_interesting = true;
            note = "NotPermitted";
        } else if (timing_anomaly) {
            is_interesting = true;
            note = "TIMING-ANOMALY";
        } else if (kr != kIOReturnBadArgument &&
                   kr != kIOReturnNotPrivileged &&
                   kr != kIOReturnUnsupported &&
                   kr != kIOReturnError &&
                   kr != kIOReturnExclusiveAccess &&
                   kr != kIOReturnNotOpen &&
                   kr != (kern_return_t)0xe00002bc) {
            is_interesting = true;
            note = "UNEXPECTED-CODE";
        }

        if (is_interesting) {
            interesting++;
            uint64_t avg = st->count > 0 ? st->total_us / st->count : 0;
            printf("[iter=%d] sel=%u mut=%-10s sc=%d ss=%zu -> 0x%08x (%s) %llu us (avg=%llu) %s\n",
                   iter, sel, mut_names[mut], sc, actual_ss,
                   kr, err_name(kr), dur, avg, note);
        }

        if ((iter + 1) % 1000 == 0) {
            fprintf(stderr, "  [%d/%d] interesting=%d timing_anomalies=%d\n",
                    iter + 1, iterations, interesting, timing_anomalies);
        }
    }

    IOServiceClose(conn);

    /* Print per-selector summary */
    printf("\n=== Per-Selector Summary ===\n");
    printf("%-5s %8s %8s %8s %8s %8s %s\n",
           "Sel", "Calls", "AvgUs", "MinUs", "MaxUs", "Anomaly", "ReturnCodes");

    for (uint32_t s = sel_start; s <= sel_end; s++) {
        selector_stats_t *st = &sel_stats[s];
        if (st->count == 0) continue;

        uint64_t avg = st->total_us / st->count;
        printf("%-5u %8llu %8llu %8llu %8llu %8d  ",
               s, st->count, avg, st->min_us, st->max_us, st->anomaly_count);

        selector_codes_t *sc = &sel_codes[s];
        for (int i = 0; i < sc->code_count; i++) {
            if (i > 0) printf(",");
            printf("%s", err_name(sc->codes[i]));
        }
        printf("\n");
    }

    printf("\n=== Final Summary ===\n");
    printf("Service: %s\n", service_name);
    printf("Selectors: %u-%u\n", sel_start, sel_end);
    printf("Total iterations: %d\n", total);
    printf("Interesting findings: %d\n", interesting);
    printf("Timing anomalies: %d\n", timing_anomalies);
    printf("Seed: %llu (reproduce with --seed %llu)\n", seed, seed);

    return 0;
}
