/*
 * aks_struct_probe.c — AppleKeyStore struct-aware selector probe
 *
 * Uses reversed struct formats from XNU sources to probe AKS selectors
 * with correctly-shaped input, targeting the ~70 selectors that return
 * BadArgument (reachable but need correct struct format).
 *
 * Historical selector map (XNU AppleKeyStore.h + content_protection_test.c):
 *   0  = initUserClient/getStatus (succeeds, no args)
 *   1  = getKeyBagInfo (succeeds, reads scalar as key ID)
 *   2  = KeyBagCreate
 *   3  = KeyBagCopyData (scalar=keybag_id, struct_out=0x8000)
 *   4  = KeyBagRelease (scalar=keybag_id)
 *   6  = KeyBagCreateWithData (struct_in=keybag_blob TLV)
 *   7  = getLockState (scalar=keybag_id)
 *   8  = LockDevice
 *   9  = UnlockDevice (struct_in=passcode)
 *   10 = KeyWrap (scalar=keybag_id+class, struct_in=key)
 *   11 = KeyUnwrap (scalar=keybag_id+class, struct_in=wrapped_key)
 *   12 = KeyBagUnlock (scalar=keybag_id, struct_in=passcode)
 *   13 = KeyBagLock (scalar=keybag_id)
 *   14 = KeyBagGetSystem (scalar_out=keybag_id)
 *   15 = KeyBagChangeSecret (scalar=keybag_id, struct=old+new)
 *   16 = getOSType/isReady (succeeds, no args)
 *   19 = OblitClassD (NotPermitted)
 *   20+ = Extended operations (identity, ref_key, etc.)
 *
 * Authorized security research tool for MacBook Neo (A18 Pro).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <IOKit/IOKitLib.h>

#define MAX_STRUCT_OUT 0x10000  /* 64KB max struct output */

static mach_timebase_info_data_t g_timebase;

static uint64_t ns_elapsed(uint64_t start, uint64_t end) {
    return (end - start) * g_timebase.numer / g_timebase.denom;
}

static io_connect_t open_aks(void) {
    CFMutableDictionaryRef match = IOServiceMatching("AppleKeyStore");
    if (!match) return 0;
    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    if (kr != KERN_SUCCESS) return 0;
    io_service_t service = IOIteratorNext(iter);
    IOObjectRelease(iter);
    if (!service) return 0;
    io_connect_t conn = 0;
    kr = IOServiceOpen(service, mach_task_self(), 0, &conn);
    IOObjectRelease(service);
    return (kr == KERN_SUCCESS) ? conn : 0;
}

static const char *ioreturn_name(kern_return_t kr) {
    switch (kr) {
        case 0x00000000: return "SUCCESS";
        case 0xe00002c1: return "NotPrivileged";
        case 0xe00002c2: return "BadArgument";
        case 0xe00002c6: return "BadMessageID";
        case 0xe00002c7: return "Unsupported";
        case 0xe00002e2: return "NotPermitted";
        case 0xe00002f0: return "NotFound";
        case 0xe00002be: return "NoResources";
        case 0xe00002bc: return "NoMemory";
        case 0xe00002bd: return "NoDevice";
        case 0xe00002cd: return "Aborted";
        default: return "Unknown";
    }
}

typedef struct {
    uint32_t sel;
    const char *name;
    uint32_t sc_in;     /* scalar input count */
    uint32_t sc_out;    /* scalar output count */
    size_t struct_in;   /* struct input size */
    size_t struct_out;  /* struct output size */
    const char *desc;
} probe_config_t;

static void probe_selector(io_connect_t conn, const probe_config_t *cfg,
                           uint64_t *scalars_in, void *struct_in_data) {
    uint64_t sout[16] = {0};
    uint32_t sout_cnt = cfg->sc_out ? cfg->sc_out : 16;
    uint8_t struct_out[MAX_STRUCT_OUT];
    size_t struct_out_size = cfg->struct_out ? cfg->struct_out : MAX_STRUCT_OUT;
    memset(struct_out, 0, sizeof(struct_out));

    uint64_t start = mach_absolute_time();
    kern_return_t kr = IOConnectCallMethod(conn, cfg->sel,
        scalars_in, cfg->sc_in,
        struct_in_data, cfg->struct_in,
        sout, &sout_cnt,
        struct_out, &struct_out_size);
    uint64_t end = mach_absolute_time();
    uint64_t us = ns_elapsed(start, end) / 1000;

    printf("  sel %3u [%-20s]: 0x%08x (%s) %llu us", cfg->sel, cfg->name, kr,
           ioreturn_name(kr), us);

    if (kr == 0) {
        /* Print scalar output */
        if (sout_cnt > 0) {
            printf(" sout=[");
            for (uint32_t i = 0; i < sout_cnt; i++) {
                printf("0x%llx", sout[i]);
                if (i + 1 < sout_cnt) printf(",");
            }
            printf("]");
        }
        /* Print struct output size and first bytes */
        if (struct_out_size > 0) {
            printf(" struct_out=%zu [", struct_out_size);
            for (size_t i = 0; i < struct_out_size && i < 16; i++)
                printf("%02x", struct_out[i]);
            if (struct_out_size > 16) printf("...");
            printf("]");
        }
    }
    printf(" | %s\n", cfg->desc);
}

/* Test group 1: Info selectors (should succeed) */
static void test_info_selectors(io_connect_t conn) {
    printf("=== Group 1: Info Selectors (expected: SUCCESS) ===\n");

    probe_config_t cfgs[] = {
        {0,  "initUserClient", 0, 1, 0, 0, "status query"},
        {1,  "getKeyBagInfo", 0, 1, 0, 0, "keybag info, no args"},
        {1,  "getKeyBagInfo+sc", 1, 1, 0, 0, "keybag info, scalar=0"},
        {16, "getOSType", 0, 1, 0, 0, "type/ready check"},
    };

    for (size_t i = 0; i < sizeof(cfgs)/sizeof(cfgs[0]); i++) {
        uint64_t scalars[1] = {0};
        probe_selector(conn, &cfgs[i], scalars, NULL);
    }
}

/* Test group 2: Keybag operations with scalar-only */
static void test_keybag_scalars(io_connect_t conn) {
    printf("\n=== Group 2: Keybag Operations (scalar-only) ===\n");

    /* Try getting system keybag ID first */
    probe_config_t get_sys = {14, "KeyBagGetSystem", 0, 1, 0, 0, "get system keybag ID"};
    uint64_t sys_id_scalars[1] = {0};
    probe_selector(conn, &get_sys, sys_id_scalars, NULL);

    /* Try lock state with keybag_id = 0, 1, 2 */
    for (uint64_t bag_id = 0; bag_id <= 2; bag_id++) {
        char desc[64];
        snprintf(desc, sizeof(desc), "lock state bag_id=%llu", bag_id);
        probe_config_t cfg = {7, "getLockState", 1, 1, 0, 0, desc};
        uint64_t scalars[1] = {bag_id};
        probe_selector(conn, &cfg, scalars, NULL);
    }

    /* KeyBagCopyData with bag_id = 0, 1, 2 */
    for (uint64_t bag_id = 0; bag_id <= 2; bag_id++) {
        char desc[64];
        snprintf(desc, sizeof(desc), "copy data bag_id=%llu", bag_id);
        probe_config_t cfg = {3, "KeyBagCopyData", 1, 0, 0, 0x8000, desc};
        uint64_t scalars[1] = {bag_id};
        probe_selector(conn, &cfg, scalars, NULL);
    }
}

/* Test group 3: Key operations with struct input */
static void test_key_operations(io_connect_t conn) {
    printf("\n=== Group 3: Key Operations (struct input) ===\n");

    /* aks_raw_key_t: uint32_t keybytecount + uint8_t keybytes[128] */
    struct {
        uint32_t keybytecount;
        uint8_t keybytes[128];
    } __attribute__((packed)) raw_key;

    /* Try KeyWrap (sel 10) with bag_id=0, class=4 (classD), 32-byte key */
    memset(&raw_key, 0, sizeof(raw_key));
    raw_key.keybytecount = 32;
    memset(raw_key.keybytes, 0x41, 32);

    {
        probe_config_t cfg = {10, "KeyWrap", 2, 0, sizeof(raw_key), 256, "wrap key bag=0 class=4"};
        uint64_t scalars[2] = {0, 4}; /* bag_id=0, class=D(4) */
        probe_selector(conn, &cfg, scalars, &raw_key);
    }

    /* Try KeyUnwrap (sel 11) */
    {
        probe_config_t cfg = {11, "KeyUnwrap", 2, 0, sizeof(raw_key), 256, "unwrap key bag=0 class=4"};
        uint64_t scalars[2] = {0, 4};
        probe_selector(conn, &cfg, scalars, &raw_key);
    }

    /* Try UnlockDevice (sel 9) with empty passcode */
    {
        uint8_t empty_passcode[8] = {0};
        probe_config_t cfg = {9, "UnlockDevice", 0, 0, sizeof(empty_passcode), 0, "unlock with empty"};
        uint64_t scalars[1] = {0};
        probe_selector(conn, &cfg, scalars, empty_passcode);
    }

    /* Try ChangeSecret (sel 15): struct = version(4) + old_len(4) + old + new_len(4) + new */
    {
        struct {
            uint32_t version;
            uint32_t old_len;
            uint32_t new_len;
        } __attribute__((packed)) change_secret = {2, 0, 0};
        probe_config_t cfg = {15, "ChangeSecret", 1, 0, sizeof(change_secret), 0, "change empty→empty"};
        uint64_t scalars[1] = {0}; /* bag_id=0 */
        probe_selector(conn, &cfg, scalars, &change_secret);
    }
}

/* Test group 4: Extended selectors (20-70) with various struct sizes */
static void test_extended_selectors(io_connect_t conn) {
    printf("\n=== Group 4: Extended Selectors (20-70) ===\n");

    /* Systematic sweep: try each selector with:
     * (a) no args
     * (b) 1 scalar + empty struct
     * (c) 2 scalars + 132-byte struct (aks_raw_key_t size)
     */

    uint8_t struct_buf[256];
    memset(struct_buf, 0, sizeof(struct_buf));

    /* First pass: identify which selectors are reachable (not BadMessageID) */
    printf("  --- Pass 1: No-args scan (identifying reachable selectors) ---\n");
    int reachable[201];
    memset(reachable, 0, sizeof(reachable));

    for (uint32_t sel = 20; sel <= 70; sel++) {
        uint64_t sout[16] = {0};
        uint32_t sout_cnt = 16;
        uint8_t sout_buf[4096];
        size_t sout_size = 4096;

        kern_return_t kr = IOConnectCallMethod(conn, sel,
            NULL, 0, NULL, 0,
            sout, &sout_cnt, sout_buf, &sout_size);

        if (kr != (kern_return_t)0xe00002c6) { /* Not BadMessageID = reachable */
            reachable[sel] = 1;
            printf("  sel %3u: 0x%08x (%s)\n", sel, kr, ioreturn_name(kr));
        }
    }

    /* Second pass: try struct input on BadArgument selectors */
    printf("\n  --- Pass 2: Struct input on BadArgument selectors ---\n");

    struct {
        uint32_t sc_count;
        size_t struct_size;
        const char *desc;
    } input_shapes[] = {
        {1, 0, "1 scalar"},
        {2, 0, "2 scalars"},
        {1, 132, "1 scalar + 132B struct"},
        {2, 132, "2 scalars + 132B struct"},
        {1, 256, "1 scalar + 256B struct"},
        {2, 256, "2 scalars + 256B struct"},
        {0, 132, "132B struct only"},
        {0, 256, "256B struct only"},
    };

    for (uint32_t sel = 20; sel <= 70; sel++) {
        if (!reachable[sel]) continue;

        /* Check if it's BadArgument (potentially needs correct struct) */
        kern_return_t base_kr;
        {
            uint64_t sout[16]; uint32_t sout_cnt = 16;
            uint8_t sb[4096]; size_t sb_size = 4096;
            base_kr = IOConnectCallMethod(conn, sel, NULL, 0, NULL, 0,
                sout, &sout_cnt, sb, &sb_size);
        }

        if (base_kr != (kern_return_t)0xe00002c2) continue; /* Only test BadArg sels */

        int found_different = 0;
        for (size_t s = 0; s < sizeof(input_shapes)/sizeof(input_shapes[0]); s++) {
            uint64_t scalars[2] = {0, 0};
            uint64_t sout[16]; uint32_t sout_cnt = 16;
            uint8_t sb[4096]; size_t sb_size = 4096;

            kern_return_t kr = IOConnectCallMethod(conn, sel,
                scalars, input_shapes[s].sc_count,
                struct_buf, input_shapes[s].struct_size,
                sout, &sout_cnt, sb, &sb_size);

            if (kr != base_kr) {
                printf("  sel %3u + %-25s: 0x%08x (%s) ← DIFFERENT!\n",
                       sel, input_shapes[s].desc, kr, ioreturn_name(kr));
                found_different = 1;
            }
        }

        if (!found_different) {
            printf("  sel %3u: all shapes → BadArgument (uniform)\n", sel);
        }
    }
}

/* Test group 5: High selectors (70-200) quick scan */
static void test_high_selectors(io_connect_t conn) {
    printf("\n=== Group 5: High Selectors (71-200) Quick Scan ===\n");

    int count_badarg = 0, count_notpriv = 0, count_other = 0;

    for (uint32_t sel = 71; sel <= 200; sel++) {
        uint64_t sout[16]; uint32_t sout_cnt = 16;
        uint8_t sb[4096]; size_t sb_size = 4096;

        kern_return_t kr = IOConnectCallMethod(conn, sel,
            NULL, 0, NULL, 0,
            sout, &sout_cnt, sb, &sb_size);

        if (kr == (kern_return_t)0xe00002c2) count_badarg++;
        else if (kr == (kern_return_t)0xe00002c1) count_notpriv++;
        else {
            printf("  sel %3u: 0x%08x (%s)\n", sel, kr, ioreturn_name(kr));
            count_other++;
        }
    }

    printf("  Summary (71-200): %d BadArg, %d NotPriv, %d other\n",
           count_badarg, count_notpriv, count_other);

    /* Test the BadArg ones with struct input */
    printf("\n  --- Struct input on high BadArg selectors ---\n");

    uint8_t struct_buf[256];
    memset(struct_buf, 0, sizeof(struct_buf));
    int diff_count = 0;

    for (uint32_t sel = 71; sel <= 200; sel++) {
        uint64_t sout[16]; uint32_t sout_cnt = 16;
        uint8_t sb[4096]; size_t sb_size = 4096;

        kern_return_t base_kr = IOConnectCallMethod(conn, sel,
            NULL, 0, NULL, 0,
            sout, &sout_cnt, sb, &sb_size);

        if (base_kr != (kern_return_t)0xe00002c2) continue;

        /* Try with 2 scalars + 256B struct */
        uint64_t scalars[2] = {0, 0};
        sout_cnt = 16; sb_size = 4096;
        kern_return_t kr = IOConnectCallMethod(conn, sel,
            scalars, 2, struct_buf, 256,
            sout, &sout_cnt, sb, &sb_size);

        if (kr != base_kr) {
            printf("  sel %3u + 2sc+256B: 0x%08x (%s) ← DIFFERENT!\n",
                   sel, kr, ioreturn_name(kr));
            diff_count++;
        }
    }

    if (diff_count == 0)
        printf("  No high selectors changed behavior with struct input\n");
}

int main(void) {
    mach_timebase_info(&g_timebase);

    printf("=== AppleKeyStore Struct-Aware Probe ===\n");
    printf("PID: %d, UID: %d\n\n", getpid(), getuid());

    io_connect_t conn = open_aks();
    if (!conn) {
        printf("FATAL: Cannot open AppleKeyStore\n");
        return 1;
    }
    printf("Opened AppleKeyStore connection: 0x%x\n\n", conn);

    test_info_selectors(conn);
    test_keybag_scalars(conn);
    test_key_operations(conn);
    test_extended_selectors(conn);
    test_high_selectors(conn);

    IOServiceClose(conn);
    printf("\n=== Done ===\n");
    return 0;
}
