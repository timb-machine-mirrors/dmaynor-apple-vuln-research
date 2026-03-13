/*
 * wifi_apple80211_probe.c — WiFi IOCTL probe via Apple80211 private framework
 *
 * Since IOServiceOpen on IOUserNetworkWLAN returns kIOReturnError,
 * we use the Apple80211 private framework which opens the UserClient
 * through its own authorization path.
 *
 * Key functions (from Apple80211/IO80211 framework):
 *   Apple80211Open(apple80211ref *)
 *   Apple80211BindToInterface(ref, ifname)
 *   Apple80211Get(ref, ioctl_type, ioctl_num, buf, buf_len)
 *   Apple80211Set(ref, ioctl_type, ioctl_num, buf, buf_len)
 *   Apple80211Close(ref)
 *
 * Authorized security research — MacBook Neo (A18 Pro).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <dlfcn.h>
#include <time.h>

/* Apple80211 opaque handle type */
typedef void* Apple80211Ref;

/* Function pointer types for private API */
typedef int (*Apple80211Open_t)(Apple80211Ref *ref);
typedef int (*Apple80211Close_t)(Apple80211Ref ref);
typedef int (*Apple80211BindToInterface_t)(Apple80211Ref ref, const char *ifname);
typedef int (*Apple80211Get_t)(Apple80211Ref ref, int type, int ioctl_num,
                                void *data, int *data_len);
typedef int (*Apple80211Set_t)(Apple80211Ref ref, int type, int ioctl_num,
                                void *data, int data_len);
typedef int (*Apple80211GetIfListCopy_t)(Apple80211Ref ref, void **list);

/* Known APPLE80211 IOCTL numbers (from reverse engineering) */
/* These are well-known IOCTLs documented in various open-source headers */
#define APPLE80211_IOC_CARD_CAPABILITIES      12
#define APPLE80211_IOC_STATE                   13
#define APPLE80211_IOC_PHY_MODE                14
#define APPLE80211_IOC_OP_MODE                 15
#define APPLE80211_IOC_RSSI                    16
#define APPLE80211_IOC_NOISE                   17
#define APPLE80211_IOC_INT_MIT                 18
#define APPLE80211_IOC_RATE                    20
#define APPLE80211_IOC_STATUS_DEV_NAME         21
#define APPLE80211_IOC_SSID                    1
#define APPLE80211_IOC_AUTH_TYPE               2
#define APPLE80211_IOC_CIPHER_KEY              3
#define APPLE80211_IOC_CHANNEL                 4
#define APPLE80211_IOC_POWERSAVE               5
#define APPLE80211_IOC_PROTMODE                 6
#define APPLE80211_IOC_TXPOWER                  7
#define APPLE80211_IOC_RATE_SET                 8
#define APPLE80211_IOC_LOCALE                   28
#define APPLE80211_IOC_DEAUTH                   22
#define APPLE80211_IOC_SCAN_REQ                 30
#define APPLE80211_IOC_SCAN_RESULT              31
#define APPLE80211_IOC_ASSOCIATION_STATUS        50
#define APPLE80211_IOC_COUNTRY_CODE             51
#define APPLE80211_IOC_POWER                     19
#define APPLE80211_IOC_MCS_INDEX                57
#define APPLE80211_IOC_DRIVER_VERSION           43
#define APPLE80211_IOC_HARDWARE_VERSION         44
#define APPLE80211_IOC_BSSID                    9
#define APPLE80211_IOC_TX_ANTENNA               37
#define APPLE80211_IOC_ANTENNA_DIVERSITY        39
#define APPLE80211_IOC_ROM                      46
#define APPLE80211_IOC_MONITOR_MODE             110
#define APPLE80211_IOC_TX_ACTION_FRAME          300
#define APPLE80211_IOC_ACTION_FRAME_PARAMS      301
#define APPLE80211_IOC_NAN_VENDOR_SPECIFIC_ATTR 500  /* estimated */
#define APPLE80211_IOC_DEBUG_CMD                400  /* estimated */

/* IOCTL type: GET=0, SET=1 */
#define APPLE80211_GET 0
#define APPLE80211_SET 1

static Apple80211Open_t pApple80211Open;
static Apple80211Close_t pApple80211Close;
static Apple80211BindToInterface_t pApple80211BindToInterface;
static Apple80211Get_t pApple80211Get;
static Apple80211Set_t pApple80211Set;
static Apple80211GetIfListCopy_t pApple80211GetIfListCopy;

static bool load_framework(void) {
    void *handle = dlopen("/System/Library/PrivateFrameworks/Apple80211.framework/Apple80211",
                          RTLD_NOW);
    if (!handle) {
        /* Try IO80211 instead */
        handle = dlopen("/System/Library/PrivateFrameworks/IO80211.framework/IO80211",
                       RTLD_NOW);
    }
    if (!handle) {
        fprintf(stderr, "Cannot load Apple80211 framework: %s\n", dlerror());
        return false;
    }

    pApple80211Open = dlsym(handle, "Apple80211Open");
    pApple80211Close = dlsym(handle, "Apple80211Close");
    pApple80211BindToInterface = dlsym(handle, "Apple80211BindToInterface");
    pApple80211Get = dlsym(handle, "Apple80211Get");
    pApple80211Set = dlsym(handle, "Apple80211Set");
    pApple80211GetIfListCopy = dlsym(handle, "Apple80211GetIfListCopy");

    if (!pApple80211Open || !pApple80211Close || !pApple80211BindToInterface ||
        !pApple80211Get || !pApple80211Set) {
        fprintf(stderr, "Missing required Apple80211 symbols\n");
        return false;
    }

    printf("Apple80211 framework loaded\n");
    printf("  Open:  %p\n", pApple80211Open);
    printf("  Close: %p\n", pApple80211Close);
    printf("  Bind:  %p\n", pApple80211BindToInterface);
    printf("  Get:   %p\n", pApple80211Get);
    printf("  Set:   %p\n", pApple80211Set);
    return true;
}

/* ================================================================
 * Open and bind to WiFi interface
 * ================================================================ */
static Apple80211Ref open_wifi(const char *ifname) {
    Apple80211Ref ref = NULL;
    int err = pApple80211Open(&ref);
    if (err != 0) {
        printf("Apple80211Open failed: %d\n", err);
        return NULL;
    }

    err = pApple80211BindToInterface(ref, ifname);
    if (err != 0) {
        printf("Apple80211BindToInterface(%s) failed: %d\n", ifname, err);
        pApple80211Close(ref);
        return NULL;
    }

    printf("Bound to %s\n\n", ifname);
    return ref;
}

/* ================================================================
 * GET IOCTL with timing
 * ================================================================ */
typedef struct {
    int err;
    double elapsed_us;
    int data_len;
} ioctl_result_t;

static ioctl_result_t do_get(Apple80211Ref ref, int ioctl_num, void *buf, int buf_len) {
    ioctl_result_t result;
    result.data_len = buf_len;
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    result.err = pApple80211Get(ref, APPLE80211_GET, ioctl_num, buf, &result.data_len);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    result.elapsed_us = (t1.tv_sec - t0.tv_sec) * 1e6 +
                        (t1.tv_nsec - t0.tv_nsec) / 1e3;
    return result;
}

/* ================================================================
 * Scan all GET IOCTLs
 * ================================================================ */
static void scan_get_ioctls(Apple80211Ref ref, int max_ioctl) {
    printf("=== GET IOCTL Scan (0-%d) ===\n\n", max_ioctl);

    int success = 0, denied = 0, error = 0;

    for (int ioctl = 0; ioctl <= max_ioctl; ioctl++) {
        uint8_t buf[8192];
        memset(buf, 0, sizeof(buf));
        ioctl_result_t r = do_get(ref, ioctl, buf, sizeof(buf));

        if (r.err == 0) {
            success++;
            /* Check for non-zero data */
            bool has_data = false;
            for (int j = 0; j < r.data_len; j++) {
                if (buf[j] != 0) { has_data = true; break; }
            }
            printf("IOCTL %-4d: SUCCESS (%d bytes)", ioctl, r.data_len);
            if (has_data && r.data_len > 0) {
                printf("  ");
                for (int j = 0; j < r.data_len && j < 32; j++)
                    printf("%02x", buf[j]);
                if (r.data_len > 32) printf("...");
            }
            printf("  (%.0fus)\n", r.elapsed_us);
        } else if (r.err == -1 || r.err == 1) {
            /* Common errors: -1 = not supported, 1 = permission denied */
            if (r.err == 1) denied++;
            else error++;
        } else {
            error++;
            /* Only print unusual errors */
            if (r.err != -1 && r.err != -2 && r.err != -6) {
                printf("IOCTL %-4d: err=%d (%.0fus)\n", ioctl, r.err, r.elapsed_us);
            }
        }
    }

    printf("\n--- Summary ---\n");
    printf("SUCCESS: %d\n", success);
    printf("Denied:  %d\n", denied);
    printf("Error:   %d\n", error);
    printf("Total:   %d scanned\n", max_ioctl + 1);
}

/* ================================================================
 * Test specific high-value IOCTLs
 * ================================================================ */
static void test_specific_ioctls(Apple80211Ref ref) {
    printf("\n=== Specific IOCTL Tests ===\n\n");

    struct {
        int ioctl;
        const char *name;
    } tests[] = {
        {APPLE80211_IOC_SSID,              "SSID"},
        {APPLE80211_IOC_BSSID,             "BSSID"},
        {APPLE80211_IOC_CHANNEL,           "CHANNEL"},
        {APPLE80211_IOC_TXPOWER,           "TXPOWER"},
        {APPLE80211_IOC_RATE,              "RATE"},
        {APPLE80211_IOC_RSSI,              "RSSI"},
        {APPLE80211_IOC_NOISE,             "NOISE"},
        {APPLE80211_IOC_STATE,             "STATE"},
        {APPLE80211_IOC_OP_MODE,           "OP_MODE"},
        {APPLE80211_IOC_PHY_MODE,          "PHY_MODE"},
        {APPLE80211_IOC_POWER,             "POWER"},
        {APPLE80211_IOC_COUNTRY_CODE,      "COUNTRY_CODE"},
        {APPLE80211_IOC_DRIVER_VERSION,    "DRIVER_VERSION"},
        {APPLE80211_IOC_HARDWARE_VERSION,  "HARDWARE_VERSION"},
        {APPLE80211_IOC_CARD_CAPABILITIES, "CARD_CAPABILITIES"},
        {APPLE80211_IOC_LOCALE,            "LOCALE"},
        {APPLE80211_IOC_MCS_INDEX,         "MCS_INDEX"},
        {APPLE80211_IOC_TX_ANTENNA,        "TX_ANTENNA"},
        {APPLE80211_IOC_ROM,               "ROM"},
        {APPLE80211_IOC_MONITOR_MODE,      "MONITOR_MODE"},
        {APPLE80211_IOC_ASSOCIATION_STATUS, "ASSOC_STATUS"},
        {0, NULL}
    };

    for (int i = 0; tests[i].name; i++) {
        uint8_t buf[4096];
        memset(buf, 0, sizeof(buf));
        ioctl_result_t r = do_get(ref, tests[i].ioctl, buf, sizeof(buf));

        printf("%-20s (IOCTL %3d): ", tests[i].name, tests[i].ioctl);
        if (r.err == 0) {
            printf("SUCCESS (%d bytes)", r.data_len);
            if (r.data_len > 0) {
                printf(" = ");
                /* Try printing as string first */
                bool is_printable = true;
                for (int j = 0; j < r.data_len && j < 64; j++) {
                    if (buf[j] != 0 && (buf[j] < 0x20 || buf[j] > 0x7e)) {
                        is_printable = false;
                        break;
                    }
                }
                if (is_printable && buf[0] != 0) {
                    printf("\"%.*s\"", r.data_len > 64 ? 64 : r.data_len, buf);
                } else {
                    for (int j = 0; j < r.data_len && j < 24; j++)
                        printf("%02x", buf[j]);
                    if (r.data_len > 24) printf("...");
                }
            }
        } else {
            printf("err=%d", r.err);
        }
        printf("\n");
    }
}

/* ================================================================
 * Test monitor mode
 * ================================================================ */
static void test_monitor_mode(Apple80211Ref ref) {
    printf("\n=== Monitor Mode Test ===\n\n");

    /* GET current monitor mode status */
    uint8_t buf[256];
    memset(buf, 0, sizeof(buf));
    ioctl_result_t r = do_get(ref, APPLE80211_IOC_MONITOR_MODE, buf, sizeof(buf));
    printf("GET monitor_mode (IOCTL %d): err=%d, %d bytes\n",
           APPLE80211_IOC_MONITOR_MODE, r.err, r.data_len);
    if (r.err == 0) {
        printf("  Data: ");
        for (int j = 0; j < r.data_len && j < 16; j++)
            printf("%02x ", buf[j]);
        printf("\n");
        printf("  Monitor mode current state: %s\n",
               buf[0] ? "ENABLED" : "DISABLED");
    }

    /* Try SET monitor mode = 1 (ENABLE) */
    printf("\nAttempting to SET monitor_mode = 1...\n");
    uint32_t enable = 1;
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    int err = pApple80211Set(ref, APPLE80211_SET, APPLE80211_IOC_MONITOR_MODE,
                              &enable, sizeof(enable));
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double elapsed = (t1.tv_sec - t0.tv_sec) * 1e6 + (t1.tv_nsec - t0.tv_nsec) / 1e3;
    printf("SET monitor_mode=1: err=%d (%.0fus)\n", err, elapsed);

    if (err == 0) {
        printf("*** MONITOR MODE ENABLED FROM UNPRIVILEGED PROCESS ***\n");

        /* Read back to confirm */
        memset(buf, 0, sizeof(buf));
        r = do_get(ref, APPLE80211_IOC_MONITOR_MODE, buf, sizeof(buf));
        printf("  Readback: err=%d, monitor=%d\n", r.err, buf[0]);

        /* Disable it immediately */
        uint32_t disable = 0;
        pApple80211Set(ref, APPLE80211_SET, APPLE80211_IOC_MONITOR_MODE,
                        &disable, sizeof(disable));
        printf("  Monitor mode disabled\n");
    }
}

/* ================================================================
 * Test debug commands
 * ================================================================ */
static void test_debug_cmds(Apple80211Ref ref) {
    printf("\n=== Debug Command Test ===\n\n");

    /* Try a range of IOCTLs in the debug command area (300-500) */
    printf("Scanning debug/advanced IOCTL range 300-500...\n\n");
    for (int ioctl = 300; ioctl <= 500; ioctl++) {
        uint8_t buf[4096];
        memset(buf, 0, sizeof(buf));
        ioctl_result_t r = do_get(ref, ioctl, buf, sizeof(buf));
        if (r.err == 0) {
            printf("IOCTL %-4d: SUCCESS (%d bytes)", ioctl, r.data_len);
            if (r.data_len > 0) {
                printf("  ");
                for (int j = 0; j < r.data_len && j < 16; j++)
                    printf("%02x", buf[j]);
            }
            printf("\n");
        }
    }
}

/* ================================================================
 * MAIN
 * ================================================================ */
int main(int argc, char *argv[]) {
    printf("MT7932 WiFi Apple80211 Probe\n");
    printf("Target: MacBook Neo (A18 Pro), macOS 26 Tahoe\n");
    printf("=================================================\n\n");

    if (argc < 2) {
        printf("Usage: %s <command> [interface]\n", argv[0]);
        printf("  --info           Get specific WiFi info IOCTLs\n");
        printf("  --scan-get       Scan all GET IOCTLs (0-511)\n");
        printf("  --monitor        Test monitor mode enable\n");
        printf("  --debug          Test debug command IOCTLs (300-500)\n");
        printf("  --all            Run all tests\n");
        printf("\nDefault interface: en0\n");
        return 1;
    }

    if (!load_framework()) return 1;

    const char *ifname = "en0";
    /* Check for interface arg */
    for (int i = 1; i < argc; i++) {
        if (strncmp(argv[i], "--iface=", 8) == 0) ifname = argv[i] + 8;
    }

    Apple80211Ref ref = open_wifi(ifname);
    if (!ref) return 1;

    bool do_info = false, do_scan = false, do_monitor = false, do_debug = false;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--info") == 0) do_info = true;
        else if (strcmp(argv[i], "--scan-get") == 0) do_scan = true;
        else if (strcmp(argv[i], "--monitor") == 0) do_monitor = true;
        else if (strcmp(argv[i], "--debug") == 0) do_debug = true;
        else if (strcmp(argv[i], "--all") == 0) {
            do_info = do_scan = do_monitor = do_debug = true;
        }
    }

    if (do_info) test_specific_ioctls(ref);
    if (do_scan) scan_get_ioctls(ref, 511);
    if (do_monitor) test_monitor_mode(ref);
    if (do_debug) test_debug_cmds(ref);

    pApple80211Close(ref);
    printf("\n=== Probe Complete ===\n");
    return 0;
}
