/*
 * DCP Proxy Struct-Aware Probe
 * Target: MacBook Air M5 (T8142)
 *
 * Selectors 13-31 on DCPAVControllerProxy return BadArgument.
 * This probe systematically tests different input struct sizes
 * and formats to find valid command structures.
 *
 * DCP uses EPIC (Endpoint Protocol for Interface Communication)
 * which has specific message formats.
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
        case 0xe00002ed: return "InternalError";
        case 0xe00002d8: return "NoMemory";
        default: return "Other";
    }
}

// Test a specific selector with various struct sizes
void test_selector_sizes(io_connect_t conn, uint32_t sel) {
    // DCP EPIC messages often have specific sizes
    size_t test_sizes[] = {4, 8, 12, 16, 20, 24, 32, 40, 48, 56, 64,
                           128, 256, 512, 1024, 2048, 4096};
    int num_sizes = sizeof(test_sizes) / sizeof(test_sizes[0]);

    for (int i = 0; i < num_sizes; i++) {
        char *in_buf = calloc(1, test_sizes[i]);
        char out_buf[4096] = {0};
        size_t out_size = sizeof(out_buf);

        kern_return_t kr = IOConnectCallStructMethod(conn, sel,
            in_buf, test_sizes[i], out_buf, &out_size);

        if (kr != 0xe00002c7 && kr != 0xe00002c9 && kr != 0xe00002c2) {
            printf("  sel %2u size=%4zu: 0x%08x (%s)", sel, test_sizes[i], kr, err_name(kr));
            if (kr == KERN_SUCCESS) {
                printf(" out_size=%zu", out_size);
                if (out_size > 0 && out_size <= 64) {
                    printf(" data=[");
                    for (size_t j = 0; j < out_size && j < 32; j++)
                        printf("%02x", (unsigned char)out_buf[j]);
                    printf("]");
                }
            }
            printf("\n");
        }
        free(in_buf);
    }
}

// Test with scalar inputs of different counts
void test_selector_scalars(io_connect_t conn, uint32_t sel) {
    for (int count = 1; count <= 6; count++) {
        uint64_t input[6] = {0};
        uint64_t output[16] = {0};
        uint32_t outputCnt = 16;

        kern_return_t kr = IOConnectCallScalarMethod(conn, sel,
            input, count, output, &outputCnt);

        if (kr != 0xe00002c7 && kr != 0xe00002c9 && kr != 0xe00002c2) {
            printf("  sel %2u scalars=%d: 0x%08x (%s)", sel, count, kr, err_name(kr));
            if (kr == KERN_SUCCESS) {
                printf(" out=[");
                for (uint32_t j = 0; j < outputCnt; j++)
                    printf("0x%llx%s", output[j], j < outputCnt-1 ? "," : "");
                printf("]");
            }
            printf("\n");
        }
    }
}

// Test mixed method (scalar in + struct out, struct in + scalar out)
void test_selector_mixed(io_connect_t conn, uint32_t sel) {
    // Scalar in, struct out
    {
        uint64_t input[6] = {0};
        char out_buf[4096] = {0};
        size_t out_size = sizeof(out_buf);

        kern_return_t kr = IOConnectCallMethod(conn, sel,
            input, 1, NULL, 0, NULL, NULL, out_buf, &out_size);

        if (kr != 0xe00002c7 && kr != 0xe00002c9 && kr != 0xe00002c2) {
            printf("  sel %2u scalar_in+struct_out: 0x%08x (%s)", sel, kr, err_name(kr));
            if (kr == KERN_SUCCESS && out_size > 0) {
                printf(" out_size=%zu data=[", out_size);
                for (size_t j = 0; j < out_size && j < 32; j++)
                    printf("%02x", (unsigned char)out_buf[j]);
                printf("]");
            }
            printf("\n");
        }
    }

    // Struct in, scalar out
    {
        char in_buf[64] = {0};
        uint64_t output[16] = {0};
        uint32_t outputCnt = 16;

        kern_return_t kr = IOConnectCallMethod(conn, sel,
            NULL, 0, in_buf, 64, output, &outputCnt, NULL, NULL);

        if (kr != 0xe00002c7 && kr != 0xe00002c9 && kr != 0xe00002c2) {
            printf("  sel %2u struct_in+scalar_out: 0x%08x (%s)", sel, kr, err_name(kr));
            if (kr == KERN_SUCCESS && outputCnt > 0) {
                printf(" out=[");
                for (uint32_t j = 0; j < outputCnt; j++)
                    printf("0x%llx%s", output[j], j < outputCnt-1 ? "," : "");
                printf("]");
            }
            printf("\n");
        }
    }
}

// Probe higher selectors (32-127) for hidden methods
void test_high_selectors(io_connect_t conn, const char *class_name) {
    printf("\n[%s] Extended selector probe (32-255):\n", class_name);
    int found = 0;
    for (uint32_t sel = 32; sel < 256; sel++) {
        uint64_t input[6] = {0};
        uint64_t output[4] = {0};
        uint32_t outputCnt = 4;

        kern_return_t kr = IOConnectCallScalarMethod(conn, sel, input, 0, output, &outputCnt);
        if (kr != 0xe00002c9 && kr != 0xe00002c2) { // Not Unsupported or NotReady
            printf("  sel %3u: 0x%08x (%s)", sel, kr, err_name(kr));
            if (kr == KERN_SUCCESS) printf(" *** SUCCESS ***");
            printf("\n");
            found++;
        }
    }
    if (found == 0) printf("  (all Unsupported or NotReady for 32-255)\n");
}

// Test shared memory mapping with different types
void test_memory_mapping(io_connect_t conn, const char *class_name) {
    printf("\n[%s] Memory mapping probe (types 0-15):\n", class_name);
    for (uint32_t type = 0; type < 16; type++) {
        mach_vm_address_t addr = 0;
        mach_vm_size_t size = 0;

        kern_return_t kr = IOConnectMapMemory64(conn, type, mach_task_self(),
            &addr, &size, kIOMapAnywhere | kIOMapReadOnly);

        if (kr == KERN_SUCCESS) {
            printf("  *** MAPPED *** type=%u addr=0x%llx size=0x%llx (%llu bytes)\n",
                   type, (uint64_t)addr, (uint64_t)size, (uint64_t)size);
            // Print first 64 bytes
            unsigned char *p = (unsigned char *)(uintptr_t)addr;
            printf("    First 64 bytes: ");
            for (int j = 0; j < 64 && j < (int)size; j++)
                printf("%02x", p[j]);
            printf("\n");
            // Check if it looks like a struct/framebuffer
            printf("    Hex dump (first 256 bytes):\n");
            for (int row = 0; row < 4 && row * 64 < (int)size; row++) {
                printf("    %04x: ", row * 64);
                for (int j = 0; j < 64 && (row * 64 + j) < (int)size; j++) {
                    printf("%02x", p[row * 64 + j]);
                    if (j % 4 == 3) printf(" ");
                }
                printf("\n");
            }
        } else if (kr != 0xe00002c9 && kr != 0xe00002c2) {
            printf("  type=%u: 0x%08x (%s)\n", type, kr, err_name(kr));
        }
    }
}

// Test notification ports
void test_notifications(io_connect_t conn, const char *class_name) {
    printf("\n[%s] Notification port probe (types 0-7):\n", class_name);
    for (uint32_t type = 0; type < 8; type++) {
        mach_port_t port;
        kern_return_t kr = mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port);
        if (kr != KERN_SUCCESS) continue;

        kr = IOConnectSetNotificationPort(conn, type, port, 0);
        if (kr == KERN_SUCCESS) {
            printf("  *** NOTIFY PORT SET *** type=%u\n", type);
        } else if (kr != 0xe00002c9 && kr != 0xe00002c2) {
            printf("  type=%u: 0x%08x (%s)\n", type, kr, err_name(kr));
        }
        mach_port_deallocate(mach_task_self(), port);
    }
}

int main(int argc, char **argv) {
    printf("=== DCP Proxy Struct-Aware Probe ===\n");
    printf("PID: %d, UID: %d\n\n", getpid(), getuid());

    // Test DCPAVControllerProxy first (most selectors)
    const char *targets[] = {
        "DCPAVControllerProxy",
        "DCPAVDeviceProxy",
        "DCPAVServiceProxy",
        "DCPDPControllerProxy",
        "IOMobileFramebufferShim",
    };
    int num_targets = sizeof(targets) / sizeof(targets[0]);

    for (int t = 0; t < num_targets; t++) {
        io_iterator_t iter;
        kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault,
            IOServiceMatching(targets[t]), &iter);
        if (kr != KERN_SUCCESS) continue;

        io_service_t svc = IOIteratorNext(iter);  // Just test first instance
        if (!svc) { IOObjectRelease(iter); continue; }

        io_connect_t conn = 0;
        kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
        if (kr != KERN_SUCCESS || !conn) {
            IOObjectRelease(svc);
            IOObjectRelease(iter);
            continue;
        }

        printf("=== %s (first instance) ===\n", targets[t]);

        // Test BadArgument selectors with different struct sizes
        printf("\n[Struct size sweep for active selectors]\n");
        for (uint32_t sel = 0; sel < 32; sel++) {
            // Quick check if this selector is active
            uint64_t dummy[1] = {0};
            kr = IOConnectCallScalarMethod(conn, sel, dummy, 0, NULL, NULL);
            if (kr == 0xe00002c7) { // BadArgument = active handler
                printf("\nSelector %u (BadArgument with no input):\n", sel);
                test_selector_sizes(conn, sel);
                test_selector_scalars(conn, sel);
                test_selector_mixed(conn, sel);
            }
        }

        // Extended selector probe
        test_high_selectors(conn, targets[t]);

        // Memory mapping
        test_memory_mapping(conn, targets[t]);

        // Notification ports
        test_notifications(conn, targets[t]);

        IOServiceClose(conn);
        IOObjectRelease(svc);
        IOObjectRelease(iter);
    }

    printf("\n=== Probe Complete ===\n");
    return 0;
}
