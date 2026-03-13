/*
 * necp_leak_test2.c — Simpler NECP leak test using necp_open/client_action
 *
 * Creates NECP fds (not clients) in a child, exits, measures wired delta.
 */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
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

static void child_alloc(int count) {
    int opened = 0;
    for (int i = 0; i < count; i++) {
        int fd = syscall(501, 0, 0); /* necp_open */
        if (fd >= 0) {
            opened++;
            /* Add a client to each fd to increase kernel memory usage */
            uint8_t client_id[16] = {0};
            uint8_t params[256];
            memset(params, 0, sizeof(params));
            /* Try adding multiple clients per fd */
            for (int j = 0; j < 100; j++) {
                syscall(502, fd, 1, client_id, 16, params, 64);
            }
        }
    }
    printf("  child[%d]: opened %d NECP fds (100 clients each)\n", getpid(), opened);
    fflush(stdout);
    _exit(0);
}

int main() {
    printf("NECP Leak Test v2 — Multi-fd + Multi-client\n");
    printf("============================================\n\n");

    uint64_t baseline = get_wired_bytes();
    printf("Baseline wired: %llu MB\n", baseline / (1024*1024));

    /* Spawn 5 children, each opening 200 fds with 100 clients each */
    printf("\nSpawning 5 children (200 fds × 100 clients each)...\n");
    pid_t pids[5];
    for (int i = 0; i < 5; i++) {
        pids[i] = fork();
        if (pids[i] == 0) {
            child_alloc(200);
        }
    }

    /* Wait for all children */
    for (int i = 0; i < 5; i++) {
        int status;
        waitpid(pids[i], &status, 0);
    }

    uint64_t after_exit = get_wired_bytes();
    printf("\nWired after all children exit: %llu MB (delta: %+lld MB)\n",
           after_exit / (1024*1024),
           ((int64_t)after_exit - (int64_t)baseline) / (1024*1024));

    /* Wait for GC */
    sleep(10);
    uint64_t after_gc = get_wired_bytes();
    printf("Wired after 10s GC: %llu MB (delta: %+lld MB)\n",
           after_gc / (1024*1024),
           ((int64_t)after_gc - (int64_t)baseline) / (1024*1024));

    sleep(20);
    uint64_t final = get_wired_bytes();
    int64_t delta = (int64_t)final - (int64_t)baseline;
    printf("Wired after 30s total: %llu MB (delta: %+lld MB)\n\n",
           final / (1024*1024), delta / (1024*1024));

    if (delta > 50 * 1024 * 1024) {
        printf("VERDICT: LEAK — %lld MB retained after process exit + 30s\n", delta/(1024*1024));
    } else if (delta > 10 * 1024 * 1024) {
        printf("VERDICT: PARTIAL LEAK — %lld MB retained\n", delta/(1024*1024));
    } else {
        printf("VERDICT: NO LEAK — memory reclaimed within 30s\n");
    }
    return 0;
}
