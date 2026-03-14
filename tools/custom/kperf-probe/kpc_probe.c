/*
 * kpc_probe.c — Test kpc/kperf hardware performance counter access
 * from unprivileged userspace on macOS 26 / A18 Pro
 *
 * Compile: clang -o kpc_probe kpc_probe.c -F/System/Library/PrivateFrameworks -framework kperf
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <dlfcn.h>
#include <sys/sysctl.h>
#include <mach/mach.h>
#include <signal.h>
#include <setjmp.h>

/* Flush after every printf */
#define printf(...) do { fprintf(stdout, __VA_ARGS__); fflush(stdout); } while(0)

/* KPC class masks (from kernel header) */
#define KPC_CLASS_FIXED_MASK         (1u << 0)
#define KPC_CLASS_CONFIGURABLE_MASK  (1u << 1)
#define KPC_CLASS_POWER_MASK         (1u << 2)
#define KPC_CLASS_RAWPMU_MASK        (1u << 3)

#define KPC_ALL_CLASSES (KPC_CLASS_FIXED_MASK | KPC_CLASS_CONFIGURABLE_MASK | \
                         KPC_CLASS_POWER_MASK | KPC_CLASS_RAWPMU_MASK)

/* Function pointer types for kpc API */
typedef int     (*kpc_get_counting_t)(void);
typedef int     (*kpc_set_counting_t)(uint32_t classes);
typedef uint32_t(*kpc_get_counter_count_t)(uint32_t classes);
typedef uint32_t(*kpc_get_config_count_t)(uint32_t classes);
typedef int     (*kpc_get_config_t)(uint32_t classes, uint64_t *config);
typedef int     (*kpc_set_config_t)(uint32_t classes, uint64_t *config);
typedef int     (*kpc_get_cpu_counters_t)(int all_cpus, uint32_t classes, int *curcpu, uint64_t *buf);
typedef int     (*kpc_get_thread_counters_t)(int tid, uint32_t count, uint64_t *buf);
typedef int     (*kpc_get_thread_counting_t)(void);
typedef int     (*kpc_set_thread_counting_t)(uint32_t classes);
typedef int     (*kpc_force_all_ctrs_set_t)(int val);
typedef int     (*kpc_force_all_ctrs_get_t)(void);
typedef int     (*kpc_pmu_version_t)(void);
typedef uint64_t*(*kpc_counterbuf_alloc_t)(void);
typedef void    (*kpc_counterbuf_free_t)(uint64_t *);
typedef int     (*kpc_set_period_t)(uint32_t classes, uint64_t *period);
typedef int     (*kpc_get_period_t)(uint32_t classes, uint64_t *period);
typedef int     (*kpc_set_actionid_t)(uint32_t classes, uint32_t *actionid);
typedef int     (*kpc_get_actionid_t)(uint32_t classes, uint32_t *actionid);

/* kperf API */
typedef int     (*kperf_bless_get_t)(void);
typedef int     (*kperf_bless_set_t)(int val);

/* Globals */
static void *kperf_handle = NULL;
static int test_pass = 0, test_fail = 0, test_info = 0;

#define RESOLVE(name) \
    name##_t name##_fn = (name##_t)dlsym(kperf_handle, #name); \
    if (!name##_fn) { \
        printf("  [SKIP] %s: symbol not found\n", #name); \
    }

#define HEADER(s) printf("\n=== %s ===\n", s)

static const char *class_name(uint32_t mask) {
    switch (mask) {
        case KPC_CLASS_FIXED_MASK: return "FIXED";
        case KPC_CLASS_CONFIGURABLE_MASK: return "CONFIGURABLE";
        case KPC_CLASS_POWER_MASK: return "POWER";
        case KPC_CLASS_RAWPMU_MASK: return "RAWPMU";
        default: return "UNKNOWN";
    }
}

static void test_sysctl_read(const char *name) {
    size_t len = 0;
    int ret = sysctlbyname(name, NULL, &len, NULL, 0);
    if (ret == 0 && len > 0) {
        uint8_t *buf = malloc(len);
        ret = sysctlbyname(name, buf, &len, NULL, 0);
        if (ret == 0) {
            printf("  [PASS] %s: readable, %zu bytes", name, len);
            if (len <= 8) {
                uint64_t val = 0;
                memcpy(&val, buf, len < 8 ? len : 8);
                printf(" = %llu (0x%llx)", val, val);
            }
            printf("\n");
            test_pass++;
        } else {
            printf("  [FAIL] %s: size ok (%zu) but read failed: %s\n", name, len, strerror(errno));
            test_fail++;
        }
        free(buf);
    } else {
        printf("  [BLOCKED] %s: %s\n", name, strerror(errno));
        test_fail++;
    }
}

static void test_sysctl_write(const char *name, void *val, size_t len) {
    int ret = sysctlbyname(name, NULL, NULL, val, len);
    if (ret == 0) {
        printf("  [VULN] %s: WRITABLE from unprivileged!\n", name);
        test_pass++;
    } else {
        printf("  [BLOCKED] %s write: %s\n", name, strerror(errno));
        test_info++;
    }
}

int main(int argc, char **argv) {
    printf("kpc_probe — Hardware Performance Counter Access Test\n");
    printf("pid: %d  uid: %d  euid: %d\n", getpid(), getuid(), geteuid());
    printf("============================================================\n");

    /* Load kperf framework */
    kperf_handle = dlopen("/System/Library/PrivateFrameworks/kperf.framework/kperf", RTLD_LAZY);
    if (!kperf_handle) {
        printf("FATAL: Cannot load kperf framework: %s\n", dlerror());
        printf("Trying fallback paths...\n");
        kperf_handle = dlopen("libkperf.dylib", RTLD_LAZY);
    }
    if (!kperf_handle) {
        printf("FATAL: No kperf library found. Continuing with sysctl tests only.\n");
    }

    /* ===== SECTION 1: PMU Version ===== */
    if (kperf_handle) {
        HEADER("PMU Version");
        RESOLVE(kpc_pmu_version);
        if (kpc_pmu_version_fn) {
            int ver = kpc_pmu_version_fn();
            printf("  PMU version: %d", ver);
            switch(ver) {
                case 0: printf(" (ERROR/unsupported)"); break;
                case 1: printf(" (Intel v3)"); break;
                case 2: printf(" (ARM Apple)"); break;
                case 3: printf(" (Intel v2)"); break;
                case 4: printf(" (ARM v2)"); break;
                default: printf(" (unknown)"); break;
            }
            printf("\n");
            test_pass++;
        }
    }

    /* ===== SECTION 2: Counter Counts ===== */
    if (kperf_handle) {
        HEADER("Counter Counts");
        RESOLVE(kpc_get_counter_count);
        RESOLVE(kpc_get_config_count);
        if (kpc_get_counter_count_fn) {
            uint32_t masks[] = {KPC_CLASS_FIXED_MASK, KPC_CLASS_CONFIGURABLE_MASK,
                                KPC_CLASS_POWER_MASK, KPC_CLASS_RAWPMU_MASK};
            for (int i = 0; i < 4; i++) {
                uint32_t cnt = kpc_get_counter_count_fn(masks[i]);
                printf("  %s counters: %u\n", class_name(masks[i]), cnt);
                if (cnt > 0) test_pass++; else test_info++;
            }
            uint32_t total = kpc_get_counter_count_fn(KPC_ALL_CLASSES);
            printf("  ALL classes total counters: %u\n", total);
        }
        if (kpc_get_config_count_fn) {
            uint32_t masks[] = {KPC_CLASS_FIXED_MASK, KPC_CLASS_CONFIGURABLE_MASK,
                                KPC_CLASS_POWER_MASK, KPC_CLASS_RAWPMU_MASK};
            for (int i = 0; i < 4; i++) {
                uint32_t cnt = kpc_get_config_count_fn(masks[i]);
                printf("  %s config registers: %u\n", class_name(masks[i]), cnt);
            }
        }
    }

    /* ===== SECTION 3: Current Counting State ===== */
    if (kperf_handle) {
        HEADER("Counting State");
        RESOLVE(kpc_get_counting);
        RESOLVE(kpc_get_thread_counting);
        if (kpc_get_counting_fn) {
            int counting = kpc_get_counting_fn();
            printf("  kpc_get_counting(): %d (0x%x)\n", counting, counting);
            if (counting != 0) {
                printf("  [INFO] PMC counting is currently ENABLED\n");
            }
            test_pass++;
        }
        if (kpc_get_thread_counting_fn) {
            int tc = kpc_get_thread_counting_fn();
            printf("  kpc_get_thread_counting(): %d (0x%x)\n", tc, tc);
            test_pass++;
        }
    }

    /* ===== SECTION 4: Force All Counters ===== */
    if (kperf_handle) {
        HEADER("Force All Counters (privilege test)");
        RESOLVE(kpc_force_all_ctrs_get);
        RESOLVE(kpc_force_all_ctrs_set);
        if (kpc_force_all_ctrs_get_fn) {
            int val = kpc_force_all_ctrs_get_fn();
            printf("  kpc_force_all_ctrs_get(): %d\n", val);
            test_pass++;
        }
        if (kpc_force_all_ctrs_set_fn) {
            int ret = kpc_force_all_ctrs_set_fn(1);
            if (ret == 0) {
                printf("  [VULN] kpc_force_all_ctrs_set(1): SUCCESS — unprivileged can force all counters!\n");
                /* Revert */
                kpc_force_all_ctrs_set_fn(0);
                test_pass++;
            } else {
                printf("  [BLOCKED] kpc_force_all_ctrs_set(1): returned %d (expected — requires root/entitlement)\n", ret);
                test_info++;
            }
        }
    }

    /* ===== SECTION 5: Enable Counting ===== */
    if (kperf_handle) {
        HEADER("Enable Counting (privilege test)");
        RESOLVE(kpc_set_counting);
        if (kpc_set_counting_fn) {
            /* Try enabling fixed counters */
            int ret = kpc_set_counting_fn(KPC_CLASS_FIXED_MASK);
            if (ret == 0) {
                printf("  [VULN] kpc_set_counting(FIXED): SUCCESS — unprivileged can enable PMC counting!\n");
                test_pass++;
            } else {
                printf("  [BLOCKED] kpc_set_counting(FIXED): returned %d\n", ret);
                test_info++;
            }
            /* Try configurable */
            ret = kpc_set_counting_fn(KPC_CLASS_CONFIGURABLE_MASK);
            if (ret == 0) {
                printf("  [VULN] kpc_set_counting(CONFIGURABLE): SUCCESS!\n");
                test_pass++;
            } else {
                printf("  [BLOCKED] kpc_set_counting(CONFIGURABLE): returned %d\n", ret);
                test_info++;
            }
        }
        RESOLVE(kpc_set_thread_counting);
        if (kpc_set_thread_counting_fn) {
            int ret = kpc_set_thread_counting_fn(KPC_CLASS_FIXED_MASK | KPC_CLASS_CONFIGURABLE_MASK);
            if (ret == 0) {
                printf("  [VULN] kpc_set_thread_counting(FIXED|CONFIG): SUCCESS!\n");
                test_pass++;
            } else {
                printf("  [BLOCKED] kpc_set_thread_counting(): returned %d\n", ret);
                test_info++;
            }
        }
    }

    /* ===== SECTION 6: Read Configuration ===== */
    if (kperf_handle) {
        HEADER("Read PMC Configuration");
        RESOLVE(kpc_get_config);
        RESOLVE(kpc_get_counter_count);
        if (kpc_get_config_fn && kpc_get_counter_count_fn) {
            uint32_t masks[] = {KPC_CLASS_FIXED_MASK, KPC_CLASS_CONFIGURABLE_MASK, KPC_CLASS_POWER_MASK};
            for (int i = 0; i < 3; i++) {
                uint32_t cnt = kpc_get_counter_count_fn(masks[i]);
                if (cnt == 0) continue;
                uint64_t *cfg = calloc(cnt, sizeof(uint64_t));
                int ret = kpc_get_config_fn(masks[i], cfg);
                if (ret == 0) {
                    printf("  [PASS] kpc_get_config(%s): readable\n", class_name(masks[i]));
                    for (uint32_t j = 0; j < cnt && j < 16; j++) {
                        printf("    config[%u] = 0x%016llx\n", j, cfg[j]);
                    }
                    test_pass++;
                } else {
                    printf("  [BLOCKED] kpc_get_config(%s): returned %d\n", class_name(masks[i]), ret);
                    test_fail++;
                }
                free(cfg);
            }
        }
    }

    /* ===== SECTION 7: Write Configuration ===== */
    if (kperf_handle) {
        HEADER("Write PMC Configuration (privilege test)");
        RESOLVE(kpc_set_config);
        RESOLVE(kpc_get_config_count);
        if (kpc_set_config_fn && kpc_get_config_count_fn) {
            uint32_t cnt = kpc_get_config_count_fn(KPC_CLASS_CONFIGURABLE_MASK);
            if (cnt > 0) {
                uint64_t *cfg = calloc(cnt, sizeof(uint64_t));
                /* ARM PMU event: CPU_CYCLES = 0x02, INST_RETIRED = 0x8c */
                cfg[0] = 0x02;  /* cycles */
                if (cnt > 1) cfg[1] = 0x8c;  /* instructions */
                int ret = kpc_set_config_fn(KPC_CLASS_CONFIGURABLE_MASK, cfg);
                if (ret == 0) {
                    printf("  [VULN] kpc_set_config(CONFIGURABLE): SUCCESS — unprivileged can configure PMCs!\n");
                    test_pass++;
                } else {
                    printf("  [BLOCKED] kpc_set_config(CONFIGURABLE): returned %d\n", ret);
                    test_info++;
                }
                free(cfg);
            }
        }
    }

    /* ===== SECTION 8: Read Counter Values ===== */
    if (kperf_handle) {
        HEADER("Read Counter Values");
        RESOLVE(kpc_get_cpu_counters);
        RESOLVE(kpc_get_counter_count);
        if (kpc_get_cpu_counters_fn && kpc_get_counter_count_fn) {
            uint32_t total = kpc_get_counter_count_fn(KPC_ALL_CLASSES);
            if (total == 0) total = 16;  /* fallback */
            uint64_t *buf = calloc(total, sizeof(uint64_t));
            int curcpu = -1;

            /* Try reading current CPU counters */
            int ret = kpc_get_cpu_counters_fn(0, KPC_CLASS_FIXED_MASK | KPC_CLASS_CONFIGURABLE_MASK,
                                               &curcpu, buf);
            if (ret == 0) {
                printf("  [VULN] kpc_get_cpu_counters(current CPU): SUCCESS — counter values readable!\n");
                printf("  Current CPU: %d\n", curcpu);
                for (uint32_t j = 0; j < total && j < 16; j++) {
                    if (buf[j] != 0)
                        printf("    counter[%u] = %llu (0x%llx)\n", j, buf[j], buf[j]);
                }
                test_pass++;
            } else {
                printf("  [BLOCKED] kpc_get_cpu_counters(current): returned %d\n", ret);
                test_fail++;
            }

            /* Try ALL CPUs */
            memset(buf, 0, total * sizeof(uint64_t));
            curcpu = -1;
            ret = kpc_get_cpu_counters_fn(1, KPC_CLASS_FIXED_MASK | KPC_CLASS_CONFIGURABLE_MASK,
                                           &curcpu, buf);
            if (ret == 0) {
                printf("  [VULN] kpc_get_cpu_counters(ALL CPUs): SUCCESS — cross-CPU counters readable!\n");
                for (uint32_t j = 0; j < total && j < 16; j++) {
                    if (buf[j] != 0)
                        printf("    counter[%u] = %llu (0x%llx)\n", j, buf[j], buf[j]);
                }
                test_pass++;
            } else {
                printf("  [BLOCKED] kpc_get_cpu_counters(all CPUs): returned %d\n", ret);
                test_info++;
            }

            free(buf);
        }

        /* Thread counters */
        RESOLVE(kpc_get_thread_counters);
        if (kpc_get_thread_counters_fn) {
            uint64_t tbuf[16] = {0};
            int ret = kpc_get_thread_counters_fn(0, 16, tbuf);
            if (ret == 0) {
                printf("  [PASS] kpc_get_thread_counters(): readable\n");
                for (int j = 0; j < 16; j++) {
                    if (tbuf[j] != 0)
                        printf("    thread_counter[%d] = %llu\n", j, tbuf[j]);
                }
                test_pass++;
            } else {
                printf("  [BLOCKED] kpc_get_thread_counters(): returned %d\n", ret);
                test_fail++;
            }
        }
    }

    /* ===== SECTION 9: Period (PMI) ===== */
    if (kperf_handle) {
        HEADER("PMI Period");
        RESOLVE(kpc_get_period);
        RESOLVE(kpc_get_counter_count);
        if (kpc_get_period_fn && kpc_get_counter_count_fn) {
            uint32_t cnt = kpc_get_counter_count_fn(KPC_CLASS_CONFIGURABLE_MASK);
            if (cnt > 0) {
                uint64_t *period = calloc(cnt, sizeof(uint64_t));
                int ret = kpc_get_period_fn(KPC_CLASS_CONFIGURABLE_MASK, period);
                if (ret == 0) {
                    printf("  [PASS] kpc_get_period(CONFIGURABLE): readable\n");
                    for (uint32_t j = 0; j < cnt && j < 16; j++) {
                        printf("    period[%u] = %llu\n", j, period[j]);
                    }
                    test_pass++;
                } else {
                    printf("  [BLOCKED] kpc_get_period(): returned %d\n", ret);
                    test_fail++;
                }
                free(period);
            }
        }
    }

    /* ===== SECTION 10: Action IDs ===== */
    if (kperf_handle) {
        HEADER("Action IDs");
        RESOLVE(kpc_get_actionid);
        RESOLVE(kpc_get_counter_count);
        if (kpc_get_actionid_fn && kpc_get_counter_count_fn) {
            uint32_t cnt = kpc_get_counter_count_fn(KPC_ALL_CLASSES);
            if (cnt > 0 && cnt < 256) {
                uint32_t *aids = calloc(cnt, sizeof(uint32_t));
                int ret = kpc_get_actionid_fn(KPC_CLASS_FIXED_MASK | KPC_CLASS_CONFIGURABLE_MASK, aids);
                if (ret == 0) {
                    printf("  [PASS] kpc_get_actionid(): readable\n");
                    for (uint32_t j = 0; j < cnt && j < 16; j++) {
                        printf("    actionid[%u] = %u\n", j, aids[j]);
                    }
                    test_pass++;
                } else {
                    printf("  [BLOCKED] kpc_get_actionid(): returned %d\n", ret);
                    test_fail++;
                }
                free(aids);
            }
        }
    }

    /* ===== SECTION 11: kperf blessing ===== */
    if (kperf_handle) {
        HEADER("kperf Bless State");
        RESOLVE(kperf_bless_get);
        RESOLVE(kperf_bless_set);
        if (kperf_bless_get_fn) {
            int blessed = kperf_bless_get_fn();
            printf("  kperf_bless_get(): %d\n", blessed);
            test_pass++;
        }
        if (kperf_bless_set_fn) {
            int ret = kperf_bless_set_fn(1);
            if (ret == 0) {
                printf("  [VULN] kperf_bless_set(1): SUCCESS — unprivileged can bless!\n");
                kperf_bless_set_fn(0);
                test_pass++;
            } else {
                printf("  [BLOCKED] kperf_bless_set(1): returned %d\n", ret);
                test_info++;
            }
        }
    }

    /* ===== SECTION 12: Sysctl kern.kpc ===== */
    HEADER("Sysctl: kern.kpc namespace");
    const char *kpc_sysctls[] = {
        "kern.kpc.counter_count",
        "kern.kpc.counting",
        "kern.kpc.config_count",
        "kern.kpc.thread_counting",
        "kern.kpc.force_all_ctrs",
        "kern.kpc.pmu_version",
        NULL
    };
    for (int i = 0; kpc_sysctls[i]; i++) {
        test_sysctl_read(kpc_sysctls[i]);
    }

    /* Test sysctl writes */
    printf("\n  --- sysctl write tests ---\n");
    uint32_t val32 = 3;
    test_sysctl_write("kern.kpc.counting", &val32, sizeof(val32));
    test_sysctl_write("kern.kpc.thread_counting", &val32, sizeof(val32));
    uint32_t force = 1;
    test_sysctl_write("kern.kpc.force_all_ctrs", &force, sizeof(force));

    /* ===== SECTION 13: Sysctl kern.kperf ===== */
    HEADER("Sysctl: kern.kperf / kperf-related");
    const char *kperf_sysctls[] = {
        "kern.kperf.state",
        "kern.kperf.sampling",
        "kern.kperf.reset",
        "kern.kperf.blessed_pid",
        "kern.kperf.blessed_preempt",
        "kern.monotonic.task_thread_counting",
        "kern.monotonic.supported",
        "kern.monotonic.retrograde_updates",
        NULL
    };
    for (int i = 0; kperf_sysctls[i]; i++) {
        test_sysctl_read(kperf_sysctls[i]);
    }

    /* ===== SECTION 14: kdebug sysctls ===== */
    HEADER("Sysctl: kdebug namespace");
    const char *kdebug_sysctls[] = {
        "kern.kdebug.oldest_time",
        "kern.kdebug.typefilter_deny",
        NULL
    };
    for (int i = 0; kdebug_sysctls[i]; i++) {
        test_sysctl_read(kdebug_sysctls[i]);
    }

    /* ===== SECTION 15: thread_selfcounts ===== */
    HEADER("thread_selfcounts (Mach trap)");
    {
        /* thread_selfcounts is mach trap #-61 on ARM64
         * It fills a struct with performance counters for the current thread.
         * struct { uint64_t instructions; uint64_t cycles; } on modern macOS
         */
        struct {
            uint64_t instructions;
            uint64_t cycles;
        } counts1 = {0}, counts2 = {0};

        /* thread_selfcounts kind 1 = THREAD_SELFCOUNTS_CURRENT
         * Available via syscall or the thin wrapper.
         * We'll use the syscall directly. */
        extern int thread_selfcounts(int kind, void *buf, size_t size);
        int ret1 = thread_selfcounts(1, &counts1, sizeof(counts1));

        /* Do some work */
        volatile uint64_t x = 0;
        for (volatile int i = 0; i < 10000000; i++) x += i;

        int ret2 = thread_selfcounts(1, &counts2, sizeof(counts2));

        if (ret1 == 0 && ret2 == 0) {
            printf("  [VULN] thread_selfcounts(1): ACCESSIBLE from unprivileged!\n");
            printf("  Before work:\n");
            printf("    instructions: %llu\n", counts1.instructions);
            printf("    cycles:       %llu\n", counts1.cycles);
            printf("  After work:\n");
            printf("    instructions: %llu\n", counts2.instructions);
            printf("    cycles:       %llu\n", counts2.cycles);
            printf("  Delta:\n");
            printf("    instructions: %llu\n", counts2.instructions - counts1.instructions);
            printf("    cycles:       %llu\n", counts2.cycles - counts1.cycles);
            if (counts2.instructions > counts1.instructions) {
                printf("  [CONFIRMED] Self-process instruction/cycle counting works!\n");
                test_pass++;
            }
        } else {
            printf("  [BLOCKED] thread_selfcounts(1): ret=%d/%d\n", ret1, ret2);
            test_fail++;
        }

        /* Also try kind 2 (if it exists) */
        struct {
            uint64_t vals[8];
        } counts3 = {0};
        int ret3 = thread_selfcounts(2, &counts3, sizeof(counts3));
        if (ret3 == 0) {
            printf("  [INFO] thread_selfcounts(2): accessible\n");
            for (int j = 0; j < 8; j++) {
                if (counts3.vals[j] != 0)
                    printf("    val[%d] = %llu\n", j, counts3.vals[j]);
            }
            test_pass++;
        } else {
            printf("  [INFO] thread_selfcounts(2): returned %d (may not exist)\n", ret3);
        }
    }

    /* ===== SECTION 16: kdebug_signpost ===== */
    HEADER("kdebug_signpost / kdebug_trace");
    {
        /* kdebug_signpost is a syscall wrapper */
        extern int kdebug_signpost(uint32_t code, uintptr_t arg1, uintptr_t arg2,
                                    uintptr_t arg3, uintptr_t arg4);
        extern int kdebug_trace(uint32_t code, uintptr_t arg1, uintptr_t arg2,
                                 uintptr_t arg3, uintptr_t arg4);

        int ret = kdebug_signpost(0x1234, 0, 0, 0, 0);
        printf("  kdebug_signpost(): returned %d (errno=%d: %s)\n", ret, errno, ret ? strerror(errno) : "ok");
        if (ret == 0) test_pass++;

        errno = 0;
        ret = kdebug_trace(0xDEAD0000, 1, 2, 3, 4);
        printf("  kdebug_trace(): returned %d (errno=%d: %s)\n", ret, errno, ret ? strerror(errno) : "ok");
        if (ret == 0) test_pass++;
    }

    /* ===== SECTION 17: Counterbuf Alloc ===== */
    if (kperf_handle) {
        HEADER("Counter Buffer Allocation");
        RESOLVE(kpc_counterbuf_alloc);
        RESOLVE(kpc_counterbuf_free);
        if (kpc_counterbuf_alloc_fn) {
            uint64_t *buf = kpc_counterbuf_alloc_fn();
            if (buf) {
                printf("  [PASS] kpc_counterbuf_alloc(): %p\n", buf);
                if (kpc_counterbuf_free_fn) kpc_counterbuf_free_fn(buf);
                test_pass++;
            } else {
                printf("  [FAIL] kpc_counterbuf_alloc(): returned NULL\n");
                test_fail++;
            }
        }
    }

    /* ===== Summary ===== */
    printf("\n============================================================\n");
    printf("SUMMARY: %d passed, %d blocked/failed, %d info\n", test_pass, test_fail, test_info);
    printf("============================================================\n");

    if (kperf_handle) dlclose(kperf_handle);
    return 0;
}
