/*
 * missing_probe.c — Targeted IOKit UserClient probe for classes missed by full sweep
 *
 * Uses class-specific matching to avoid iterator order issues and hangs.
 * Tests IOServiceOpen types 0-3 with a 5-second timeout (alarm signal).
 *
 * Build: clang -o missing_probe missing_probe.c -framework IOKit -framework CoreFoundation
 */

#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <setjmp.h>
#include <unistd.h>
#include <mach/mach.h>

static const char *ioreturn_name(kern_return_t kr) {
    switch (kr) {
        case KERN_SUCCESS:           return "SUCCESS";
        case 0xe00002bc:             return "kIOReturnError";
        case 0xe00002c1:             return "kIOReturnNotPrivileged";
        case 0xe00002c5:             return "kIOReturnExclusiveAccess";
        case 0xe00002c7:             return "kIOReturnBadArgument";
        case 0xe00002cd:             return "kIOReturnUnsupported";
        case 0xe00002d2:             return "kIOReturnNotFound";
        case 0xe00002e2:             return "kIOReturnNotPermitted";
        default:                     return "UNKNOWN";
    }
}

static jmp_buf timeout_jmp;
static volatile sig_atomic_t timed_out = 0;

static void alarm_handler(int sig) {
    timed_out = 1;
    longjmp(timeout_jmp, 1);
}

static const char *missing_classes[] = {
    "AppleANS3CGv2Controller",
    "AppleActuatorHIDEventDriver",
    "AppleATCDPAltModePort",
    "AppleATCDPINAdapterPort",
    "AppleAUXDPTX",
    "AppleBiometricServices",
    "AppleBluetoothModule",
    "AppleCentauriManager",
    "AppleCS42L84Audio",
    "AppleDeviceManagementHIDEventService",
    "AppleDialogSPMIPMURTC",
    "AppleHIDTransportHibernator",
    "AppleImage4",
    "AppleKeyStoreTest",
    "AppleLockdownMode",
    "AppleMobileApNonce",
    "AppleMultitouchDevice",
    "AppleParadeDP855TCON",
    "AppleProcessorTraceT8142",
    "AppleQSPIMCController",
    "AppleS5L8940XI2CController",
    "AppleS8000AESAccelerator",
    "AppleSCSISubsystemGlobals",
    "AppleSN012776Amp",
    "AppleSPIMCController",
    "AppleSPU",
    "AppleSPUAppDriver",
    "AppleSPUProfileDriver",
    "AppleSSE",
    "AppleSandDollar",
    "AppleThunderboltHALType7",
    "AppleUSBDeviceNCMControl",
    "CoreKDLDriver",
    "IOAVBNub",
    "IOAVBValidate",
    "IOPAudioClientManagerDevice",
    "IOPAudioIsolatedIOBufferDevice",
    "IOPAudioIsolatedVoiceTriggerDevice",
    "IOPAudioLPMicDevice",
    "IOTimeSyncClockManager",
    "IOTimeSyncgPTPManager",
    "IOUSBDeviceConfigurator",
    NULL
};

int main(void) {
    printf("=== M5 Missing Classes Targeted Probe ===\n");
    printf("UID: %d, EUID: %d\n", getuid(), geteuid());
    printf("Timeout per IOServiceOpen: 5 seconds\n\n");

    struct sigaction sa;
    sa.sa_handler = alarm_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGALRM, &sa, NULL);

    mach_port_t masterPort;
    IOMainPort(kIOMainPortDefault, &masterPort);

    int total_tested = 0;
    int total_opened = 0;

    for (int i = 0; missing_classes[i] != NULL; i++) {
        const char *cls = missing_classes[i];

        CFMutableDictionaryRef matchDict = IOServiceMatching(cls);
        if (!matchDict) {
            printf("[SKIP] %s — could not create matching dict\n", cls);
            continue;
        }

        io_iterator_t iter;
        kern_return_t kr = IOServiceGetMatchingServices(masterPort, matchDict, &iter);
        if (kr != KERN_SUCCESS) {
            printf("[SKIP] %s — no matching services (0x%08x)\n", cls, kr);
            continue;
        }

        io_service_t service = IOIteratorNext(iter);
        if (service == IO_OBJECT_NULL) {
            printf("[SKIP] %s — no instances found\n", cls);
            IOObjectRelease(iter);
            continue;
        }

        total_tested++;

        for (int type = 0; type < 4; type++) {
            timed_out = 0;
            fflush(stdout);

            if (setjmp(timeout_jmp) == 0) {
                alarm(5);
                io_connect_t conn = IO_OBJECT_NULL;
                kr = IOServiceOpen(service, mach_task_self(), type, &conn);
                alarm(0);

                if (kr == KERN_SUCCESS && conn != IO_OBJECT_NULL) {
                    total_opened++;
                    printf("[OPEN] %s type=%d → SUCCESS\n", cls, type);

                    /* Quick selector probe - selectors 0-31 */
                    for (uint32_t sel = 0; sel < 32; sel++) {
                        uint64_t output[4] = {0};
                        uint32_t outputCnt = 4;
                        kern_return_t skr = IOConnectCallScalarMethod(conn, sel, NULL, 0, output, &outputCnt);
                        if (skr == KERN_SUCCESS) {
                            printf("       sel %d: SUCCESS\n", sel);
                        } else if (skr != 0xe00002cd && skr != 0xe00002c2 && skr != 0xe00002c7) {
                            printf("       sel %d: 0x%08x (%s)\n", sel, skr, ioreturn_name(skr));
                        }
                    }

                    IOServiceClose(conn);
                } else {
                    if (type == 0) {
                        printf("[DENY] %s type=%d → 0x%08x (%s)\n", cls, type, kr, ioreturn_name(kr));
                    }
                }
            } else {
                printf("[HANG] %s type=%d → TIMED OUT (5s)\n", cls, type);
                /* Don't try more types if it hangs */
                break;
            }
        }

        IOObjectRelease(service);
        /* Release remaining services */
        while ((service = IOIteratorNext(iter)) != IO_OBJECT_NULL)
            IOObjectRelease(service);
        IOObjectRelease(iter);
    }

    printf("\n=== SUMMARY ===\n");
    printf("Classes tested: %d\n", total_tested);
    printf("Successful opens: %d\n", total_opened);

    return 0;
}
