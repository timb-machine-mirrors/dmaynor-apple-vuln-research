// fork_hang_scan.c — Test AES-like fork-sensitive hang pattern across all open UserClients
// Phase 15.1: Fork-hang pattern scan
// Build: clang -framework IOKit -framework CoreFoundation -o fork_hang_scan fork_hang_scan.c
// Run: ./fork_hang_scan
//
// For each IOKit service that opens from unprivileged AND has succeeding selectors,
// fork a child and have the child call each succeeding selector. If the child hangs
// (timeout + SIGKILL doesn't work), we've found an AES-like bug.

#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <errno.h>

#define TIMEOUT_SEC 5
#define KILL_WAIT_SEC 3

typedef struct {
    const char *class_name;
    uint32_t type;
    uint32_t selectors[8];
    int num_selectors;
} target_t;

// All services with succeeding selectors from the audit
// EXCLUDING AppleS8000AESAccelerator sel 2 (known hang)
static target_t targets[] = {
    {"AppleKeyStore", 0, {0, 1, 16}, 3},
    {"AppleFDEKeyStore", 0, {0, 1}, 2},
    {"IOTimeSyncClockManager", 0, {5, 6}, 2},
    {"IOTimeSyncgPTPManager", 0, {9}, 1},
    {"IOTimeSyncTranslationMach", 0, {8, 15}, 2},
    {"IOTimeSyncDomain", 0, {8, 15}, 2},
    // Also test some that open but with NotReady selectors — try with struct input
    {"AppleBiometricServices", 0, {0, 1}, 2},
    {"AppleMultitouchDevice", 0, {0, 1}, 2},
    {"AppleSMCKeysEndpoint", 0, {0, 1}, 2},
    // IOSurfaceRoot (opens, known to be framework-mediated)
    {"IOSurfaceRoot", 0, {0, 1, 6}, 3},
    // AppleAPFSContainer (if accessible)
    {"AppleAPFSContainer", 0, {0, 1, 2}, 3},
    // Try more P1 services
    {"RTBuddy", 0, {0, 1}, 2},
    {"IOReportHub", 0, {0, 1}, 2},
    {"IOPMrootDomain", 0, {0, 1}, 2},
    // HPM services (3 instances × 8 types open, all NotReady)
    {"AppleHPMInterfaceType10", 0, {0, 1}, 2},
    {NULL, 0, {0}, 0}
};

static int test_fork_hang(const char *class_name, uint32_t type, uint32_t selector) {
    // Open the service in parent first
    io_service_t service = IOServiceGetMatchingService(kIOMainPortDefault,
        IOServiceMatching(class_name));
    if (!service) return -1; // Service not found

    io_connect_t conn;
    kern_return_t kr = IOServiceOpen(service, mach_task_self(), type, &conn);
    IOObjectRelease(service);
    if (kr != KERN_SUCCESS) return -2; // Can't open

    // Call selector in parent first (establish state)
    uint64_t output[4] = {0};
    uint32_t outputCnt = 4;
    kr = IOConnectCallScalarMethod(conn, selector, NULL, 0, output, &outputCnt);

    // Now fork and have child call the same selector
    pid_t child = fork();
    if (child == 0) {
        // Child: call the selector on inherited connection
        uint64_t cout[4] = {0};
        uint32_t coutCnt = 4;
        IOConnectCallScalarMethod(conn, selector, NULL, 0, cout, &coutCnt);
        _exit(0);
    }

    // Parent: wait with timeout
    int status;
    struct timeval start, now;
    gettimeofday(&start, NULL);

    while (1) {
        pid_t result = waitpid(child, &status, WNOHANG);
        if (result > 0) {
            // Child exited normally
            IOServiceClose(conn);
            return 0;
        }
        if (result < 0) {
            IOServiceClose(conn);
            return 0;
        }

        gettimeofday(&now, NULL);
        double elapsed = (now.tv_sec - start.tv_sec) + (now.tv_usec - start.tv_usec) / 1e6;

        if (elapsed > TIMEOUT_SEC) {
            // Timeout — try to kill
            kill(child, SIGKILL);

            // Wait a bit more
            usleep(KILL_WAIT_SEC * 1000000);
            result = waitpid(child, &status, WNOHANG);
            IOServiceClose(conn);

            if (result == 0) {
                // SIGKILL didn't work — UNKILLABLE!
                return 1; // HANG DETECTED
            }
            return 2; // Timeout but SIGKILL worked (slow but not unkillable)
        }

        usleep(100000); // 100ms poll
    }
}

// Also test with struct method (some selectors need struct input)
static int test_fork_hang_struct(const char *class_name, uint32_t type, uint32_t selector) {
    io_service_t service = IOServiceGetMatchingService(kIOMainPortDefault,
        IOServiceMatching(class_name));
    if (!service) return -1;

    io_connect_t conn;
    kern_return_t kr = IOServiceOpen(service, mach_task_self(), type, &conn);
    IOObjectRelease(service);
    if (kr != KERN_SUCCESS) return -2;

    // Call with struct input in parent
    char input[64] = {0};
    char output[4096] = {0};
    size_t outsize = sizeof(output);
    kr = IOConnectCallStructMethod(conn, selector, input, sizeof(input), output, &outsize);

    // Fork child
    pid_t child = fork();
    if (child == 0) {
        char cin[64] = {0};
        char cout[4096] = {0};
        size_t coutsize = sizeof(cout);
        IOConnectCallStructMethod(conn, selector, cin, sizeof(cin), cout, &coutsize);
        _exit(0);
    }

    // Wait with timeout
    int status;
    struct timeval start, now;
    gettimeofday(&start, NULL);

    while (1) {
        pid_t result = waitpid(child, &status, WNOHANG);
        if (result > 0) { IOServiceClose(conn); return 0; }
        if (result < 0) { IOServiceClose(conn); return 0; }

        gettimeofday(&now, NULL);
        double elapsed = (now.tv_sec - start.tv_sec) + (now.tv_usec - start.tv_usec) / 1e6;

        if (elapsed > TIMEOUT_SEC) {
            kill(child, SIGKILL);
            usleep(KILL_WAIT_SEC * 1000000);
            result = waitpid(child, &status, WNOHANG);
            IOServiceClose(conn);
            return (result == 0) ? 1 : 2;
        }
        usleep(100000);
    }
}

int main(int argc, char *argv[]) {
    printf("Fork-Hang Pattern Scan — Phase 15.1\n");
    printf("PID: %d, UID: %d\n", getpid(), getuid());
    printf("Timeout: %d sec, Kill wait: %d sec\n\n", TIMEOUT_SEC, KILL_WAIT_SEC);

    int total_tests = 0;
    int hangs = 0;
    int timeouts = 0;
    int not_found = 0;

    for (int i = 0; targets[i].class_name; i++) {
        printf("%-35s: ", targets[i].class_name);
        fflush(stdout);

        int found_issue = 0;
        for (int s = 0; s < targets[i].num_selectors; s++) {
            total_tests++;
            int result = test_fork_hang(targets[i].class_name, targets[i].type, targets[i].selectors[s]);

            switch (result) {
                case -1:
                    if (s == 0) { printf("NOT FOUND"); not_found++; }
                    break;
                case -2:
                    if (s == 0) printf("OPEN FAILED");
                    break;
                case 0:
                    printf("sel%u:OK ", targets[i].selectors[s]);
                    break;
                case 1:
                    printf("sel%u:**HANG** ", targets[i].selectors[s]);
                    hangs++;
                    found_issue = 1;
                    break;
                case 2:
                    printf("sel%u:SLOW ", targets[i].selectors[s]);
                    timeouts++;
                    break;
            }
            fflush(stdout);

            if (result == -1 || result == -2) break;
        }

        // Also test struct method for sel 0
        if (!found_issue) {
            int struct_result = test_fork_hang_struct(targets[i].class_name, targets[i].type, 0);
            if (struct_result == 1) {
                printf("sel0_struct:**HANG** ");
                hangs++;
            }
        }

        printf("\n");
    }

    // Also test the known AES hang as control
    printf("\n--- Control test: AppleS8000AESAccelerator sel 2 ---\n");
    printf("SKIPPED (known hang — would create unkillable process)\n");

    printf("\n========================================\n");
    printf("Fork-Hang Scan Results:\n");
    printf("  Total tests: %d\n", total_tests);
    printf("  Hangs (unkillable): %d\n", hangs);
    printf("  Timeouts (slow): %d\n", timeouts);
    printf("  Not found: %d\n", not_found);
    printf("========================================\n");

    return 0;
}
