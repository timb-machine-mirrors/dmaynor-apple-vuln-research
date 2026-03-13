/*
 * IOTimeSync Deep Probe
 * Target: MacBook Air M5 (T8142)
 *
 * Working selectors from audit:
 * - IOTimeSyncClockManager: sel 5, 6 succeed; 13,14,16 NotPrivileged
 * - IOTimeSyncgPTPManager: sel 9 succeeds; 6 NotPrivileged
 * - IOTimeSyncTranslationMach: sel 8, 15 succeed
 * - IOTimeSyncDomain: sel 8, 15 succeed
 *
 * Goal: Extract actual data from working selectors, probe output buffers,
 * test with different input parameters.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>

static const char *err_name(kern_return_t kr) {
    switch (kr) {
        case 0: return "SUCCESS";
        case 0xe00002c2: return "NotReady";
        case 0xe00002c1: return "NotPrivileged";
        case 0xe00002e2: return "NotPermitted";
        case 0xe00002bc: return "Error";
        case 0xe00002c7: return "BadArgument";
        case 0xe00002c9: return "Unsupported";
        default: return "Other";
    }
}

void deep_probe_selector(io_connect_t conn, uint32_t sel, const char *svc_name) {
    // Test 1: Scalar output extraction (0-6 inputs, up to 16 outputs)
    for (int in_cnt = 0; in_cnt <= 6; in_cnt++) {
        uint64_t input[6] = {0};
        uint64_t output[16] = {0};
        uint32_t outputCnt = 16;

        kern_return_t kr = IOConnectCallScalarMethod(conn, sel,
            input, in_cnt, output, &outputCnt);

        if (kr == KERN_SUCCESS && outputCnt > 0) {
            printf("  sel %2u (scalar in=%d out=%u): SUCCESS data=[", sel, in_cnt, outputCnt);
            for (uint32_t j = 0; j < outputCnt; j++)
                printf("0x%llx%s", output[j], j < outputCnt-1 ? ", " : "");
            printf("]\n");
        } else if (kr == KERN_SUCCESS) {
            printf("  sel %2u (scalar in=%d): SUCCESS (no output)\n", sel, in_cnt);
        }
    }

    // Test 2: Struct output
    for (int in_size = 0; in_size <= 64; in_size += 8) {
        char in_buf[64] = {0};
        char out_buf[4096] = {0};
        size_t out_size = sizeof(out_buf);

        kern_return_t kr = IOConnectCallStructMethod(conn, sel,
            in_buf, in_size, out_buf, &out_size);

        if (kr == KERN_SUCCESS && out_size > 0) {
            printf("  sel %2u (struct in=%d out=%zu): SUCCESS data=[", sel, in_size, out_size);
            for (size_t j = 0; j < out_size && j < 64; j++)
                printf("%02x", (unsigned char)out_buf[j]);
            if (out_size > 64) printf("...");
            printf("]\n");

            // Try to interpret as uint64_t values
            if (out_size >= 8) {
                printf("    As uint64: ");
                for (size_t j = 0; j + 8 <= out_size && j < 64; j += 8) {
                    uint64_t val;
                    memcpy(&val, out_buf + j, 8);
                    printf("0x%llx ", val);
                }
                printf("\n");
            }
        }
    }

    // Test 3: Mixed scalar in + struct out
    for (int in_cnt = 0; in_cnt <= 3; in_cnt++) {
        uint64_t input[6] = {0};
        char out_buf[4096] = {0};
        size_t out_size = sizeof(out_buf);

        kern_return_t kr = IOConnectCallMethod(conn, sel,
            input, in_cnt, NULL, 0, NULL, NULL, out_buf, &out_size);

        if (kr == KERN_SUCCESS && out_size > 0) {
            printf("  sel %2u (mixed scalar=%d → struct out=%zu): data=[", sel, in_cnt, out_size);
            for (size_t j = 0; j < out_size && j < 64; j++)
                printf("%02x", (unsigned char)out_buf[j]);
            printf("]\n");
        }
    }

    // Test 4: With non-zero scalar inputs (e.g., passing a port ID or index)
    for (uint64_t val = 0; val <= 3; val++) {
        uint64_t input[1] = {val};
        uint64_t output[16] = {0};
        uint32_t outputCnt = 16;

        kern_return_t kr = IOConnectCallScalarMethod(conn, sel,
            input, 1, output, &outputCnt);

        if (kr == KERN_SUCCESS && outputCnt > 0) {
            printf("  sel %2u (input=%llu out=%u): ", sel, val, outputCnt);
            for (uint32_t j = 0; j < outputCnt; j++)
                printf("0x%llx%s", output[j], j < outputCnt-1 ? ", " : "");
            printf("\n");
        }
    }
}

void probe_service(const char *class_name) {
    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault,
        IOServiceMatching(class_name), &iter);
    if (kr != KERN_SUCCESS) {
        printf("[%s] Not found\n", class_name);
        return;
    }

    io_service_t svc;
    int inst = 0;
    while ((svc = IOIteratorNext(iter)) != 0) {
        inst++;
        io_name_t name;
        IORegistryEntryGetName(svc, name);

        io_connect_t conn = 0;
        kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
        if (kr != KERN_SUCCESS || !conn) {
            printf("[%s] Instance %d: DENIED (0x%08x)\n", class_name, inst, kr);
            IOObjectRelease(svc);
            continue;
        }

        printf("\n=== %s Instance %d (\"%s\") ===\n", class_name, inst, name);

        // Full selector sweep to find active ones
        printf("\n[Selector sweep 0-31]\n");
        for (uint32_t sel = 0; sel < 32; sel++) {
            uint64_t output[16] = {0};
            uint32_t outputCnt = 16;

            kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, output, &outputCnt);
            if (kr == KERN_SUCCESS) {
                printf("  sel %2u: SUCCESS out=[", sel);
                for (uint32_t j = 0; j < outputCnt; j++)
                    printf("0x%llx%s", output[j], j < outputCnt-1 ? ", " : "");
                printf("]\n");
            } else if (kr == 0xe00002c1) {
                printf("  sel %2u: NotPrivileged\n", sel);
            } else if (kr != 0xe00002c9 && kr != 0xe00002c2) {
                printf("  sel %2u: 0x%08x (%s)\n", sel, kr, err_name(kr));
            }
        }

        // Deep probe successful selectors
        printf("\n[Deep probing successful/interesting selectors]\n");
        for (uint32_t sel = 0; sel < 32; sel++) {
            uint64_t output[16] = {0};
            uint32_t outputCnt = 16;

            kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, output, &outputCnt);
            if (kr == KERN_SUCCESS) {
                printf("\n--- Deep probe sel %u ---\n", sel);
                deep_probe_selector(conn, sel, class_name);
            }
        }

        // Memory mapping
        printf("\n[Memory mapping probe]\n");
        for (uint32_t type = 0; type < 8; type++) {
            mach_vm_address_t addr = 0;
            mach_vm_size_t size = 0;
            kr = IOConnectMapMemory64(conn, type, mach_task_self(),
                &addr, &size, kIOMapAnywhere | kIOMapReadOnly);
            if (kr == KERN_SUCCESS) {
                printf("  *** MAPPED *** type=%u addr=0x%llx size=0x%llx\n",
                       type, (uint64_t)addr, (uint64_t)size);
                unsigned char *p = (unsigned char *)(uintptr_t)addr;
                printf("  Data: ");
                for (int j = 0; j < 64 && j < (int)size; j++)
                    printf("%02x", p[j]);
                printf("\n");
            }
        }

        // Notification ports
        printf("\n[Notification ports]\n");
        for (uint32_t type = 0; type < 4; type++) {
            mach_port_t port;
            mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
            kr = IOConnectSetNotificationPort(conn, type, port, 0);
            if (kr == KERN_SUCCESS) {
                printf("  *** NOTIFY PORT SET *** type=%u\n", type);
            }
            mach_port_deallocate(mach_task_self(), port);
        }

        // Call working selectors multiple times to check for changing values
        printf("\n[Temporal analysis — calling 3x with 100ms gaps]\n");
        for (uint32_t sel = 0; sel < 32; sel++) {
            uint64_t output[16] = {0};
            uint32_t outputCnt = 16;
            kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, output, &outputCnt);
            if (kr != KERN_SUCCESS) continue;

            uint64_t vals[3][16] = {{0}};
            uint32_t cnts[3] = {0};
            for (int t = 0; t < 3; t++) {
                cnts[t] = 16;
                IOConnectCallScalarMethod(conn, sel, NULL, 0, vals[t], &cnts[t]);
                usleep(100000);
            }

            // Check if any values changed
            int changed = 0;
            for (uint32_t j = 0; j < cnts[0]; j++) {
                if (vals[0][j] != vals[1][j] || vals[1][j] != vals[2][j]) {
                    changed = 1;
                    break;
                }
            }
            if (changed) {
                printf("  sel %u: VALUES CHANGING (time-varying data)\n", sel);
                for (int t = 0; t < 3; t++) {
                    printf("    t=%d: [", t);
                    for (uint32_t j = 0; j < cnts[t]; j++)
                        printf("0x%llx%s", vals[t][j], j < cnts[t]-1 ? ", " : "");
                    printf("]\n");
                }
            }
        }

        IOServiceClose(conn);
        IOObjectRelease(svc);
    }
    IOObjectRelease(iter);
}

int main(int argc, char **argv) {
    printf("=== IOTimeSync Deep Probe ===\n");
    printf("PID: %d, UID: %d\n\n", getpid(), getuid());

    const char *services[] = {
        "IOTimeSyncClockManager",
        "IOTimeSyncgPTPManager",
        "IOTimeSyncTranslationMach",
        "IOTimeSyncDomain",
    };

    for (int i = 0; i < 4; i++) {
        probe_service(services[i]);
    }

    printf("\n=== Probe Complete ===\n");
    return 0;
}
