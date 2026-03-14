/*
 * kpc_probe2.c — Additional kpc/kperf tests (thread_selfcounts, sysctl, kdebug)
 * Split from kpc_probe.c to avoid hangs in kpc_get_thread_counters
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <dlfcn.h>
#include <sys/sysctl.h>
#include <mach/mach.h>
#include <mach/mach_time.h>

#define HEADER(s) do { fprintf(stdout, "\n=== %s ===\n", s); fflush(stdout); } while(0)
#define LOG(...) do { fprintf(stdout, __VA_ARGS__); fflush(stdout); } while(0)

static void test_sysctl_read(const char *name) {
    size_t len = 0;
    int ret = sysctlbyname(name, NULL, &len, NULL, 0);
    if (ret == 0 && len > 0) {
        uint8_t *buf = malloc(len);
        ret = sysctlbyname(name, buf, &len, NULL, 0);
        if (ret == 0) {
            LOG("  [PASS] %s: readable, %zu bytes", name, len);
            if (len <= 8) {
                uint64_t val = 0;
                memcpy(&val, buf, len < 8 ? len : 8);
                LOG(" = %llu (0x%llx)", val, val);
            }
            LOG("\n");
        } else {
            LOG("  [FAIL] %s: size ok (%zu) but read failed: %s\n", name, len, strerror(errno));
        }
        free(buf);
    } else {
        LOG("  [BLOCKED] %s: %s\n", name, strerror(errno));
    }
}

static void test_sysctl_write(const char *name, void *val, size_t len) {
    int ret = sysctlbyname(name, NULL, NULL, val, len);
    if (ret == 0) {
        LOG("  [VULN] %s: WRITABLE from unprivileged!\n", name);
    } else {
        LOG("  [BLOCKED] %s write: %s\n", name, strerror(errno));
    }
}

int main(void) {
    LOG("kpc_probe2 — Supplementary Tests\n");
    LOG("pid: %d  uid: %d  euid: %d\n", getpid(), getuid(), geteuid());
    LOG("============================================================\n");

    /* ===== thread_selfcounts ===== */
    HEADER("thread_selfcounts (Mach trap)");
    {
        struct { uint64_t instructions; uint64_t cycles; } counts1 = {0}, counts2 = {0};

        extern int thread_selfcounts(int kind, void *buf, size_t size);

        LOG("  Calling thread_selfcounts(1)...\n");
        errno = 0;
        int ret1 = thread_selfcounts(1, &counts1, sizeof(counts1));
        LOG("  thread_selfcounts(1) returned %d (errno=%d)\n", ret1, errno);

        if (ret1 == 0) {
            /* Do some work */
            volatile uint64_t x = 0;
            for (volatile int i = 0; i < 10000000; i++) x += i;

            errno = 0;
            int ret2 = thread_selfcounts(1, &counts2, sizeof(counts2));
            LOG("  thread_selfcounts(1) #2 returned %d\n", ret2);

            if (ret2 == 0) {
                LOG("  [ACCESSIBLE] thread_selfcounts works from unprivileged!\n");
                LOG("  Before work:  instructions=%llu  cycles=%llu\n",
                    counts1.instructions, counts1.cycles);
                LOG("  After work:   instructions=%llu  cycles=%llu\n",
                    counts2.instructions, counts2.cycles);
                LOG("  Delta:        instructions=%llu  cycles=%llu\n",
                    counts2.instructions - counts1.instructions,
                    counts2.cycles - counts1.cycles);
            }
        } else {
            LOG("  [BLOCKED] thread_selfcounts(1) not available\n");
        }
    }

    /* ===== kern.kpc sysctls ===== */
    HEADER("Sysctl: kern.kpc namespace");
    test_sysctl_read("kern.kpc.counter_count");
    test_sysctl_read("kern.kpc.counting");
    test_sysctl_read("kern.kpc.config_count");
    test_sysctl_read("kern.kpc.thread_counting");
    test_sysctl_read("kern.kpc.force_all_ctrs");
    test_sysctl_read("kern.kpc.pmu_version");

    LOG("\n  --- sysctl write tests ---\n");
    uint32_t val32 = 3;
    test_sysctl_write("kern.kpc.counting", &val32, sizeof(val32));
    test_sysctl_write("kern.kpc.thread_counting", &val32, sizeof(val32));
    uint32_t force = 1;
    test_sysctl_write("kern.kpc.force_all_ctrs", &force, sizeof(force));

    /* ===== kern.kperf sysctls ===== */
    HEADER("Sysctl: kern.kperf namespace");
    test_sysctl_read("kern.kperf.state");
    test_sysctl_read("kern.kperf.sampling");
    test_sysctl_read("kern.kperf.reset");
    test_sysctl_read("kern.kperf.blessed_pid");
    test_sysctl_read("kern.kperf.blessed_preempt");

    /* ===== kern.monotonic sysctls ===== */
    HEADER("Sysctl: kern.monotonic namespace");
    test_sysctl_read("kern.monotonic.task_thread_counting");
    test_sysctl_read("kern.monotonic.supported");
    test_sysctl_read("kern.monotonic.retrograde_updates");
    test_sysctl_read("kern.monotonic.kdebug_test");
    test_sysctl_read("kern.monotonic.pmis");
    test_sysctl_read("kern.monotonic.debug");

    /* ===== kdebug sysctls ===== */
    HEADER("Sysctl: kern.kdebug namespace");
    test_sysctl_read("kern.kdebug.oldest_time");

    /* ===== kdebug_signpost ===== */
    HEADER("kdebug_signpost / kdebug_trace");
    {
        extern int kdebug_signpost(uint32_t code, uintptr_t a1, uintptr_t a2,
                                    uintptr_t a3, uintptr_t a4);
        extern int kdebug_trace(uint32_t code, uintptr_t a1, uintptr_t a2,
                                 uintptr_t a3, uintptr_t a4);
        errno = 0;
        int ret = kdebug_signpost(0x1234, 0, 0, 0, 0);
        LOG("  kdebug_signpost(): %d (errno=%d: %s)\n", ret, errno, ret ? strerror(errno) : "ok");

        errno = 0;
        ret = kdebug_trace(0xDEAD0000, 1, 2, 3, 4);
        LOG("  kdebug_trace(): %d (errno=%d: %s)\n", ret, errno, ret ? strerror(errno) : "ok");
    }

    /* ===== mach_absolute_time for comparison ===== */
    HEADER("mach_absolute_time (baseline)");
    {
        uint64_t t1 = mach_absolute_time();
        volatile uint64_t x = 0;
        for (volatile int i = 0; i < 1000000; i++) x += i;
        uint64_t t2 = mach_absolute_time();
        LOG("  mach_absolute_time delta: %llu ticks\n", t2 - t1);
    }

    /* ===== commpage performance counters ===== */
    HEADER("Commpage PMC access");
    {
        /* The commpage sometimes has performance counter data at known offsets.
         * On arm64, commpage base is typically 0x0000000FFFFFC000.
         * Check if any PMC-related data is accessible. */
        LOG("  [INFO] Commpage PMC access requires further reverse engineering\n");
        LOG("  [INFO] Known commpage base on arm64: 0xFFFFFC000\n");
    }

    LOG("\n============================================================\n");
    LOG("kpc_probe2 complete\n");
    return 0;
}
