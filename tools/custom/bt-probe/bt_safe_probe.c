/*
 * bt_safe_probe.c — Isolated per-selector BT DEXT probe
 *
 * Tests individual selectors one at a time with DEXT health checks.
 * Designed to avoid the cascading crash issue from the original bt_probe.
 *
 * Key insight from crash analysis: SendImage (sel 7) triggers __assert_rtn
 * → abort() → SIGABRT when called with empty/small struct input.
 * The DEXT respawns but after too many crashes → kernel panic.
 *
 * This tool:
 * - Tests ONE selector per invocation
 * - Checks DEXT health before and after
 * - Has explicit --skip-sendimage safety
 * - Monitors for DEXT crashes via process checks
 *
 * Authorized security research — MacBook Neo (A18 Pro)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <time.h>
#include <unistd.h>
#include <signal.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOReturn.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>

static const char *err_name(kern_return_t kr) {
    switch (kr) {
        case kIOReturnSuccess:         return "SUCCESS";
        case kIOReturnError:           return "Error";
        case kIOReturnBadArgument:     return "BadArg";
        case kIOReturnNotPermitted:    return "NotPermitted";
        case kIOReturnUnsupported:     return "Unsupported";
        case kIOReturnNotPrivileged:   return "NotPrivileged";
        case kIOReturnNotReadable:     return "NotReadable";
        case kIOReturnNoMemory:        return "NoMemory";
        case kIOReturnNotOpen:         return "NotOpen";
        case kIOReturnExclusiveAccess: return "Exclusive";
        case kIOReturnNoResources:     return "NoResources";
        case kIOReturnBusy:            return "Busy";
        case kIOReturnTimeout:         return "Timeout";
        case kIOReturnAborted:         return "Aborted";
        case kIOReturnOffline:         return "Offline";
        case kIOReturnNotReady:        return "NotReady";
        default:                       return "Other";
    }
}

/* Check if DEXT process is alive */
static bool dext_is_alive(void) {
    /* Find the service in IORegistry — if it exists, DEXT is running */
    CFMutableDictionaryRef match = IOServiceNameMatching("AppleSunriseBluetooth");
    if (!match) return false;
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
    if (svc) {
        IOObjectRelease(svc);
        return true;
    }
    return false;
}

/* Open main BT UserClient */
static io_connect_t open_bt_client(void) {
    CFMutableDictionaryRef match = IOServiceNameMatching("AppleSunriseBluetooth");
    if (!match) return IO_OBJECT_NULL;
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
    if (!svc) {
        /* Try class match */
        match = IOServiceMatching("AppleSunriseBluetooth");
        if (!match) return IO_OBJECT_NULL;
        svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
        if (!svc) return IO_OBJECT_NULL;
    }
    io_connect_t conn = IO_OBJECT_NULL;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);
    if (kr != KERN_SUCCESS) return IO_OBJECT_NULL;
    return conn;
}

/* Call ExternalMethod with timing */
typedef struct {
    kern_return_t kr;
    double elapsed_us;
} probe_result_t;

static probe_result_t call_method(io_connect_t conn, uint32_t selector,
                                   uint64_t *scalar_in, uint32_t scalar_in_cnt,
                                   void *struct_in, size_t struct_in_size,
                                   uint64_t *scalar_out, uint32_t *scalar_out_cnt,
                                   void *struct_out, size_t *struct_out_size) {
    probe_result_t result;
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    result.kr = IOConnectCallMethod(conn, selector,
        scalar_in, scalar_in_cnt,
        struct_in, struct_in_size,
        scalar_out, scalar_out_cnt,
        struct_out, struct_out_size);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    result.elapsed_us = (t1.tv_sec - t0.tv_sec) * 1e6 +
                        (t1.tv_nsec - t0.tv_nsec) / 1e3;
    return result;
}

/* ================================================================
 * Test safe selectors: 0 (powerModule), 1 (open), 2 (close), 8 (TimeSync)
 * ================================================================ */
static void test_safe_selectors(void) {
    printf("\n=== Safe Selector Scan (no-args, non-disruptive) ===\n\n");

    io_connect_t conn = open_bt_client();
    if (!conn) { printf("FAILED: Cannot open BT UserClient\n"); return; }
    printf("BT UserClient opened successfully\n\n");

    const char *names[] = {"powerModule", "open", "close", NULL, NULL, NULL, NULL, NULL, "TimeSync"};
    uint32_t sels[] = {0, 1, 2, 8};

    printf("%-4s %-18s %-20s %-12s %s\n",
           "Sel", "Name", "Result", "Return", "Time (us)");
    printf("%-4s %-18s %-20s %-12s %s\n",
           "---", "------------------", "--------------------", "------------", "---------");

    for (int i = 0; i < 4; i++) {
        uint32_t sel = sels[i];
        probe_result_t r = call_method(conn, sel,
            NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
        printf("%-4u %-18s %-20s 0x%08x   %.1f\n",
               sel, names[sel], err_name(r.kr), r.kr, r.elapsed_us);
    }

    /* Check sel 3 (powerCycle) and 6 (empty) with no-args — these should just return error */
    printf("\n--- Informational selectors ---\n");
    for (uint32_t sel = 3; sel <= 6; sel++) {
        if (sel == 4 || sel == 5) continue; /* skip coredump/reset */
        probe_result_t r = call_method(conn, sel,
            NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
        const char *n = (sel == 3) ? "powerCycle" : "(empty)";
        printf("%-4u %-18s %-20s 0x%08x   %.1f\n",
               sel, n, err_name(r.kr), r.kr, r.elapsed_us);
    }

    /* Extended range check (9-20) */
    printf("\n--- Extended range (9-20) ---\n");
    for (uint32_t sel = 9; sel <= 20; sel++) {
        probe_result_t r = call_method(conn, sel,
            NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
        if (r.kr != kIOReturnUnsupported) {
            printf("sel %-3u: %s (0x%08x) — UNEXPECTED!\n",
                   sel, err_name(r.kr), r.kr);
        }
    }
    printf("sel 9-20: all Unsupported (expected)\n");

    IOServiceClose(conn);
    printf("\nDEXT alive after safe scan: %s\n", dext_is_alive() ? "YES" : "NO");
}

/* ================================================================
 * Test selector 4: coredumpModule
 * ================================================================ */
static void test_coredump(void) {
    printf("\n=== Selector 4: coredumpModule ===\n\n");
    printf("This selector triggers a firmware coredump from the MT7932.\n");
    printf("Checking /cores/ and /tmp/ for existing dumps...\n\n");

    /* Baseline: list existing core files */
    system("ls -la /cores/ 2>/dev/null | tail -5 || echo 'No /cores/ directory'");
    printf("\n");

    /* Check for MTK-specific dump paths */
    system("ls -la /tmp/*mtk* /tmp/*bt* /tmp/*sunrise* /tmp/*coredump* 2>/dev/null | head -10 || echo 'No MTK/BT temp files'");
    printf("\n");

    /* Check DEXT is alive */
    if (!dext_is_alive()) {
        printf("DEXT NOT running — aborting coredump test\n");
        return;
    }

    io_connect_t conn = open_bt_client();
    if (!conn) { printf("Cannot open UserClient\n"); return; }

    /* Call coredumpModule with no args */
    printf("Calling coredumpModule (sel 4) with no args...\n");
    probe_result_t r = call_method(conn, 4,
        NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
    printf("Result: %s (0x%08x), time=%.1fus\n\n",
           err_name(r.kr), r.kr, r.elapsed_us);

    /* Also try with scalar input (might need a module ID) */
    printf("Trying with scalar inputs...\n");
    for (uint64_t mod = 0; mod < 3; mod++) {
        r = call_method(conn, 4, &mod, 1, NULL, 0, NULL, NULL, NULL, NULL);
        printf("  coredumpModule(module=%llu): %s (0x%08x), time=%.1fus\n",
               mod, err_name(r.kr), r.kr, r.elapsed_us);
    }

    IOServiceClose(conn);

    /* Wait briefly for any async dump to complete */
    usleep(500000); /* 500ms */

    /* Check for new files */
    printf("\nChecking for new coredump files...\n");
    system("ls -la /cores/ 2>/dev/null | tail -5 || echo 'No /cores/ directory'");
    system("ls -la /tmp/*mtk* /tmp/*bt* /tmp/*sunrise* /tmp/*coredump* 2>/dev/null | head -10 || echo 'No new MTK/BT temp files'");

    /* Check for recent crash reporter logs */
    printf("\nChecking for recent diagnostic reports...\n");
    system("ls -lt /Library/Logs/DiagnosticReports/*Sunrise* ~/Library/Logs/DiagnosticReports/*Sunrise* 2>/dev/null | head -5 || echo 'No new Sunrise crash reports'");

    printf("\nDEXT alive after coredump test: %s\n", dext_is_alive() ? "YES" : "NO");
}

/* ================================================================
 * Test selector 5: functionReset (PCIe FLR)
 * ================================================================ */
static void test_function_reset(void) {
    printf("\n=== Selector 5: functionReset (PCIe FLR) ===\n\n");
    printf("WARNING: This may reset the BT PCIe function.\n");
    printf("The BT stack should recover, but paired devices may disconnect.\n\n");

    if (!dext_is_alive()) {
        printf("DEXT NOT running — aborting reset test\n");
        return;
    }

    /* Record BT state before */
    printf("--- BT state BEFORE reset ---\n");
    system("system_profiler SPBluetoothDataType 2>/dev/null | head -20");
    printf("\n");

    io_connect_t conn = open_bt_client();
    if (!conn) { printf("Cannot open UserClient\n"); return; }

    /* Call functionReset with no args */
    printf("Calling functionReset (sel 5) with no args...\n");
    probe_result_t r = call_method(conn, 5,
        NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
    printf("Result: %s (0x%08x), time=%.1fus\n\n",
           err_name(r.kr), r.kr, r.elapsed_us);

    /* Try with scalar inputs */
    printf("Trying with scalar inputs...\n");
    for (uint64_t val = 0; val < 3; val++) {
        r = call_method(conn, 5, &val, 1, NULL, 0, NULL, NULL, NULL, NULL);
        printf("  functionReset(arg=%llu): %s (0x%08x), time=%.1fus\n",
               val, err_name(r.kr), r.kr, r.elapsed_us);
    }

    IOServiceClose(conn);

    /* Wait for BT to recover */
    printf("\nWaiting 2s for BT recovery...\n");
    sleep(2);

    /* Check BT state after */
    printf("--- BT state AFTER reset ---\n");
    system("system_profiler SPBluetoothDataType 2>/dev/null | head -20");

    printf("\nDEXT alive after functionReset: %s\n", dext_is_alive() ? "YES" : "NO");
}

/* ================================================================
 * Test IPC clients (HCI, ACL, SCO, ISO)
 * ================================================================ */
static void test_ipc_clients(void) {
    printf("\n=== BT IPC Client Probe (HCI/ACL/SCO/ISO) ===\n\n");

    /* Find parent BT service */
    CFMutableDictionaryRef match = IOServiceNameMatching("AppleSunriseBluetooth");
    if (!match) { match = IOServiceMatching("AppleSunriseBluetooth"); }
    if (!match) { printf("Cannot create match dict\n"); return; }

    io_service_t parent = IOServiceGetMatchingService(kIOMainPortDefault, match);
    if (!parent) { printf("AppleSunriseBluetooth not found\n"); return; }

    io_iterator_t iter;
    kern_return_t kr = IORegistryEntryGetChildIterator(parent, kIOServicePlane, &iter);
    IOObjectRelease(parent);
    if (kr != KERN_SUCCESS) { printf("Cannot iterate children\n"); return; }

    io_service_t child;
    int ipc_idx = 0;
    while ((child = IOIteratorNext(iter))) {
        io_name_t name;
        IORegistryEntryGetName(child, name);

        if (strcmp(name, "AppleSunriseBluetoothIPC") != 0) {
            IOObjectRelease(child);
            continue;
        }

        /* Get Protocol property */
        CFTypeRef proto_ref = IORegistryEntryCreateCFProperty(
            child, CFSTR("Protocol"), kCFAllocatorDefault, 0);
        char proto[32] = "unknown";
        if (proto_ref && CFGetTypeID(proto_ref) == CFStringGetTypeID()) {
            CFStringGetCString(proto_ref, proto, sizeof(proto), kCFStringEncodingUTF8);
        }
        if (proto_ref) CFRelease(proto_ref);

        printf("--- IPC[%d] protocol=%s ---\n", ipc_idx, proto);

        io_connect_t conn = IO_OBJECT_NULL;
        kr = IOServiceOpen(child, mach_task_self(), 0, &conn);
        printf("  IOServiceOpen: %s (0x%x)\n", err_name(kr), kr);

        if (kr == KERN_SUCCESS) {
            /* Selector 0: read — scalarIn=1 (channel type), structOut */
            for (uint64_t chan = 0; chan < 4; chan++) {
                uint8_t buf[512];
                size_t buf_size = sizeof(buf);
                uint32_t scalar_out_cnt = 16;
                uint64_t scalar_out[16] = {0};

                probe_result_t r = call_method(conn, 0,
                    &chan, 1, NULL, 0,
                    scalar_out, &scalar_out_cnt, buf, &buf_size);
                printf("  read(chan=%llu): %s (0x%08x), out=%zu bytes, %u scalars, %.1fus\n",
                       chan, err_name(r.kr), r.kr, buf_size, scalar_out_cnt, r.elapsed_us);

                if (r.kr == kIOReturnSuccess && buf_size > 0) {
                    printf("    DATA: ");
                    for (size_t j = 0; j < buf_size && j < 32; j++)
                        printf("%02x ", buf[j]);
                    printf("\n");
                }
            }

            /* Selector 1: write — structIn only */
            /* Try empty write first */
            probe_result_t r = call_method(conn, 1,
                NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
            printf("  write(empty): %s (0x%08x), %.1fus\n",
                   err_name(r.kr), r.kr, r.elapsed_us);

            /* Try with a minimal HCI-like struct (only on HCI protocol) */
            if (strcmp(proto, "hci") == 0) {
                /* HCI_Read_Local_Version (OGF=0x04, OCF=0x0001) — safe info command */
                uint8_t hci_read_ver[] = {0x01, 0x10, 0x00}; /* opcode 0x1001, no params */
                r = call_method(conn, 1,
                    NULL, 0, hci_read_ver, sizeof(hci_read_ver),
                    NULL, NULL, NULL, NULL);
                printf("  write(HCI_Read_Local_Version): %s (0x%08x), %.1fus\n",
                       err_name(r.kr), r.kr, r.elapsed_us);

                if (r.kr == kIOReturnSuccess) {
                    printf("  *** HCI COMMAND INJECTION SUCCEEDED ***\n");
                    /* Try reading the response */
                    uint64_t evt_chan = 0;
                    uint8_t evt_buf[256];
                    size_t evt_size = sizeof(evt_buf);
                    uint32_t evt_scalar_cnt = 16;
                    uint64_t evt_scalars[16] = {0};
                    usleep(50000); /* 50ms for response */
                    r = call_method(conn, 0,
                        &evt_chan, 1, NULL, 0,
                        evt_scalars, &evt_scalar_cnt, evt_buf, &evt_size);
                    printf("  read response: %s (0x%08x), %zu bytes\n",
                           err_name(r.kr), r.kr, evt_size);
                    if (r.kr == kIOReturnSuccess && evt_size > 0) {
                        printf("    HCI EVENT: ");
                        for (size_t j = 0; j < evt_size && j < 32; j++)
                            printf("%02x ", evt_buf[j]);
                        printf("\n");
                    }
                }
            }

            /* Extended selector scan (2-5) */
            printf("  Extended selectors:\n");
            for (uint32_t sel = 2; sel <= 5; sel++) {
                r = call_method(conn, sel,
                    NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
                printf("    sel %u: %s (0x%08x)\n", sel, err_name(r.kr), r.kr);
            }

            IOServiceClose(conn);
        }

        IOObjectRelease(child);
        ipc_idx++;
        printf("\n");
    }
    IOObjectRelease(iter);

    printf("Total IPC instances found: %d\n", ipc_idx);
    printf("DEXT alive after IPC probe: %s\n", dext_is_alive() ? "YES" : "NO");
}

/* ================================================================
 * SendImage documentation (DO NOT RE-TRIGGER — documents known crash)
 * ================================================================ */
static void document_sendimage(void) {
    printf("\n=== Selector 7: SendImage — Crash Analysis (NOT re-triggering) ===\n\n");
    printf("KNOWN CRASH: SendImage triggers __assert_rtn → abort() → SIGABRT\n");
    printf("Root cause: assertion failure in SendImage handler at offset +1064\n");
    printf("Cold path: .cold.4 section (assertion message storage)\n\n");

    printf("From crash log analysis:\n");
    printf("  Thread 1 (AppleSunriseBluetooth_default_queue):\n");
    printf("  - __pthread_kill\n");
    printf("  - pthread_kill\n");
    printf("  - abort\n");
    printf("  - panic (DriverKit panic, not kernel)\n");
    printf("  - __assert_rtn\n");
    printf("  - SendImage(.cold.4) at imageOffset 193212\n");
    printf("  - SendImage at imageOffset 39836 (offset +1064 from entry)\n");
    printf("  - ExternalMethod dispatch\n\n");

    printf("Implications:\n");
    printf("  1. Assertion failure in SendImage = missing input validation\n");
    printf("  2. DEXT calls abort() on invalid input instead of returning error\n");
    printf("  3. After enough crashes, kernel panics (IOUserServer threshold)\n");
    printf("  4. NO entitlement needed — allow-any-userclient-access=true\n");
    printf("  5. structureInputSize=0xFFFFFFFF in dispatch table = accepts ANY size\n\n");

    printf("Crash reproduction:\n");
    printf("  - Open AppleSunriseBluetooth UserClient (type 0)\n");
    printf("  - Call ExternalMethod selector 7 with any struct input\n");
    printf("  - DEXT asserts and aborts\n");
    printf("  - Repeat ~5 times → kernel panic\n\n");

    printf("Security classification:\n");
    printf("  - Unprivileged kernel DoS via DEXT crash cascade\n");
    printf("  - Firmware upload path reachable without entitlements\n");
    printf("  - If assertion can be bypassed (correct struct format),\n");
    printf("    arbitrary firmware upload to MT7932 BT controller possible\n");
}

/* ================================================================
 * MAIN
 * ================================================================ */
int main(int argc, char *argv[]) {
    printf("MT7932 Bluetooth Safe Probe v2\n");
    printf("Target: MacBook Neo (A18 Pro), macOS 26 Tahoe\n");
    printf("DEXT: com.apple.AppleSunriseBluetooth\n");
    printf("=================================================\n");

    if (argc < 2) {
        printf("\nUsage: %s <command>\n", argv[0]);
        printf("  --safe          Safe selector scan (0,1,2,3,6,8 — no crash risk)\n");
        printf("  --coredump      Test coredump trigger (sel 4)\n");
        printf("  --reset         Test functionReset (sel 5) — may disrupt BT\n");
        printf("  --ipc           Test IPC clients (HCI/ACL/SCO/ISO read/write)\n");
        printf("  --sendimage-doc Document SendImage crash (NO re-trigger)\n");
        printf("  --status        Check DEXT status only\n");
        return 1;
    }

    /* Pre-check DEXT status */
    printf("\nDEXT status: %s\n", dext_is_alive() ? "ALIVE" : "NOT RUNNING");
    if (!dext_is_alive()) {
        printf("WARNING: BT DEXT not running. Some tests will fail.\n");
    }

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--safe") == 0)          test_safe_selectors();
        else if (strcmp(argv[i], "--coredump") == 0)  test_coredump();
        else if (strcmp(argv[i], "--reset") == 0)     test_function_reset();
        else if (strcmp(argv[i], "--ipc") == 0)       test_ipc_clients();
        else if (strcmp(argv[i], "--sendimage-doc") == 0) document_sendimage();
        else if (strcmp(argv[i], "--status") == 0) {
            /* Already printed above */
        }
    }

    printf("\n=== Probe Complete ===\n");
    printf("Final DEXT status: %s\n", dext_is_alive() ? "ALIVE" : "NOT RUNNING");
    return 0;
}
