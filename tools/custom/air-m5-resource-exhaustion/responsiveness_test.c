/*
 * responsiveness_test.c — Measure system responsiveness under memory pressure
 *
 * Tests:
 *   1. fork+exec latency (process creation)
 *   2. file I/O latency (write + fsync)
 *   3. Mach message round-trip
 *   4. Memory allocation latency
 *
 * Run this in parallel with combined_exhaustion to measure degradation.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <mach/mach.h>
#include <mach/host_info.h>

static volatile int g_running = 1;

static void sig_handler(int s) { g_running = 0; }

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

/* Test 1: fork+exec latency */
static double test_fork_exec(void) {
    double start = now_ms();
    pid_t child = fork();
    if (child == 0) {
        char *args[] = { "/usr/bin/true", NULL };
        execv("/usr/bin/true", args);
        _exit(1);
    } else if (child > 0) {
        int status;
        waitpid(child, &status, 0);
    }
    return now_ms() - start;
}

/* Test 2: file I/O latency */
static double test_file_io(void) {
    double start = now_ms();
    int fd = open("/tmp/responsiveness_test.tmp", O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) return -1;
    char buf[4096];
    memset(buf, 'A', sizeof(buf));
    write(fd, buf, sizeof(buf));
    fsync(fd);
    close(fd);
    unlink("/tmp/responsiveness_test.tmp");
    return now_ms() - start;
}

/* Test 3: host_statistics latency (kernel round-trip) */
static double test_kernel_rpc(void) {
    double start = now_ms();
    vm_statistics64_data_t vm_stat;
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    host_statistics64(mach_host_self(), HOST_VM_INFO64, (host_info64_t)&vm_stat, &count);
    return now_ms() - start;
}

/* Test 4: Memory allocation latency */
static double test_malloc(void) {
    double start = now_ms();
    void *p = malloc(1024 * 1024); /* 1MB */
    if (p) {
        memset(p, 0, 1024 * 1024); /* force pages */
        free(p);
    }
    return now_ms() - start;
}

int main(int argc, char *argv[]) {
    signal(SIGINT, sig_handler);
    signal(SIGTERM, sig_handler);

    int interval = 2; /* seconds between rounds */
    if (argc > 1) interval = atoi(argv[1]);

    printf("=== System Responsiveness Monitor ===\n");
    printf("  PID: %d  Interval: %ds\n", getpid(), interval);
    printf("  %-8s %-12s %-12s %-12s %-12s %-10s %-10s\n",
           "Round", "ForkExec", "FileIO", "KernelRPC", "Malloc1MB", "FreeMB", "WiredMB");

    int round = 0;
    while (g_running) {
        double fe = test_fork_exec();
        double fi = test_file_io();
        double kr = test_kernel_rpc();
        double ml = test_malloc();

        /* Quick VM stats */
        vm_statistics64_data_t vm;
        mach_msg_type_number_t cnt = HOST_VM_INFO64_COUNT;
        host_statistics64(mach_host_self(), HOST_VM_INFO64, (host_info64_t)&vm, &cnt);
        vm_size_t page_sz;
        host_page_size(mach_host_self(), &page_sz);
        uint64_t free_mb = (vm.free_count * page_sz) / (1024 * 1024);
        uint64_t wired_mb = (vm.wire_count * page_sz) / (1024 * 1024);

        printf("  %-8d %-12.2f %-12.2f %-12.3f %-12.2f %-10llu %-10llu\n",
               round++, fe, fi, kr, ml, free_mb, wired_mb);
        fflush(stdout);

        sleep(interval);
    }

    printf("\n  [Done]\n");
    return 0;
}
