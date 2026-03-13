/*
 * amfi_struct_probe.c — AMFI UserClient struct-aware probe
 *
 * Tests all 12 active AMFI selectors with correct argument formats
 * derived from reverse-engineering the dispatch table.
 *
 * Dispatch table (from BKC analysis):
 *   sel 3:  loadJitCodeDirectoryHash       (stIn=20)
 *   sel 4:  flushAllValidations            (none)
 *   sel 5:  loadCompilationServiceCodeDirectoryHash (stIn=20)
 *   sel 9:  setDenylist                    (scIn=1, stIn=ANY)
 *   sel 10: setPermissiveTCMode            (none)
 *   sel 11: armSecurityBootMode            (scIn=1)
 *   sel 12: turnOffDeveloperMode           (none)
 *   sel 13: garbageCollectXNUProfiles      (none)
 *   sel 14: turnOnDeveloperMode            (none)
 *   sel 15: isDeveloperModeWritable        (scOut=1)
 *   sel 16: completeSecurityBootMode       (scIn=1)
 *   sel 17: updateDeviceState              (none)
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
        fprintf(stderr, "IOServiceOpen failed: 0x%x\n", kr);
        return 0;
    }
    return conn;
}

/* Test selector with no arguments */
static kern_return_t test_no_args(io_connect_t conn, uint32_t sel) {
    return IOConnectCallMethod(conn, sel,
        NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
}

/* Test selector with scalar input */
static kern_return_t test_scalar_in(io_connect_t conn, uint32_t sel, uint64_t val) {
    uint64_t input[] = { val };
    return IOConnectCallMethod(conn, sel,
        input, 1, NULL, 0, NULL, NULL, NULL, NULL);
}

/* Test selector with scalar output */
static kern_return_t test_scalar_out(io_connect_t conn, uint32_t sel, uint64_t *out) {
    uint32_t count = 1;
    return IOConnectCallMethod(conn, sel,
        NULL, 0, NULL, 0, out, &count, NULL, NULL);
}

/* Test selector with struct input */
static kern_return_t test_struct_in(io_connect_t conn, uint32_t sel,
                                     const void *data, size_t len) {
    return IOConnectCallMethod(conn, sel,
        NULL, 0, data, len, NULL, NULL, NULL, NULL);
}

/* Test selector with scalar + struct input */
static kern_return_t test_scalar_struct_in(io_connect_t conn, uint32_t sel,
                                            uint64_t scalar, const void *data, size_t len) {
    uint64_t input[] = { scalar };
    return IOConnectCallMethod(conn, sel,
        input, 1, data, len, NULL, NULL, NULL, NULL);
}

/*
 * Probe sel 3: loadJitCodeDirectoryHash
 * Expected: 20-byte struct input (SHA-1 code directory hash)
 */
static void probe_sel3_loadJitCDHash(io_connect_t conn) {
    printf("\n=== sel 3: loadJitCodeDirectoryHash (stIn=20) ===\n");
    kern_return_t kr;

    /* Test 1: no args */
    kr = test_no_args(conn, 3);
    printf("  no-args:   0x%08x (%s)\n", kr, result_name(kr));

    /* Test 2: 20-byte zero hash */
    uint8_t zero_hash[20] = {0};
    kr = test_struct_in(conn, 3, zero_hash, 20);
    printf("  20B zeros: 0x%08x (%s)\n", kr, result_name(kr));

    /* Test 3: SHA-1 of "test" */
    uint8_t test_hash[20];
    CC_SHA1("test", 4, test_hash);
    kr = test_struct_in(conn, 3, test_hash, 20);
    printf("  20B SHA1:  0x%08x (%s)\n", kr, result_name(kr));

    /* Test 4: wrong size (16 bytes) */
    uint8_t short_buf[16] = {0};
    kr = test_struct_in(conn, 3, short_buf, 16);
    printf("  16B:       0x%08x (%s)\n", kr, result_name(kr));

    /* Test 5: wrong size (32 bytes = SHA-256) */
    uint8_t long_buf[32] = {0};
    kr = test_struct_in(conn, 3, long_buf, 32);
    printf("  32B:       0x%08x (%s)\n", kr, result_name(kr));

    /* Test 6: 20-byte all-FF hash */
    uint8_t ff_hash[20];
    memset(ff_hash, 0xFF, 20);
    kr = test_struct_in(conn, 3, ff_hash, 20);
    printf("  20B 0xFF:  0x%08x (%s)\n", kr, result_name(kr));
}

/*
 * Probe sel 5: loadCompilationServiceCodeDirectoryHash
 * Expected: 20-byte struct input (SHA-1 code directory hash)
 */
static void probe_sel5_loadCompilationServiceCDHash(io_connect_t conn) {
    printf("\n=== sel 5: loadCompilationServiceCodeDirectoryHash (stIn=20) ===\n");
    kern_return_t kr;

    uint8_t zero_hash[20] = {0};
    kr = test_struct_in(conn, 5, zero_hash, 20);
    printf("  20B zeros: 0x%08x (%s)\n", kr, result_name(kr));

    uint8_t test_hash[20];
    CC_SHA1("test", 4, test_hash);
    kr = test_struct_in(conn, 5, test_hash, 20);
    printf("  20B SHA1:  0x%08x (%s)\n", kr, result_name(kr));

    uint8_t ff_hash[20];
    memset(ff_hash, 0xFF, 20);
    kr = test_struct_in(conn, 5, ff_hash, 20);
    printf("  20B 0xFF:  0x%08x (%s)\n", kr, result_name(kr));
}

/*
 * Probe sel 9: setDenylist
 * Expected: 1 scalar + ANY size struct
 */
static void probe_sel9_setDenylist(io_connect_t conn) {
    printf("\n=== sel 9: setDenylist (scIn=1, stIn=ANY) ===\n");
    kern_return_t kr;

    /* Test with scalar only */
    kr = test_scalar_in(conn, 9, 0);
    printf("  scalar=0, no struct: 0x%08x (%s)\n", kr, result_name(kr));

    kr = test_scalar_in(conn, 9, 1);
    printf("  scalar=1, no struct: 0x%08x (%s)\n", kr, result_name(kr));

    /* Test with scalar + various struct sizes */
    uint8_t small_buf[4] = {0};
    kr = test_scalar_struct_in(conn, 9, 0, small_buf, 4);
    printf("  scalar=0, 4B struct:  0x%08x (%s)\n", kr, result_name(kr));

    /* Test with a plausible denylist entry (path-like) */
    const char *test_path = "/usr/bin/test_binary";
    kr = test_scalar_struct_in(conn, 9, 1, test_path, strlen(test_path) + 1);
    printf("  scalar=1, path str:   0x%08x (%s)\n", kr, result_name(kr));

    /* Test with CDHash-like blob */
    uint8_t cdhash[20] = {0x01, 0x02, 0x03};
    kr = test_scalar_struct_in(conn, 9, 0, cdhash, 20);
    printf("  scalar=0, 20B hash:   0x%08x (%s)\n", kr, result_name(kr));

    /* Test with XML/plist-like data */
    const char *plist = "<?xml version=\"1.0\"?><plist><array><string>test</string></array></plist>";
    kr = test_scalar_struct_in(conn, 9, 0, plist, strlen(plist));
    printf("  scalar=0, plist:      0x%08x (%s)\n", kr, result_name(kr));
}

/*
 * Probe sel 10: setPermissiveTCMode
 * Expected: no args
 */
static void probe_sel10_setPermissiveTCMode(io_connect_t conn) {
    printf("\n=== sel 10: setPermissiveTCMode (none) ===\n");
    kern_return_t kr;

    kr = test_no_args(conn, 10);
    printf("  no-args:   0x%08x (%s)\n", kr, result_name(kr));

    /* Try with struct in case there's an internal check */
    uint8_t buf[8] = {1, 0, 0, 0, 0, 0, 0, 0};
    kr = test_struct_in(conn, 10, buf, 8);
    printf("  8B [1...]: 0x%08x (%s)\n", kr, result_name(kr));
}

/*
 * Probe sel 11: armSecurityBootMode
 * Expected: 1 scalar
 */
static void probe_sel11_armSecurityBootMode(io_connect_t conn) {
    printf("\n=== sel 11: armSecurityBootMode (scIn=1) ===\n");
    kern_return_t kr;

    uint64_t modes[] = {0, 1, 2, 3, 0xFF, 0xFFFFFFFF};
    for (int i = 0; i < 6; i++) {
        kr = test_scalar_in(conn, 11, modes[i]);
        printf("  scalar=0x%llx: 0x%08x (%s)\n", modes[i], kr, result_name(kr));
    }
}

/*
 * Probe sel 12-14: Developer mode controls
 */
static void probe_developer_mode(io_connect_t conn) {
    printf("\n=== sel 12: turnOffDeveloperMode (none) ===\n");
    kern_return_t kr = test_no_args(conn, 12);
    printf("  no-args:   0x%08x (%s)\n", kr, result_name(kr));

    printf("\n=== sel 13: garbageCollectXNUProfiles (none) ===\n");
    kr = test_no_args(conn, 13);
    printf("  no-args:   0x%08x (%s)\n", kr, result_name(kr));

    printf("\n=== sel 14: turnOnDeveloperMode (none) ===\n");
    kr = test_no_args(conn, 14);
    printf("  no-args:   0x%08x (%s)\n", kr, result_name(kr));
}

/*
 * Probe sel 15: isDeveloperModeWritable
 * Expected: scOut=1 (query)
 */
static void probe_sel15_isDeveloperModeWritable(io_connect_t conn) {
    printf("\n=== sel 15: isDeveloperModeWritable (scOut=1) ===\n");
    kern_return_t kr;
    uint64_t output = 0xDEADBEEF;

    kr = test_scalar_out(conn, 15, &output);
    printf("  scOut:     0x%08x (%s), output=0x%llx\n", kr, result_name(kr), output);

    /* Try no-args for comparison */
    kr = test_no_args(conn, 15);
    printf("  no-args:   0x%08x (%s)\n", kr, result_name(kr));
}

/*
 * Probe sel 16: completeSecurityBootMode
 * Expected: 1 scalar
 */
static void probe_sel16_completeSecurityBootMode(io_connect_t conn) {
    printf("\n=== sel 16: completeSecurityBootMode (scIn=1) ===\n");
    kern_return_t kr;

    uint64_t modes[] = {0, 1, 2, 3};
    for (int i = 0; i < 4; i++) {
        kr = test_scalar_in(conn, 16, modes[i]);
        printf("  scalar=%llu: 0x%08x (%s)\n", modes[i], kr, result_name(kr));
    }
}

/*
 * Probe sel 4: flushAllValidations (none)
 * Probe sel 17: updateDeviceState (none)
 * Both succeed with no args per previous scan
 */
static void probe_succeeding_selectors(io_connect_t conn) {
    printf("\n=== sel 4: flushAllValidations (none) — previously SUCCESS ===\n");
    kern_return_t kr = test_no_args(conn, 4);
    printf("  no-args:   0x%08x (%s)\n", kr, result_name(kr));

    printf("\n=== sel 17: updateDeviceState (none) — previously SUCCESS ===\n");
    kr = test_no_args(conn, 17);
    printf("  no-args:   0x%08x (%s)\n", kr, result_name(kr));
}

/*
 * Probe selectors 0-2 (not in dispatch table but showed activity)
 */
static void probe_undocumented_selectors(io_connect_t conn) {
    printf("\n=== sel 0-2: Not in dispatch table ===\n");
    kern_return_t kr;
    for (int sel = 0; sel <= 2; sel++) {
        kr = test_no_args(conn, sel);
        printf("  sel %d no-args:   0x%08x (%s)\n", sel, kr, result_name(kr));

        uint8_t buf[20] = {0};
        kr = test_struct_in(conn, sel, buf, 20);
        printf("  sel %d 20B struct: 0x%08x (%s)\n", sel, kr, result_name(kr));
    }
}

int main(int argc, char **argv) {
    printf("AMFI UserClient Struct-Aware Probe\n");
    printf("==================================\n");
    printf("Process: pid=%d, uid=%d, euid=%d\n", getpid(), getuid(), geteuid());

    io_connect_t conn = open_amfi();
    if (!conn) return 1;
    printf("AMFI connection: 0x%x\n", conn);

    /* Probe all selectors */
    probe_undocumented_selectors(conn);
    probe_sel3_loadJitCDHash(conn);
    probe_succeeding_selectors(conn);
    probe_sel5_loadCompilationServiceCDHash(conn);
    probe_sel9_setDenylist(conn);
    probe_sel10_setPermissiveTCMode(conn);
    probe_sel11_armSecurityBootMode(conn);
    probe_developer_mode(conn);
    probe_sel15_isDeveloperModeWritable(conn);
    probe_sel16_completeSecurityBootMode(conn);

    IOServiceClose(conn);
    printf("\n=== PROBE COMPLETE ===\n");
    return 0;
}
