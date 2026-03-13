/*
 * ane_struct_probe2.c — Advanced VirtANEModel probing
 *
 * Tests alternate calling patterns:
 * 1. IOConnectCallStructMethod (struct-only, no scalar args)
 * 2. Sel 1 init first, then struct calls
 * 3. Scalar-based calls (scalars carrying the selector + struct size)
 * 4. Mixed scalar+struct calls
 * 5. IOConnectCallAsyncStructMethod
 * 6. Dictionary-based calls via callIOUserClientWithDictionary pattern
 *
 * Build:
 *   clang -o ane_struct_probe2 ane_struct_probe2.c \
 *     -framework IOKit -framework CoreFoundation -framework IOSurface
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>
#include <IOSurface/IOSurface.h>
#include "ane_structs.h"

static int is_blocked_service(const char *name) {
    if (!name) return 1;
    if (strstr(name, "Sunrise") || strstr(name, "HCI_IPC") ||
        strstr(name, "AMFI") || strstr(name, "Bluetooth") ||
        strstr(name, "AppleMobileFileIntegrity")) return 1;
    return 0;
}

static io_connect_t open_ane(const char *svc, uint32_t type) {
    if (is_blocked_service(svc)) return 0;
    io_service_t s = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching(svc));
    if (!s) return 0;
    io_connect_t c = 0;
    kern_return_t kr = IOServiceOpen(s, mach_task_self(), type, &c);
    IOObjectRelease(s);
    if (kr != KERN_SUCCESS) { fprintf(stderr, "Open %s type %u: 0x%x\n", svc, type, kr); return 0; }
    return c;
}

static const char *kr_name(kern_return_t kr) {
    switch (kr) {
        case 0: return "SUCCESS";
        case 0xe00002bc: return "Unsupported";
        case 0xe00002c2: return "BadArg";
        case 0xe00002cd: return "NotPrivileged";
        case 0xe00002d2: return "ExclusiveAccess";
        case 0xe00002ed: return "InternalError";
        default: return "???";
    }
}

int main(int argc, char **argv) {
    printf("=== ANE Struct Probe v2 — Alternate Calling Conventions ===\n\n");

    io_connect_t conn = open_ane("H11ANEIn", 1);
    if (!conn) {
        fprintf(stderr, "Failed to open DirectPath client\n");
        return 1;
    }
    printf("[+] Opened DirectPath client: %u\n\n", conn);

    /* First do sel 1 (connect/init) */
    {
        kern_return_t kr = IOConnectCallMethod(conn, 1, NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
        printf("[+] Sel 1 (init): %s (0x%x)\n\n", kr_name(kr), kr);
    }

    VirtANEModel in, out;
    memset(&in, 0, sizeof(in));
    memset(&out, 0, sizeof(out));

    printf("--- Test 1: IOConnectCallStructMethod (struct-only, no scalar at all) ---\n");
    for (uint32_t sel = 0; sel <= 25; sel++) {
        memset(&out, 0, sizeof(out));
        size_t outSize = sizeof(out);
        kern_return_t kr = IOConnectCallStructMethod(conn, sel, &in, sizeof(in), &out, &outSize);
        if (kr != 0xe00002c2) { /* Only print non-BadArg */
            printf("  sel %2u: %s (0x%x) outSize=%zu returnCode=%lld\n",
                sel, kr_name(kr), kr, outSize, (long long)out.returnCode);
        }
    }
    printf("  (all others: BadArg)\n\n");

    printf("--- Test 2: Scalar input with struct values embedded ---\n");
    for (uint32_t sel = 0; sel <= 25; sel++) {
        uint64_t scIn[6] = {0};
        size_t outSize = sizeof(out);
        memset(&out, 0, sizeof(out));

        /* Pattern: pass selector context as scalar, struct as struct */
        scIn[0] = sel;   /* maybe selector echo */
        scIn[1] = 0xa50; /* struct size hint */

        kern_return_t kr = IOConnectCallMethod(conn, sel,
            scIn, 2,
            &in, sizeof(in),
            NULL, NULL,
            &out, &outSize);
        if (kr != 0xe00002c2) {
            printf("  sel %2u (2 scalars + struct): %s (0x%x)\n", sel, kr_name(kr), kr);
        }
    }
    printf("  (all: BadArg)\n\n");

    printf("--- Test 3: Only scalar input, no struct ---\n");
    for (uint32_t sel = 0; sel <= 25; sel++) {
        for (int nsc = 1; nsc <= 4; nsc++) {
            uint64_t scIn[4] = {0};
            uint64_t scOut[8] = {0};
            uint32_t scOutCnt = 8;

            kern_return_t kr = IOConnectCallMethod(conn, sel,
                scIn, nsc,
                NULL, 0,
                scOut, &scOutCnt,
                NULL, NULL);
            if (kr != 0xe00002c2) {
                printf("  sel %2u (%d scalar in, 8 scalar out): %s (0x%x) scOutCnt=%u",
                    sel, nsc, kr_name(kr), kr, scOutCnt);
                for (uint32_t i = 0; i < scOutCnt; i++) printf(" [%u]=%llu", i, scOut[i]);
                printf("\n");
            }
        }
    }
    printf("  (all tested: BadArg unless noted above)\n\n");

    printf("--- Test 4: Scalar output only, no input ---\n");
    for (uint32_t sel = 0; sel <= 25; sel++) {
        uint64_t scOut[16] = {0};
        uint32_t scOutCnt = 16;
        kern_return_t kr = IOConnectCallMethod(conn, sel,
            NULL, 0, NULL, 0,
            scOut, &scOutCnt, NULL, NULL);
        if (kr != 0xe00002c2 && kr != 0) {
            printf("  sel %2u (16 scalar out): %s (0x%x) scOutCnt=%u\n",
                sel, kr_name(kr), kr, scOutCnt);
        } else if (kr == 0 && sel != 1) {
            printf("  sel %2u (16 scalar out): SUCCESS scOutCnt=%u\n", sel, scOutCnt);
        }
    }
    printf("  (sel 1 = SUCCESS with 0 scalar out, all others: BadArg)\n\n");

    printf("--- Test 5: IOConnectCallStructMethod with smaller struct sizes ---\n");
    /* Maybe the kernel expects exactly the struct size it wants, not 2640 */
    uint32_t small_sizes[] = {4, 8, 12, 16, 24, 32, 40, 48, 64, 96, 128, 192};
    for (uint32_t sel = 0; sel <= 25; sel++) {
        for (int si = 0; si < sizeof(small_sizes)/sizeof(small_sizes[0]); si++) {
            uint8_t buf_in[192] = {0};
            uint8_t buf_out[192] = {0};
            size_t outSize = small_sizes[si];

            kern_return_t kr = IOConnectCallStructMethod(conn, sel,
                buf_in, small_sizes[si],
                buf_out, &outSize);
            if (kr != 0xe00002c2) {
                printf("  sel %2u size %3u: %s (0x%x) outSize=%zu\n",
                    sel, small_sizes[si], kr_name(kr), kr, outSize);
            }
        }
    }
    printf("  (all tested: BadArg)\n\n");

    printf("--- Test 6: IOConnectCallStructMethod with input only (no output) ---\n");
    for (uint32_t sel = 0; sel <= 25; sel++) {
        kern_return_t kr = IOConnectCallStructMethod(conn, sel, &in, sizeof(in), NULL, NULL);
        if (kr != 0xe00002c2) {
            printf("  sel %2u in-only: %s (0x%x)\n", sel, kr_name(kr), kr);
        }
    }
    printf("  (all tested: BadArg)\n\n");

    printf("--- Test 7: Open type=0 (requires entitlement) ---\n");
    io_connect_t conn0 = open_ane("H11ANEIn", 0);
    if (conn0) {
        printf("[+] Type 0 opened! Testing...\n");
        for (uint32_t sel = 0; sel <= 25; sel++) {
            memset(&out, 0, sizeof(out));
            size_t outSize = sizeof(out);
            kern_return_t kr = IOConnectCallStructMethod(conn0, sel, &in, sizeof(in), &out, &outSize);
            if (kr != 0xe00002c2) {
                printf("  sel %2u: %s (0x%x)\n", sel, kr_name(kr), kr);
            }
        }
        IOServiceClose(conn0);
    } else {
        printf("  Type 0: Unsupported (as expected, requires entitlement)\n");
    }

    printf("\n--- Test 8: Test with ANEClientHints and ANEPrivilegedVMAccess ---\n");
    io_connect_t hconn = open_ane("ANEClientHints", 0);
    if (hconn) {
        printf("[+] ANEClientHints opened\n");
        for (uint32_t sel = 0; sel <= 10; sel++) {
            uint64_t scOut[4] = {0};
            uint32_t scOutCnt = 4;
            kern_return_t kr = IOConnectCallMethod(hconn, sel,
                NULL, 0, NULL, 0,
                scOut, &scOutCnt, NULL, NULL);
            if (kr != 0xe00002c2) {
                printf("  sel %u: %s (0x%x) scOutCnt=%u", sel, kr_name(kr), kr, scOutCnt);
                for (uint32_t i = 0; i < scOutCnt; i++) printf(" [%u]=%llu", i, scOut[i]);
                printf("\n");
            }
        }
        IOServiceClose(hconn);
    }

    io_connect_t vmconn = open_ane("ANEPrivilegedVMAccess", 0);
    if (vmconn) {
        printf("[+] ANEPrivilegedVMAccess opened!\n");
        for (uint32_t sel = 0; sel <= 10; sel++) {
            uint64_t scOut[4] = {0};
            uint32_t scOutCnt = 4;
            kern_return_t kr = IOConnectCallMethod(vmconn, sel,
                NULL, 0, NULL, 0,
                scOut, &scOutCnt, NULL, NULL);
            printf("  sel %u: %s (0x%x)\n", sel, kr_name(kr), kr);
        }
        IOServiceClose(vmconn);
    } else {
        printf("  ANEPrivilegedVMAccess: not found or not openable\n");
    }

    printf("\n--- Test 9: Larger selector range (sel 0-255) with no-arg call ---\n");
    int success_count = 0;
    for (uint32_t sel = 0; sel <= 255; sel++) {
        kern_return_t kr = IOConnectCallMethod(conn, sel,
            NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
        if (kr == 0) success_count++;
    }
    printf("  %d/256 selectors return SUCCESS with no args (expected: all 256)\n", success_count);

    printf("\n--- Test 10: Sel 1 properties —- check if it returns any data ---\n");
    {
        /* Try all scalar output counts for sel 1 */
        for (int nout = 1; nout <= 16; nout++) {
            uint64_t scOut[16] = {0};
            uint32_t scOutCnt = nout;
            kern_return_t kr = IOConnectCallMethod(conn, 1,
                NULL, 0, NULL, 0,
                scOut, &scOutCnt, NULL, NULL);
            if (kr == 0 && scOutCnt > 0) {
                printf("  sel 1 (%d scalar out): SUCCESS scOutCnt=%u", nout, scOutCnt);
                for (uint32_t i = 0; i < scOutCnt; i++) printf(" [%u]=0x%llx", i, scOut[i]);
                printf("\n");
            } else if (kr != 0xe00002c2) {
                printf("  sel 1 (%d scalar out): %s (0x%x)\n", nout, kr_name(kr), kr);
            }
        }
    }

    IOServiceClose(conn);
    printf("\n[+] Done\n");
    return 0;
}
