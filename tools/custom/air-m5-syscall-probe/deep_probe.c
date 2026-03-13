/*
 * deep_probe.c — Deep investigation of interesting syscall findings
 *
 * Targets:
 * 1. shared_region_map_and_slide_2_np (536) — returns SUCCESS with 0 args
 * 2. memorystatus_get_level (453) — returns memory pressure level
 * 3. memorystatus_available_memory (534) — returns 0, check real API
 * 4. persona (494) — ESRCH vs EPERM differential
 * 5. work_interval_ctl (499) — try via framework/Mach API
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/syscall.h>
#include <sys/mman.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <sys/wait.h>
#include <dlfcn.h>
#include <dispatch/dispatch.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static uint8_t g_buf[1048576] __attribute__((aligned(4096)));

static void print_hex(const uint8_t *data, size_t len, size_t max) {
    size_t show = len < max ? len : max;
    for (size_t i = 0; i < show; i++) {
        if (i && i % 32 == 0) printf("\n    ");
        printf("%02x ", data[i]);
    }
    if (show < len) printf("... (%zu more)", len - show);
    printf("\n");
}

/* ============ shared_region deep probe ============ */
static void deep_shared_region(void) {
    printf("\n=== shared_region_map_and_slide_2_np Deep Probe ===\n\n");

    /* Try with various arg combinations to understand what it accepts */
    struct test {
        int fd; uint32_t count; void *mappings; uint32_t slide; void *slide_start; uint32_t slide_size;
        const char *desc;
    } tests[] = {
        {0, 0, NULL, 0, NULL, 0, "all zeros"},
        {-1, 0, NULL, 0, NULL, 0, "fd=-1"},
        {0, 1, g_buf, 0, NULL, 0, "count=1, mappings=buf"},
        {0, 0, NULL, 0x1000, NULL, 0, "slide=0x1000"},
        {0, 100, g_buf, 0, NULL, 0, "count=100, mappings=buf"},
    };

    for (size_t i = 0; i < sizeof(tests)/sizeof(tests[0]); i++) {
        pid_t child = fork();
        if (child == 0) {
            int ret = syscall(536, tests[i].fd, tests[i].count, tests[i].mappings,
                            tests[i].slide, tests[i].slide_start, tests[i].slide_size);
            printf("  %-35s → ret=%d errno=%d (%s)\n", tests[i].desc, ret, errno, strerror(errno));
            _exit(0);
        }
        int status;
        waitpid(child, &status, 0);
        if (WIFSIGNALED(status)) {
            printf("  %-35s → KILLED by signal %d\n", tests[i].desc, WTERMSIG(status));
        }
    }

    /* shared_region_check_np (294) — get shared cache base address */
    printf("\n  shared_region_check_np (294):\n");
    uint64_t base = 0;
    int ret = syscall(294, &base);
    printf("    → ret=%d, base=0x%llx (errno=%d: %s)\n", ret, base, errno, strerror(errno));
    if (ret == 0 && base != 0) {
        printf("    *** SHARED CACHE BASE ADDRESS: 0x%llx ***\n", base);
        /* This gives the dyld shared cache slide — info leak! */
    }

    /* Try reading the shared region */
    printf("\n  Checking shared cache via dlsym:\n");
    void *dyld_get_shared_cache_range = dlsym(RTLD_DEFAULT, "_dyld_get_shared_cache_range");
    if (dyld_get_shared_cache_range) {
        size_t cache_len = 0;
        void *cache_start = ((void *(*)(size_t *))dyld_get_shared_cache_range)(&cache_len);
        printf("    dyld shared cache: %p, length=0x%zx (%.1f MB)\n",
               cache_start, cache_len, cache_len / 1048576.0);
    }

    void *dyld_shared_cache_find_iterate_text = dlsym(RTLD_DEFAULT, "_dyld_shared_cache_some_image_overridden");
    printf("    _dyld_shared_cache_some_image_overridden: %p\n", dyld_shared_cache_find_iterate_text);
}

/* ============ memorystatus deep probe ============ */
static void deep_memorystatus(void) {
    printf("\n=== memorystatus Deep Probe ===\n\n");

    /* memorystatus_get_level — poll it multiple times */
    printf("  Memory pressure level polling (10 samples, 100ms apart):\n");
    for (int i = 0; i < 10; i++) {
        int32_t level = -1;
        syscall(453, &level);
        printf("    sample %d: level=%d\n", i, level);
        usleep(100000);
    }

    /* memorystatus_available_memory — try different arg formats */
    printf("\n  memorystatus_available_memory (534) — arg format testing:\n");
    {
        /* Try as return value */
        long ret = syscall(534);
        printf("    no args → ret=%ld (0x%lx)\n", ret, ret);
    }
    {
        uint64_t mem = 0xDEADBEEF;
        int ret = syscall(534, &mem);
        printf("    &uint64 → ret=%d, mem=0x%llx\n", ret, mem);
    }
    {
        /* Try proc_info style with pid */
        uint64_t mem = 0;
        int ret = syscall(534, getpid(), &mem);
        printf("    pid,&uint64 → ret=%d, mem=0x%llx\n", ret, mem);
    }

    /* Try higher memorystatus commands that we might have missed */
    printf("\n  Extended memorystatus_control command sweep (25-50):\n");
    for (int cmd = 25; cmd <= 50; cmd++) {
        memset(g_buf, 0, 4096);
        int ret = syscall(440, cmd, getpid(), 0, g_buf, 4096);
        int saved = errno;
        if (ret >= 0) {
            printf("    CMD %d → SUCCESS (ret=%d) ***\n", cmd, ret);
        } else if (saved != 1 && saved != 22) {
            /* Only print non-EPERM, non-EINVAL — those are boring */
            printf("    CMD %d → FAILED (errno=%d: %s)\n", cmd, saved, strerror(saved));
        }
    }

    /* Try vm_pressure_monitor (Mach call) */
    printf("\n  vm_pressure_monitor via mach:\n");
    /* This is available via /usr/include/mach/host_info.h */
    kern_return_t kr;

    /* HOST_VM_INFO64 — already known accessible, get detailed stats */
    vm_statistics64_data_t vm_stat;
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    kr = host_statistics64(mach_host_self(), HOST_VM_INFO64, (host_info64_t)&vm_stat, &count);
    if (kr == KERN_SUCCESS) {
        printf("    VM Stats:\n");
        printf("      free:        %llu pages (%.1f MB)\n", (uint64_t)vm_stat.free_count, vm_stat.free_count * 16384.0 / 1048576);
        printf("      active:      %llu pages (%.1f MB)\n", (uint64_t)vm_stat.active_count, vm_stat.active_count * 16384.0 / 1048576);
        printf("      inactive:    %llu pages (%.1f MB)\n", (uint64_t)vm_stat.inactive_count, vm_stat.inactive_count * 16384.0 / 1048576);
        printf("      wired:       %llu pages (%.1f MB)\n", (uint64_t)vm_stat.wire_count, vm_stat.wire_count * 16384.0 / 1048576);
        printf("      compressed:  %llu pages (%.1f MB)\n", (uint64_t)vm_stat.compressor_page_count, vm_stat.compressor_page_count * 16384.0 / 1048576);
        printf("      throttled:   %llu pages\n", (uint64_t)vm_stat.throttled_count);
        printf("      speculative: %llu pages\n", (uint64_t)vm_stat.speculative_count);
        printf("      purgeable:   %llu pages (%.1f MB)\n", (uint64_t)vm_stat.purgeable_count, vm_stat.purgeable_count * 16384.0 / 1048576);
        printf("      external:    %llu pages\n", (uint64_t)vm_stat.external_page_count);
        printf("      internal:    %llu pages\n", (uint64_t)vm_stat.internal_page_count);
        printf("      zero_fill:   %llu\n", vm_stat.zero_fill_count);
        printf("      reactivated: %llu\n", vm_stat.reactivations);
        printf("      pageins:     %llu\n", vm_stat.pageins);
        printf("      pageouts:    %llu\n", vm_stat.pageouts);
        printf("      swapins:     %llu\n", vm_stat.swapins);
        printf("      swapouts:    %llu\n", vm_stat.swapouts);
        printf("      cow_faults:  %llu\n", vm_stat.cow_faults);
        printf("      decompressions: %llu\n", vm_stat.decompressions);
        printf("      compressions:   %llu\n", vm_stat.compressions);
    }

    /* HOST_CPU_LOAD_INFO — per-CPU utilization */
    printf("\n    CPU Load:\n");
    host_cpu_load_info_data_t cpu_load;
    count = HOST_CPU_LOAD_INFO_COUNT;
    kr = host_statistics(mach_host_self(), HOST_CPU_LOAD_INFO, (host_info_t)&cpu_load, &count);
    if (kr == KERN_SUCCESS) {
        printf("      user:   %u ticks\n", cpu_load.cpu_ticks[CPU_STATE_USER]);
        printf("      system: %u ticks\n", cpu_load.cpu_ticks[CPU_STATE_SYSTEM]);
        printf("      idle:   %u ticks\n", cpu_load.cpu_ticks[CPU_STATE_IDLE]);
        printf("      nice:   %u ticks\n", cpu_load.cpu_ticks[CPU_STATE_NICE]);
    }

    /* processor_info — per-core data */
    printf("\n    Per-CPU Load (all cores):\n");
    natural_t ncpus = 0;
    processor_cpu_load_info_t cpu_load_info;
    mach_msg_type_number_t cpu_count;
    kr = host_processor_info(mach_host_self(), PROCESSOR_CPU_LOAD_INFO, &ncpus, (processor_info_array_t *)&cpu_load_info, &cpu_count);
    if (kr == KERN_SUCCESS) {
        printf("      %u CPUs:\n", ncpus);
        for (natural_t i = 0; i < ncpus; i++) {
            uint32_t total = cpu_load_info[i].cpu_ticks[CPU_STATE_USER] +
                           cpu_load_info[i].cpu_ticks[CPU_STATE_SYSTEM] +
                           cpu_load_info[i].cpu_ticks[CPU_STATE_IDLE] +
                           cpu_load_info[i].cpu_ticks[CPU_STATE_NICE];
            float usage = total > 0 ? 100.0 * (1.0 - (float)cpu_load_info[i].cpu_ticks[CPU_STATE_IDLE] / total) : 0;
            printf("      CPU %2u: user=%u sys=%u idle=%u (%.1f%% used)\n",
                   i, cpu_load_info[i].cpu_ticks[CPU_STATE_USER],
                   cpu_load_info[i].cpu_ticks[CPU_STATE_SYSTEM],
                   cpu_load_info[i].cpu_ticks[CPU_STATE_IDLE], usage);
        }
        vm_deallocate(mach_task_self(), (vm_address_t)cpu_load_info, cpu_count * sizeof(natural_t));
    }
}

/* ============ persona deep probe ============ */
static void deep_persona(void) {
    printf("\n=== persona Deep Probe ===\n\n");

    /* ESRCH on INFO/PIDINFO means "no persona for this process" — not denied, just absent.
     * Try to find valid personas in the system by iterating IDs. */
    printf("  Scanning persona IDs 0-500 (INFO op):\n");
    int found = 0;
    for (uid_t id = 0; id <= 500; id++) {
        /* persona(PERSONA_OP_INFO, 0, id, buf, NULL, NULL) */
        memset(g_buf, 0, 4096);
        int ret = syscall(494, 4, 0, id, g_buf, NULL, NULL);
        if (ret == 0) {
            printf("    ID %u → SUCCESS\n", id);
            printf("      ");
            print_hex(g_buf, 128, 128);
            found++;
        } else if (errno != 3 && errno != 1) {
            /* Not ESRCH, not EPERM — interesting */
            printf("    ID %u → errno=%d (%s)\n", id, errno, strerror(errno));
        }
    }
    printf("  Found %d valid personas\n", found);

    /* Try PIDINFO on various system PIDs */
    printf("\n  PIDINFO on system PIDs:\n");
    pid_t test_pids[] = {0, 1, getpid(), getppid()};
    const char *pid_names[] = {"kernel", "launchd", "self", "parent"};
    for (int i = 0; i < 4; i++) {
        memset(g_buf, 0, 4096);
        int ret = syscall(494, 5, 0, test_pids[i], g_buf, NULL, NULL);
        printf("    pid=%d (%s) → ret=%d errno=%d (%s)\n",
               test_pids[i], pid_names[i], ret, errno, strerror(errno));
        if (ret == 0) {
            printf("      ");
            print_hex(g_buf, 64, 64);
        }
    }

    /* Try different persona types */
    printf("\n  FIND_BY_TYPE for types 0-5:\n");
    for (int type = 0; type <= 5; type++) {
        uid_t ids[64];
        size_t count = 64;
        int ret = syscall(494, 8, 0, type, NULL, ids, &count);
        printf("    type=%d → ret=%d, count=%zu, errno=%d (%s)\n",
               type, ret, count, errno, strerror(errno));
        if (ret == 0 && count > 0) {
            printf("      IDs: ");
            for (size_t j = 0; j < count && j < 10; j++) printf("%u ", ids[j]);
            printf("\n");
        }
    }
}

/* ============ work_interval via Mach ports ============ */
static void deep_work_interval(void) {
    printf("\n=== work_interval Deep Probe ===\n\n");

    /* Check if work_interval functions are available via libsystem */
    void *wi_create = dlsym(RTLD_DEFAULT, "work_interval_create");
    void *wi_notify = dlsym(RTLD_DEFAULT, "work_interval_notify");
    void *wi_destroy = dlsym(RTLD_DEFAULT, "work_interval_destroy");
    void *wi_join = dlsym(RTLD_DEFAULT, "work_interval_join");
    void *wi_copy_port = dlsym(RTLD_DEFAULT, "work_interval_copy_port");

    printf("  work_interval API availability:\n");
    printf("    work_interval_create:    %p\n", wi_create);
    printf("    work_interval_notify:    %p\n", wi_notify);
    printf("    work_interval_destroy:   %p\n", wi_destroy);
    printf("    work_interval_join:      %p\n", wi_join);
    printf("    work_interval_copy_port: %p\n", wi_copy_port);

    /* Try the C API if available */
    if (wi_create) {
        printf("\n  Attempting work_interval_create via C API:\n");
        typedef int (*wi_create_fn)(void **wi, uint32_t flags);
        typedef int (*wi_destroy_fn)(void *);
        void *wi = NULL;
        int ret = ((wi_create_fn)wi_create)(&wi, 0);
        printf("    flags=0 → ret=%d, wi=%p, errno=%d (%s)\n", ret, wi, errno, strerror(errno));
        if (ret == 0 && wi) {
            printf("    *** WORK INTERVAL CREATED FROM UNPRIVILEGED ***\n");
            ((wi_destroy_fn)wi_destroy)(wi);
        }

        /* Try with different flags */
        uint32_t test_flags[] = {0x1, 0x2, 0x4, 0x8, 0x10, 0x20, 0x40, 0x80};
        for (int i = 0; i < 8; i++) {
            wi = NULL;
            ret = ((wi_create_fn)wi_create)(&wi, test_flags[i]);
            printf("    flags=0x%02x → ret=%d errno=%d (%s)\n", test_flags[i], ret, errno, strerror(errno));
            if (ret == 0 && wi) {
                printf("      *** SUCCESS with flag 0x%x ***\n", test_flags[i]);
                ((wi_destroy_fn)wi_destroy)(wi);
            }
        }
    }

    /* Try thread_policy_set for RT scheduling */
    printf("\n  Thread RT scheduling:\n");
    thread_time_constraint_policy_data_t policy;
    policy.period = 10000000;       /* 10ms */
    policy.computation = 5000000;    /* 5ms */
    policy.constraint = 8000000;     /* 8ms */
    policy.preemptible = 1;
    kern_return_t kr = thread_policy_set(mach_thread_self(),
                                         THREAD_TIME_CONSTRAINT_POLICY,
                                         (thread_policy_t)&policy,
                                         THREAD_TIME_CONSTRAINT_POLICY_COUNT);
    printf("    THREAD_TIME_CONSTRAINT_POLICY → kr=%d (%s)\n", kr, mach_error_string(kr));

    if (kr == KERN_SUCCESS) {
        printf("    *** RT SCHEDULING ACHIEVED FROM UNPRIVILEGED ***\n");
        /* Read back */
        mach_msg_type_number_t count = THREAD_TIME_CONSTRAINT_POLICY_COUNT;
        boolean_t get_default = 0;
        kr = thread_policy_get(mach_thread_self(),
                              THREAD_TIME_CONSTRAINT_POLICY,
                              (thread_policy_t)&policy, &count, &get_default);
        if (kr == KERN_SUCCESS) {
            printf("    Read back: period=%u computation=%u constraint=%u preemptible=%d\n",
                   policy.period, policy.computation, policy.constraint, policy.preemptible);
        }
    }

    /* thread_policy_set THREAD_PRECEDENCE_POLICY */
    thread_precedence_policy_data_t prec;
    prec.importance = 63;  /* max */
    kr = thread_policy_set(mach_thread_self(),
                          THREAD_PRECEDENCE_POLICY,
                          (thread_policy_t)&prec,
                          THREAD_PRECEDENCE_POLICY_COUNT);
    printf("    THREAD_PRECEDENCE_POLICY(63) → kr=%d (%s)\n", kr, mach_error_string(kr));
}

/* ============ additional info leak probes ============ */
static void deep_info_leaks(void) {
    printf("\n=== Additional Info Leak Probes ===\n\n");

    /* task_info on self — can we get memory map? */
    struct task_basic_info_64 tbi;
    mach_msg_type_number_t count = TASK_BASIC_INFO_64_COUNT;
    kern_return_t kr = task_info(mach_task_self(), TASK_BASIC_INFO_64, (task_info_t)&tbi, &count);
    if (kr == KERN_SUCCESS) {
        printf("  TASK_BASIC_INFO_64:\n");
        printf("    virtual_size:  %llu (%.1f MB)\n", tbi.virtual_size, tbi.virtual_size / 1048576.0);
        printf("    resident_size: %llu (%.1f MB)\n", tbi.resident_size, tbi.resident_size / 1048576.0);
        printf("    suspend_count: %d\n", tbi.suspend_count);
    }

    /* TASK_VM_INFO */
    task_vm_info_data_t vm_info;
    count = TASK_VM_INFO_COUNT;
    kr = task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&vm_info, &count);
    if (kr == KERN_SUCCESS) {
        printf("  TASK_VM_INFO:\n");
        printf("    virtual_size:    %llu\n", vm_info.virtual_size);
        printf("    region_count:    %d\n", vm_info.region_count);
        printf("    page_size:       %d\n", vm_info.page_size);
        printf("    phys_footprint:  %llu (%.1f MB)\n", vm_info.phys_footprint, vm_info.phys_footprint / 1048576.0);
        printf("    min_address:     0x%llx\n", vm_info.min_address);
        printf("    max_address:     0x%llx\n", vm_info.max_address);
    }

    /* TASK_ABSOLUTETIME_INFO */
    task_absolutetime_info_data_t abs_info;
    count = TASK_ABSOLUTETIME_INFO_COUNT;
    kr = task_info(mach_task_self(), TASK_ABSOLUTETIME_INFO, (task_info_t)&abs_info, &count);
    if (kr == KERN_SUCCESS) {
        printf("  TASK_ABSOLUTETIME_INFO:\n");
        printf("    total_user:      %llu\n", abs_info.total_user);
        printf("    total_system:    %llu\n", abs_info.total_system);
        printf("    threads_user:    %llu\n", abs_info.threads_user);
        printf("    threads_system:  %llu\n", abs_info.threads_system);
    }

    /* THREAD_IDENTIFIER_INFO — get thread ID */
    thread_identifier_info_data_t tid;
    count = THREAD_IDENTIFIER_INFO_COUNT;
    kr = thread_info(mach_thread_self(), THREAD_IDENTIFIER_INFO, (thread_info_t)&tid, &count);
    if (kr == KERN_SUCCESS) {
        printf("  THREAD_IDENTIFIER_INFO:\n");
        printf("    thread_id:       %llu\n", tid.thread_id);
        printf("    thread_handle:   0x%llx\n", tid.thread_handle);
        printf("    dispatch_qaddr:  0x%llx\n", tid.dispatch_qaddr);
    }
}

int main(int argc, char *argv[]) {
    printf("Exotic Syscall Deep Probe — macOS 26 Tahoe, Apple M5\n");
    printf("====================================================\n");
    printf("UID: %d, PID: %d\n", getuid(), getpid());

    const char *mode = argc > 1 ? argv[1] : "all";

    if (strcmp(mode, "all") == 0 || strcmp(mode, "shared") == 0)
        deep_shared_region();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "memory") == 0)
        deep_memorystatus();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "persona") == 0)
        deep_persona();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "work") == 0)
        deep_work_interval();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "info") == 0)
        deep_info_leaks();

    printf("\n=== Deep Probe Complete ===\n");
    return 0;
}
