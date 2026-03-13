/*
 * hang_isolator.c — Isolate which IOKit services cause kernel hangs
 *
 * Forks a child process per IOServiceOpen attempt. If the child doesn't
 * complete within TIMEOUT_SEC, it's killed and reported as a hang.
 *
 * Build: clang -o hang_isolator hang_isolator.c -framework IOKit -framework CoreFoundation
 */

#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <mach/mach.h>

#define TIMEOUT_SEC 10

/* Classes that opened successfully in the sweep — test selectors on these */
static const char *open_classes[] = {
    "IOPMrootDomain", "AUC", "AppleFDEKeyStore", "AppleKeyStore",
    "IOReportHub", "EXBrightPILKext", "AppleDockChannel",
    "AIDImageDownloader", "RTBuddy", "AppleHIDTransportManagement",
    "AppleHIDTransportInterface", "AppleDPTXController",
    "IOTimeSyncTranslationMach", "IOTimeSyncDomain",
    "AppleMobileFileIntegrity", "DCPAVDeviceProxy", "DCPAVServiceProxy",
    "DCPDPControllerProxy", "DCPDPServiceProxy", "DCPDPDeviceProxy",
    "DCPAVControllerProxy", "DCPAVVideoInterfaceProxy",
    "AppleCLPC", "com_apple_filesystems_lifs", "ApplePMPv2",
    "AppleAPFSContainer", "AppleHPMInterfaceType11", "AppleHPMInterfaceType10",
    "IOPortTransportStateCC", "AppleAuthCPRelay", "IODPPortService",
    "IOUSBDeviceInterface", "IOThunderboltControllerType7",
    "AppleSMCKeysEndpoint", "AppleBTM", "AppleSPUHIDDevice",
    "AppleCS42L84Mikey", "IOHIDUserDevice", "AppleStockholmControl",
    "AppleBiometricServices", "AppleMobileApNonce", "AppleMultitouchDevice",
    "AppleS8000AESAccelerator", "AppleSCSISubsystemGlobals",
    "AppleSPUAppDriver", "AppleSPUProfileDriver", "IOAVBValidate",
    "IOTimeSyncClockManager", "IOTimeSyncgPTPManager",
    "AppleANS3CGv2Controller", "AppleDeviceManagementHIDEventService",
    "IOUSBMassStorageResource",
    NULL
};

static int test_service_open(const char *class_name, int type) {
    /* This runs in a child process */
    mach_port_t masterPort;
    IOMainPort(kIOMainPortDefault, &masterPort);

    CFMutableDictionaryRef matchDict = IOServiceMatching(class_name);
    if (!matchDict) return 2;

    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(masterPort, matchDict, &iter);
    if (kr != KERN_SUCCESS) return 2;

    io_service_t service = IOIteratorNext(iter);
    if (service == IO_OBJECT_NULL) {
        IOObjectRelease(iter);
        return 2;
    }

    io_connect_t conn = IO_OBJECT_NULL;
    kr = IOServiceOpen(service, mach_task_self(), type, &conn);

    if (kr == KERN_SUCCESS && conn != IO_OBJECT_NULL) {
        IOServiceClose(conn);
        IOObjectRelease(service);
        IOObjectRelease(iter);
        return 0;
    }

    IOObjectRelease(service);
    IOObjectRelease(iter);
    return 1;
}

static int test_selector(const char *class_name, int type, uint32_t selector) {
    /* This runs in a child process */
    mach_port_t masterPort;
    IOMainPort(kIOMainPortDefault, &masterPort);

    CFMutableDictionaryRef matchDict = IOServiceMatching(class_name);
    if (!matchDict) return 2;

    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(masterPort, matchDict, &iter);
    if (kr != KERN_SUCCESS) return 2;

    io_service_t service = IOIteratorNext(iter);
    if (service == IO_OBJECT_NULL) {
        IOObjectRelease(iter);
        return 2;
    }

    io_connect_t conn = IO_OBJECT_NULL;
    kr = IOServiceOpen(service, mach_task_self(), type, &conn);
    if (kr != KERN_SUCCESS || conn == IO_OBJECT_NULL) {
        IOObjectRelease(service);
        IOObjectRelease(iter);
        return 1;
    }

    uint64_t output[4] = {0};
    uint32_t outputCnt = 4;
    kr = IOConnectCallScalarMethod(conn, selector, NULL, 0, output, &outputCnt);

    IOServiceClose(conn);
    IOObjectRelease(service);
    IOObjectRelease(iter);

    /* Exit code encodes the result: 0=success, 3=hung (will be killed) */
    return (kr == KERN_SUCCESS) ? 0 : 1;
}

static int fork_test(const char *desc, int (*test_fn)(void), int timeout) {
    fflush(stdout);
    fflush(stderr);

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return -1;
    }

    if (pid == 0) {
        /* Child */
        _exit(test_fn());
    }

    /* Parent — wait with timeout */
    int status;
    for (int i = 0; i < timeout; i++) {
        pid_t w = waitpid(pid, &status, WNOHANG);
        if (w > 0) {
            if (WIFEXITED(status)) {
                return WEXITSTATUS(status);
            }
            return -1;
        }
        sleep(1);
    }

    /* Timeout — try to kill */
    kill(pid, SIGKILL);
    sleep(1);
    pid_t w = waitpid(pid, &status, WNOHANG);
    if (w == 0) {
        /* Still alive after SIGKILL — truly stuck in kernel */
        printf("[UNKILLABLE] %s — process stuck in kernel after SIGKILL\n", desc);
        return -2;
    }
    printf("[TIMEOUT] %s — killed after %ds\n", desc, timeout);
    return -1;
}

/* Globals for the fork_test callback */
static const char *g_class;
static int g_type;
static uint32_t g_selector;

static int do_open_test(void) {
    return test_service_open(g_class, g_type);
}

static int do_selector_test(void) {
    return test_selector(g_class, g_type, g_selector);
}

int main(void) {
    printf("=== M5 Kernel Hang Isolator ===\n");
    printf("Testing IOServiceOpen + selector calls with %ds timeout per test\n", TIMEOUT_SEC);
    printf("Each test runs in a forked child process\n\n");

    int hangs = 0;
    int unkillable = 0;

    /* Phase 1: Test selector calls on all services that opened */
    printf("--- Phase 1: Selector isolation on opened services ---\n");
    for (int i = 0; open_classes[i] != NULL; i++) {
        g_class = open_classes[i];

        /* Test type 0 open first */
        g_type = 0;
        char desc[512];
        snprintf(desc, sizeof(desc), "%s type=0 open", g_class);
        int result = fork_test(desc, do_open_test, TIMEOUT_SEC);
        if (result < 0) {
            hangs++;
            if (result == -2) unkillable++;
            continue; /* Skip selectors if open hangs */
        }
        if (result == 0) {
            /* Opened — now test each selector individually */
            for (uint32_t sel = 0; sel < 32; sel++) {
                g_selector = sel;
                snprintf(desc, sizeof(desc), "%s type=0 sel=%d", g_class, sel);
                result = fork_test(desc, do_selector_test, TIMEOUT_SEC);
                if (result < 0) {
                    hangs++;
                    if (result == -2) unkillable++;
                }
            }
        }
        printf("[OK] %s — completed\n", g_class);
    }

    printf("\n=== RESULTS ===\n");
    printf("Total hangs: %d\n", hangs);
    printf("Unkillable processes: %d\n", unkillable);

    return 0;
}
