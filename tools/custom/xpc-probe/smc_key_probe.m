// smc_key_probe.m — Probe AppleSMC with proper SMC key struct format
// Authorized security research on MacBook Neo (A18 Pro)
// Phase 15.5: SMC key read using proper AppleSMCClient struct format
//
// SMC struct format (from public headers/RE):
//   struct SMCKeyData {
//     uint32_t key;        // 4-char key code (e.g., 'TC0P' = CPU temp)
//     uint8_t  vers[6];    // version info
//     uint8_t  pLimitData;
//     uint8_t  keyInfo;    // key attributes
//     uint8_t  result;     // return code
//     uint8_t  status;
//     uint8_t  data8;      // command type
//     uint32_t data32;     // additional data
//     uint8_t  bytes[32];  // key data (value)
//   };
// Total: 4 + 6 + 1 + 1 + 1 + 1 + 1 + 4 + 32 = 51 bytes (padded to some alignment)
//
// Usage: clang -framework Foundation -framework IOKit -o smc_key_probe smc_key_probe.m && ./smc_key_probe

#import <Foundation/Foundation.h>
#include <IOKit/IOKitLib.h>
#include <stdio.h>
#include <string.h>

// SMC data types from public knowledge
#define SMC_CMD_READ_BYTES  5
#define SMC_CMD_WRITE_BYTES 6
#define SMC_CMD_READ_INDEX  8
#define SMC_CMD_READ_KEYINFO 9
#define SMC_CMD_READ_PLIMIT  11
#define SMC_CMD_READ_VERS   12

// SMC key data structure (80 bytes based on common implementations)
typedef struct {
    uint32_t key;           // SMC key (4-char code, big-endian)
    uint8_t  vers[6];       // {major, minor, build, reserved, release, count}
    uint8_t  pLimitData;
    uint8_t  keyInfo;
    uint8_t  result;
    uint8_t  status;
    uint8_t  data8;         // command/selector
    uint32_t data32;        // additional data (e.g., key index for READ_INDEX)
    uint8_t  bytes[32];     // data payload
} __attribute__((packed)) SMCKeyData;

// Known SMC keys
static uint32_t make_key(const char *s) {
    return ((uint32_t)s[0] << 24) | ((uint32_t)s[1] << 16) | ((uint32_t)s[2] << 8) | s[3];
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== AppleSMC Key Probe ===\n");
        printf("Phase 15.5 — PID: %d, UID: %d\n\n", getpid(), getuid());

        io_service_t smc = IOServiceGetMatchingService(kIOMainPortDefault,
            IOServiceMatching("AppleSMC"));
        if (!smc) {
            printf("[-] AppleSMC not found\n");
            return 1;
        }

        io_connect_t conn = 0;
        kern_return_t kr = IOServiceOpen(smc, mach_task_self(), 0, &conn);
        if (kr != KERN_SUCCESS) {
            printf("[-] IOServiceOpen failed: 0x%x\n", kr);
            IOObjectRelease(smc);
            return 1;
        }
        printf("[+] AppleSMC opened (conn=0x%x)\n\n", conn);

        // Test 1: Try struct method with different struct sizes
        printf("=== Struct Size Sensitivity (sel 2) ===\n");
        size_t sizes[] = {4, 8, 16, 32, 48, 52, 56, 64, 80, 96, 128, 256};
        for (int i = 0; i < 12; i++) {
            uint8_t in[256] = {0};
            uint8_t out[256] = {0};
            size_t outSize = 256;
            kr = IOConnectCallStructMethod(conn, 2, in, sizes[i], out, &outSize);
            printf("  size=%3zu: %s (0x%x), outSize=%zu\n",
                   sizes[i], kr == 0 ? "SUCCESS" : (kr == 0xe00002c2 ? "NotReady" : "FAIL"), kr, outSize);
        }

        // Test 2: Try SMC key read commands via struct on sel 2
        printf("\n=== SMC Key Read via sel 2 (cmd=READ_BYTES) ===\n");
        {
            SMCKeyData in = {0};
            SMCKeyData out = {0};
            size_t outSize = sizeof(SMCKeyData);

            // Known temperature/info keys
            struct { const char *name; const char *key; } keys[] = {
                {"#KEY (key count)", "#KEY"},
                {"TC0P (CPU temp)", "TC0P"},
                {"TC0D (CPU die temp)", "TC0D"},
                {"TC0E (CPU Eff temp)", "TC0E"},
                {"TG0P (GPU temp)", "TG0P"},
                {"TB0T (Battery temp)", "TB0T"},
                {"F0Ac (Fan 0 actual)", "F0Ac"},
                {"FS! (Fan control)", "FS! "},
                {"BCLM (Battery charge limit)", "BCLM"},
                {"DPLM (Display limit)", "DPLM"},
                {"MSWR (Machine SW Reset)", "MSWR"},
                {"REV (Revision)", "REV "},
                {"NATJ (GPU utilization)", "NATJ"},
                {"MSLD (Lid state)", "MSLD"},
                {"MSDW (Shutdown cause)", "MSDW"},
                {"AC-W (AC watts)", "AC-W"},
                {NULL, NULL}
            };

            for (int ki = 0; keys[ki].name; ki++) {
                memset(&in, 0, sizeof(in));
                memset(&out, 0, sizeof(out));
                outSize = sizeof(out);

                in.key = make_key(keys[ki].key);
                in.data8 = SMC_CMD_READ_BYTES;

                kr = IOConnectCallStructMethod(conn, 2, &in, sizeof(in), &out, &outSize);
                printf("  %-30s: %s (0x%x)", keys[ki].name,
                       kr == 0 ? "SUCCESS" : (kr == 0xe00002c2 ? "NotReady" : "FAIL"), kr);
                if (kr == KERN_SUCCESS) {
                    printf(" result=%d, data=", out.result);
                    for (int b = 0; b < 8; b++) printf("%02x", out.bytes[b]);
                }
                printf("\n");
            }
        }

        // Test 3: Try READ_INDEX to enumerate keys
        printf("\n=== SMC Key Enumeration via READ_INDEX ===\n");
        for (uint32_t idx = 0; idx < 10; idx++) {
            SMCKeyData in = {0};
            SMCKeyData out = {0};
            size_t outSize = sizeof(out);

            in.data8 = SMC_CMD_READ_INDEX;
            in.data32 = idx;

            kr = IOConnectCallStructMethod(conn, 2, &in, sizeof(in), &out, &outSize);
            printf("  Index %u: %s (0x%x)", idx,
                   kr == 0 ? "SUCCESS" : (kr == 0xe00002c2 ? "NotReady" : "FAIL"), kr);
            if (kr == KERN_SUCCESS && out.key != 0) {
                char kstr[5] = {
                    (out.key >> 24) & 0xFF,
                    (out.key >> 16) & 0xFF,
                    (out.key >> 8) & 0xFF,
                    out.key & 0xFF, 0
                };
                printf(" key='%s'", kstr);
            }
            printf("\n");
        }

        // Test 4: Try sel 0/1 with SMC structs
        printf("\n=== Sel 0/1 with SMC struct ===\n");
        {
            SMCKeyData in = {0};
            SMCKeyData out = {0};
            size_t outSize = sizeof(out);

            in.key = make_key("#KEY");
            in.data8 = SMC_CMD_READ_BYTES;

            kr = IOConnectCallStructMethod(conn, 0, &in, sizeof(in), &out, &outSize);
            printf("  Sel 0 + #KEY READ: %s (0x%x), outSize=%zu\n",
                   kr == 0 ? "SUCCESS" : "FAIL", kr, outSize);
            if (kr == KERN_SUCCESS) {
                printf("    Result: %d, data: ", out.result);
                for (int b = 0; b < 8; b++) printf("%02x", out.bytes[b]);
                printf("\n");
            }

            memset(&out, 0, sizeof(out));
            outSize = sizeof(out);
            kr = IOConnectCallStructMethod(conn, 1, &in, sizeof(in), &out, &outSize);
            printf("  Sel 1 + #KEY READ: %s (0x%x), outSize=%zu\n",
                   kr == 0 ? "SUCCESS" : "FAIL", kr, outSize);
            if (kr == KERN_SUCCESS) {
                printf("    Result: %d, data: ", out.result);
                for (int b = 0; b < 8; b++) printf("%02x", out.bytes[b]);
                printf("\n");
            }
        }

        // Test 5: Try different connection types for sel 2
        printf("\n=== Different Connection Types for sel 2 ===\n");
        IOServiceClose(conn);
        for (uint32_t type = 0; type < 4; type++) {
            conn = 0;
            kr = IOServiceOpen(smc, mach_task_self(), type, &conn);
            if (kr == KERN_SUCCESS) {
                SMCKeyData in = {0};
                SMCKeyData out = {0};
                size_t outSize = sizeof(out);
                in.key = make_key("#KEY");
                in.data8 = SMC_CMD_READ_BYTES;

                kr = IOConnectCallStructMethod(conn, 2, &in, sizeof(in), &out, &outSize);
                printf("  Type %u, sel 2: %s (0x%x)\n", type,
                       kr == 0 ? "SUCCESS" : (kr == 0xe00002c2 ? "NotReady" : "FAIL"), kr);

                // Also try sel 5 (historical readKey)
                kr = IOConnectCallStructMethod(conn, 5, &in, sizeof(in), &out, &outSize);
                printf("  Type %u, sel 5: %s (0x%x)\n", type,
                       kr == 0 ? "SUCCESS" : "FAIL", kr);

                IOServiceClose(conn);
            }
        }

        IOObjectRelease(smc);
        printf("\n=== SMC Key Probe Complete ===\n");
    }
    return 0;
}
