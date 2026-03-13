/*
 * DCP Display Coprocessor Deep Probe
 * Target: MacBook Air M5 (T8142), macOS 26.3.1
 *
 * Tests all DCP-related UserClients with various input formats:
 * - DCPAVControllerProxy (display controller)
 * - DCPAVDeviceProxy (display device)
 * - DCPAVServiceProxy (display service)
 * - DCPAVVideoInterfaceProxy (video interface)
 * - DCPDPControllerProxy (DisplayPort controller)
 * - DCPDPDeviceProxy (DisplayPort device)
 * - DCPDPServiceProxy (DisplayPort service)
 * - IODPPortService (DP port)
 * - IOMobileFramebufferShim (framebuffer)
 * - AppleDPTXController (DP TX)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <signal.h>
#include <setjmp.h>
#include <sys/time.h>

static volatile sig_atomic_t timed_out = 0;
static sigjmp_buf jump_buf;

void alarm_handler(int sig) {
    timed_out = 1;
    siglongjmp(jump_buf, 1);
}

static const char *err_name(kern_return_t kr) {
    switch (kr) {
        case 0: return "SUCCESS";
        case 0xe00002c2: return "NotReady";
        case 0xe00002c1: return "NotPrivileged";
        case 0xe00002e2: return "NotPermitted";
        case 0xe00002bc: return "Error";
        case 0xe00002c7: return "BadArgument";
        case 0xe00002c9: return "Unsupported";
        case 0xe00002ed: return "InternalError";
        case 0xe00002d8: return "NoMemory";
        case 0xe00002be: return "Aborted";
        default: return "Other";
    }
}

typedef struct {
    const char *class_name;
    const char *description;
    int type; // IOServiceOpen type parameter
} dcp_target_t;

static dcp_target_t targets[] = {
    {"DCPAVControllerProxy", "Display AV Controller", 0},
    {"DCPAVDeviceProxy", "Display AV Device", 0},
    {"DCPAVServiceProxy", "Display AV Service", 0},
    {"DCPAVVideoInterfaceProxy", "Video Interface", 0},
    {"DCPDPControllerProxy", "DisplayPort Controller", 0},
    {"DCPDPDeviceProxy", "DisplayPort Device", 0},
    {"DCPDPServiceProxy", "DisplayPort Service", 0},
    {"IODPPortService", "DP Port Service", 0},
    {"IOMobileFramebufferShim", "Framebuffer Shim", 0},
    {"AppleDPTXController", "DP TX Controller", 0},
    {"DCPAVPowerControllerProxy", "Display Power Controller", 0},
    {"DCPAVSACController", "Display SAC Controller", 0},
    {"DCPAVRemoteSACControllerProxy", "Remote SAC Controller", 0},
    {"AppleDCPExpert", "DCP Expert", 0},
    {"AppleDCPLinkServiceSoC", "DCP Link Service", 0},
    {"AppleDisplayConnectionManager", "Display Connection Manager", 0},
};
static int num_targets = sizeof(targets) / sizeof(targets[0]);

// Test IOServiceOpen with types 0-3
void test_open(const char *class_name, const char *desc) {
    io_iterator_t iter;
    io_service_t svc;

    kern_return_t kr = IOServiceGetMatchingServices(
        kIOMainPortDefault,
        IOServiceMatching(class_name),
        &iter);

    if (kr != KERN_SUCCESS) {
        printf("  [%s] No matching services found\n", class_name);
        return;
    }

    int svc_count = 0;
    while ((svc = IOIteratorNext(iter)) != 0) {
        svc_count++;
        io_name_t name;
        IORegistryEntryGetName(svc, name);

        printf("  [%s] Instance %d: \"%s\"\n", class_name, svc_count, name);

        for (int type = 0; type <= 3; type++) {
            io_connect_t conn = 0;
            timed_out = 0;

            signal(SIGALRM, alarm_handler);
            alarm(5);

            if (sigsetjmp(jump_buf, 1) == 0) {
                kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
                alarm(0);
            } else {
                printf("    type=%d: TIMEOUT (5s) — possible kernel deadlock\n", type);
                continue;
            }

            if (kr == KERN_SUCCESS && conn) {
                printf("    type=%d: OPEN (conn=0x%x) *** ACCESSIBLE ***\n", type, conn);

                // Probe selectors 0-31 with scalar input
                printf("    Probing selectors 0-31 (scalar):\n");
                int interesting = 0;
                for (uint32_t sel = 0; sel < 32; sel++) {
                    uint64_t input[6] = {0};
                    uint64_t output[4] = {0};
                    uint32_t outputCnt = 4;

                    kr = IOConnectCallScalarMethod(conn, sel, input, 0, output, &outputCnt);
                    if (kr != 0xe00002c2 && kr != 0xe00002c9) { // Not NotReady, Not Unsupported
                        printf("      sel %2u: 0x%08x (%s)", sel, kr, err_name(kr));
                        if (kr == KERN_SUCCESS) {
                            printf(" *** SUCCESS ***");
                            if (outputCnt > 0) {
                                printf(" out=[");
                                for (uint32_t j = 0; j < outputCnt; j++)
                                    printf("0x%llx%s", output[j], j < outputCnt-1 ? "," : "");
                                printf("]");
                            }
                        }
                        printf("\n");
                        interesting++;
                    }
                }
                if (interesting == 0) printf("      (all NotReady or Unsupported)\n");

                // Probe with struct input (empty)
                printf("    Probing selectors 0-15 (struct, empty input):\n");
                interesting = 0;
                for (uint32_t sel = 0; sel < 16; sel++) {
                    char out_buf[4096] = {0};
                    size_t out_size = sizeof(out_buf);

                    kr = IOConnectCallStructMethod(conn, sel, NULL, 0, out_buf, &out_size);
                    if (kr != 0xe00002c2 && kr != 0xe00002c9) {
                        printf("      sel %2u: 0x%08x (%s)", sel, kr, err_name(kr));
                        if (kr == KERN_SUCCESS) {
                            printf(" *** SUCCESS *** out_size=%zu", out_size);
                            if (out_size > 0 && out_size <= 64) {
                                printf(" data=[");
                                for (size_t j = 0; j < out_size && j < 32; j++)
                                    printf("%02x", (unsigned char)out_buf[j]);
                                if (out_size > 32) printf("...");
                                printf("]");
                            }
                        }
                        printf("\n");
                        interesting++;
                    }
                }
                if (interesting == 0) printf("      (all NotReady or Unsupported)\n");

                // Probe with small struct input (common DCP command format)
                printf("    Probing selectors 0-15 (struct, 32-byte zero input):\n");
                interesting = 0;
                char in_buf[32] = {0};
                for (uint32_t sel = 0; sel < 16; sel++) {
                    char out_buf[4096] = {0};
                    size_t out_size = sizeof(out_buf);

                    kr = IOConnectCallStructMethod(conn, sel, in_buf, sizeof(in_buf), out_buf, &out_size);
                    if (kr != 0xe00002c2 && kr != 0xe00002c9) {
                        printf("      sel %2u: 0x%08x (%s)", sel, kr, err_name(kr));
                        if (kr == KERN_SUCCESS) {
                            printf(" *** SUCCESS *** out_size=%zu", out_size);
                            if (out_size > 0 && out_size <= 64) {
                                printf(" data=[");
                                for (size_t j = 0; j < out_size && j < 32; j++)
                                    printf("%02x", (unsigned char)out_buf[j]);
                                if (out_size > 32) printf("...");
                                printf("]");
                            }
                        }
                        printf("\n");
                        interesting++;
                    }
                }
                if (interesting == 0) printf("      (all NotReady or Unsupported)\n");

                // Test shared memory mapping
                mach_vm_address_t addr = 0;
                mach_vm_size_t size = 0;
                kr = IOConnectMapMemory64(conn, 0, mach_task_self(), &addr, &size,
                                          kIOMapAnywhere | kIOMapReadOnly);
                if (kr == KERN_SUCCESS) {
                    printf("    *** SHARED MEMORY MAPPED *** type=0 addr=0x%llx size=0x%llx\n",
                           (uint64_t)addr, (uint64_t)size);
                    // Try reading first 64 bytes
                    printf("    First 64 bytes: ");
                    unsigned char *p = (unsigned char *)(uintptr_t)addr;
                    for (int j = 0; j < 64 && j < (int)size; j++)
                        printf("%02x", p[j]);
                    printf("\n");
                } else if (kr != 0xe00002c2) {
                    printf("    MapMemory type=0: 0x%08x (%s)\n", kr, err_name(kr));
                }

                // Try type 1 shared memory
                addr = 0; size = 0;
                kr = IOConnectMapMemory64(conn, 1, mach_task_self(), &addr, &size,
                                          kIOMapAnywhere | kIOMapReadOnly);
                if (kr == KERN_SUCCESS) {
                    printf("    *** SHARED MEMORY MAPPED *** type=1 addr=0x%llx size=0x%llx\n",
                           (uint64_t)addr, (uint64_t)size);
                } else if (kr != 0xe00002c2 && kr != 0xe00002c9) {
                    printf("    MapMemory type=1: 0x%08x (%s)\n", kr, err_name(kr));
                }

                IOServiceClose(conn);
            } else if (kr != 0xe00002c2) { // don't print NotReady spam
                printf("    type=%d: 0x%08x (%s)\n", type, kr, err_name(kr));
            }
        }
        IOObjectRelease(svc);
    }
    IOObjectRelease(iter);

    if (svc_count == 0) {
        printf("  [%s] No instances in registry\n", class_name);
    }
}

// Specific test: IOMobileFramebufferUserClient (different class)
void test_framebuffer(void) {
    io_iterator_t iter;
    io_service_t svc;

    printf("\n=== IOMobileFramebuffer Deep Probe ===\n");

    kern_return_t kr = IOServiceGetMatchingServices(
        kIOMainPortDefault,
        IOServiceMatching("IOMobileFramebufferShim"),
        &iter);

    if (kr != KERN_SUCCESS) {
        printf("  No IOMobileFramebufferShim found\n");
        return;
    }

    while ((svc = IOIteratorNext(iter)) != 0) {
        io_name_t name;
        IORegistryEntryGetName(svc, name);
        printf("  Instance: \"%s\"\n", name);

        // IOMobileFramebuffer typically uses type 0 for IOMobileFramebufferUserClient
        // and type 1 for IOMobileFramebufferDiagnosticsUserClient
        for (int type = 0; type <= 5; type++) {
            io_connect_t conn = 0;
            signal(SIGALRM, alarm_handler);
            alarm(5);
            timed_out = 0;

            if (sigsetjmp(jump_buf, 1) == 0) {
                kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
                alarm(0);
            } else {
                printf("    type=%d: TIMEOUT\n", type);
                continue;
            }

            if (kr == KERN_SUCCESS && conn) {
                printf("    type=%d: OPEN (conn=0x%x) *** ACCESSIBLE ***\n", type, conn);

                // Extended selector probe for framebuffer (0-63)
                printf("    Probing selectors 0-63:\n");
                for (uint32_t sel = 0; sel < 64; sel++) {
                    uint64_t input[6] = {0};
                    uint64_t output[4] = {0};
                    uint32_t outputCnt = 4;

                    kr = IOConnectCallScalarMethod(conn, sel, input, 0, output, &outputCnt);
                    if (kr == KERN_SUCCESS) {
                        printf("      sel %2u: SUCCESS out=[", sel);
                        for (uint32_t j = 0; j < outputCnt; j++)
                            printf("0x%llx%s", output[j], j < outputCnt-1 ? "," : "");
                        printf("]\n");
                    } else if (kr != 0xe00002c2 && kr != 0xe00002c9) {
                        printf("      sel %2u: 0x%08x (%s)\n", sel, kr, err_name(kr));
                    }
                }

                // Test notification port (used by WindowServer)
                mach_port_t notify_port;
                kr = mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &notify_port);
                if (kr == KERN_SUCCESS) {
                    kr = IOConnectSetNotificationPort(conn, 0, notify_port, 0);
                    printf("    SetNotificationPort type=0: 0x%08x (%s)\n", kr, err_name(kr));
                    mach_port_deallocate(mach_task_self(), notify_port);
                }

                IOServiceClose(conn);
            } else {
                printf("    type=%d: 0x%08x (%s)\n", type, kr, err_name(kr));
            }
        }
        IOObjectRelease(svc);
    }
    IOObjectRelease(iter);
}

// DART mapper info extraction
void probe_dcp_darts(void) {
    printf("\n=== DCP DART Mapper Configuration ===\n");
    const char *dart_names[] = {
        "dart-dcp", "dart-dcpext0", "dart-dcpext1",
        "dart-disp0", "dart-dispext0", "dart-dispext1",
        "dart-disp0-isoc", "dart-dispext0-isoc", "dart-dispext1-isoc",
    };

    for (int i = 0; i < 9; i++) {
        io_iterator_t iter;
        CFMutableDictionaryRef match = IOServiceNameMatching(dart_names[i]);
        kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
        if (kr != KERN_SUCCESS) continue;

        io_service_t svc;
        while ((svc = IOIteratorNext(iter)) != 0) {
            CFMutableDictionaryRef props = NULL;
            IORegistryEntryCreateCFProperties(svc, &props, kCFAllocatorDefault, 0);
            if (props) {
                // Extract bypass-sid if present
                CFDataRef bypass = CFDictionaryGetValue(props, CFSTR("bypass-sid"));
                CFNumberRef mapper_cnt = CFDictionaryGetValue(props, CFSTR("mapper-count"));

                printf("  %s:", dart_names[i]);

                if (bypass) {
                    const uint8_t *bytes = CFDataGetBytePtr(bypass);
                    CFIndex len = CFDataGetLength(bypass);
                    printf(" bypass-sid=[");
                    for (CFIndex j = 0; j < len; j += 4) {
                        uint32_t sid = 0;
                        memcpy(&sid, bytes + j, 4);
                        printf("%u%s", sid, j + 4 < len ? "," : "");
                    }
                    printf("]");
                }

                if (mapper_cnt) {
                    int32_t cnt = 0;
                    CFNumberGetValue(mapper_cnt, kCFNumberSInt32Type, &cnt);
                    printf(" mappers=%d", cnt);
                }

                printf("\n");
                CFRelease(props);
            }
            IOObjectRelease(svc);
        }
        IOObjectRelease(iter);
    }
}

int main(int argc, char **argv) {
    printf("=== DCP Display Coprocessor Deep Probe ===\n");
    printf("Target: MacBook Air M5 (T8142)\n");
    printf("PID: %d, UID: %d\n\n", getpid(), getuid());

    // Probe all DCP-related UserClients
    for (int i = 0; i < num_targets; i++) {
        printf("\n--- %s (%s) ---\n", targets[i].class_name, targets[i].description);
        test_open(targets[i].class_name, targets[i].description);
    }

    // Deep framebuffer probe
    test_framebuffer();

    // DART mapper info
    probe_dcp_darts();

    printf("\n=== Probe Complete ===\n");
    return 0;
}
