#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>

// SMC uses 4-char keys like "TC0P" (CPU temp), "F0Ac" (fan speed), etc.
// SMC external method uses struct input with a key structure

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

typedef struct {
    uint32_t data_size;
    uint32_t data_type;
    uint8_t  data[32];
} smc_val_t;

#define SMC_CMD_READ_KEYINFO  9
#define SMC_CMD_READ_KEY     5
#define SMC_CMD_WRITE_KEY    6

static uint32_t str_to_key(const char *s) {
    return ((uint32_t)s[0] << 24) | ((uint32_t)s[1] << 16) | 
           ((uint32_t)s[2] << 8)  | ((uint32_t)s[3]);
}

int main() {
    io_service_t svc = IOServiceGetMatchingService(
        kIOMainPortDefault, IOServiceMatching("AppleSMC"));
    if (!svc) { printf("AppleSMC NOT FOUND\n"); return 1; }
    
    io_connect_t conn;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);
    if (kr) { printf("Open failed: 0x%x\n", kr); return 1; }
    
    printf("=== AppleSMC Deep Probe (M5/T8142) ===\n\n");
    
    // Probe selectors 0-20
    printf("--- Selector Survey ---\n");
    for (uint32_t sel = 0; sel <= 30; sel++) {
        uint64_t sout[16] = {0};
        uint32_t soutcnt = 16;
        kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, sout, &soutcnt);
        if (kr != (kern_return_t)0xe00002bc) { // MIG_BAD_ID
            printf("  sel=%2u -> 0x%08x", sel, kr);
            if (kr == 0 && soutcnt > 0) printf(" out[0]=0x%llx", sout[0]);
            printf("\n");
        }
    }
    
    // SMC uses struct method with smc_keydata_t
    printf("\n--- SMC Key Reading ---\n");
    const char *keys[] = {
        "#KEY",  // Total key count
        "TC0P",  // CPU proximity temp
        "TC0D",  // CPU die temp
        "TC0E",  // CPU efficiency core temp
        "TA0P",  // Ambient temp
        "TB0T",  // Battery temp
        "TW0P",  // WiFi temp
        "F0Ac",  // Fan 0 actual speed
        "F0Mx",  // Fan 0 max speed
        "F0Mn",  // Fan 0 min speed
        "BCLM",  // Battery charge limit max
        "BFCL",  // Battery charge force limit
        "CH0I",  // Charging current
        "CH0B",  // Charging voltage
        "MSSP",  // SSD present
        "MSSM",  // SSD smart
        "BATP",  // Battery present
        "BRSC",  // Battery RSOC
        NULL
    };
    
    for (int i = 0; keys[i]; i++) {
        smc_keydata_t in = {0};
        smc_keydata_t out = {0};
        size_t outsz = sizeof(out);
        
        in.key = str_to_key(keys[i]);
        in.data[0] = SMC_CMD_READ_KEYINFO;
        
        kr = IOConnectCallStructMethod(conn, 2, &in, sizeof(in), &out, &outsz);
        if (kr == 0) {
            // Now read the actual value
            smc_keydata_t in2 = {0};
            smc_keydata_t out2 = {0};
            size_t outsz2 = sizeof(out2);
            
            in2.key = str_to_key(keys[i]);
            in2.data[0] = SMC_CMD_READ_KEY;
            in2.data_size = out.data_size;
            in2.data_type = out.data_type;
            
            kr = IOConnectCallStructMethod(conn, 2, &in2, sizeof(in2), &out2, &outsz2);
            
            printf("  %s: info_kr=0 size=%u type=0x%08x read_kr=0x%x", 
                   keys[i], out.data_size, out.data_type, kr);
            if (kr == 0) {
                printf(" data=");
                for (uint32_t j = 0; j < out.data_size && j < 8; j++)
                    printf("%02x", out2.data[j]);
                
                // Decode common types
                if (out.data_size == 2) {
                    int16_t val = (out2.data[0] << 8) | out2.data[1];
                    printf(" (=%d / %.1f°C)", val, val / 256.0);
                } else if (out.data_size == 4 && out.data_type == 0x666C7434) { // flt4
                    float fval;
                    uint32_t raw = ((uint32_t)out2.data[0] << 24) | ((uint32_t)out2.data[1] << 16) |
                                   ((uint32_t)out2.data[2] << 8) | out2.data[3];
                    memcpy(&fval, &raw, 4);
                    printf(" (=%.2f)", fval);
                }
            }
            printf("\n");
        } else {
            printf("  %s: keyinfo -> 0x%08x\n", keys[i], kr);
        }
    }
    
    // Get total key count
    printf("\n--- Key Count ---\n");
    smc_keydata_t kin = {0};
    smc_keydata_t kout = {0};
    size_t koutsz = sizeof(kout);
    kin.key = str_to_key("#KEY");
    kin.data[0] = SMC_CMD_READ_KEY;
    kin.data_size = 4;
    kr = IOConnectCallStructMethod(conn, 2, &kin, sizeof(kin), &kout, &koutsz);
    if (kr == 0) {
        uint32_t count = ((uint32_t)kout.data[0] << 24) | ((uint32_t)kout.data[1] << 16) |
                         ((uint32_t)kout.data[2] << 8) | kout.data[3];
        printf("  Total SMC keys: %u\n", count);
    }
    
    // Try to enumerate keys by index (sel 2 with index-based read)
    printf("\n--- Key Enumeration (first 20) ---\n");
    for (uint32_t idx = 0; idx < 20; idx++) {
        smc_keydata_t ein = {0};
        smc_keydata_t eout = {0};
        size_t eoutsz = sizeof(eout);
        
        ein.data[0] = 8; // CMD_GET_KEY_FROM_INDEX
        ein.key = idx;
        
        kr = IOConnectCallStructMethod(conn, 2, &ein, sizeof(ein), &eout, &eoutsz);
        if (kr == 0) {
            char keyname[5];
            keyname[0] = (eout.key >> 24) & 0xFF;
            keyname[1] = (eout.key >> 16) & 0xFF;
            keyname[2] = (eout.key >> 8) & 0xFF;
            keyname[3] = eout.key & 0xFF;
            keyname[4] = 0;
            printf("  idx=%2u: key='%s' (0x%08x)\n", idx, keyname, eout.key);
        }
    }
    
    IOServiceClose(conn);
    return 0;
}
