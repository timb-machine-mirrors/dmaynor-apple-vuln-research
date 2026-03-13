/*
 * kperf_probe.c — Probe kperf/kdebug/stackshot from unprivileged
 *
 * kperf: Hardware performance counter access
 * kdebug: Kernel debug tracing
 * stackshot: Kernel stack snapshots
 * kpc: Kernel performance counter framework
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/syscall.h>
#include <sys/sysctl.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <dlfcn.h>
#include <sys/kdebug.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static uint8_t g_buf[1048576] __attribute__((aligned(4096)));

/* ============ kperf sysctl interface ============ */
static void probe_kperf_sysctl(void) {
    printf("\n=== kperf/kpc sysctl interface ===\n\n");

    /* Enumerate kperf/kpc sysctls */
    const char *kperf_ctls[] = {
        "kperf.sampling",
        "kperf.action.count",
        "kperf.timer.count",
        "kperf.timer.pet",
        "kperf.action.list",
        "kperf.timer.list",
        "kperf.kdebug_filter",
        "kperf.lightweight_pet",
        "kperf.blessed_preempt_count",
        "kpc.counting",
        "kpc.shadow_counters",
        "kpc.thread_counting",
        "kpc.config_count",
        "kpc.counter_count",
        "kpc.config",
        "kpc.counters",
        "kpc.thread_counters",
        "kpc.force_all_ctrs",
        "kpc.pmi_count",
    };

    for (size_t i = 0; i < sizeof(kperf_ctls) / sizeof(kperf_ctls[0]); i++) {
        uint64_t val = 0;
        size_t len = sizeof(val);
        int ret = sysctlbyname(kperf_ctls[i], &val, &len, NULL, 0);
        printf("  %-40s → ", kperf_ctls[i]);
        if (ret == 0) {
            if (len <= 8) {
                printf("SUCCESS: value=%llu (0x%llx), len=%zu\n", val, val, len);
            } else {
                printf("SUCCESS: len=%zu\n", len);
            }
        } else {
            printf("FAILED (errno=%d: %s)\n", errno, strerror(errno));
        }
    }

    /* Try reading kpc counters with larger buffer */
    printf("\n  kpc.counters with large buffer:\n");
    size_t len = sizeof(g_buf);
    int ret = sysctlbyname("kpc.counters", g_buf, &len, NULL, 0);
    if (ret == 0) {
        printf("    SUCCESS: %zu bytes of counter data\n", len);
        uint64_t *counters = (uint64_t *)g_buf;
        int ncounters = len / sizeof(uint64_t);
        printf("    %d counters:\n", ncounters);
        for (int i = 0; i < ncounters && i < 32; i++) {
            if (counters[i]) printf("      [%d] = %llu\n", i, counters[i]);
        }
    } else {
        printf("    FAILED (errno=%d: %s)\n", errno, strerror(errno));
    }

    /* Try kpc.config */
    printf("\n  kpc.config with large buffer:\n");
    len = sizeof(g_buf);
    ret = sysctlbyname("kpc.config", g_buf, &len, NULL, 0);
    if (ret == 0) {
        printf("    SUCCESS: %zu bytes of config data\n", len);
        uint64_t *config = (uint64_t *)g_buf;
        int nconfig = len / sizeof(uint64_t);
        for (int i = 0; i < nconfig && i < 16; i++) {
            printf("      [%d] = 0x%llx\n", i, config[i]);
        }
    } else {
        printf("    FAILED (errno=%d: %s)\n", errno, strerror(errno));
    }

    /* Try WRITING to kpc — enable counters */
    printf("\n  kpc write tests:\n");
    uint32_t classes = 3; /* KPC_CLASS_FIXED_MASK | KPC_CLASS_CONFIGURABLE_MASK */
    ret = sysctlbyname("kpc.counting", NULL, NULL, &classes, sizeof(classes));
    printf("    kpc.counting = 3 → ret=%d errno=%d (%s)\n", ret, errno, strerror(errno));

    ret = sysctlbyname("kpc.thread_counting", NULL, NULL, &classes, sizeof(classes));
    printf("    kpc.thread_counting = 3 → ret=%d errno=%d (%s)\n", ret, errno, strerror(errno));

    uint32_t force = 1;
    ret = sysctlbyname("kpc.force_all_ctrs", NULL, NULL, &force, sizeof(force));
    printf("    kpc.force_all_ctrs = 1 → ret=%d errno=%d (%s)\n", ret, errno, strerror(errno));
}

/* ============ kdebug interface ============ */
static void probe_kdebug(void) {
    printf("\n=== kdebug trace interface ===\n\n");

    /* kdebug_trace — write trace events */
    printf("  kdebug_trace sysctls:\n");
    const char *kd_ctls[] = {
        "kern.kdebug_typefilter",
        "kern.kdebug_control",
    };
    for (size_t i = 0; i < sizeof(kd_ctls)/sizeof(kd_ctls[0]); i++) {
        size_t len = sizeof(g_buf);
        int ret = sysctlbyname(kd_ctls[i], g_buf, &len, NULL, 0);
        printf("    %-35s → ret=%d len=%zu errno=%d\n", kd_ctls[i], ret, len, errno);
    }

    /* Try kdebug_signpost via dlsym */
    printf("\n  kdebug_signpost:\n");
    typedef int (*kds_fn)(uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
    kds_fn kds = (kds_fn)dlsym(RTLD_DEFAULT, "kdebug_signpost");
    kds_fn kds_start = (kds_fn)dlsym(RTLD_DEFAULT, "kdebug_signpost_start");
    kds_fn kds_end = (kds_fn)dlsym(RTLD_DEFAULT, "kdebug_signpost_end");
    printf("    kdebug_signpost: %p, _start: %p, _end: %p\n", kds, kds_start, kds_end);
    if (kds) {
        int ret = kds(1, 0x41, 0x42, 0x43, 0);
        printf("    kdebug_signpost(1, 0x41, 0x42, 0x43, 0) → ret=%d errno=%d (%s)\n",
               ret, errno, strerror(errno));
    }
}

/* ============ stackshot interface ============ */
static void probe_stackshot(void) {
    printf("\n=== stackshot interface ===\n\n");

    /* stackshot_config_create / stackshot_capture_with_config */
    /* These are in libsystem_kernel */
    void *ss_create = dlsym(RTLD_DEFAULT, "stackshot_config_create");
    void *ss_capture = dlsym(RTLD_DEFAULT, "stackshot_capture_with_config");
    void *ss_dealloc = dlsym(RTLD_DEFAULT, "stackshot_config_dealloc");
    void *ss_set_flags = dlsym(RTLD_DEFAULT, "stackshot_config_set_flags");
    void *ss_get_buf = dlsym(RTLD_DEFAULT, "stackshot_config_get_stackshot_buffer");
    void *ss_get_size = dlsym(RTLD_DEFAULT, "stackshot_config_get_stackshot_size");

    printf("  stackshot API availability:\n");
    printf("    stackshot_config_create:               %p\n", ss_create);
    printf("    stackshot_capture_with_config:          %p\n", ss_capture);
    printf("    stackshot_config_dealloc:               %p\n", ss_dealloc);
    printf("    stackshot_config_set_flags:             %p\n", ss_set_flags);
    printf("    stackshot_config_get_stackshot_buffer:  %p\n", ss_get_buf);
    printf("    stackshot_config_get_stackshot_size:    %p\n", ss_get_size);

    if (ss_create && ss_capture && ss_dealloc && ss_set_flags && ss_get_buf && ss_get_size) {
        typedef void *(*ss_create_fn)(void);
        typedef int (*ss_capture_fn)(void *);
        typedef int (*ss_dealloc_fn)(void *);
        typedef int (*ss_set_flags_fn)(void *, uint64_t);
        typedef void *(*ss_get_buf_fn)(void *);
        typedef uint32_t (*ss_get_size_fn)(void *);

        printf("\n  Attempting stackshot capture:\n");

        void *config = ((ss_create_fn)ss_create)();
        if (config) {
            printf("    config created: %p\n", config);

            /* Try with minimal flags */
            uint64_t flags_tests[] = {
                0,                     /* no flags */
                0x2,                   /* STACKSHOT_SAVE_LOADINFO */
                0x4,                   /* STACKSHOT_GET_GLOBAL_MEM_STATS */
                0x800,                 /* STACKSHOT_THREAD_WAITINFO */
                0x100000,              /* STACKSHOT_NO_IO_STATS */
            };
            const char *flag_names[] = {
                "no flags",
                "SAVE_LOADINFO",
                "GET_GLOBAL_MEM_STATS",
                "THREAD_WAITINFO",
                "NO_IO_STATS",
            };

            for (size_t i = 0; i < sizeof(flags_tests)/sizeof(flags_tests[0]); i++) {
                void *cfg = ((ss_create_fn)ss_create)();
                if (!cfg) continue;

                ((ss_set_flags_fn)ss_set_flags)(cfg, flags_tests[i]);
                int ret = ((ss_capture_fn)ss_capture)(cfg);
                printf("    flags=0x%llx (%-25s) → ret=%d", flags_tests[i], flag_names[i], ret);

                if (ret == 0) {
                    uint32_t size = ((ss_get_size_fn)ss_get_size)(cfg);
                    void *buf = ((ss_get_buf_fn)ss_get_buf)(cfg);
                    printf(" *** SUCCESS: %u bytes at %p ***\n", size, buf);

                    /* Peek at contents */
                    if (buf && size > 0) {
                        printf("      first 64 bytes: ");
                        uint8_t *data = (uint8_t *)buf;
                        for (int j = 0; j < 64 && j < size; j++) {
                            printf("%02x ", data[j]);
                        }
                        printf("\n");
                    }
                } else {
                    printf(" (errno=%d: %s)\n", errno, strerror(errno));
                }
                ((ss_dealloc_fn)ss_dealloc)(cfg);
            }
        }
    }
}

/* ============ Mach processor info ============ */
static void probe_processor_info(void) {
    printf("\n=== Mach processor info ===\n\n");

    /* host_processor_info flavors */
    int flavors[] = {1, 2, 3, 4, 5};
    const char *flavor_names[] = {
        "PROCESSOR_BASIC_INFO", "PROCESSOR_CPU_LOAD_INFO",
        "PROCESSOR_PM_REGS_INFO", "PROCESSOR_TEMPERATURE",
        "PROCESSOR_PM_REGS_INFO2"
    };

    for (int fi = 0; fi < 5; fi++) {
        natural_t ncpus = 0;
        processor_info_array_t info;
        mach_msg_type_number_t info_count;
        kern_return_t kr = host_processor_info(mach_host_self(), flavors[fi], &ncpus, &info, &info_count);
        printf("  %-30s → ", flavor_names[fi]);
        if (kr == KERN_SUCCESS) {
            printf("SUCCESS: %u CPUs, %u ints\n", ncpus, info_count);
            /* Print first CPU's data */
            int per_cpu = info_count / ncpus;
            if (per_cpu > 0) {
                printf("    CPU 0 (%d ints): ", per_cpu);
                for (int j = 0; j < per_cpu && j < 8; j++) {
                    printf("0x%x ", info[j]);
                }
                printf("\n");
            }
            vm_deallocate(mach_task_self(), (vm_address_t)info, info_count * sizeof(natural_t));
        } else {
            printf("FAILED (kr=%d: %s)\n", kr, mach_error_string(kr));
        }
    }

    /* processor_set_info */
    printf("\n  processor_set_info:\n");
    processor_set_name_array_t psets;
    mach_msg_type_number_t pcount;
    kern_return_t kr = host_processor_sets(mach_host_self(), &psets, &pcount);
    printf("    host_processor_sets → kr=%d pcount=%u\n", kr, pcount);

    /* Try host_get_clock_service */
    printf("\n  host_get_clock_service:\n");
    clock_serv_t clock;
    kr = host_get_clock_service(mach_host_self(), SYSTEM_CLOCK, &clock);
    printf("    SYSTEM_CLOCK → kr=%d port=0x%x\n", kr, clock);
    if (kr == KERN_SUCCESS) {
        /* clock_get_time requires mach/clock.h */
        printf("    (clock port obtained, skipping clock_get_time)\n");
    }
    kr = host_get_clock_service(mach_host_self(), CALENDAR_CLOCK, &clock);
    printf("    CALENDAR_CLOCK → kr=%d port=0x%x\n", kr, clock);
    kr = host_get_clock_service(mach_host_self(), REALTIME_CLOCK, &clock);
    printf("    REALTIME_CLOCK → kr=%d port=0x%x\n", kr, clock);
}

/* ============ commpage info ============ */
static void probe_commpage(void) {
    printf("\n=== commpage data ===\n\n");

    /* The commpage is mapped at a known address and readable */
    /* arm64: 0xFFFFFC000 for 64-bit, but we access via _COMM_PAGE macros */

    /* Use mach_absolute_time (reads commpage timebase) */
    uint64_t t1 = mach_absolute_time();
    usleep(1000); /* 1ms */
    uint64_t t2 = mach_absolute_time();
    printf("  mach_absolute_time: %llu → %llu (delta=%llu for 1ms)\n", t1, t2, t2-t1);

    /* Get timebase info */
    mach_timebase_info_data_t tbi;
    mach_timebase_info(&tbi);
    printf("  mach_timebase_info: numer=%u denom=%u (%.3f ns/tick)\n",
           tbi.numer, tbi.denom, (double)tbi.numer / tbi.denom);

    /* CPU family and type from sysctl */
    int cpufamily = 0;
    size_t len = sizeof(cpufamily);
    sysctlbyname("hw.cpufamily", &cpufamily, &len, NULL, 0);
    printf("  hw.cpufamily: 0x%x\n", cpufamily);

    int cpusubfamily = 0;
    len = sizeof(cpusubfamily);
    sysctlbyname("hw.cpusubfamily", &cpusubfamily, &len, NULL, 0);
    printf("  hw.cpusubfamily: 0x%x\n", cpusubfamily);

    /* Try reading ARM system registers via sysctl (some are exposed) */
    printf("\n  ARM feature sysctls:\n");
    const char *arm_ctls[] = {
        "hw.optional.arm.FEAT_AES",
        "hw.optional.arm.FEAT_PMULL",
        "hw.optional.arm.FEAT_SHA1",
        "hw.optional.arm.FEAT_SHA256",
        "hw.optional.arm.FEAT_SHA512",
        "hw.optional.arm.FEAT_CRC32",
        "hw.optional.arm.FEAT_LSE",
        "hw.optional.arm.FEAT_LSE2",
        "hw.optional.arm.FEAT_FHM",
        "hw.optional.arm.FEAT_DotProd",
        "hw.optional.arm.FEAT_SHA3",
        "hw.optional.arm.FEAT_RDM",
        "hw.optional.arm.FEAT_LRCPC",
        "hw.optional.arm.FEAT_LRCPC2",
        "hw.optional.arm.FEAT_FCMA",
        "hw.optional.arm.FEAT_JSCVT",
        "hw.optional.arm.FEAT_PAuth",
        "hw.optional.arm.FEAT_PAuth2",
        "hw.optional.arm.FEAT_FPAC",
        "hw.optional.arm.FEAT_DPB",
        "hw.optional.arm.FEAT_DPB2",
        "hw.optional.arm.FEAT_SB",
        "hw.optional.arm.FEAT_SPECRES",
        "hw.optional.arm.FEAT_SSBS",
        "hw.optional.arm.FEAT_BTI",
        "hw.optional.arm.FEAT_MTE",
        "hw.optional.arm.FEAT_MTE2",
        "hw.optional.arm.FEAT_MTE4",
        "hw.optional.arm.FEAT_CSV2",
        "hw.optional.arm.FEAT_CSV3",
        "hw.optional.arm.FEAT_SME",
        "hw.optional.arm.FEAT_SME2",
    };

    for (size_t i = 0; i < sizeof(arm_ctls)/sizeof(arm_ctls[0]); i++) {
        int val = 0;
        len = sizeof(val);
        int ret = sysctlbyname(arm_ctls[i], &val, &len, NULL, 0);
        if (ret == 0 && val) {
            printf("    %-45s = %d\n", arm_ctls[i], val);
        }
    }
}

int main(int argc, char *argv[]) {
    printf("kperf/kdebug/stackshot Probe — macOS 26 Tahoe, Apple M5\n");
    printf("========================================================\n");
    printf("UID: %d, PID: %d\n", getuid(), getpid());

    const char *mode = argc > 1 ? argv[1] : "all";

    if (strcmp(mode, "all") == 0 || strcmp(mode, "kperf") == 0)
        probe_kperf_sysctl();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "kdebug") == 0)
        probe_kdebug();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "stackshot") == 0)
        probe_stackshot();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "processor") == 0)
        probe_processor_info();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "commpage") == 0)
        probe_commpage();

    printf("\n=== Probe Complete ===\n");
    return 0;
}
