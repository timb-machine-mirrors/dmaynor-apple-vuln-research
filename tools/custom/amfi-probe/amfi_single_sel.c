/*
 * amfi_single_sel.c — Test ONE AMFI selector at a time
 *
 * Usage: ./amfi_single_sel <selector_number>
 *
 * WARNING: One of these selectors caused a TXM kernel panic.
 * Run only one selector per boot to isolate the trigger.
 *
 * Selector map:
 *   3  - loadJitCodeDirectoryHash (stIn=20)        ← LIKELY TXM TRIGGER
 *   4  - flushAllValidations (none)                 ← previously SUCCESS
 *   5  - loadCompilationServiceCDHash (stIn=20)     ← LIKELY TXM TRIGGER
 *   9  - setDenylist (scIn=1, stIn=ANY)
 *  10  - setPermissiveTCMode (none)
 *  11  - armSecurityBootMode (scIn=1)               ← LIKELY TXM TRIGGER
 *  12  - turnOffDeveloperMode (none)
 *  13  - garbageCollectXNUProfiles (none)
 *  14  - turnOnDeveloperMode (none)
 *  15  - isDeveloperModeWritable (scOut=1)
 *  16  - completeSecurityBootMode (scIn=1)          ← LIKELY TXM TRIGGER
 *  17  - updateDeviceState (none)                   ← previously SUCCESS
 *
 * Recommended test order (most likely triggers first):
 *   Safe first:  17, 15, 4, 13        (previously SUCCESS or query-only)
 *   Then:        12, 14, 9, 10        (state changes, lower TXM risk)
 *   Then:        3, 5                 (CDHash loading — reaches TXM)
 *   Last:        11, 16              (boot security state — highest TXM risk)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>
#include <CommonCrypto/CommonDigest.h>

static const char *result_name(kern_return_t kr) {
    switch (kr) {
        case KERN_SUCCESS:          return "SUCCESS";
        case 0xe00002bc:            return "kIOReturnError";
        case 0xe00002c1:            return "kIOReturnBadArgument";
        case 0xe00002c2:            return "kIOReturnNotPermitted";
        case 0xe00002cd:            return "kIOReturnUnsupported";
        case 0xe00002d8:            return "kIOReturnNotPrivileged";
        case 0xe00002f0:            return "kIOReturnNoMemory";
        case 0xe00002be:            return "kIOReturnExclusiveAccess";
        default:                    return "unknown";
    }
}

static io_connect_t open_amfi(void) {
    io_service_t service = IOServiceGetMatchingService(
        kIOMainPortDefault,
        IOServiceMatching("AppleMobileFileIntegrity"));
    if (!service) {
        fprintf(stderr, "AMFI service not found\n");
        return 0;
    }
    io_connect_t conn;
    kern_return_t kr = IOServiceOpen(service, mach_task_self(), 0, &conn);
    IOObjectRelease(service);
    if (kr != KERN_SUCCESS) {
        fprintf(stderr, "IOServiceOpen failed: 0x%x (%s)\n", kr, result_name(kr));
        return 0;
    }
    printf("AMFI connection opened: 0x%x\n", conn);
    return conn;
}

static void test_sel_3(io_connect_t conn) {
    printf("Testing sel 3: loadJitCodeDirectoryHash (stIn=20)\n");
    kern_return_t kr;

    uint8_t zero_hash[20] = {0};
    kr = IOConnectCallMethod(conn, 3, NULL, 0, zero_hash, 20, NULL, NULL, NULL, NULL);
    printf("  20B zeros: 0x%08x (%s)\n", kr, result_name(kr));

    uint8_t test_hash[20];
    CC_SHA1("test", 4, test_hash);
    kr = IOConnectCallMethod(conn, 3, NULL, 0, test_hash, 20, NULL, NULL, NULL, NULL);
    printf("  20B SHA1:  0x%08x (%s)\n", kr, result_name(kr));

    uint8_t ff_hash[20];
    memset(ff_hash, 0xFF, 20);
    kr = IOConnectCallMethod(conn, 3, NULL, 0, ff_hash, 20, NULL, NULL, NULL, NULL);
    printf("  20B 0xFF:  0x%08x (%s)\n", kr, result_name(kr));
}

static void test_sel_4(io_connect_t conn) {
    printf("Testing sel 4: flushAllValidations (none)\n");
    kern_return_t kr = IOConnectCallMethod(conn, 4, NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
    printf("  no-args: 0x%08x (%s)\n", kr, result_name(kr));
}

static void test_sel_5(io_connect_t conn) {
    printf("Testing sel 5: loadCompilationServiceCDHash (stIn=20)\n");
    kern_return_t kr;

    uint8_t zero_hash[20] = {0};
    kr = IOConnectCallMethod(conn, 5, NULL, 0, zero_hash, 20, NULL, NULL, NULL, NULL);
    printf("  20B zeros: 0x%08x (%s)\n", kr, result_name(kr));

    uint8_t test_hash[20];
    CC_SHA1("test", 4, test_hash);
    kr = IOConnectCallMethod(conn, 5, NULL, 0, test_hash, 20, NULL, NULL, NULL, NULL);
    printf("  20B SHA1:  0x%08x (%s)\n", kr, result_name(kr));
}

static void test_sel_9(io_connect_t conn) {
    printf("Testing sel 9: setDenylist (scIn=1, stIn=ANY)\n");
    kern_return_t kr;

    uint64_t input[] = { 0 };
    kr = IOConnectCallMethod(conn, 9, input, 1, NULL, 0, NULL, NULL, NULL, NULL);
    printf("  scalar=0, no struct: 0x%08x (%s)\n", kr, result_name(kr));

    uint8_t buf[4] = {0};
    kr = IOConnectCallMethod(conn, 9, input, 1, buf, 4, NULL, NULL, NULL, NULL);
    printf("  scalar=0, 4B struct: 0x%08x (%s)\n", kr, result_name(kr));
}

static void test_sel_10(io_connect_t conn) {
    printf("Testing sel 10: setPermissiveTCMode (none)\n");
    kern_return_t kr = IOConnectCallMethod(conn, 10, NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
    printf("  no-args: 0x%08x (%s)\n", kr, result_name(kr));
}

static void test_sel_11(io_connect_t conn) {
    printf("Testing sel 11: armSecurityBootMode (scIn=1)\n");
    kern_return_t kr;

    uint64_t vals[] = {0, 1, 2, 3};
    for (int i = 0; i < 4; i++) {
        kr = IOConnectCallMethod(conn, 11, &vals[i], 1, NULL, 0, NULL, NULL, NULL, NULL);
        printf("  scalar=%llu: 0x%08x (%s)\n", vals[i], kr, result_name(kr));
    }
}

static void test_sel_12(io_connect_t conn) {
    printf("Testing sel 12: turnOffDeveloperMode (none)\n");
    kern_return_t kr = IOConnectCallMethod(conn, 12, NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
    printf("  no-args: 0x%08x (%s)\n", kr, result_name(kr));
}

static void test_sel_13(io_connect_t conn) {
    printf("Testing sel 13: garbageCollectXNUProfiles (none)\n");
    kern_return_t kr = IOConnectCallMethod(conn, 13, NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
    printf("  no-args: 0x%08x (%s)\n", kr, result_name(kr));
}

static void test_sel_14(io_connect_t conn) {
    printf("Testing sel 14: turnOnDeveloperMode (none)\n");
    kern_return_t kr = IOConnectCallMethod(conn, 14, NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
    printf("  no-args: 0x%08x (%s)\n", kr, result_name(kr));
}

static void test_sel_15(io_connect_t conn) {
    printf("Testing sel 15: isDeveloperModeWritable (scOut=1)\n");
    kern_return_t kr;
    uint64_t output = 0xDEADBEEF;
    uint32_t count = 1;
    kr = IOConnectCallMethod(conn, 15, NULL, 0, NULL, 0, &output, &count, NULL, NULL);
    printf("  scOut: 0x%08x (%s), output=0x%llx\n", kr, result_name(kr), output);
}

static void test_sel_16(io_connect_t conn) {
    printf("Testing sel 16: completeSecurityBootMode (scIn=1)\n");
    kern_return_t kr;

    uint64_t vals[] = {0, 1, 2, 3};
    for (int i = 0; i < 4; i++) {
        kr = IOConnectCallMethod(conn, 16, &vals[i], 1, NULL, 0, NULL, NULL, NULL, NULL);
        printf("  scalar=%llu: 0x%08x (%s)\n", vals[i], kr, result_name(kr));
    }
}

static void test_sel_17(io_connect_t conn) {
    printf("Testing sel 17: updateDeviceState (none)\n");
    kern_return_t kr = IOConnectCallMethod(conn, 17, NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
    printf("  no-args: 0x%08x (%s)\n", kr, result_name(kr));
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <selector>\n", argv[0]);
        fprintf(stderr, "\nSafe order:  17, 15, 4, 13 (query/flush)\n");
        fprintf(stderr, "Then:        12, 14, 9, 10 (state changes)\n");
        fprintf(stderr, "Then:        3, 5          (CDHash → TXM)\n");
        fprintf(stderr, "Last:        11, 16        (boot security → TXM)\n");
        return 1;
    }

    int sel = atoi(argv[1]);
    printf("=== AMFI Single Selector Test ===\n");
    printf("PID: %d, UID: %d\n", getpid(), getuid());
    printf("Selector: %d\n\n", sel);

    io_connect_t conn = open_amfi();
    if (!conn) return 1;

    switch (sel) {
        case 3:  test_sel_3(conn); break;
        case 4:  test_sel_4(conn); break;
        case 5:  test_sel_5(conn); break;
        case 9:  test_sel_9(conn); break;
        case 10: test_sel_10(conn); break;
        case 11: test_sel_11(conn); break;
        case 12: test_sel_12(conn); break;
        case 13: test_sel_13(conn); break;
        case 14: test_sel_14(conn); break;
        case 15: test_sel_15(conn); break;
        case 16: test_sel_16(conn); break;
        case 17: test_sel_17(conn); break;
        default:
            fprintf(stderr, "Unknown selector %d\n", sel);
            IOServiceClose(conn);
            return 1;
    }

    IOServiceClose(conn);
    printf("\n=== COMPLETED (no panic) ===\n");
    return 0;
}
