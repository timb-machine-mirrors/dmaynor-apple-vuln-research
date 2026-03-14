/*
 * pmc_reader.c — Read performance counters via thread_selfcounts
 * Tests whether cross-process activity is visible through self-counters.
 *
 * Compile: clang -o pmc_reader pmc_reader.c
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <mach/mach_time.h>

extern int thread_selfcounts(int kind, void *buf, size_t size);

struct perf_counts {
    uint64_t instructions;
    uint64_t cycles;
};

static volatile int keep_running = 1;

void sighandler(int sig) { keep_running = 0; }

/* Sample counters at high frequency, print deltas */
static void sample_loop(int samples, int interval_us, const char *label) {
    struct perf_counts prev = {0}, curr = {0};
    thread_selfcounts(1, &prev, sizeof(prev));

    fprintf(stdout, "\n--- %s: %d samples at %d us intervals ---\n", label, samples, interval_us);
    fprintf(stdout, "%8s %15s %15s %10s\n", "sample", "delta_insn", "delta_cyc", "IPC*1000");
    fflush(stdout);

    for (int i = 0; i < samples && keep_running; i++) {
        usleep(interval_us);
        thread_selfcounts(1, &curr, sizeof(curr));

        uint64_t di = curr.instructions - prev.instructions;
        uint64_t dc = curr.cycles - prev.cycles;
        uint64_t ipc1000 = dc > 0 ? (di * 1000) / dc : 0;

        fprintf(stdout, "%8d %15llu %15llu %10llu\n", i, di, dc, ipc1000);
        prev = curr;
    }
    fflush(stdout);
}

/* Worker: do CPU-intensive work (busy loop) */
static void worker_busy(void) {
    volatile uint64_t x = 0;
    while (keep_running) {
        for (int i = 0; i < 10000000; i++) x += i * i;
    }
    _exit(0);
}

/* Worker: do memory-intensive work (cache thrashing) */
static void worker_cache_thrash(void) {
    size_t sz = 16 * 1024 * 1024;  /* 16MB > L2 cache */
    volatile uint8_t *buf = malloc(sz);
    if (!buf) _exit(1);
    memset((void*)buf, 0, sz);
    while (keep_running) {
        /* Random access pattern to thrash cache */
        for (int i = 0; i < 1000000; i++) {
            size_t idx = ((uint64_t)i * 2654435761ULL) % sz;
            buf[idx] ^= 1;
        }
    }
    free((void*)buf);
    _exit(0);
}

int main(int argc, char **argv) {
    signal(SIGCHLD, SIG_IGN);
    signal(SIGINT, sighandler);

    fprintf(stdout, "pmc_reader — Performance Counter Cross-Process Leakage Test\n");
    fprintf(stdout, "pid: %d  uid: %d\n", getpid(), getuid());
    fprintf(stdout, "============================================================\n\n");
    fflush(stdout);

    /* Verify thread_selfcounts works */
    struct perf_counts test = {0};
    if (thread_selfcounts(1, &test, sizeof(test)) != 0) {
        fprintf(stderr, "FATAL: thread_selfcounts not available\n");
        return 1;
    }
    fprintf(stdout, "thread_selfcounts available: instructions=%llu cycles=%llu\n\n",
            test.instructions, test.cycles);
    fflush(stdout);

    int samples = 20;
    int interval_us = 50000;  /* 50ms */

    /* Phase 1: Baseline — no background work */
    fprintf(stdout, "PHASE 1: Baseline (idle system, no background work)\n");
    fflush(stdout);
    sample_loop(samples, interval_us, "Baseline");

    /* Phase 2: With CPU-intensive background process */
    fprintf(stdout, "\nPHASE 2: With CPU-busy background process\n");
    fflush(stdout);
    pid_t child1 = fork();
    if (child1 == 0) {
        worker_busy();
    }
    usleep(100000);  /* let worker start */
    sample_loop(samples, interval_us, "With CPU worker");
    kill(child1, SIGKILL);
    waitpid(child1, NULL, 0);

    /* Phase 3: With cache-thrashing background process */
    fprintf(stdout, "\nPHASE 3: With cache-thrashing background process\n");
    fflush(stdout);
    pid_t child2 = fork();
    if (child2 == 0) {
        worker_cache_thrash();
    }
    usleep(100000);
    sample_loop(samples, interval_us, "With cache-thrash worker");
    kill(child2, SIGKILL);
    waitpid(child2, NULL, 0);

    /* Phase 4: Multiple workers */
    fprintf(stdout, "\nPHASE 4: With 4 CPU workers (all cores busy)\n");
    fflush(stdout);
    pid_t children[4];
    for (int i = 0; i < 4; i++) {
        children[i] = fork();
        if (children[i] == 0) worker_busy();
    }
    usleep(100000);
    sample_loop(samples, interval_us, "With 4 CPU workers");
    for (int i = 0; i < 4; i++) {
        kill(children[i], SIGKILL);
        waitpid(children[i], NULL, 0);
    }

    /* Analysis */
    fprintf(stdout, "\n============================================================\n");
    fprintf(stdout, "ANALYSIS:\n");
    fprintf(stdout, "  thread_selfcounts measures ONLY the calling thread's own counters.\n");
    fprintf(stdout, "  If delta values change significantly between phases, it indicates\n");
    fprintf(stdout, "  cross-process interference (cache contention, scheduling effects).\n");
    fprintf(stdout, "  However, this is INDIRECT leakage — the counters themselves\n");
    fprintf(stdout, "  don't directly expose other processes' values.\n\n");
    fprintf(stdout, "  The kpc_get_cpu_counters() API (which would show ALL CPU activity)\n");
    fprintf(stdout, "  is BLOCKED from unprivileged — this is the correct security posture.\n");
    fprintf(stdout, "============================================================\n");
    fflush(stdout);

    return 0;
}
