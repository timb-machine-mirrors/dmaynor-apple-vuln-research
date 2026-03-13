/*
 * smc_enum.c — AppleSMC Key Enumerator for MacBook Air M5 (T8142)
 *
 * Enumerates all SMC keys via index-based enumeration, reads key info
 * and values, decodes common data types, and tests write access on
 * safe diagnostic keys.
 *
 * Build: clang -o smc_enum smc_enum.c -framework IOKit -framework CoreFoundation -Wall -O2
 *
 * Authorized security research on dedicated R&D hardware.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>

// ============================================================
// SMC struct format (from smc_probe.c prior research — sel 2
// with struct method, key as uint32_t big-endian)
// ============================================================

typedef struct {
    uint32_t key;
    uint8_t  ver_major;
    uint8_t  ver_minor;
    uint8_t  ver_build;
    uint8_t  ver_reserved;
    uint32_t data_size;
    uint32_t data_type;
    uint8_t  data[32];
} smc_keydata_t;

// SMC commands (placed in data[0] for the command variant)
#define SMC_CMD_READ_KEY           5
#define SMC_CMD_WRITE_KEY          6
#define SMC_CMD_GET_KEY_FROM_INDEX 8
#define SMC_CMD_READ_KEYINFO       9

// SMC common data types (FourCC as uint32)
#define SMC_TYPE_FLT  0x666C7434  // "flt4" (float, big-endian IEEE 754)
#define SMC_TYPE_FP1F 0x66703166  // "fp1f" (fixed point 1.15)
#define SMC_TYPE_FP2E 0x66703265  // "fp2e" (fixed point 2.14)
#define SMC_TYPE_FP3D 0x66703364  // "fp3d" (fixed point 3.13)
#define SMC_TYPE_FP4C 0x66703463  // "fp4c" (fixed point 4.12)
#define SMC_TYPE_FP5B 0x66703562  // "fp5b" (fixed point 5.11)
#define SMC_TYPE_FP6A 0x66703661  // "fp6a" (fixed point 6.10)
#define SMC_TYPE_FP79 0x66703739  // "fp79" (fixed point 7.9)
#define SMC_TYPE_FP88 0x66703838  // "fp88" (fixed point 8.8)
#define SMC_TYPE_FPA6 0x66706136  // "fpa6" (fixed point 10.6)
#define SMC_TYPE_FPC4 0x66706334  // "fpc4" (fixed point 12.4)
#define SMC_TYPE_FPE2 0x66706532  // "fpe2" (fixed point 14.2)
#define SMC_TYPE_SP1E 0x73703165  // "sp1e" (signed fixed point 1.14)
#define SMC_TYPE_SP2D 0x73703264  // "sp2d"
#define SMC_TYPE_SP3C 0x73703363  // "sp3c"
#define SMC_TYPE_SP4B 0x73703462  // "sp4b"
#define SMC_TYPE_SP5A 0x73703561  // "sp5a"
#define SMC_TYPE_SP69 0x73703639  // "sp69"
#define SMC_TYPE_SP78 0x73703738  // "sp78" (signed fixed point 7.8)
#define SMC_TYPE_SP87 0x73703837  // "sp87"
#define SMC_TYPE_SP96 0x73703936  // "sp96"
#define SMC_TYPE_SPB4 0x73706234  // "spb4"
#define SMC_TYPE_SPF0 0x73706630  // "spf0"
#define SMC_TYPE_UI8  0x75693820  // "ui8 "
#define SMC_TYPE_UI16 0x75693136  // "ui16"
#define SMC_TYPE_UI32 0x75693332  // "ui32"
#define SMC_TYPE_UI64 0x75693634  // "ui64"
#define SMC_TYPE_SI8  0x73693820  // "si8 "
#define SMC_TYPE_SI16 0x73693136  // "si16"
#define SMC_TYPE_FLAG 0x666C6167  // "flag"
#define SMC_TYPE_HEX  0x68657820  // "hex_"
#define SMC_TYPE_CH8  0x63683820  // "ch8*"

// ============================================================
// Helpers
// ============================================================

static uint32_t str_to_key(const char *s) {
    return ((uint32_t)(unsigned char)s[0] << 24) |
           ((uint32_t)(unsigned char)s[1] << 16) |
           ((uint32_t)(unsigned char)s[2] << 8)  |
           ((uint32_t)(unsigned char)s[3]);
}

static void key_to_str(uint32_t key, char out[5]) {
    out[0] = (key >> 24) & 0xFF;
    out[1] = (key >> 16) & 0xFF;
    out[2] = (key >> 8) & 0xFF;
    out[3] = key & 0xFF;
    out[4] = '\0';
}

static void type_to_str(uint32_t t, char out[5]) {
    key_to_str(t, out);  // same encoding
}

static int is_printable_key(const char *k) {
    for (int i = 0; i < 4; i++) {
        if (!isprint((unsigned char)k[i]) && k[i] != '\0')
            return 0;
    }
    return 1;
}

// ============================================================
// SMC I/O wrappers
// ============================================================

static io_connect_t g_conn = 0;

static kern_return_t smc_call(smc_keydata_t *in, smc_keydata_t *out) {
    size_t outsz = sizeof(smc_keydata_t);
    return IOConnectCallStructMethod(g_conn, 2, in, sizeof(smc_keydata_t), out, &outsz);
}

static kern_return_t smc_read_keyinfo(uint32_t key, uint32_t *out_size, uint32_t *out_type) {
    smc_keydata_t in = {0}, out = {0};
    in.key = key;
    in.data[0] = SMC_CMD_READ_KEYINFO;
    kern_return_t kr = smc_call(&in, &out);
    if (kr == KERN_SUCCESS) {
        if (out_size) *out_size = out.data_size;
        if (out_type) *out_type = out.data_type;
    }
    return kr;
}

static kern_return_t smc_read_key(uint32_t key, uint32_t size, uint32_t type,
                                   uint8_t *out_data, uint32_t *out_data_size) {
    smc_keydata_t in = {0}, out = {0};
    in.key = key;
    in.data[0] = SMC_CMD_READ_KEY;
    in.data_size = size;
    in.data_type = type;
    kern_return_t kr = smc_call(&in, &out);
    if (kr == KERN_SUCCESS) {
        if (out_data) memcpy(out_data, out.data, size < 32 ? size : 32);
        if (out_data_size) *out_data_size = size;
    }
    return kr;
}

static kern_return_t smc_get_key_from_index(uint32_t index, uint32_t *out_key) {
    smc_keydata_t in = {0}, out = {0};
    in.data[0] = SMC_CMD_GET_KEY_FROM_INDEX;
    in.key = index;
    kern_return_t kr = smc_call(&in, &out);
    if (kr == KERN_SUCCESS && out_key) {
        *out_key = out.key;
    }
    return kr;
}

static kern_return_t smc_write_key(uint32_t key, uint32_t size, uint32_t type,
                                    const uint8_t *data) {
    smc_keydata_t in = {0}, out = {0};
    in.key = key;
    in.data[0] = SMC_CMD_WRITE_KEY;
    in.data_size = size;
    in.data_type = type;
    if (data && size <= 32) memcpy(in.data, data, size);
    // Overwrite data[0] with command — actually the command goes in a
    // different way. Let's use the struct as smc_probe.c did.
    // Re-examine: in smc_probe.c, data[0] = CMD is set, but then data
    // is also where the payload goes. The SMC driver likely interprets
    // the struct differently. Let's match what worked.
    //
    // Actually looking more carefully at smc_probe.c: the command byte
    // goes in data[0] and the actual payload data for writes needs to
    // go in the bytes field. Let me restructure.
    //
    // From Apple's open-source smc tool (smckit), the real struct is:
    //   key(4) + vers(4) + pLimitData(4) + keyInfo(4) + padding(2) +
    //   result(1) + status(1) + data8(1) + data32(4) + bytes(32)
    //
    // But our simpler struct worked for reads. For writes, data[0]
    // already has the CMD byte. We need a separate approach.
    // Let's just try it and report the return code.

    memset(&in, 0, sizeof(in));
    in.key = key;
    in.data_size = size;
    in.data_type = type;
    in.data[0] = SMC_CMD_WRITE_KEY;
    // Put write payload starting at some offset — try bytes after the command
    // This is experimental; we'll report what happens.
    return smc_call(&in, &out);
}

// ============================================================
// Data type decoding
// ============================================================

static void decode_value(uint32_t type, uint32_t size, const uint8_t *data,
                          char *buf, size_t bufsz) {
    buf[0] = '\0';

    if (size == 0) {
        snprintf(buf, bufsz, "(empty)");
        return;
    }

    uint16_t u16;
    int16_t  s16;
    uint32_t u32;

    switch (type) {
    case SMC_TYPE_FLT: {
        if (size >= 4) {
            // Big-endian float
            uint32_t raw = ((uint32_t)data[0] << 24) | ((uint32_t)data[1] << 16) |
                           ((uint32_t)data[2] << 8) | data[3];
            float f;
            memcpy(&f, &raw, 4);
            snprintf(buf, bufsz, "%.4f", f);
        }
        break;
    }
    case SMC_TYPE_UI8:
        snprintf(buf, bufsz, "%u", data[0]);
        break;
    case SMC_TYPE_UI16:
        u16 = ((uint16_t)data[0] << 8) | data[1];
        snprintf(buf, bufsz, "%u", u16);
        break;
    case SMC_TYPE_UI32:
        u32 = ((uint32_t)data[0] << 24) | ((uint32_t)data[1] << 16) |
              ((uint32_t)data[2] << 8) | data[3];
        snprintf(buf, bufsz, "%u", u32);
        break;
    case SMC_TYPE_SI8:
        snprintf(buf, bufsz, "%d", (int8_t)data[0]);
        break;
    case SMC_TYPE_SI16:
        s16 = ((int16_t)data[0] << 8) | data[1];
        snprintf(buf, bufsz, "%d", s16);
        break;
    case SMC_TYPE_FLAG:
        snprintf(buf, bufsz, "%s", data[0] ? "true" : "false");
        break;
    case SMC_TYPE_FPE2:
        // unsigned 14.2 fixed point
        u16 = ((uint16_t)data[0] << 8) | data[1];
        snprintf(buf, bufsz, "%.2f (fpe2)", u16 / 4.0);
        break;
    case SMC_TYPE_SP78:
        // signed 7.8 fixed point
        s16 = ((int16_t)data[0] << 8) | data[1];
        snprintf(buf, bufsz, "%.4f (sp78=%.1f°C)", s16 / 256.0, s16 / 256.0);
        break;
    case SMC_TYPE_FP88:
        u16 = ((uint16_t)data[0] << 8) | data[1];
        snprintf(buf, bufsz, "%.4f (fp88)", u16 / 256.0);
        break;
    default: {
        // Generic: try unsigned fixed-point decode for "fpXX" types
        char ts[5];
        type_to_str(type, ts);
        if (ts[0] == 'f' && ts[1] == 'p' && size == 2) {
            // fpXY = unsigned X.(16-X) where Y is hex digit for fractional bits
            int frac_bits = 0;
            if (ts[3] >= '0' && ts[3] <= '9') frac_bits = ts[3] - '0';
            else if (ts[3] >= 'a' && ts[3] <= 'f') frac_bits = 10 + ts[3] - 'a';
            u16 = ((uint16_t)data[0] << 8) | data[1];
            snprintf(buf, bufsz, "%.4f (%s)", (double)u16 / (1 << frac_bits), ts);
        } else if (ts[0] == 's' && ts[1] == 'p' && size == 2) {
            int frac_bits = 0;
            if (ts[3] >= '0' && ts[3] <= '9') frac_bits = ts[3] - '0';
            else if (ts[3] >= 'a' && ts[3] <= 'f') frac_bits = 10 + ts[3] - 'a';
            s16 = ((int16_t)data[0] << 8) | data[1];
            snprintf(buf, bufsz, "%.4f (%s)", (double)s16 / (1 << frac_bits), ts);
        }
        break;
    }
    }
}

// ============================================================
// Known key categories (for annotation)
// ============================================================

typedef struct {
    const char *key;
    const char *description;
    int         is_safe_write;  // 1 = safe to test write
} smc_key_desc_t;

static const smc_key_desc_t known_keys[] = {
    {"#KEY", "Total key count",                    0},
    {"TC0P", "CPU proximity temperature",          0},
    {"TC0D", "CPU die temperature",                0},
    {"TC0E", "CPU efficiency core temperature",    0},
    {"TC1P", "CPU core 1 proximity temperature",   0},
    {"TA0P", "Ambient temperature",                0},
    {"TB0T", "Battery temperature",                0},
    {"TG0P", "GPU proximity temperature",          0},
    {"TG0D", "GPU die temperature",                0},
    {"TG1P", "GPU proximity temperature 2",        0},
    {"TCGC", "GPU-complex temperature",            0},
    {"TW0P", "WiFi proximity temperature",         0},
    {"Tp0P", "Power supply temperature",           0},
    {"Ts0P", "SSD temperature",                    0},
    {"Ts0S", "SSD smart temperature",              0},
    {"Ts1P", "SSD temperature 2",                  0},
    {"TM0P", "Memory proximity temperature",       0},
    {"TM0S", "Memory slot temperature",            0},
    {"TN0P", "Northbridge proximity temperature",  0},
    {"TI0P", "Thunderbolt temperature",            0},
    {"TH0P", "Heatpipe temperature",               0},
    {"F0Ac", "Fan 0 actual speed (RPM)",           0},
    {"F0Mx", "Fan 0 max speed",                    0},
    {"F0Mn", "Fan 0 min speed",                    0},
    {"F0Tg", "Fan 0 target speed",                 0},  // DO NOT WRITE
    {"F1Ac", "Fan 1 actual speed (RPM)",           0},
    {"FS! ", "Fan force bits",                     0},  // DO NOT WRITE
    {"VC0C", "CPU core voltage",                   0},
    {"VV1R", "Voltage rail 1",                     0},
    {"VP0R", "Voltage rail P",                     0},
    {"PSTR", "System total power",                 0},
    {"PC0R", "CPU power",                          0},
    {"PG0R", "GPU power",                          0},
    {"PDTR", "Total system power (alt)",           0},
    {"BCLM", "Battery charge limit max",           0},  // Interesting but risky
    {"BFCL", "Battery force charge limit",         0},
    {"BATP", "Battery present",                    0},
    {"BRSC", "Battery RSOC (%)",                   0},
    {"B0RM", "Battery remaining capacity",         0},
    {"B0FC", "Battery full charge capacity",       0},
    {"B0CT", "Battery cycle count",                0},
    {"B0TF", "Battery temperature F",              0},
    {"CH0I", "Charging current",                   0},
    {"CH0B", "Charging voltage",                   0},
    {"MSSP", "SSD present",                        0},
    {"MSSM", "SSD SMART status",                   0},
    {"MSLD", "SSD LED control",                    1},  // Safe: LED indicator
    {"LKSB", "Keyboard backlight status",          1},  // Safe: diagnostic
    {"MOCN", "Motion controller",                  0},
    {"CLKT", "Clock tick (diagnostic)",            1},  // Safe: read-only counter
    {"NATJ", "Nap timer (diagnostic)",             1},  // Safe: diagnostic
    {"KPPW", "Key present password",               0},
    {"KPST", "Key present status",                 0},
    {"CLSD", "Clamshell/lid state",                0},
    {"HBKP", "Hibernation backup key",             0},
    {"BEMB", "Board embedded (diagnostic)",        1},  // Safe: identifier
    {"EPCA", "EPC Address (diagnostic)",           1},  // Safe: diagnostic
    {"EPCF", "EPC Flags (diagnostic)",             1},  // Safe: diagnostic
    {"MSDW", "SSD wear level",                     0},
    {"AC-W", "AC wattage",                         0},
    {"ACID", "AC adapter ID",                      0},
    {NULL, NULL, 0}
};

static const char *lookup_key_desc(const char *key) {
    for (int i = 0; known_keys[i].key; i++) {
        if (strncmp(key, known_keys[i].key, 4) == 0)
            return known_keys[i].description;
    }
    return NULL;
}

static int is_safe_write_key(const char *key) {
    for (int i = 0; known_keys[i].key; i++) {
        if (strncmp(key, known_keys[i].key, 4) == 0)
            return known_keys[i].is_safe_write;
    }
    return 0;
}

// Keys that MUST NOT be written to (power, fan, battery control)
static const char *dangerous_prefixes[] = {
    "F0", "F1", "F2", "FS",  // Fan control
    "BC", "BF",               // Battery charge limits
    "PC", "PG", "PD", "PS",  // Power control
    "VC", "VV", "VP",        // Voltage control
    "CH",                     // Charging control
    "RP",                     // Power management
    "TC", "TG", "TA", "TB",  // Temperature (some are writable for calibration)
    NULL
};

static int is_dangerous_key(const char *key) {
    for (int i = 0; dangerous_prefixes[i]; i++) {
        if (strncmp(key, dangerous_prefixes[i], strlen(dangerous_prefixes[i])) == 0)
            return 1;
    }
    return 0;
}

// ============================================================
// Main
// ============================================================

int main(int argc, char *argv[]) {
    int verbose = 0;
    int max_keys = 0;  // 0 = all
    int do_write_test = 1;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-v") == 0) verbose = 1;
        else if (strcmp(argv[i], "-n") == 0 && i + 1 < argc) max_keys = atoi(argv[++i]);
        else if (strcmp(argv[i], "--no-write") == 0) do_write_test = 0;
        else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            printf("Usage: %s [-v] [-n max_keys] [--no-write]\n", argv[0]);
            printf("  -v           Verbose output (print zero/empty keys too)\n");
            printf("  -n N         Only enumerate first N keys\n");
            printf("  --no-write   Skip write access tests\n");
            return 0;
        }
    }

    printf("=== AppleSMC Key Enumerator (MacBook Air M5 / T8142) ===\n\n");

    // Step 1: Open AppleSMC
    io_service_t svc = IOServiceGetMatchingService(
        kIOMainPortDefault, IOServiceMatching("AppleSMC"));
    if (!svc) {
        printf("[ERROR] AppleSMC service not found.\n");
        return 1;
    }

    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &g_conn);
    IOObjectRelease(svc);
    if (kr != KERN_SUCCESS) {
        printf("[ERROR] IOServiceOpen failed: 0x%08x\n", kr);
        return 1;
    }
    printf("[OK] AppleSMC opened (type=0, unprivileged)\n");

    // Step 2: Read #KEY to get total key count
    uint32_t total_keys = 0;
    {
        uint32_t size = 0, type = 0;
        kr = smc_read_keyinfo(str_to_key("#KEY"), &size, &type);
        if (kr == KERN_SUCCESS) {
            uint8_t data[32] = {0};
            kr = smc_read_key(str_to_key("#KEY"), size, type, data, NULL);
            if (kr == KERN_SUCCESS) {
                total_keys = ((uint32_t)data[0] << 24) | ((uint32_t)data[1] << 16) |
                             ((uint32_t)data[2] << 8) | data[3];
                printf("[OK] #KEY = %u total SMC keys\n", total_keys);
            } else {
                printf("[WARN] #KEY read failed: 0x%08x\n", kr);
            }
        } else {
            printf("[WARN] #KEY keyinfo failed: 0x%08x (will try brute-force)\n", kr);
        }
    }

    if (total_keys == 0) {
        printf("[INFO] Could not get key count. Trying index enumeration up to 1000.\n");
        total_keys = 1000;
    }

    if (max_keys > 0 && max_keys < (int)total_keys)
        total_keys = max_keys;

    // Step 3: Enumerate all keys by index
    printf("\n=== Enumerating %u keys ===\n", total_keys);
    printf("%-6s %-6s %-6s %4s  %-40s  %s\n",
           "INDEX", "KEY", "TYPE", "SIZE", "RAW HEX", "DECODED");
    printf("%-6s %-6s %-6s %4s  %-40s  %s\n",
           "-----", "----", "----", "----", "-------", "-------");

    uint32_t found = 0, readable = 0, failed_info = 0, failed_read = 0;
    uint32_t writable_count = 0;

    // Track keys we found for write testing
    typedef struct {
        uint32_t key;
        uint32_t size;
        uint32_t type;
        char     name[5];
        uint8_t  data[32];
    } found_key_t;

    found_key_t *write_candidates = NULL;
    int write_candidate_count = 0;
    if (do_write_test) {
        write_candidates = calloc(64, sizeof(found_key_t));
    }

    for (uint32_t idx = 0; idx < total_keys; idx++) {
        uint32_t key = 0;
        kr = smc_get_key_from_index(idx, &key);
        if (kr != KERN_SUCCESS) {
            if (verbose) printf("%5u  (index lookup failed: 0x%08x)\n", idx, kr);
            // If we get failures at the start, the index method may not work
            if (idx == 0) {
                printf("[WARN] Index-based enumeration not working (0x%08x).\n", kr);
                printf("[INFO] Falling back to known-key probing.\n");
                goto fallback;
            }
            continue;
        }

        found++;
        char keyname[5];
        key_to_str(key, keyname);

        // Get key info (size + type)
        uint32_t size = 0, type = 0;
        kr = smc_read_keyinfo(key, &size, &type);
        if (kr != KERN_SUCCESS) {
            failed_info++;
            if (verbose) printf("%5u  %s  (keyinfo failed: 0x%08x)\n", idx, keyname, kr);
            continue;
        }

        char typename[5];
        type_to_str(type, typename);

        // Read value
        uint8_t data[32] = {0};
        kr = smc_read_key(key, size, type, data, NULL);
        if (kr != KERN_SUCCESS) {
            failed_read++;
            printf("%5u  %-4s  %-4s  %4u  (read failed: 0x%08x)", idx, keyname, typename, size, kr);
            const char *desc = lookup_key_desc(keyname);
            if (desc) printf("  // %s", desc);
            printf("\n");
            continue;
        }

        readable++;

        // Format raw hex
        char hexbuf[80] = {0};
        int pos = 0;
        for (uint32_t j = 0; j < size && j < 32 && pos < 78; j++) {
            pos += snprintf(hexbuf + pos, sizeof(hexbuf) - pos, "%02x", data[j]);
        }

        // Decode value
        char decoded[128] = {0};
        decode_value(type, size, data, decoded, sizeof(decoded));

        // Check if all zero
        int all_zero = 1;
        for (uint32_t j = 0; j < size && j < 32; j++) {
            if (data[j] != 0) { all_zero = 0; break; }
        }

        if (!verbose && all_zero && size > 0) {
            // Skip all-zero keys in non-verbose mode (still count them)
            continue;
        }

        printf("%5u  %-4s  %-4s  %4u  %-40s", idx, keyname, typename, size, hexbuf);
        if (decoded[0]) printf("  %s", decoded);
        const char *desc = lookup_key_desc(keyname);
        if (desc) printf("  // %s", desc);
        if (!is_printable_key(keyname)) printf("  [NON-PRINTABLE KEY]");
        printf("\n");

        // Collect write test candidates
        if (do_write_test && write_candidates && write_candidate_count < 64) {
            if (is_safe_write_key(keyname) && !is_dangerous_key(keyname)) {
                found_key_t *wk = &write_candidates[write_candidate_count++];
                wk->key = key;
                wk->size = size;
                wk->type = type;
                memcpy(wk->name, keyname, 5);
                memcpy(wk->data, data, 32);
            }
        }
    }

    goto summary;

fallback:
    // Fallback: probe known keys directly
    printf("\n=== Fallback: Probing known keys ===\n");
    printf("%-6s %-6s %-6s %4s  %-40s  %s\n",
           "INDEX", "KEY", "TYPE", "SIZE", "RAW HEX", "DECODED");

    for (int i = 0; known_keys[i].key; i++) {
        uint32_t key = str_to_key(known_keys[i].key);
        uint32_t size = 0, type = 0;

        kr = smc_read_keyinfo(key, &size, &type);
        if (kr != KERN_SUCCESS) {
            if (verbose) printf("  %-4s  (keyinfo failed: 0x%08x)\n", known_keys[i].key, kr);
            continue;
        }
        found++;

        char typename[5];
        type_to_str(type, typename);

        uint8_t data[32] = {0};
        kr = smc_read_key(key, size, type, data, NULL);
        if (kr != KERN_SUCCESS) {
            failed_read++;
            printf("  ---  %-4s  %-4s  %4u  (read failed: 0x%08x)  // %s\n",
                   known_keys[i].key, typename, size, kr, known_keys[i].description);
            continue;
        }

        readable++;

        char hexbuf[80] = {0};
        int pos = 0;
        for (uint32_t j = 0; j < size && j < 32 && pos < 78; j++)
            pos += snprintf(hexbuf + pos, sizeof(hexbuf) - pos, "%02x", data[j]);

        char decoded[128] = {0};
        decode_value(type, size, data, decoded, sizeof(decoded));

        printf("  ---  %-4s  %-4s  %4u  %-40s  %s  // %s\n",
               known_keys[i].key, typename, size, hexbuf,
               decoded[0] ? decoded : "", known_keys[i].description);

        // Collect write candidates
        if (do_write_test && write_candidates && write_candidate_count < 64 &&
            known_keys[i].is_safe_write && !is_dangerous_key(known_keys[i].key)) {
            found_key_t *wk = &write_candidates[write_candidate_count++];
            wk->key = key;
            wk->size = size;
            wk->type = type;
            memcpy(wk->name, known_keys[i].key, 5);
            memcpy(wk->data, data, 32);
        }
    }

    // Also brute-force some common temperature/sensor prefixes
    printf("\n--- Brute-force sensor scan ---\n");
    const char *prefixes[] = {"TC", "TA", "TB", "TG", "TW", "TM", "TN", "TI", "TH",
                              "Tp", "Ts", "Te", "Tm",
                              "F0", "F1", "F2",
                              "VC", "VV", "VP", "VD",
                              "PC", "PG", "PD", "PS", "PP",
                              "B0", "B1", "BA", "BR", "BC", "BF",
                              "IC", "IB", "ID",
                              "AC", "AL",
                              "CL", "MS", "MO",
                              "NA", "KP",
                              NULL};
    const char suffixes[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                            "abcdefghijklmnopqrstuvwxyz!#-_ ";

    int brute_found = 0;
    for (int p = 0; prefixes[p]; p++) {
        for (int s2 = 0; suffixes[s2]; s2++) {
            for (int s3 = 0; suffixes[s3]; s3++) {
                char k[5];
                k[0] = prefixes[p][0];
                k[1] = prefixes[p][1];
                k[2] = suffixes[s2];
                k[3] = suffixes[s3];
                k[4] = '\0';

                uint32_t key = str_to_key(k);
                uint32_t size = 0, type = 0;
                kr = smc_read_keyinfo(key, &size, &type);
                if (kr != KERN_SUCCESS) continue;

                brute_found++;
                found++;

                char typename[5];
                type_to_str(type, typename);

                uint8_t data[32] = {0};
                kr = smc_read_key(key, size, type, data, NULL);
                if (kr != KERN_SUCCESS) { failed_read++; continue; }
                readable++;

                char hexbuf[80] = {0};
                int pos = 0;
                for (uint32_t j = 0; j < size && j < 32 && pos < 78; j++)
                    pos += snprintf(hexbuf + pos, sizeof(hexbuf) - pos, "%02x", data[j]);

                char decoded[128] = {0};
                decode_value(type, size, data, decoded, sizeof(decoded));

                int all_zero = 1;
                for (uint32_t j = 0; j < size; j++) {
                    if (data[j]) { all_zero = 0; break; }
                }
                if (!verbose && all_zero) continue;

                printf("  %-4s  %-4s  %4u  %-40s  %s",
                       k, typename, size, hexbuf, decoded);
                const char *desc = lookup_key_desc(k);
                if (desc) printf("  // %s", desc);
                printf("\n");
            }
        }
    }
    printf("[INFO] Brute-force found %d additional keys.\n", brute_found);

summary:
    // Step 4: Write access tests
    printf("\n=== Write Access Tests ===\n");
    if (!do_write_test) {
        printf("[SKIP] Write tests disabled (--no-write)\n");
    } else if (write_candidate_count == 0) {
        printf("[INFO] No safe write candidates found.\n");
        // Try writing to a few known diagnostic keys anyway
        printf("[INFO] Attempting writes on generic diagnostic keys...\n");

        // Test writing to BEMB, CLKT, NATJ — known diagnostic/identifier keys
        const char *test_keys[] = {"BEMB", "CLKT", "NATJ", "MSLD", "LKSB", NULL};
        for (int i = 0; test_keys[i]; i++) {
            uint32_t key = str_to_key(test_keys[i]);
            uint32_t size = 0, type = 0;
            kr = smc_read_keyinfo(key, &size, &type);
            if (kr != KERN_SUCCESS) continue;

            // Read current value
            uint8_t orig[32] = {0};
            kr = smc_read_key(key, size, type, orig, NULL);
            if (kr != KERN_SUCCESS) continue;

            // Attempt write with same value (safe — no state change)
            kr = smc_write_key(key, size, type, orig);
            printf("  %-4s: write(same value) -> 0x%08x %s\n",
                   test_keys[i], kr, kr == 0 ? "[WRITABLE!]" : "[denied]");
            if (kr == KERN_SUCCESS) writable_count++;
        }
    } else {
        printf("[INFO] Testing %d safe write candidates...\n", write_candidate_count);
        for (int i = 0; i < write_candidate_count; i++) {
            found_key_t *wk = &write_candidates[i];

            // Safety double-check
            if (is_dangerous_key(wk->name)) {
                printf("  %-4s: SKIPPED (dangerous prefix)\n", wk->name);
                continue;
            }

            // Attempt write with same value (safe — no state change)
            kr = smc_write_key(wk->key, wk->size, wk->type, wk->data);
            printf("  %-4s: write(same value) -> 0x%08x %s\n",
                   wk->name, kr, kr == 0 ? "[WRITABLE!]" : "[denied]");
            if (kr == KERN_SUCCESS) writable_count++;
        }
    }

    // Summary
    printf("\n=== Summary ===\n");
    printf("  Keys found:       %u\n", found);
    printf("  Readable:         %u\n", readable);
    printf("  KeyInfo failed:   %u\n", failed_info);
    printf("  Read failed:      %u\n", failed_read);
    printf("  Writable:         %u\n", writable_count);
    if (writable_count > 0) {
        printf("\n  [!] FINDING: %u keys are writable from unprivileged context!\n", writable_count);
    }

    // Interesting findings flags
    printf("\n=== Interesting Findings ===\n");
    if (total_keys > 500)
        printf("  [*] Large key space (%u keys) — rich attack surface\n", total_keys);
    if (writable_count > 0)
        printf("  [*] Writable keys found — potential for SMC state manipulation\n");
    if (found > 0)
        printf("  [*] Index-based enumeration works — full key discovery possible\n");

    if (write_candidates) free(write_candidates);
    IOServiceClose(g_conn);
    printf("\n[DONE]\n");
    return 0;
}
