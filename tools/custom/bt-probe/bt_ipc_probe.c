/*
 * bt_ipc_probe.c — Individual BT IPC channel probe (HCI/ACL/SCO/ISO)
 *
 * Previous testing crashed on HCI write (NULL deref in hci_ipc_send_frame)
 * which killed the DEXT before ACL/SCO/ISO could be tested.
 *
 * This tool tests each IPC channel independently:
 * - Enumerate all IPC instances and protocols
 * - Test specific protocol (--hci, --acl, --sco, --iso)
 * - Read-only mode by default (--write to enable writes)
 * - HCI write uses valid packet format (not empty)
 *
 * Authorized security research — MacBook Neo (A18 Pro)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <time.h>
#include <unistd.h>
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
        case kIOReturnInternalError:   return "InternalError";
        default:                       return "Other";
    }
}

static bool dext_is_alive(void) {
    CFMutableDictionaryRef match = IOServiceNameMatching("AppleSunriseBluetooth");
    if (!match) return false;
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
    if (svc) { IOObjectRelease(svc); return true; }
    return false;
}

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

static void hexdump(const uint8_t *buf, size_t len, size_t max) {
    for (size_t i = 0; i < len && i < max; i++)
        printf("%02x ", buf[i]);
    if (len > max) printf("... (%zu more)", len - max);
    printf("\n");
}

/* ================================================================
 * Find and open a specific IPC protocol's service
 * ================================================================ */
static io_service_t find_ipc_service(const char *target_proto) {
    CFMutableDictionaryRef match = IOServiceNameMatching("AppleSunriseBluetooth");
    if (!match) { match = IOServiceMatching("AppleSunriseBluetooth"); }
    if (!match) return IO_OBJECT_NULL;

    io_service_t parent = IOServiceGetMatchingService(kIOMainPortDefault, match);
    if (!parent) return IO_OBJECT_NULL;

    io_iterator_t iter;
    kern_return_t kr = IORegistryEntryGetChildIterator(parent, kIOServicePlane, &iter);
    IOObjectRelease(parent);
    if (kr != KERN_SUCCESS) return IO_OBJECT_NULL;

    io_service_t child;
    io_service_t found = IO_OBJECT_NULL;
    while ((child = IOIteratorNext(iter))) {
        io_name_t name;
        IORegistryEntryGetName(child, name);
        if (strcmp(name, "AppleSunriseBluetoothIPC") != 0) {
            IOObjectRelease(child);
            continue;
        }

        CFTypeRef proto_ref = IORegistryEntryCreateCFProperty(
            child, CFSTR("Protocol"), kCFAllocatorDefault, 0);
        char proto[32] = "unknown";
        if (proto_ref && CFGetTypeID(proto_ref) == CFStringGetTypeID()) {
            CFStringGetCString(proto_ref, proto, sizeof(proto), kCFStringEncodingUTF8);
        }
        if (proto_ref) CFRelease(proto_ref);

        if (strcasecmp(proto, target_proto) == 0) {
            found = child;
            break;
        }
        IOObjectRelease(child);
    }
    IOObjectRelease(iter);
    return found;
}

/* ================================================================
 * Enumerate all IPC instances
 * ================================================================ */
static void enumerate_ipc(void) {
    printf("\n=== BT IPC Instance Enumeration ===\n\n");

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
    int total = 0, ipc_count = 0;
    while ((child = IOIteratorNext(iter))) {
        io_name_t name;
        IORegistryEntryGetName(child, name);
        total++;

        if (strcmp(name, "AppleSunriseBluetoothIPC") == 0) {
            CFTypeRef proto_ref = IORegistryEntryCreateCFProperty(
                child, CFSTR("Protocol"), kCFAllocatorDefault, 0);
            char proto[32] = "unknown";
            if (proto_ref && CFGetTypeID(proto_ref) == CFStringGetTypeID()) {
                CFStringGetCString(proto_ref, proto, sizeof(proto), kCFStringEncodingUTF8);
            }
            if (proto_ref) CFRelease(proto_ref);

            /* Try to open without actually testing */
            io_connect_t conn = IO_OBJECT_NULL;
            kr = IOServiceOpen(child, mach_task_self(), 0, &conn);
            printf("  IPC[%d] protocol=%-6s  open=%s (0x%x)\n",
                   ipc_count, proto, err_name(kr), kr);
            if (conn) IOServiceClose(conn);
            ipc_count++;
        } else {
            printf("  child: %s\n", name);
        }
        IOObjectRelease(child);
    }
    IOObjectRelease(iter);
    printf("\nTotal children: %d, IPC instances: %d\n", total, ipc_count);
}

/* ================================================================
 * Probe a single IPC channel — READ ONLY
 * ================================================================ */
static void probe_ipc_read(const char *proto_name) {
    printf("\n=== IPC Read Probe: %s ===\n\n", proto_name);

    if (!dext_is_alive()) {
        printf("DEXT NOT running — aborting\n");
        return;
    }

    io_service_t svc = find_ipc_service(proto_name);
    if (!svc) {
        printf("IPC service '%s' not found\n", proto_name);
        return;
    }

    io_connect_t conn = IO_OBJECT_NULL;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);
    printf("IOServiceOpen: %s (0x%x)\n\n", err_name(kr), kr);
    if (kr != KERN_SUCCESS) return;

    /* Test read (sel 0) with different channel values and input formats */

    /* Format 1: scalar-in channel type, struct-out buffer */
    printf("--- Read (sel 0): scalar channel + struct output ---\n");
    for (uint64_t chan = 0; chan < 5; chan++) {
        uint8_t buf[1024];
        size_t buf_size = sizeof(buf);
        memset(buf, 0, buf_size);
        uint32_t scalar_out_cnt = 16;
        uint64_t scalar_out[16] = {0};

        probe_result_t r = call_method(conn, 0,
            &chan, 1, NULL, 0,
            scalar_out, &scalar_out_cnt, buf, &buf_size);
        printf("  read(chan=%llu): %s (0x%08x), out=%zu bytes, %u scalars, %.1fus\n",
               chan, err_name(r.kr), r.kr, buf_size, scalar_out_cnt, r.elapsed_us);

        if (r.kr == kIOReturnSuccess && buf_size > 0) {
            printf("    DATA: "); hexdump(buf, buf_size, 64);
        }
        if (r.kr == kIOReturnSuccess && scalar_out_cnt > 0) {
            printf("    SCALARS: ");
            for (uint32_t j = 0; j < scalar_out_cnt && j < 8; j++)
                printf("0x%llx ", scalar_out[j]);
            printf("\n");
        }
    }

    /* Format 2: no-args read */
    printf("\n--- Read (sel 0): no arguments ---\n");
    {
        uint8_t buf[1024];
        size_t buf_size = sizeof(buf);
        probe_result_t r = call_method(conn, 0,
            NULL, 0, NULL, 0, NULL, NULL, buf, &buf_size);
        printf("  read(no-args): %s (0x%08x), out=%zu bytes, %.1fus\n",
               err_name(r.kr), r.kr, buf_size, r.elapsed_us);
        if (r.kr == kIOReturnSuccess && buf_size > 0) {
            printf("    DATA: "); hexdump(buf, buf_size, 64);
        }
    }

    /* Format 3: struct-in read (some protocols use this) */
    printf("\n--- Read (sel 0): struct input ---\n");
    for (size_t sz = 1; sz <= 16; sz *= 2) {
        uint8_t in_buf[16] = {0};
        uint8_t out_buf[1024];
        size_t out_size = sizeof(out_buf);
        probe_result_t r = call_method(conn, 0,
            NULL, 0, in_buf, sz, NULL, NULL, out_buf, &out_size);
        printf("  read(struct_in=%zu): %s (0x%08x), out=%zu bytes, %.1fus\n",
               sz, err_name(r.kr), r.kr, out_size, r.elapsed_us);
    }

    /* Scan extended selectors 2-9 */
    printf("\n--- Extended selectors (2-9) ---\n");
    for (uint32_t sel = 2; sel <= 9; sel++) {
        probe_result_t r = call_method(conn, sel,
            NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
        printf("  sel %u: %s (0x%08x), %.1fus\n",
               sel, err_name(r.kr), r.kr, r.elapsed_us);
    }

    IOServiceClose(conn);
    printf("\nDEXT alive: %s\n", dext_is_alive() ? "YES" : "NO");
}

/* ================================================================
 * Probe IPC channel WRITE — careful mode
 * ================================================================ */
static void probe_ipc_write(const char *proto_name) {
    printf("\n=== IPC Write Probe: %s ===\n\n", proto_name);
    printf("*** CAUTION: Write operations may crash DEXT ***\n\n");

    if (!dext_is_alive()) {
        printf("DEXT NOT running — aborting\n");
        return;
    }

    io_service_t svc = find_ipc_service(proto_name);
    if (!svc) {
        printf("IPC service '%s' not found\n", proto_name);
        return;
    }

    io_connect_t conn = IO_OBJECT_NULL;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);
    printf("IOServiceOpen: %s (0x%x)\n\n", err_name(kr), kr);
    if (kr != KERN_SUCCESS) return;

    if (strcasecmp(proto_name, "hci") == 0) {
        /*
         * HCI channel: write with VALID HCI command packet format.
         * Empty write crashes (NULL deref in hci_ipc_send_frame).
         *
         * BT HCI command format (little-endian):
         *   [2 bytes opcode][1 byte param_len][params...]
         *
         * Safe commands to try:
         *   HCI_Read_Local_Version: opcode 0x1001, params=0
         *   HCI_Read_BD_ADDR: opcode 0x1009, params=0
         *   HCI_Read_Local_Name: opcode 0x0c14, params=0
         *   HCI_Reset: opcode 0x0c03, params=0 (potentially disruptive)
         */

        printf("--- HCI Write: valid command packets ---\n");
        printf("NOTE: Skipping empty write (known NULL deref crash)\n\n");

        /* HCI_Read_Local_Version (OGF=0x04 Informational, OCF=0x001) */
        uint8_t hci_read_ver[] = {0x01, 0x10, 0x00};
        printf("HCI_Read_Local_Version (0x1001, safe info cmd):\n");
        probe_result_t r = call_method(conn, 1,
            NULL, 0, hci_read_ver, sizeof(hci_read_ver),
            NULL, NULL, NULL, NULL);
        printf("  result: %s (0x%08x), %.1fus\n", err_name(r.kr), r.kr, r.elapsed_us);

        if (!dext_is_alive()) {
            printf("  *** DEXT CRASHED on HCI_Read_Local_Version! ***\n");
            IOServiceClose(conn);
            return;
        }

        /* HCI_Read_BD_ADDR (OGF=0x04, OCF=0x009) */
        uint8_t hci_read_addr[] = {0x09, 0x10, 0x00};
        printf("\nHCI_Read_BD_ADDR (0x1009, safe info cmd):\n");
        r = call_method(conn, 1,
            NULL, 0, hci_read_addr, sizeof(hci_read_addr),
            NULL, NULL, NULL, NULL);
        printf("  result: %s (0x%08x), %.1fus\n", err_name(r.kr), r.kr, r.elapsed_us);

        if (!dext_is_alive()) {
            printf("  *** DEXT CRASHED on HCI_Read_BD_ADDR! ***\n");
            IOServiceClose(conn);
            return;
        }

        /* HCI_Read_Local_Name (OGF=0x03 HC&BB, OCF=0x014) */
        uint8_t hci_read_name[] = {0x14, 0x0c, 0x00};
        printf("\nHCI_Read_Local_Name (0x0c14, safe info cmd):\n");
        r = call_method(conn, 1,
            NULL, 0, hci_read_name, sizeof(hci_read_name),
            NULL, NULL, NULL, NULL);
        printf("  result: %s (0x%08x), %.1fus\n", err_name(r.kr), r.kr, r.elapsed_us);

        if (!dext_is_alive()) {
            printf("  *** DEXT CRASHED on HCI_Read_Local_Name! ***\n");
            IOServiceClose(conn);
            return;
        }

        /* Try to read HCI event response */
        printf("\n--- Checking for HCI event responses ---\n");
        usleep(100000); /* 100ms */
        for (uint64_t chan = 0; chan < 4; chan++) {
            uint8_t evt_buf[1024];
            size_t evt_size = sizeof(evt_buf);
            uint32_t scalar_out_cnt = 16;
            uint64_t scalar_out[16] = {0};
            r = call_method(conn, 0,
                &chan, 1, NULL, 0,
                scalar_out, &scalar_out_cnt, evt_buf, &evt_size);
            if (r.kr == kIOReturnSuccess && (evt_size > 0 || scalar_out_cnt > 0)) {
                printf("  read(chan=%llu): SUCCESS, %zu bytes, %u scalars\n",
                       chan, evt_size, scalar_out_cnt);
                if (evt_size > 0) {
                    printf("    DATA: "); hexdump(evt_buf, evt_size, 64);
                }
            }
        }

        /* Try MTK vendor command format
         * MTK uses custom HCI commands with vendor OGF (0x3F)
         * Known: MTK_WMT_FUNC_TEST = 0xFCF0
         */
        printf("\n--- MTK Vendor Commands ---\n");
        /* MTK WMT test: opcode 0xFCF0, param_len=1, param=0x01 */
        uint8_t mtk_wmt_test[] = {0xF0, 0xFC, 0x01, 0x01};
        printf("MTK_WMT_FUNC_TEST (0xFCF0):\n");
        r = call_method(conn, 1,
            NULL, 0, mtk_wmt_test, sizeof(mtk_wmt_test),
            NULL, NULL, NULL, NULL);
        printf("  result: %s (0x%08x), %.1fus\n", err_name(r.kr), r.kr, r.elapsed_us);

        if (!dext_is_alive()) {
            printf("  *** DEXT CRASHED on MTK vendor command! ***\n");
            IOServiceClose(conn);
            return;
        }

        /* Also try with scalar inputs (some IPC use scalar channel + struct data) */
        printf("\n--- HCI Write with scalar+struct ---\n");
        for (uint64_t type = 0; type < 4; type++) {
            r = call_method(conn, 1,
                &type, 1, hci_read_ver, sizeof(hci_read_ver),
                NULL, NULL, NULL, NULL);
            printf("  write(type=%llu, HCI_Read_Ver): %s (0x%08x), %.1fus\n",
                   type, err_name(r.kr), r.kr, r.elapsed_us);
            if (!dext_is_alive()) {
                printf("  *** DEXT CRASHED! Stopping. ***\n");
                IOServiceClose(conn);
                return;
            }
        }

    } else {
        /*
         * ACL/SCO/ISO channels: different packet formats
         * ACL: [2 conn_handle + flags][2 data_len][data...]
         * SCO: [2 conn_handle + flags][1 data_len][data...]
         * ISO: [2 conn_handle + flags][2 data_len + TS/seq][data...]
         *
         * Start with non-empty but minimal packets
         */

        printf("--- %s Write: minimal valid packets ---\n", proto_name);

        /* Test 1: Minimal 4-byte header (works for all types) */
        uint8_t min_pkt[] = {0x00, 0x00, 0x00, 0x00};
        printf("\nMinimal 4-byte header (zeroes):\n");
        probe_result_t r = call_method(conn, 1,
            NULL, 0, min_pkt, sizeof(min_pkt),
            NULL, NULL, NULL, NULL);
        printf("  result: %s (0x%08x), %.1fus\n", err_name(r.kr), r.kr, r.elapsed_us);

        if (!dext_is_alive()) {
            printf("  *** DEXT CRASHED on 4-byte zeroes! ***\n");
            IOServiceClose(conn);
            return;
        }

        /* Test 2: 1-byte */
        uint8_t one = 0x00;
        printf("\n1-byte zero:\n");
        r = call_method(conn, 1,
            NULL, 0, &one, 1,
            NULL, NULL, NULL, NULL);
        printf("  result: %s (0x%08x), %.1fus\n", err_name(r.kr), r.kr, r.elapsed_us);

        if (!dext_is_alive()) {
            printf("  *** DEXT CRASHED on 1-byte! ***\n");
            IOServiceClose(conn);
            return;
        }

        /* Test 3: 8-byte with conn_handle=0, len=0 */
        uint8_t eight_bytes[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
        printf("\n8-byte header:\n");
        r = call_method(conn, 1,
            NULL, 0, eight_bytes, sizeof(eight_bytes),
            NULL, NULL, NULL, NULL);
        printf("  result: %s (0x%08x), %.1fus\n", err_name(r.kr), r.kr, r.elapsed_us);

        if (!dext_is_alive()) {
            printf("  *** DEXT CRASHED on 8-byte! ***\n");
            IOServiceClose(conn);
            return;
        }

        /* Test 4: scalar+struct combined */
        printf("\n--- With scalar channel type ---\n");
        for (uint64_t type = 0; type < 4; type++) {
            r = call_method(conn, 1,
                &type, 1, min_pkt, sizeof(min_pkt),
                NULL, NULL, NULL, NULL);
            printf("  write(type=%llu, 4-byte): %s (0x%08x), %.1fus\n",
                   type, err_name(r.kr), r.kr, r.elapsed_us);
            if (!dext_is_alive()) {
                printf("  *** DEXT CRASHED! Stopping. ***\n");
                IOServiceClose(conn);
                return;
            }
        }

        /* Test 5: Check for read response after writes */
        printf("\n--- Checking for responses ---\n");
        usleep(100000);
        for (uint64_t chan = 0; chan < 4; chan++) {
            uint8_t out_buf[1024];
            size_t out_size = sizeof(out_buf);
            r = call_method(conn, 0,
                &chan, 1, NULL, 0, NULL, NULL, out_buf, &out_size);
            if (r.kr != kIOReturnBadArgument) {
                printf("  read(chan=%llu): %s (0x%08x), out=%zu bytes\n",
                       chan, err_name(r.kr), r.kr, out_size);
                if (r.kr == kIOReturnSuccess && out_size > 0) {
                    printf("    DATA: "); hexdump(out_buf, out_size, 64);
                }
            }
        }
    }

    IOServiceClose(conn);
    printf("\nDEXT alive after write probe: %s\n", dext_is_alive() ? "YES" : "NO");
}

/* ================================================================
 * Crash threshold test — count DEXT crashes before kernel panic
 * Uses powerCycle (non-crashing) then SendImage to trigger crash
 * ================================================================ */
static void test_crash_threshold(int max_crashes) {
    printf("\n=== DEXT Crash Threshold Test ===\n\n");
    printf("*** WARNING: This WILL crash the DEXT repeatedly ***\n");
    printf("*** May result in kernel panic if threshold is reached ***\n");
    printf("*** Max crashes to test: %d ***\n\n", max_crashes);

    int crashes = 0;
    for (int i = 0; i < max_crashes; i++) {
        printf("--- Crash attempt %d/%d ---\n", i+1, max_crashes);

        if (!dext_is_alive()) {
            printf("  DEXT not running, waiting 3s for respawn...\n");
            sleep(3);
            if (!dext_is_alive()) {
                printf("  DEXT did not respawn — possible kernel panic or threshold reached\n");
                printf("  Total crashes before stop: %d\n", crashes);
                return;
            }
        }

        io_service_t svc = find_ipc_service("hci");
        if (!svc) {
            /* Try opening main service instead */
            CFMutableDictionaryRef match = IOServiceNameMatching("AppleSunriseBluetooth");
            if (!match) { printf("  Cannot create match\n"); break; }
            svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
            if (!svc) { printf("  Cannot find service\n"); break; }
        }

        io_connect_t conn = IO_OBJECT_NULL;
        kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
        IOObjectRelease(svc);
        if (kr != KERN_SUCCESS) {
            printf("  IOServiceOpen failed: %s (0x%x)\n", err_name(kr), kr);
            continue;
        }

        /* Trigger crash via HCI write with empty struct */
        probe_result_t r = call_method(conn, 1,
            NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
        printf("  write(empty): %s (0x%08x), %.1fus\n",
               err_name(r.kr), r.kr, r.elapsed_us);

        IOServiceClose(conn);
        crashes++;

        /* Wait for crash to propagate and DEXT to respawn */
        printf("  Waiting 2s for DEXT respawn...\n");
        sleep(2);
        printf("  DEXT alive: %s\n", dext_is_alive() ? "YES" : "NO");
    }

    printf("\nTotal crashes triggered: %d\n", crashes);
    printf("DEXT final state: %s\n", dext_is_alive() ? "ALIVE" : "DEAD");
}

/* ================================================================
 * Coredump file search
 * ================================================================ */
static void search_coredump(void) {
    printf("\n=== Coredump File Search ===\n\n");

    printf("--- Standard locations ---\n");
    system("ls -la /cores/ 2>/dev/null || echo '/cores/: empty or not accessible'");
    printf("\n");

    printf("--- DiagnosticReports ---\n");
    system("ls -lt /Library/Logs/DiagnosticReports/*Sunrise* /Library/Logs/DiagnosticReports/*Bluetooth* 2>/dev/null | head -10 || echo 'No BT crash reports'");
    printf("\n");

    printf("--- MTK/Sunrise specific ---\n");
    system("find /tmp /var/tmp /private/var/log -maxdepth 4 \\( -name '*coredump*' -o -name '*mtk*' -o -name '*sunrise*' -o -name '*bt_dump*' -o -name '*fw_dump*' -o -name '*MediaTek*' \\) 2>/dev/null | head -20 || echo 'None found'");
    printf("\n");

    printf("--- Sysdiagnose ---\n");
    system("ls -lt /private/var/tmp/sysdiagnose* 2>/dev/null | head -5 || echo 'No sysdiagnose files'");
    printf("\n");

    printf("--- DEXT container logs ---\n");
    /* DriverKit DEXTs run in IOUserServer processes, check their log dir */
    system("ls -lt /private/var/db/dext/* 2>/dev/null | head -10 || echo 'No DEXT db entries'");
    printf("\n");

    printf("--- Bluetooth log directory ---\n");
    system("ls -lt /private/var/log/bluetooth/ 2>/dev/null | head -10 || echo 'No /var/log/bluetooth/'");
    printf("\n");

    printf("--- Console/unified log for recent coredump entries ---\n");
    system("log show --last 1h --predicate 'process == \"com.apple.AppleSunriseBluetooth\" AND (eventMessage CONTAINS \"coredump\" OR eventMessage CONTAINS \"dump\" OR eventMessage CONTAINS \"core\")' --style compact 2>/dev/null | tail -20 || echo 'No relevant log entries'");
}

/* ================================================================
 * MAIN
 * ================================================================ */
int main(int argc, char *argv[]) {
    printf("MT7932 BT IPC Deep Probe v1\n");
    printf("Target: MacBook Neo (A18 Pro), macOS 26 Tahoe\n");
    printf("=================================================\n");

    if (argc < 2) {
        printf("\nUsage: %s <command> [options]\n\n", argv[0]);
        printf("Enumeration:\n");
        printf("  --enum              Enumerate all IPC instances\n");
        printf("  --coredump-search   Search for coredump files\n\n");
        printf("Read-only probing (safe):\n");
        printf("  --read-hci          Probe HCI channel (read only)\n");
        printf("  --read-acl          Probe ACL channel (read only)\n");
        printf("  --read-sco          Probe SCO channel (read only)\n");
        printf("  --read-iso          Probe ISO channel (read only)\n\n");
        printf("Write probing (may crash DEXT):\n");
        printf("  --write-hci         Write to HCI (valid packets, not empty)\n");
        printf("  --write-acl         Write to ACL channel\n");
        printf("  --write-sco         Write to SCO channel\n");
        printf("  --write-iso         Write to ISO channel\n\n");
        printf("Crash testing (DANGEROUS):\n");
        printf("  --crash-threshold N Test how many DEXT crashes before panic\n");
        return 1;
    }

    printf("\nDEXT status: %s\n", dext_is_alive() ? "ALIVE" : "NOT RUNNING");

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--enum") == 0)              enumerate_ipc();
        else if (strcmp(argv[i], "--coredump-search") == 0) search_coredump();
        else if (strcmp(argv[i], "--read-hci") == 0)     probe_ipc_read("hci");
        else if (strcmp(argv[i], "--read-acl") == 0)     probe_ipc_read("acl");
        else if (strcmp(argv[i], "--read-sco") == 0)     probe_ipc_read("sco");
        else if (strcmp(argv[i], "--read-iso") == 0)     probe_ipc_read("iso");
        else if (strcmp(argv[i], "--write-hci") == 0)    probe_ipc_write("hci");
        else if (strcmp(argv[i], "--write-acl") == 0)    probe_ipc_write("acl");
        else if (strcmp(argv[i], "--write-sco") == 0)    probe_ipc_write("sco");
        else if (strcmp(argv[i], "--write-iso") == 0)    probe_ipc_write("iso");
        else if (strcmp(argv[i], "--crash-threshold") == 0) {
            int n = (i+1 < argc) ? atoi(argv[++i]) : 3;
            if (n > 10) n = 10; /* safety cap */
            test_crash_threshold(n);
        }
    }

    printf("\n=== Probe Complete ===\n");
    printf("Final DEXT status: %s\n", dext_is_alive() ? "ALIVE" : "NOT RUNNING");
    return 0;
}
