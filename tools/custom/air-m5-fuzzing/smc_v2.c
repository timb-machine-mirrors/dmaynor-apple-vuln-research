#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>

// Correct AppleSMC key data structure (verified against smc-command)
typedef struct {
    uint32_t key;
    struct {
        uint8_t  data_size;
        uint32_t data_type;
        uint8_t  data_attributes;
    } __attribute__((packed)) key_info;
    uint8_t  result;
    uint8_t  status;
    uint8_t  data8;
    uint32_t data32;
    uint8_t  bytes[32];
} __attribute__((packed)) smc_param_t;

// Alternative: try the versioned struct
typedef struct {
    char   key[4];
    uint32_t vers;
    uint32_t pLimitData;
    uint32_t keyInfo;
    uint32_t result;
    uint8_t  status;
    uint8_t  data8;
    uint32_t data32;
    uint8_t  bytes[32];
} __attribute__((packed)) smc_alt_t;

int main() {
    io_service_t svc = IOServiceGetMatchingService(
        kIOMainPortDefault, IOServiceMatching("AppleSMC"));
    if (!svc) { printf("NOT FOUND\n"); return 1; }
    
    io_connect_t conn;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);
    if (kr) { printf("Open failed: 0x%x\n", kr); return 1; }
    
    printf("=== SMC V2 Probe (trying various struct layouts) ===\n");
    printf("sizeof(smc_param_t) = %zu\n", sizeof(smc_param_t));
    printf("sizeof(smc_alt_t) = %zu\n\n", sizeof(smc_alt_t));
    
    // Try various struct sizes on sel 2
    printf("--- Struct size sweep on sel 2 ---\n");
    for (size_t sz = 1; sz <= 128; sz++) {
        uint8_t in[128] = {0};
        uint8_t out[128] = {0};
        size_t outsz = 128;
        
        // Put "#KEY" at start
        in[0] = '#'; in[1] = 'K'; in[2] = 'E'; in[3] = 'Y';
        
        kr = IOConnectCallStructMethod(conn, 2, in, sz, out, &outsz);
        if (kr != 0xe00002c2) { // Not BadArg
            printf("  sz=%3zu -> 0x%08x outsz=%zu\n", sz, kr, outsz);
        }
    }
    
    // Try sel 2 with various struct sizes and data[0] as command
    printf("\n--- Struct size + command sweep on sel 2 ---\n");
    for (size_t sz = 48; sz <= 80; sz += 4) {
        for (uint8_t cmd = 0; cmd < 20; cmd++) {
            uint8_t in[128] = {0};
            uint8_t out[128] = {0};
            size_t outsz = 128;
            
            // Key at offset 0
            in[0] = '#'; in[1] = 'K'; in[2] = 'E'; in[3] = 'Y';
            // Command at various offsets
            in[4] = cmd;
            
            kr = IOConnectCallStructMethod(conn, 2, in, sz, out, &outsz);
            if (kr != 0xe00002c2 && kr != 0xe00002c7) {
                printf("  sz=%zu cmd=%u -> 0x%08x outsz=%zu\n", sz, cmd, kr, outsz);
            }
        }
    }
    
    // Try calling with IOConnectCallMethod (mixed scalar+struct)
    printf("\n--- Mixed scalar+struct on sel 2 ---\n");
    for (int sc = 0; sc <= 4; sc++) {
        uint64_t sin[4] = {0};
        uint8_t strin[64] = {0};
        uint8_t strout[128] = {0};
        size_t stroutsz = 128;
        uint64_t sout[4] = {0};
        uint32_t soutcnt = 4;
        
        sin[0] = 5; // READ command
        strin[0] = '#'; strin[1] = 'K'; strin[2] = 'E'; strin[3] = 'Y';
        
        kr = IOConnectCallMethod(conn, 2, sin, sc, strin, 64, sout, &soutcnt, strout, &stroutsz);
        if (kr != 0xe00002c2) {
            printf("  sc=%d -> 0x%08x soutcnt=%u stroutsz=%zu\n", sc, kr, soutcnt, stroutsz);
        }
    }
    
    // Try sel 0 and 1 with struct
    printf("\n--- Sel 0 and 1 struct attempts ---\n");
    for (uint32_t sel = 0; sel <= 1; sel++) {
        for (size_t sz = 4; sz <= 80; sz += 4) {
            uint8_t in[128] = {0};
            uint8_t out[128] = {0};
            size_t outsz = 128;
            kr = IOConnectCallStructMethod(conn, sel, in, sz, out, &outsz);
            if (kr != 0xe00002c2) {
                printf("  sel=%u sz=%zu -> 0x%08x outsz=%zu\n", sel, sz, kr, outsz);
                if (kr == 0 && outsz > 0) {
                    printf("    out: ");
                    for (size_t i = 0; i < outsz && i < 32; i++)
                        printf("%02x", out[i]);
                    printf("\n");
                }
            }
        }
    }
    
    IOServiceClose(conn);
    return 0;
}
