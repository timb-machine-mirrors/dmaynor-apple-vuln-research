/*
 * info_leak_deep.c — Deep investigation of info leak findings
 *
 * Finding 1: shared_region_check_np leaks dyld shared cache base
 * Finding 2: thread_handle may leak kernel heap pointer
 * Finding 3: THREAD_PRECEDENCE_POLICY lets unprivileged set max priority
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/syscall.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <dlfcn.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

/* ============ shared cache ASLR leak ============ */
static void probe_shared_cache_aslr(void) {
    printf("\n=== Shared Cache ASLR Leak Analysis ===\n\n");

    /* Get shared cache base */
    uint64_t base = 0;
    int ret = syscall(294, &base);
    printf("  shared_region_check_np → base=0x%llx (ret=%d)\n", base, ret);

    /* Get cache range via dyld API */
    void *fn = dlsym(RTLD_DEFAULT, "_dyld_get_shared_cache_range");
    if (fn) {
        size_t len = 0;
        void *start = ((void *(*)(size_t *))fn)(&len);
        printf("  _dyld_get_shared_cache_range → %p, len=0x%zx (%.1f MB)\n", start, len, len/1048576.0);
    }

    /* Compare across multiple invocations — is it per-boot randomized? */
    printf("\n  Checking if base changes across fork():\n");
    for (int i = 0; i < 5; i++) {
        pid_t child = fork();
        if (child == 0) {
            uint64_t child_base = 0;
            syscall(294, &child_base);
            printf("    child %d: base=0x%llx\n", i, child_base);
            _exit(0);
        }
        int status;
        waitpid(child, &status, 0);
    }
    /* Expected: same across all children (per-boot, not per-process) */

    /* Can we resolve symbols from the leaked base? */
    printf("\n  Symbol resolution from leaked base:\n");
    void *known_fn = dlsym(RTLD_DEFAULT, "printf");
    printf("    printf @ %p (offset from cache base: 0x%llx)\n",
           known_fn, (uint64_t)known_fn - base);
    void *malloc_fn = dlsym(RTLD_DEFAULT, "malloc");
    printf("    malloc @ %p (offset: 0x%llx)\n",
           malloc_fn, (uint64_t)malloc_fn - base);
    void *objc_fn = dlsym(RTLD_DEFAULT, "objc_msgSend");
    printf("    objc_msgSend @ %p (offset: 0x%llx)\n",
           objc_fn, (uint64_t)objc_fn - base);

    /* Security implication: knowing cache base + offsets = bypass ASLR for all shared libraries */
    printf("\n  ASLR Impact: Cache base + known offsets → resolve ANY shared cache symbol\n");
    printf("  This is per-boot randomization, NOT per-process\n");
    printf("  All processes share the same cache base → cross-process ASLR bypass\n");
}

static void *thread_handle_probe(void *arg) {
    int idx = *(int *)arg;
    thread_identifier_info_data_t child_tid;
    mach_msg_type_number_t c = THREAD_IDENTIFIER_INFO_COUNT;
    kern_return_t kr2 = thread_info(mach_thread_self(), THREAD_IDENTIFIER_INFO, (thread_info_t)&child_tid, &c);
    if (kr2 == KERN_SUCCESS) {
        printf("    thread %d:       handle=0x%llx, id=%llu\n",
               idx, child_tid.thread_handle, child_tid.thread_id);
    }
    return NULL;
}

/* ============ thread_handle kernel pointer leak ============ */
static void probe_thread_handle_leak(void) {
    printf("\n=== Thread Handle Pointer Leak Analysis ===\n\n");

    /* Get thread_handle for multiple threads */
    printf("  Thread handles across threads:\n");

    /* Main thread */
    thread_identifier_info_data_t tid;
    mach_msg_type_number_t count = THREAD_IDENTIFIER_INFO_COUNT;
    kern_return_t kr = thread_info(mach_thread_self(), THREAD_IDENTIFIER_INFO, (thread_info_t)&tid, &count);
    if (kr == KERN_SUCCESS) {
        printf("    main thread:    handle=0x%llx, id=%llu, dispatch=0x%llx\n",
               tid.thread_handle, tid.thread_id, tid.dispatch_qaddr);
    }

    /* Spawn threads and check their handles */
    for (int i = 0; i < 5; i++) {
        pthread_t thread;
        pthread_create(&thread, NULL, thread_handle_probe, &i);
        pthread_join(thread, NULL);
    }

    /* Analysis: are handles sequential? kernel heap addresses? */
    printf("\n  Handle analysis:\n");
    printf("    If handles are sequential → kernel thread struct addresses\n");
    printf("    Useful for: KASLR defeat, kernel heap layout inference\n");

    /* Also check other thread_info flavors */
    printf("\n  Additional thread_info flavors:\n");

    /* THREAD_BASIC_INFO */
    thread_basic_info_data_t tbi;
    count = THREAD_BASIC_INFO_COUNT;
    kr = thread_info(mach_thread_self(), THREAD_BASIC_INFO, (thread_info_t)&tbi, &count);
    if (kr == KERN_SUCCESS) {
        printf("    THREAD_BASIC_INFO: user=%d.%06ds sys=%d.%06ds cpu=%d flags=0x%x policy=%d\n",
               tbi.user_time.seconds, tbi.user_time.microseconds,
               tbi.system_time.seconds, tbi.system_time.microseconds,
               tbi.cpu_usage, tbi.flags, tbi.policy);
    }

    /* Try THREAD_EXTENDED_INFO (13) */
    uint64_t ext_buf[64];
    count = 64;
    kr = thread_info(mach_thread_self(), 13, (thread_info_t)ext_buf, &count);
    if (kr == KERN_SUCCESS) {
        printf("    THREAD_EXTENDED_INFO (13): returned %u words\n", count);
        for (int i = 0; i < count && i < 16; i++) {
            if (ext_buf[i]) printf("      [%d] = 0x%llx\n", i, ext_buf[i]);
        }
    } else {
        printf("    THREAD_EXTENDED_INFO (13): kr=%d (%s)\n", kr, mach_error_string(kr));
    }
}

/* ============ thread priority escalation ============ */
static void probe_priority_escalation(void) {
    printf("\n=== Thread Priority Escalation Analysis ===\n\n");

    /* We can set THREAD_PRECEDENCE_POLICY to 63 (max) */
    /* Can we also set THREAD_TIME_CONSTRAINT_POLICY? It failed with invalid arg */

    /* Try various constraint values */
    printf("  THREAD_TIME_CONSTRAINT_POLICY variations:\n");
    struct {
        uint32_t period, computation, constraint;
        int preemptible;
        const char *desc;
    } rt_tests[] = {
        {10000000, 5000000, 8000000, 1, "standard 10ms RT"},
        {48000, 24000, 48000, 0, "audio 48kHz non-preempt"},
        {1000000, 500000, 1000000, 1, "1ms RT"},
        {100000000, 50000000, 100000000, 1, "100ms RT (relaxed)"},
        {0, 0, 0, 0, "all zeros"},
        {1, 1, 1, 1, "minimum period"},
    };

    for (size_t i = 0; i < sizeof(rt_tests)/sizeof(rt_tests[0]); i++) {
        thread_time_constraint_policy_data_t policy;
        policy.period = rt_tests[i].period;
        policy.computation = rt_tests[i].computation;
        policy.constraint = rt_tests[i].constraint;
        policy.preemptible = rt_tests[i].preemptible;
        kern_return_t kr = thread_policy_set(mach_thread_self(),
                                             THREAD_TIME_CONSTRAINT_POLICY,
                                             (thread_policy_t)&policy,
                                             THREAD_TIME_CONSTRAINT_POLICY_COUNT);
        printf("    %-30s → kr=%d (%s)\n", rt_tests[i].desc, kr, mach_error_string(kr));
    }

    /* What about THREAD_AFFINITY_POLICY? */
    printf("\n  THREAD_AFFINITY_POLICY:\n");
    thread_affinity_policy_data_t affinity;
    affinity.affinity_tag = 1;
    kern_return_t kr = thread_policy_set(mach_thread_self(),
                                         THREAD_AFFINITY_POLICY,
                                         (thread_policy_t)&affinity,
                                         THREAD_AFFINITY_POLICY_COUNT);
    printf("    tag=1 → kr=%d (%s)\n", kr, mach_error_string(kr));

    /* THREAD_THROUGHPUT_QOS_POLICY */
    printf("\n  THREAD_THROUGHPUT_QOS_POLICY:\n");
    for (int qos = 0; qos <= 5; qos++) {
        thread_throughput_qos_policy_data_t qos_pol;
        qos_pol.thread_throughput_qos_tier = qos;
        kr = thread_policy_set(mach_thread_self(),
                              THREAD_THROUGHPUT_QOS_POLICY,
                              (thread_policy_t)&qos_pol,
                              THREAD_THROUGHPUT_QOS_POLICY_COUNT);
        printf("    tier=%d → kr=%d (%s)\n", qos, kr, mach_error_string(kr));
    }

    /* THREAD_LATENCY_QOS_POLICY */
    printf("\n  THREAD_LATENCY_QOS_POLICY:\n");
    for (int qos = 0; qos <= 5; qos++) {
        thread_latency_qos_policy_data_t lat_pol;
        lat_pol.thread_latency_qos_tier = qos;
        kr = thread_policy_set(mach_thread_self(),
                              THREAD_LATENCY_QOS_POLICY,
                              (thread_policy_t)&lat_pol,
                              THREAD_LATENCY_QOS_POLICY_COUNT);
        printf("    tier=%d → kr=%d (%s)\n", qos, kr, mach_error_string(kr));
    }

    /* THREAD_PRECEDENCE_POLICY sweep — what values are accepted? */
    printf("\n  THREAD_PRECEDENCE_POLICY sweep:\n");
    int prec_tests[] = {-127, -63, -1, 0, 1, 31, 63, 127, 255, 1000, 65535};
    for (size_t i = 0; i < sizeof(prec_tests)/sizeof(prec_tests[0]); i++) {
        thread_precedence_policy_data_t prec;
        prec.importance = prec_tests[i];
        kr = thread_policy_set(mach_thread_self(),
                              THREAD_PRECEDENCE_POLICY,
                              (thread_policy_t)&prec,
                              THREAD_PRECEDENCE_POLICY_COUNT);
        printf("    importance=%6d → kr=%d (%s)\n", prec_tests[i], kr, mach_error_string(kr));
    }

    /* Check: can we set priority on OTHER tasks? */
    printf("\n  Cross-task priority manipulation:\n");
    thread_precedence_policy_data_t prec;
    prec.importance = 63;

    /* Get thread ports from our own task */
    thread_act_array_t thread_list;
    mach_msg_type_number_t thread_count;
    kr = task_threads(mach_task_self(), &thread_list, &thread_count);
    printf("    own task threads: %u\n", thread_count);

    /* Try getting other task's threads (should fail) */
    mach_port_t target_task;
    kr = task_for_pid(mach_task_self(), 1, &target_task);
    printf("    task_for_pid(1) → kr=%d (expected failure)\n", kr);
}

/* ============ Mach task/thread info sweep ============ */
static void probe_mach_info_sweep(void) {
    printf("\n=== Mach Info Sweep (own task) ===\n\n");

    /* Sweep task_info flavors 1-50 */
    printf("  task_info flavor sweep:\n");
    for (int flavor = 1; flavor <= 50; flavor++) {
        uint64_t buf[256];
        mach_msg_type_number_t count = 256;
        kern_return_t kr = task_info(mach_task_self(), flavor, (task_info_t)buf, &count);
        if (kr == KERN_SUCCESS) {
            printf("    flavor %2d → SUCCESS (%u words)", flavor, count);
            /* Print first few non-zero values */
            int printed = 0;
            for (int j = 0; j < count && j < 8 && printed < 4; j++) {
                if (buf[j]) {
                    printf(" [%d]=0x%llx", j, buf[j]);
                    printed++;
                }
            }
            printf("\n");
        }
    }

    /* Sweep thread_info flavors 1-20 */
    printf("\n  thread_info flavor sweep:\n");
    for (int flavor = 1; flavor <= 20; flavor++) {
        uint64_t buf[256];
        mach_msg_type_number_t count = 256;
        kern_return_t kr = thread_info(mach_thread_self(), flavor, (thread_info_t)buf, &count);
        if (kr == KERN_SUCCESS) {
            printf("    flavor %2d → SUCCESS (%u words)", flavor, count);
            int printed = 0;
            for (int j = 0; j < count && j < 8 && printed < 4; j++) {
                if (buf[j]) {
                    printf(" [%d]=0x%llx", j, buf[j]);
                    printed++;
                }
            }
            printf("\n");
        }
    }

    /* host_info sweep */
    printf("\n  host_info flavor sweep:\n");
    for (int flavor = 1; flavor <= 20; flavor++) {
        uint64_t buf[256];
        mach_msg_type_number_t count = 256;
        kern_return_t kr = host_info(mach_host_self(), flavor, (host_info_t)buf, &count);
        if (kr == KERN_SUCCESS) {
            printf("    flavor %2d → SUCCESS (%u words)", flavor, count);
            int printed = 0;
            for (int j = 0; j < count && j < 8 && printed < 4; j++) {
                if (buf[j]) {
                    printf(" [%d]=0x%llx", j, buf[j]);
                    printed++;
                }
            }
            printf("\n");
        }
    }

    /* host_statistics sweep */
    printf("\n  host_statistics flavor sweep:\n");
    for (int flavor = 1; flavor <= 10; flavor++) {
        uint64_t buf[256];
        mach_msg_type_number_t count = 256;
        kern_return_t kr = host_statistics(mach_host_self(), flavor, (host_info_t)buf, &count);
        if (kr == KERN_SUCCESS) {
            printf("    flavor %2d → SUCCESS (%u words)\n", flavor, count);
        }
    }
    for (int flavor = 1; flavor <= 10; flavor++) {
        uint64_t buf[256];
        mach_msg_type_number_t count = 256;
        kern_return_t kr = host_statistics64(mach_host_self(), flavor, (host_info64_t)buf, &count);
        if (kr == KERN_SUCCESS) {
            printf("    flavor %2d (64) → SUCCESS (%u words)\n", flavor, count);
        }
    }
}

int main(int argc, char *argv[]) {
    printf("Info Leak Deep Probe — macOS 26 Tahoe, Apple M5\n");
    printf("================================================\n");
    printf("UID: %d, PID: %d\n", getuid(), getpid());

    const char *mode = argc > 1 ? argv[1] : "all";

    if (strcmp(mode, "all") == 0 || strcmp(mode, "aslr") == 0)
        probe_shared_cache_aslr();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "thread") == 0)
        probe_thread_handle_leak();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "priority") == 0)
        probe_priority_escalation();
    if (strcmp(mode, "all") == 0 || strcmp(mode, "mach") == 0)
        probe_mach_info_sweep();

    printf("\n=== Deep Probe Complete ===\n");
    return 0;
}
