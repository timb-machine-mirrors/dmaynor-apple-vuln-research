/*
 * uc_fuzz.c — IOKit UserClient fuzzing harness
 *
 * Black-box fuzzer for unprivileged IOKit UserClient external methods.
 * Generates mutated inputs (scalar and struct) and calls IOConnectCallMethod.
 * Monitors for crashes via return codes and timing anomalies.
 *
 * Usage:
 *   ./uc_fuzz <service> <selector> [--scalar N] [--struct-size N] [--iterations N] [--seed N]
 *   ./uc_fuzz AppleKeyStore 0-163 --iterations 10000
 *   ./uc_fuzz AppleAPFSContainer 22 --struct-size 256 --iterations 5000
 *
 * Authorized security research tool for MacBook Neo (A18 Pro).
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
#define DEFAULT_STRUCT_SIZE 256

/* Mutation strategies */
typedef enum {
    MUT_ZERO,           /* All zeros */
    MUT_MAX,            /* All 0xFF */
    MUT_RANDOM,         /* Random bytes */
    MUT_BOUNDARY,       /* Boundary values (0, 1, -1, INT_MAX, etc.) */
    MUT_BIT_FLIP,       /* Flip random bits */
    MUT_BYTE_SET,       /* Set random bytes to interesting values */
    MUT_TRUNCATE,       /* Shorter than expected */
    MUT_EXTEND,         /* Longer than expected */
    MUT_COUNT
} mutation_t;

static const char *mut_names[] = {
    "zero", "max", "random", "boundary", "bit-flip", "byte-set", "truncate", "extend"
};

/* Interesting scalar values for boundary testing */
static const uint64_t interesting_scalars[] = {
    0, 1, 2, 0xFF, 0x100, 0xFFFF, 0x10000, 0xFFFFFFFF,
    0x100000000ULL, 0x7FFFFFFFULL, 0x80000000ULL, 0xFFFFFFFFFFFFFFFFULL,
    0x7FFFFFFFFFFFFFFFULL, 0x8000000000000000ULL,
    0x4141414141414141ULL, /* AAAA pattern */
    0xDEADBEEFDEADBEEFULL,
    (uint64_t)-1, (uint64_t)-2,
};
#define NUM_INTERESTING (sizeof(interesting_scalars) / sizeof(interesting_scalars[0]))

/* RNG state (xoshiro256**) */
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
    /* SplitMix64 to seed xoshiro */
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
            for (int i = 0; i < count; i++)
                scalars[i] = rng_next();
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
        default:
            for (int i = 0; i < count; i++)
                scalars[i] = rng_next();
            break;
    }
}

/* Generate mutated struct input */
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
            /* Place interesting values at key offsets */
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
                uint8_t interesting_bytes[] = {0, 1, 0x7F, 0x80, 0xFF, 0x41};
                buf[pos] = interesting_bytes[rng_next() % 6];
            }
            break;
        case MUT_TRUNCATE:
            size = (rng_next() % max_size) + 1;  /* At least 1 byte */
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

typedef struct {
    uint32_t selector;
    mutation_t mutation;
    int scalar_count;
    size_t struct_size;
    kern_return_t result;
    uint64_t duration_us;
    bool interesting;
    char note[128];
} fuzz_result_t;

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
        fprintf(stderr, "Failed to open %s: 0x%08x\n", service_name, kr);
        return 0;
    }
    return conn;
}

static uint64_t time_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

static void fuzz_one(io_connect_t conn, uint32_t sel, int scalar_count,
                     size_t struct_size, fuzz_result_t *res) {
    uint64_t scalar_in[MAX_SCALAR_IN];
    uint64_t scalar_out[MAX_SCALAR_OUT];
    uint32_t scalar_out_cnt = MAX_SCALAR_OUT;
    uint8_t struct_in[MAX_STRUCT_SIZE];
    uint8_t struct_out[MAX_STRUCT_SIZE];
    size_t struct_out_size = MAX_STRUCT_SIZE;

    mutation_t mut = rng_next() % MUT_COUNT;
    res->selector = sel;
    res->mutation = mut;
    res->scalar_count = scalar_count;
    res->note[0] = '\0';
    res->interesting = false;

    /* Generate inputs */
    mutate_scalars(scalar_in, scalar_count, mut);
    size_t actual_struct_size = 0;
    if (struct_size > 0) {
        actual_struct_size = mutate_struct(struct_in, struct_size, mut);
    }
    res->struct_size = actual_struct_size;

    /* Time the call */
    uint64_t start = time_us();

    kern_return_t kr = IOConnectCallMethod(
        conn, sel,
        scalar_count > 0 ? scalar_in : NULL, scalar_count,
        actual_struct_size > 0 ? struct_in : NULL, actual_struct_size,
        scalar_out, &scalar_out_cnt,
        struct_out, &struct_out_size
    );

    uint64_t end = time_us();
    res->result = kr;
    res->duration_us = end - start;

    /* Flag interesting results */
    if (kr == KERN_SUCCESS) {
        res->interesting = true;
        snprintf(res->note, sizeof(res->note), "SUCCESS with mutated input");
    } else if (res->duration_us > 100000) { /* >100ms = suspiciously slow */
        res->interesting = true;
        snprintf(res->note, sizeof(res->note), "SLOW: %llu us", res->duration_us);
    } else if (kr != kIOReturnBadArgument &&
               kr != kIOReturnNotPrivileged &&
               kr != kIOReturnUnsupported &&
               kr != kIOReturnError &&
               kr != kIOReturnExclusiveAccess &&
               kr != kIOReturnNotOpen) {
        /* Unexpected error code */
        res->interesting = true;
        snprintf(res->note, sizeof(res->note), "UNEXPECTED: 0x%08x", kr);
    }
}

static volatile bool running = true;

static void sigint_handler(int sig) {
    (void)sig;
    running = false;
}

static void parse_selector_range(const char *range_str, uint32_t *start, uint32_t *end) {
    char *dash = strchr(range_str, '-');
    if (dash) {
        *start = (uint32_t)atoi(range_str);
        *end = (uint32_t)atoi(dash + 1);
    } else {
        *start = *end = (uint32_t)atoi(range_str);
    }
}

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <service> <selector|start-end> [options]\n", argv[0]);
        fprintf(stderr, "Options:\n");
        fprintf(stderr, "  --scalar N      Number of scalar inputs (default: varies)\n");
        fprintf(stderr, "  --struct-size N Struct input size in bytes (default: %d)\n", DEFAULT_STRUCT_SIZE);
        fprintf(stderr, "  --iterations N  Number of fuzz iterations (default: %d)\n", DEFAULT_ITERATIONS);
        fprintf(stderr, "  --seed N        RNG seed (default: time-based)\n");
        fprintf(stderr, "\nExamples:\n");
        fprintf(stderr, "  %s AppleKeyStore 0-163 --iterations 10000\n", argv[0]);
        fprintf(stderr, "  %s AppleAPFSContainer 22 --struct-size 256\n", argv[0]);
        return 1;
    }

    const char *service_name = argv[1];
    uint32_t sel_start, sel_end;
    parse_selector_range(argv[2], &sel_start, &sel_end);

    int scalar_count = 0;   /* 0 = auto (try both) */
    size_t struct_size = DEFAULT_STRUCT_SIZE;
    int iterations = DEFAULT_ITERATIONS;
    uint64_t seed = (uint64_t)time(NULL) ^ (uint64_t)getpid();

    for (int i = 3; i < argc; i++) {
        if (strcmp(argv[i], "--scalar") == 0 && i + 1 < argc)
            scalar_count = atoi(argv[++i]);
        else if (strcmp(argv[i], "--struct-size") == 0 && i + 1 < argc)
            struct_size = (size_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--iterations") == 0 && i + 1 < argc)
            iterations = atoi(argv[++i]);
        else if (strcmp(argv[i], "--seed") == 0 && i + 1 < argc)
            seed = (uint64_t)atoll(argv[++i]);
    }

    if (struct_size > MAX_STRUCT_SIZE) struct_size = MAX_STRUCT_SIZE;

    rng_seed(seed);
    signal(SIGINT, sigint_handler);

    printf("=== IOKit UserClient Fuzzer ===\n");
    printf("Target: %s sel %u-%u\n", service_name, sel_start, sel_end);
    printf("Scalars: %d, Struct size: %zu, Iterations: %d, Seed: %llu\n",
           scalar_count, struct_size, iterations, seed);
    printf("Press Ctrl-C to stop\n\n");

    io_connect_t conn = open_target(service_name);
    if (!conn) {
        fprintf(stderr, "Failed to open service\n");
        return 1;
    }

    int total = 0, interesting = 0;
    int sel_count = sel_end - sel_start + 1;

    for (int iter = 0; iter < iterations && running; iter++) {
        uint32_t sel = sel_start + (rng_next() % sel_count);

        /* Vary calling convention */
        int sc = scalar_count;
        size_t ss = struct_size;

        if (sc == 0) {
            /* Auto: randomly choose scalar count */
            int modes[] = {0, 1, 2, 4, 8, 16};
            sc = modes[rng_next() % 6];
        }

        /* Randomly include/exclude struct */
        if (rng_next() % 3 == 0) ss = 0;

        fuzz_result_t res;
        fuzz_one(conn, sel, sc, ss, &res);
        total++;

        if (res.interesting) {
            interesting++;
            printf("[%d] sel=%u mut=%s sc=%d ss=%zu -> 0x%08x (%llu us) %s\n",
                   iter, res.selector, mut_names[res.mutation],
                   res.scalar_count, res.struct_size,
                   res.result, res.duration_us, res.note);
        }

        /* Progress every 1000 iterations */
        if ((iter + 1) % 1000 == 0) {
            fprintf(stderr, "  [%d/%d] %d interesting findings\n", iter + 1, iterations, interesting);
        }
    }

    IOServiceClose(conn);

    printf("\n=== Summary ===\n");
    printf("Total iterations: %d\n", total);
    printf("Interesting findings: %d\n", interesting);
    printf("Seed: %llu (reproduce with --seed %llu)\n", seed, seed);

    return interesting > 0 ? 0 : 1;
}
