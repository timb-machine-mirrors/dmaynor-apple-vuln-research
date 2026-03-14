/*
 * authcp_deep_probe.c — AppleAuthCP MFi Crypto Deep Probe
 *
 * Probes AppleAuthCPUserClient selectors with systematic argument variations
 * to determine calling conventions, reach crypto operations, and identify
 * accessible functionality from unprivileged.
 *
 * AppleAuthCP handles MFi (Made for iPhone) authentication:
 * - Certificate-based device authentication
 * - ECDSA challenge-response
 * - Component trust validation
 *
 * Build: clang -o authcp_deep_probe authcp_deep_probe.c -framework IOKit -framework CoreFoundation
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <sys/time.h>

#define MAX_SEL 32
#define MAX_SCALAR 8

static const char *err_name(kern_return_t kr) {
    switch (kr) {
        case 0: return "SUCCESS";
        case 0xe00002c1: return "BadArg";
        case 0xe00002c2: return "Error";
        case 0xe00002bc: return "NotPriv";
        case 0xe0000001: return "NotPriv2";
        case 0xe00002cd: return "NotAttached";
        case 0xe00002d8: return "Unsupported";
        case 0xe00002be: return "NoMem";
        case 0xe00002ed: return "NotReady";
        case 0xe00002f0: return "NoResources";
        case 0xe00002ee: return "NotPermit";
        default: return "Unknown";
    }
}

static uint64_t now_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000ULL + tv.tv_usec;
}

/* Phase 1: Systematic scalar count probing */
static void probe_scalar_counts(io_connect_t conn, int sel) {
    printf("\n=== Sel %d: Scalar Count Probe ===\n", sel);

    for (int n_in = 0; n_in <= MAX_SCALAR; n_in++) {
        uint64_t scalars_in[MAX_SCALAR] = {0};
        uint64_t scalars_out[MAX_SCALAR] = {0};
        uint32_t out_cnt = MAX_SCALAR;

        uint64_t t0 = now_us();
        kern_return_t kr = IOConnectCallScalarMethod(conn, sel,
            n_in > 0 ? scalars_in : NULL, n_in,
            scalars_out, &out_cnt);
        uint64_t dt = now_us() - t0;

        printf("  in=%d → 0x%08x (%s) out_cnt=%u dt=%lluus",
            n_in, kr, err_name(kr), out_cnt, dt);

        if (kr == 0 && out_cnt > 0) {
            printf(" DATA:");
            for (uint32_t i = 0; i < out_cnt; i++)
                printf(" [%u]=0x%llx", i, scalars_out[i]);
        }
        printf("\n");
    }
}

/* Phase 2: Struct size probing */
static void probe_struct_sizes(io_connect_t conn, int sel) {
    printf("\n=== Sel %d: Struct Size Probe ===\n", sel);

    size_t sizes[] = {4, 8, 16, 20, 32, 48, 64, 80, 96, 128, 132, 256, 512, 1024, 4096};
    int n_sizes = sizeof(sizes) / sizeof(sizes[0]);

    for (int i = 0; i < n_sizes; i++) {
        uint8_t buf_in[4096] = {0};
        uint8_t buf_out[4096] = {0};
        size_t out_sz = sizeof(buf_out);

        /* struct-in only */
        kern_return_t kr = IOConnectCallStructMethod(conn, sel,
            buf_in, sizes[i], buf_out, &out_sz);

        printf("  struct_in=%4zu → 0x%08x (%s)", sizes[i], kr, err_name(kr));
        if (kr == 0 && out_sz > 0) {
            printf(" out_sz=%zu", out_sz);
            int nonzero = 0;
            for (size_t j = 0; j < out_sz && j < 64; j++)
                if (buf_out[j]) nonzero++;
            if (nonzero) {
                printf(" DATA:");
                for (size_t j = 0; j < out_sz && j < 64; j++)
                    printf("%02x", buf_out[j]);
            }
        }
        printf("\n");
    }
}

/* Phase 3: Mixed scalar+struct probing */
static void probe_mixed(io_connect_t conn, int sel) {
    printf("\n=== Sel %d: Mixed Scalar+Struct Probe ===\n", sel);

    for (int n_scalar = 0; n_scalar <= 4; n_scalar++) {
        size_t struct_sizes[] = {0, 4, 8, 16, 32, 64, 128, 256};
        for (int si = 0; si < 8; si++) {
            uint64_t scalars_in[4] = {0};
            uint8_t struct_in[256] = {0};
            uint8_t struct_out[4096] = {0};
            size_t struct_out_sz = sizeof(struct_out);
            uint64_t scalars_out[4] = {0};
            uint32_t scalar_out_cnt = 4;

            kern_return_t kr = IOConnectCallMethod(conn, sel,
                n_scalar > 0 ? scalars_in : NULL, n_scalar,
                struct_sizes[si] > 0 ? struct_in : NULL, struct_sizes[si],
                scalars_out, &scalar_out_cnt,
                struct_out, &struct_out_sz);

            /* Only print transitions (where result changes from previous) */
            static kern_return_t last_kr = -1;
            static int last_n = -1;
            static size_t last_s = (size_t)-1;
            if (kr != last_kr || n_scalar != last_n) {
                printf("  s_in=%d struct_in=%3zu → 0x%08x (%s)",
                    n_scalar, struct_sizes[si], kr, err_name(kr));
                if (kr == 0) {
                    printf(" s_out=%u struct_out=%zu", scalar_out_cnt, struct_out_sz);
                }
                printf("\n");
                last_kr = kr;
                last_n = n_scalar;
                last_s = struct_sizes[si];
            }
        }
    }
}

/* Phase 4: Value-dependent probing (scalar values matter?) */
static void probe_scalar_values(io_connect_t conn, int sel, int n_scalars) {
    printf("\n=== Sel %d: Scalar Value Probe (count=%d) ===\n", sel, n_scalars);

    uint64_t test_vals[] = {0, 1, 2, 3, 0xFF, 0x100, 0xFFFF, 0x10000,
                           0xFFFFFFFF, 0x100000000ULL, (uint64_t)-1};
    int n_vals = sizeof(test_vals) / sizeof(test_vals[0]);

    kern_return_t base_kr = -1;

    for (int vi = 0; vi < n_vals; vi++) {
        uint64_t scalars_in[MAX_SCALAR] = {0};
        scalars_in[0] = test_vals[vi];
        uint64_t scalars_out[MAX_SCALAR] = {0};
        uint32_t out_cnt = MAX_SCALAR;

        uint64_t t0 = now_us();
        kern_return_t kr = IOConnectCallScalarMethod(conn, sel,
            scalars_in, n_scalars,
            scalars_out, &out_cnt);
        uint64_t dt = now_us() - t0;

        if (kr != base_kr || kr == 0) {
            printf("  s[0]=0x%llx → 0x%08x (%s) dt=%lluus",
                test_vals[vi], kr, err_name(kr), dt);
            if (kr == 0 && out_cnt > 0) {
                printf(" out:");
                for (uint32_t i = 0; i < out_cnt; i++)
                    printf(" [%u]=0x%llx", i, scalars_out[i]);
            }
            printf("\n");
            base_kr = kr;
        }
    }
}

/* Phase 5: MFi challenge-response probe */
static void probe_mfi_challenge(io_connect_t conn) {
    printf("\n=== MFi Challenge-Response Probe ===\n");

    /* AuthCP typically uses:
     * - sel 0: read certificate
     * - sel 1: write challenge
     * - sel 2: read response (signature)
     * - sel 3: accessory info
     * - sel 4: firmware update
     * - sel 5: self-test
     */

    /* Test read operations with output struct */
    for (int sel = 0; sel < 8; sel++) {
        for (int n_in = 0; n_in <= 2; n_in++) {
            uint64_t scalars_in[2] = {0, 0};
            uint8_t struct_out[4096] = {0};
            size_t out_sz = sizeof(struct_out);

            kern_return_t kr = IOConnectCallMethod(conn, sel,
                n_in > 0 ? scalars_in : NULL, n_in,
                NULL, 0,
                NULL, NULL,
                struct_out, &out_sz);

            if (kr == 0 || (kr != 0xe00002c2 && kr != 0xe00002c1)) {
                printf("  sel %d (s_in=%d, struct_out) → 0x%08x (%s) out_sz=%zu\n",
                    sel, n_in, kr, err_name(kr), out_sz);
                if (kr == 0 && out_sz > 0) {
                    printf("    DATA: ");
                    for (size_t j = 0; j < out_sz && j < 64; j++)
                        printf("%02x", struct_out[j]);
                    printf("...\n");
                }
            }
        }
    }

    /* Test with 32-byte challenge input (SHA-256 size) */
    printf("\n  -- 32-byte challenge input --\n");
    uint8_t challenge[32];
    for (int i = 0; i < 32; i++) challenge[i] = i;

    for (int sel = 0; sel < 8; sel++) {
        uint8_t resp[4096] = {0};
        size_t resp_sz = sizeof(resp);

        kern_return_t kr = IOConnectCallStructMethod(conn, sel,
            challenge, 32, resp, &resp_sz);

        printf("  sel %d + 32B challenge → 0x%08x (%s)", sel, kr, err_name(kr));
        if (kr == 0 && resp_sz > 0) {
            printf(" resp_sz=%zu DATA:", resp_sz);
            for (size_t j = 0; j < resp_sz && j < 64; j++)
                printf("%02x", resp[j]);
        }
        printf("\n");
    }

    /* Test with selector + scalar index (which cert/challenge slot?) */
    printf("\n  -- Selector with index values --\n");
    for (int sel = 0; sel < 8; sel++) {
        for (uint64_t idx = 0; idx <= 3; idx++) {
            uint8_t out[4096] = {0};
            size_t out_sz = sizeof(out);

            kern_return_t kr = IOConnectCallMethod(conn, sel,
                &idx, 1, NULL, 0,
                NULL, NULL, out, &out_sz);

            if (kr != 0xe00002c2) {
                printf("  sel %d idx=%llu → 0x%08x (%s) out_sz=%zu\n",
                    sel, idx, kr, err_name(kr), out_sz);
            }
        }
    }
}

/* Phase 6: Certificate extraction attempt */
static void probe_cert_read(io_connect_t conn) {
    printf("\n=== Certificate Read Probe ===\n");

    /* Try to read the accessory certificate (visible in IORegistry) */
    /* Common AuthCP patterns: sel 0 = getCert, sel 2 = readResponse */

    for (int sel = 0; sel < 16; sel++) {
        /* Try: scalar(0) + large struct output */
        uint64_t s_in = 0;
        uint8_t buf[8192] = {0};
        size_t buf_sz = sizeof(buf);

        kern_return_t kr = IOConnectCallMethod(conn, sel,
            &s_in, 1, NULL, 0,
            NULL, NULL, buf, &buf_sz);

        if (kr == 0 && buf_sz > 0) {
            printf("  sel %d → SUCCESS out_sz=%zu\n", sel, buf_sz);
            /* Check for cert header (0x30 0x82 = ASN.1 SEQUENCE) */
            if (buf_sz > 2 && buf[0] == 0x30 && buf[1] == 0x82) {
                printf("  *** CERTIFICATE FOUND (ASN.1 SEQUENCE) ***\n");
            }
            printf("  DATA: ");
            for (size_t j = 0; j < buf_sz && j < 128; j++)
                printf("%02x", buf[j]);
            printf("\n");
        }
    }
}

int main(int argc, char **argv) {
    printf("=== AppleAuthCP Deep Probe ===\n");
    printf("Target: AppleAuthCPRelay → AppleAuthCPUserClient\n\n");

    /* Find and open the service */
    CFMutableDictionaryRef match = IOServiceMatching("AppleAuthCPRelay");
    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) {
        printf("ERROR: IOServiceGetMatchingServices failed: 0x%x\n", kr);
        return 1;
    }

    io_service_t service;
    int instance = 0;
    while ((service = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
        printf("\n--- Instance %d (service=0x%x) ---\n", instance, service);

        /* Try all connection types */
        io_connect_t conn = 0;
        int opened = 0;
        for (uint32_t type = 0; type <= 3; type++) {
            kr = IOServiceOpen(service, mach_task_self(), type, &conn);
            if (kr == KERN_SUCCESS) {
                printf("Opened type %u (conn=0x%x)\n", type, conn);
                opened = 1;
                break;
            }
        }

        if (!opened) {
            printf("Cannot open any connection type\n");
            IOObjectRelease(service);
            instance++;
            continue;
        }

        /* Run all probes on first instance */
        if (instance == 0) {
            /* Phase 1: Scalar count probing for sensitive selectors */
            int sensitive_sels[] = {0, 1, 2, 4, 5, 6, 7};
            for (int i = 0; i < 7; i++) {
                probe_scalar_counts(conn, sensitive_sels[i]);
            }

            /* Phase 2: Struct size probing */
            for (int i = 0; i < 7; i++) {
                probe_struct_sizes(conn, sensitive_sels[i]);
            }

            /* Phase 3: Mixed probing for sels that want both */
            probe_mixed(conn, 1);  /* sel 1 wants scalar AND struct */
            probe_mixed(conn, 6);  /* sel 6 wants scalar AND struct */

            /* Phase 4: Value-dependent probing */
            probe_scalar_values(conn, 0, 1);
            probe_scalar_values(conn, 2, 1);
            probe_scalar_values(conn, 4, 1);
            probe_scalar_values(conn, 5, 1);

            /* Phase 5: MFi challenge-response */
            probe_mfi_challenge(conn);

            /* Phase 6: Certificate read */
            probe_cert_read(conn);

            /* Phase 7: Extended selector scan (8-31) */
            printf("\n=== Extended Selector Scan (8-31) ===\n");
            for (int sel = 8; sel < MAX_SEL; sel++) {
                uint64_t s_out[4] = {0};
                uint32_t s_out_cnt = 4;
                uint8_t buf_out[4096] = {0};
                size_t buf_out_sz = sizeof(buf_out);

                kr = IOConnectCallMethod(conn, sel, NULL, 0, NULL, 0,
                    s_out, &s_out_cnt, buf_out, &buf_out_sz);

                if (kr != 0xe00002c2 && kr != 0xe0000001) {
                    printf("  sel %d → 0x%08x (%s)\n", sel, kr, err_name(kr));
                }
            }
        }

        IOServiceClose(conn);
        IOObjectRelease(service);
        instance++;
    }

    IOObjectRelease(iter);

    printf("\n=== Probe Complete (%d instances found) ===\n", instance);
    return 0;
}
