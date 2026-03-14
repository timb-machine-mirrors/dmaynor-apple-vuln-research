// smc_selector_probe.m — Enumerate AppleSMC UserClient selectors from unprivileged
// Authorized security research on MacBook Neo (A18 Pro)
// Phase 15.5: AppleSMC UserClient opens from unprivileged — what selectors work?
//
// Usage: clang -framework Foundation -framework IOKit -o smc_selector_probe smc_selector_probe.m && ./smc_selector_probe

#import <Foundation/Foundation.h>
#include <IOKit/IOKitLib.h>
#include <stdio.h>
#include <sys/time.h>
#include <mach/mach.h>

static double now_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000000.0 + tv.tv_usec;
}

static const char *kr_name(kern_return_t kr) {
    switch (kr) {
        case 0: return "SUCCESS";
        case 0xe00002bc: return "BadArg";
        case 0xe00002c7: return "Unsupported";
        case 0xe00002cd: return "NotAttached";
        case 0xe00002be: return "NotPrivileged";
        case 0xe00002c2: return "NotReady";
        case 0xe00002f0: return "NotPermitted";
        case 0xe00002d9: return "NotResponding";
        case 0xe00002ed: return "InvalidSelector";
        case 0xe00002e2: return "NoResources/BadArg2";
        default: return "Unknown";
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== AppleSMC UserClient Selector Probe ===\n");
        printf("Phase 15.5 — PID: %d, UID: %d\n\n", getpid(), getuid());

        // Find AppleSMC service
        io_service_t smc = IOServiceGetMatchingService(kIOMainPortDefault,
            IOServiceMatching("AppleSMC"));
        if (!smc) {
            printf("[-] AppleSMC service not found\n");
            return 1;
        }
        printf("[+] AppleSMC service found: 0x%x\n", smc);

        // Try different connection types
        printf("\n=== Connection Type Scan ===\n");
        for (uint32_t type = 0; type < 16; type++) {
            io_connect_t conn = 0;
            kern_return_t kr = IOServiceOpen(smc, mach_task_self(), type, &conn);
            if (kr == KERN_SUCCESS) {
                printf("  Type %u: OPEN (conn=0x%x)\n", type, conn);
                IOServiceClose(conn);
            } else {
                printf("  Type %u: FAILED (0x%x = %s)\n", type, kr, kr_name(kr));
            }
        }

        // Open default type for selector scanning
        io_connect_t conn = 0;
        kern_return_t kr = IOServiceOpen(smc, mach_task_self(), 0, &conn);
        if (kr != KERN_SUCCESS) {
            printf("[-] Failed to open AppleSMC type 0: 0x%x\n", kr);
            IOObjectRelease(smc);
            return 1;
        }
        printf("\n[+] AppleSMC type 0 opened: conn=0x%x\n\n", conn);

        // Scan selectors 0-127 with different calling conventions
        printf("=== Selector Scan (0-127) ===\n");
        printf("%-4s %-20s %-20s %-20s %-20s %-8s\n",
               "Sel", "NoArgs", "ScalarIn(1)", "ScalarIn(2)", "StructIn(32B)", "Time(us)");
        printf("%-4s %-20s %-20s %-20s %-20s %-8s\n",
               "---", "------", "-----------", "-----------", "-------------", "--------");

        int interesting_count = 0;

        for (uint32_t sel = 0; sel < 128; sel++) {
            // Test 1: No arguments
            double t0 = now_us();
            kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, NULL, NULL);
            double dt = now_us() - t0;
            const char *noargs = kr_name(kr);

            // Test 2: 1 scalar input
            uint64_t scIn[1] = {0};
            kern_return_t kr2 = IOConnectCallScalarMethod(conn, sel, scIn, 1, NULL, NULL);
            const char *sc1 = kr_name(kr2);

            // Test 3: 2 scalar inputs
            uint64_t scIn2[2] = {0, 0};
            kern_return_t kr3 = IOConnectCallScalarMethod(conn, sel, scIn2, 2, NULL, NULL);
            const char *sc2 = kr_name(kr3);

            // Test 4: 32-byte struct input
            uint8_t structIn[32] = {0};
            size_t structOutSize = 32;
            uint8_t structOut[32] = {0};
            kern_return_t kr4 = IOConnectCallStructMethod(conn, sel,
                structIn, sizeof(structIn),
                structOut, &structOutSize);
            const char *st = kr_name(kr4);

            // Check if any result is interesting (not Unsupported/BadArg for all)
            BOOL interesting = NO;
            if (kr == KERN_SUCCESS || kr2 == KERN_SUCCESS || kr3 == KERN_SUCCESS || kr4 == KERN_SUCCESS) {
                interesting = YES; // SUCCESS!
            } else if (kr != kr2 || kr != kr3 || kr != kr4) {
                interesting = YES; // Different responses = input-dependent
            } else if (dt > 100) {
                interesting = YES; // Slow = doing work
            }

            if (interesting) {
                printf("%-4d %-20s %-20s %-20s %-20s %-8.0f", sel, noargs, sc1, sc2, st, dt);
                if (kr == KERN_SUCCESS) printf(" **SUCCESS**");
                if (dt > 100) printf(" [SLOW]");
                printf("\n");
                interesting_count++;
            } else if (sel < 20 || sel % 16 == 0) {
                // Print first 20 and every 16th regardless
                printf("%-4d %-20s %-20s %-20s %-20s %-8.0f\n", sel, noargs, sc1, sc2, st, dt);
            }
        }

        printf("\n[+] Interesting selectors: %d / 128\n", interesting_count);

        // If any selectors succeeded, try with different scalar values
        printf("\n=== Scalar Value Sensitivity Test (key selectors) ===\n");
        uint32_t testSels[] = {2, 5, 6, 10, 11, 17, 18, 255};
        for (int si = 0; si < 8; si++) {
            uint32_t sel = testSels[si];
            printf("\nSel %d:\n", sel);
            uint64_t values[] = {0, 1, 2, 0xFF, 0x100, 0xFFFF, 0xFFFFFFFF, 0x4B455923};
            // 0x4B455923 = "KEY#" — SMC key format
            for (int vi = 0; vi < 8; vi++) {
                uint64_t scIn[2] = {values[vi], 0};
                kern_return_t kr5 = IOConnectCallScalarMethod(conn, sel, scIn, 2, NULL, NULL);
                printf("  s[0]=0x%llx: %s (0x%x)\n", values[vi], kr_name(kr5), kr5);
            }
        }

        // Test struct output
        printf("\n=== Struct Output Test (selectors that might return data) ===\n");
        for (uint32_t sel = 0; sel < 32; sel++) {
            size_t outSize = 256;
            uint8_t out[256] = {0};
            uint8_t in[32] = {0};
            kr = IOConnectCallStructMethod(conn, sel, in, 32, out, &outSize);
            if (kr == KERN_SUCCESS && outSize > 0) {
                printf("  Sel %d: SUCCESS, %zu bytes output\n", sel, outSize);
                // Hex dump first 32 bytes
                printf("    ");
                for (int i = 0; i < (outSize < 32 ? outSize : 32); i++) {
                    printf("%02x ", out[i]);
                }
                printf("\n");
            }
        }

        // Test IOConnectTrap
        printf("\n=== Trap Test ===\n");
        for (uint32_t sel = 0; sel < 8; sel++) {
            double t0 = now_us();
            kr = IOConnectTrap0(conn, sel);
            double dt = now_us() - t0;
            printf("  Trap%d: %s (0x%x, %.0fus)\n", sel, kr_name(kr), kr, dt);
        }

        IOServiceClose(conn);
        IOObjectRelease(smc);

        printf("\n=== AppleSMC Probe Complete ===\n");
    }
    return 0;
}
