/*
 * selfcounts_probe.c — Exhaustive test of thread_selfcounts Mach trap
 * Tests all kinds (0-16) and various buffer sizes to map the full interface.
 *
 * Compile: clang -o selfcounts_probe selfcounts_probe.c
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>

extern int thread_selfcounts(int kind, void *buf, size_t size);

int main(void) {
    printf("selfcounts_probe — Exhaustive thread_selfcounts Test\n");
    printf("pid: %d  uid: %d\n", getpid(), getuid());
    printf("============================================================\n\n");

    /* Test all kinds 0-16 */
    for (int kind = 0; kind <= 16; kind++) {
        uint64_t buf[32] = {0};

        /* Try various sizes */
        size_t sizes[] = {8, 16, 24, 32, 48, 64, 128, 256};
        int found = 0;

        for (int si = 0; si < 8; si++) {
            memset(buf, 0, sizeof(buf));
            errno = 0;
            int ret = thread_selfcounts(kind, buf, sizes[si]);

            if (ret == 0) {
                if (!found) {
                    printf("kind=%d: ACCESSIBLE\n", kind);
                    found = 1;
                }
                printf("  size=%3zu: ", sizes[si]);
                int nonzero = 0;
                for (size_t j = 0; j < sizes[si]/8; j++) {
                    if (buf[j] != 0) nonzero++;
                }
                printf("%d/%zu non-zero values: ", nonzero, sizes[si]/8);
                for (size_t j = 0; j < sizes[si]/8 && j < 8; j++) {
                    printf("[%zu]=%llu ", j, buf[j]);
                }
                printf("\n");
            }
        }

        if (!found) {
            /* Try with minimal size to distinguish "invalid kind" from "wrong size" */
            uint64_t tiny = 0;
            errno = 0;
            int ret = thread_selfcounts(kind, &tiny, sizeof(tiny));
            printf("kind=%d: BLOCKED (ret=%d, errno=%d)\n", kind, ret, errno);
        }
    }

    /* Detailed kind=1 analysis */
    printf("\n=== Detailed kind=1 analysis ===\n");
    {
        /* Do known amount of work, measure */
        struct { uint64_t instructions; uint64_t cycles; } c1 = {0}, c2 = {0};
        thread_selfcounts(1, &c1, sizeof(c1));

        /* 10M iterations of simple math */
        volatile uint64_t x = 0;
        for (volatile int i = 0; i < 10000000; i++) x += i;

        thread_selfcounts(1, &c2, sizeof(c2));
        printf("  10M loop iterations:\n");
        printf("    instructions: %llu (%.1f per iteration)\n",
               c2.instructions - c1.instructions,
               (double)(c2.instructions - c1.instructions) / 10000000.0);
        printf("    cycles:       %llu (%.1f per iteration)\n",
               c2.cycles - c1.cycles,
               (double)(c2.cycles - c1.cycles) / 10000000.0);
        double ipc = (double)(c2.instructions - c1.instructions) /
                     (double)(c2.cycles - c1.cycles);
        printf("    IPC: %.3f\n", ipc);
    }

    /* Test if counters are monotonic or per-sample */
    printf("\n=== Monotonicity test ===\n");
    {
        struct { uint64_t instructions; uint64_t cycles; } samples[5];
        for (int i = 0; i < 5; i++) {
            thread_selfcounts(1, &samples[i], sizeof(samples[i]));
            /* Small work between samples */
            volatile uint64_t x = 0;
            for (volatile int j = 0; j < 100000; j++) x += j;
        }
        printf("  instructions: ");
        for (int i = 0; i < 5; i++) printf("%llu ", samples[i].instructions);
        printf("\n  cycles:       ");
        for (int i = 0; i < 5; i++) printf("%llu ", samples[i].cycles);
        printf("\n  Monotonic: %s\n",
               (samples[4].instructions > samples[3].instructions &&
                samples[3].instructions > samples[2].instructions) ? "YES" : "NO");
    }

    printf("\n============================================================\n");
    printf("selfcounts_probe complete\n");
    return 0;
}
