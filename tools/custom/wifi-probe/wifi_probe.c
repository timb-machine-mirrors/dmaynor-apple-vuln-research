/*
 * wifi_probe.c — MediaTek MT7932 WiFi IOCTL probe
 *
 * Probes IO80211APIUserClient on AppleSunriseWLAN interfaces.
 * The DEXT has allow-any-userclient-access=true — no entitlements needed.
 *
 * WiFi interface hierarchy:
 *   AppleSunriseWLAN (IOUserService)
 *     ├── AppleSunriseWLANInfraInterface (en0) — 210 IOCTLs
 *     ├── AppleSunriseWLANAWDLInterface (awdl0) — 72 IOCTLs
 *     ├── AppleSunriseWLANSoftAP (ap1) — 46 IOCTLs
 *     └── AppleSunriseWLANLowLatencyInterface (llw0)
 *
 * IO80211 IOCTLs use ExternalMethod selectors.
 * Each selector maps to a get/set IOCTL handler.
 *
 * Authorized security research — MacBook Neo (A18 Pro).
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
        default:                       return "Other";
    }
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

/* Check if WiFi DEXT is alive */
static bool wifi_dext_alive(void) {
    CFMutableDictionaryRef match = IOServiceNameMatching("AppleSunriseWLAN");
    if (!match) return false;
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
    if (svc) { IOObjectRelease(svc); return true; }
    return false;
}

/* Find a WiFi interface service by name */
static io_service_t find_wifi_interface(const char *name) {
    /* Walk children of AppleSunriseWLAN */
    CFMutableDictionaryRef match = IOServiceNameMatching("AppleSunriseWLAN");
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
        io_name_t child_name;
        IORegistryEntryGetName(child, child_name);
        if (strcmp(child_name, name) == 0) {
            found = child;
            break;
        }
        IOObjectRelease(child);
    }
    IOObjectRelease(iter);
    return found;
}

/* ================================================================
 * Scan: Try opening UserClients on all WiFi interfaces
 * ================================================================ */
static void scan_interfaces(void) {
    printf("\n=== WiFi Interface Scan ===\n\n");

    const char *interfaces[] = {
        "AppleSunriseWLANInfraInterface",
        "AppleSunriseWLANAWDLInterface",
        "AppleSunriseWLANSoftAP",
        "AppleSunriseWLANLowLatencyInterface",
        NULL
    };
    const char *roles[] = {"Infra (en0)", "AWDL (awdl0)", "SoftAP (ap1)", "LLW (llw0)"};

    for (int i = 0; interfaces[i]; i++) {
        io_service_t svc = find_wifi_interface(interfaces[i]);
        if (!svc) {
            printf("%-40s: NOT FOUND\n", interfaces[i]);
            continue;
        }

        /* Try opening with different types */
        for (uint32_t type = 0; type < 3; type++) {
            io_connect_t conn = IO_OBJECT_NULL;
            kern_return_t kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
            if (kr == kIOReturnSuccess) {
                printf("%-40s type=%u: OPEN (conn=0x%x) — %s\n",
                       interfaces[i], type, conn, roles[i]);

                /* Quick selector scan (0-10) to see what's available */
                int active = 0;
                for (uint32_t sel = 0; sel <= 10; sel++) {
                    probe_result_t r = call_method(conn, sel,
                        NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);
                    if (r.kr != kIOReturnUnsupported &&
                        r.kr != (kern_return_t)0xe00002ea) {
                        active++;
                    }
                }
                printf("  → %d/11 selectors respond (not Unsupported)\n", active);

                IOServiceClose(conn);
            } else if (type == 0) {
                printf("%-40s type=%u: %s (0x%x)\n",
                       interfaces[i], type, err_name(kr), kr);
            }
        }
        IOObjectRelease(svc);
    }

    /* Also try the parent AppleSunriseWLAN directly */
    printf("\n--- Parent service ---\n");
    CFMutableDictionaryRef match = IOServiceNameMatching("AppleSunriseWLAN");
    if (match) {
        io_service_t parent = IOServiceGetMatchingService(kIOMainPortDefault, match);
        if (parent) {
            io_connect_t conn = IO_OBJECT_NULL;
            kern_return_t kr = IOServiceOpen(parent, mach_task_self(), 0, &conn);
            printf("AppleSunriseWLAN (parent) type=0: %s (0x%x)\n",
                   err_name(kr), kr);
            if (kr == kIOReturnSuccess) IOServiceClose(conn);
            IOObjectRelease(parent);
        }
    }

    /* Try CoreCapture pipes */
    printf("\n--- CoreCapture services ---\n");
    const char *cc_names[] = {"CCPipe", "CCCapture", "CCFaultReporter", NULL};
    for (int i = 0; cc_names[i]; i++) {
        match = IOServiceNameMatching(cc_names[i]);
        if (!match) continue;
        io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
        if (svc) {
            io_connect_t conn = IO_OBJECT_NULL;
            kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
            printf("%-20s: %s (0x%x)\n", cc_names[i], err_name(kr), kr);
            if (kr == kIOReturnSuccess) IOServiceClose(conn);
            IOObjectRelease(svc);
        }
    }
}

/* ================================================================
 * Deep scan: Enumerate all active IOCTL selectors on Infra interface
 * ================================================================ */
static void deep_scan(const char *iface_name, uint32_t max_sel) {
    printf("\n=== Deep Selector Scan: %s (0-%u) ===\n\n", iface_name, max_sel);

    io_service_t svc = find_wifi_interface(iface_name);
    if (!svc) {
        printf("Interface not found: %s\n", iface_name);
        return;
    }

    io_connect_t conn = IO_OBJECT_NULL;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);

    if (kr != kIOReturnSuccess) {
        printf("Cannot open UserClient: %s (0x%x)\n", err_name(kr), kr);
        return;
    }

    printf("UserClient opened successfully\n\n");

    int success_count = 0, badarg_count = 0, notpriv_count = 0;
    int other_count = 0, unsupported_count = 0;

    printf("%-5s %-20s %-12s %s\n", "Sel", "Result", "Return", "Time (us)");
    printf("%-5s %-20s %-12s %s\n", "-----", "--------------------",
           "------------", "---------");

    for (uint32_t sel = 0; sel <= max_sel; sel++) {
        /* Try with no args first */
        probe_result_t r = call_method(conn, sel,
            NULL, 0, NULL, 0, NULL, NULL, NULL, NULL);

        /* Also try with output buffer (GET-style IOCTLs) */
        uint8_t out_buf[4096];
        size_t out_size = sizeof(out_buf);
        memset(out_buf, 0, sizeof(out_buf));
        probe_result_t r_out = call_method(conn, sel,
            NULL, 0, NULL, 0,
            NULL, NULL, out_buf, &out_size);

        /* Report the more interesting result */
        probe_result_t best = r;
        const char *variant = "no-args";
        if (r_out.kr == kIOReturnSuccess && r.kr != kIOReturnSuccess) {
            best = r_out;
            variant = "struct-out";
        } else if (r_out.kr != kIOReturnUnsupported && r.kr == kIOReturnUnsupported) {
            best = r_out;
            variant = "struct-out";
        }

        switch (best.kr) {
            case kIOReturnSuccess: success_count++; break;
            case kIOReturnBadArgument: badarg_count++; break;
            case kIOReturnNotPrivileged: notpriv_count++; break;
            case kIOReturnUnsupported: unsupported_count++; continue; /* skip printing */
            default:
                if (best.kr == (kern_return_t)0xe00002ea) {
                    unsupported_count++;
                    continue;
                }
                other_count++;
                break;
        }

        /* Only print non-unsupported results */
        printf("%-5u %-20s 0x%08x   %.1f  (%s)",
               sel, err_name(best.kr), best.kr, best.elapsed_us, variant);

        if (best.kr == kIOReturnSuccess && out_size > 0 &&
            strcmp(variant, "struct-out") == 0) {
            printf("  [%zu bytes out]", out_size);
            /* Print first 16 bytes */
            printf(" ");
            for (size_t j = 0; j < out_size && j < 16; j++)
                printf("%02x", out_buf[j]);
        }
        printf("\n");
    }

    printf("\n--- Summary ---\n");
    printf("SUCCESS:     %d\n", success_count);
    printf("BadArg:      %d (need correct input struct)\n", badarg_count);
    printf("NotPriv:     %d (need entitlements)\n", notpriv_count);
    printf("Other:       %d\n", other_count);
    printf("Unsupported: %d\n", unsupported_count);
    printf("Total:       %d active (of %u scanned)\n",
           success_count + badarg_count + notpriv_count + other_count, max_sel + 1);

    IOServiceClose(conn);
}

/* ================================================================
 * Test specific high-value IOCTLs
 * ================================================================ */
static void test_high_value_ioctls(void) {
    printf("\n=== High-Value IOCTL Tests ===\n\n");

    io_service_t svc = find_wifi_interface("AppleSunriseWLANInfraInterface");
    if (!svc) { printf("Infra interface not found\n"); return; }

    io_connect_t conn = IO_OBJECT_NULL;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);
    if (kr != kIOReturnSuccess) {
        printf("Cannot open UserClient: %s\n", err_name(kr));
        return;
    }

    /* IO80211 IOCTLs use a standard header structure:
     * struct apple80211req {
     *     uint32_t req_type;   // APPLE80211_IOC_SET or GET
     *     uint32_t req_ioctl;  // IOCTL number
     *     uint32_t req_ifname; // interface index
     *     uint32_t req_len;    // data length
     *     uint8_t  req_data[]; // variable data
     * };
     *
     * However, DriverKit IO80211APIUserClient dispatches via
     * ExternalMethod selectors. Each selector maps to one IOCTL.
     * GET selectors typically need struct_out, SET selectors need struct_in.
     *
     * Based on reverse-engineering of the DEXT binary, key selectors are:
     * The exact selector mapping needs to be discovered via scanning.
     */

    /* Test: Try to get basic WiFi info (SSID, BSSID, channel) */
    printf("--- GET-style IOCTLs (struct output) ---\n\n");

    /* Scan a range of likely GET selectors with large output buffer */
    int data_sels = 0;
    for (uint32_t sel = 0; sel < 64; sel++) {
        uint8_t out_buf[8192];
        size_t out_size = sizeof(out_buf);
        memset(out_buf, 0, sizeof(out_buf));

        probe_result_t r = call_method(conn, sel,
            NULL, 0, NULL, 0,
            NULL, NULL, out_buf, &out_size);

        if (r.kr == kIOReturnSuccess && out_size > 0) {
            /* Check if output has actual data */
            bool has_data = false;
            for (size_t i = 0; i < out_size; i++) {
                if (out_buf[i] != 0) { has_data = true; break; }
            }
            if (has_data) {
                data_sels++;
                printf("sel %-4u: SUCCESS, %5zu bytes: ", sel, out_size);
                for (size_t j = 0; j < out_size && j < 32; j++)
                    printf("%02x ", out_buf[j]);
                if (out_size > 32) printf("...");
                printf("\n");

                /* Check for ASCII strings in output */
                bool has_ascii = false;
                int ascii_start = -1;
                for (size_t j = 0; j < out_size; j++) {
                    if (out_buf[j] >= 0x20 && out_buf[j] <= 0x7e) {
                        if (!has_ascii) { has_ascii = true; ascii_start = j; }
                    } else if (has_ascii && j - ascii_start >= 4) {
                        printf("  ASCII at +%d: \"", ascii_start);
                        for (int k = ascii_start; k < (int)j && k < ascii_start + 64; k++)
                            printf("%c", out_buf[k]);
                        printf("\"\n");
                        has_ascii = false;
                    } else {
                        has_ascii = false;
                    }
                }
            }
        }
    }
    printf("\n%d selectors returned non-zero data\n", data_sels);

    IOServiceClose(conn);
    printf("\nDEXT alive: %s\n", wifi_dext_alive() ? "YES" : "NO");
}

/* ================================================================
 * MAIN
 * ================================================================ */
int main(int argc, char *argv[]) {
    printf("MT7932 WiFi IOCTL Probe\n");
    printf("Target: MacBook Neo (A18 Pro), macOS 26 Tahoe\n");
    printf("DEXT: com.apple.AppleSunriseWLAN\n");
    printf("=================================================\n");

    if (argc < 2) {
        printf("\nUsage: %s <command>\n", argv[0]);
        printf("  --scan         Scan all WiFi interfaces for UserClient access\n");
        printf("  --deep-infra   Deep selector scan on Infra interface (0-511)\n");
        printf("  --deep-awdl    Deep selector scan on AWDL interface (0-127)\n");
        printf("  --deep-nan     Deep selector scan on NAN interface (0-127)\n");
        printf("  --deep-softap  Deep selector scan on SoftAP interface (0-63)\n");
        printf("  --hv           Test high-value IOCTLs on Infra\n");
        printf("  --status       Check WiFi DEXT status\n");
        return 1;
    }

    printf("\nWiFi DEXT status: %s\n", wifi_dext_alive() ? "ALIVE" : "NOT RUNNING");

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--scan") == 0) scan_interfaces();
        else if (strcmp(argv[i], "--deep-infra") == 0) deep_scan("AppleSunriseWLANInfraInterface", 511);
        else if (strcmp(argv[i], "--deep-awdl") == 0) deep_scan("AppleSunriseWLANAWDLInterface", 127);
        else if (strcmp(argv[i], "--deep-nan") == 0) {
            /* NAN interfaces are nested differently — check IORegistry */
            deep_scan("AppleSunriseWLANNANInterface", 127);
        }
        else if (strcmp(argv[i], "--deep-softap") == 0) deep_scan("AppleSunriseWLANSoftAP", 63);
        else if (strcmp(argv[i], "--hv") == 0) test_high_value_ioctls();
        else if (strcmp(argv[i], "--status") == 0) { /* already printed */ }
    }

    printf("\n=== Probe Complete ===\n");
    printf("WiFi DEXT status: %s\n", wifi_dext_alive() ? "ALIVE" : "NOT RUNNING");
    return 0;
}
