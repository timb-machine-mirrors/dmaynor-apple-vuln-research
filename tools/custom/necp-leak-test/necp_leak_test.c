/*
 * necp_leak_test.c — Test if NECP kernel memory survives process exit
 *
 * If memory is reclaimed: NECP exhaustion is a benchmark, not a bug.
 * If memory is NOT reclaimed: NECP is a real kernel memory leak (DoS).
 *
 * Method: allocate ~100MB of NECP clients, exit, measure kernel wired
 * memory before/after from a parent process.
 */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/sysctl.h>
#include <sys/wait.h>
#include <mach/mach.h>

static uint64_t get_wired_bytes(void) {
    vm_statistics64_data_t vm_stat;
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    kern_return_t kr = host_statistics64(mach_host_self(),
        HOST_VM_INFO64, (host_info64_t)&vm_stat, &count);
    if (kr != KERN_SUCCESS) return 0;
    return (uint64_t)vm_stat.wire_count * 4096;
}

/* Child: create tons of NECP clients then exit */
static void child_necp_alloc(int target_mb) {
    int fd = syscall(501, 0, 0); /* necp_open */
    if (fd < 0) {
        perror("necp_open");
        _exit(1);
    }

    int clients = 0;
    int target_clients = (target_mb * 1024 * 1024) / 2200; /* ~2.2KB per client */

    for (int i = 0; i < target_clients; i++) {
        /* necp_client_action: action=1 (ADD), client_id buffer, params */
        uint8_t client_id[16] = {0};
        uint8_t params[64] = {0};
        int ret = syscall(502, fd, 1, client_id, 16, params, 64);
        if (ret == 0) clients++;
    }

    printf("  child: created %d NECP clients (~%d MB)\n",
           clients, (int)((uint64_t)clients * 2200 / (1024*1024)));
    /* Exit WITHOUT closing fd — kernel should clean up */
    _exit(0);
}

int main(int argc, char **argv) {
    int target_mb = 100;
    if (argc > 1) target_mb = atoi(argv[1]);

    printf("NECP Kernel Memory Leak Test\n");
    printf("============================\n");
    printf("Target: ~%d MB of NECP clients\n\n", target_mb);

    /* Baseline */
    uint64_t wired_before = get_wired_bytes();
    printf("1. Wired memory before: %llu MB\n", wired_before / (1024*1024));

    /* Fork child to allocate NECP clients */
    printf("2. Forking child to allocate NECP clients...\n");
    pid_t pid = fork();
    if (pid == 0) {
        child_necp_alloc(target_mb);
        /* not reached */
    }

    /* Wait for child to finish allocating and exit */
    int status;
    waitpid(pid, &status, 0);
    printf("3. Child exited (status=%d)\n", WEXITSTATUS(status));

    /* Measure immediately after child exit */
    uint64_t wired_after_exit = get_wired_bytes();
    printf("4. Wired memory after child exit: %llu MB\n",
           wired_after_exit / (1024*1024));

    /* Wait 5s for lazy GC */
    printf("5. Waiting 5s for kernel GC...\n");
    sleep(5);
    uint64_t wired_after_gc = get_wired_bytes();
    printf("6. Wired memory after 5s GC: %llu MB\n",
           wired_after_gc / (1024*1024));

    /* Wait another 10s */
    printf("7. Waiting 10s more...\n");
    sleep(10);
    uint64_t wired_final = get_wired_bytes();
    printf("8. Wired memory final: %llu MB\n\n",
           wired_final / (1024*1024));

    /* Analysis */
    int64_t delta_exit = (int64_t)wired_after_exit - (int64_t)wired_before;
    int64_t delta_gc = (int64_t)wired_after_gc - (int64_t)wired_before;
    int64_t delta_final = (int64_t)wired_final - (int64_t)wired_before;

    printf("=== RESULTS ===\n");
    printf("Delta after child exit:  %+lld MB\n", delta_exit / (1024*1024));
    printf("Delta after 5s GC:      %+lld MB\n", delta_gc / (1024*1024));
    printf("Delta after 15s total:  %+lld MB\n\n", delta_final / (1024*1024));

    if (delta_final > (int64_t)(target_mb * 1024 * 1024 * 0.5)) {
        printf("VERDICT: LEAK CONFIRMED — kernel memory NOT reclaimed after process exit\n");
        printf("         This is a real kernel memory leak DoS bug.\n");
    } else if (delta_final > 5 * 1024 * 1024) {
        printf("VERDICT: PARTIAL LEAK — some memory not reclaimed (%lld MB retained)\n",
               delta_final / (1024*1024));
    } else {
        printf("VERDICT: NO LEAK — kernel properly reclaims NECP memory on process exit\n");
        printf("         NECP exhaustion is a same-process DoS only, not a persistent leak.\n");
    }

    return 0;
}
