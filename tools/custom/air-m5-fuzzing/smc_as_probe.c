/* smc_as_probe.c - Apple Silicon SMC struct probing */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>

static uint32_t s2k(const char *s) {
    return ((uint32_t)s[0]<<24)|((uint32_t)s[1]<<16)|((uint32_t)s[2]<<8)|(uint32_t)s[3];
}

int main() {
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, 
        IOServiceMatching("AppleSMCKeysEndpoint"));
    if (!svc) {
        printf("Trying AppleSMC...\n");
        svc = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("AppleSMC"));
    }
    if (!svc) { printf("Not found\n"); return 1; }
    
    io_connect_t conn;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);
    if (kr) { printf("Open: 0x%x\n", kr); return 1; }
    printf("Opened. Testing struct layouts...\n\n");
    
    /* The Apple Silicon SMC struct might be 80 bytes with the layout:
     * offset 0: key (uint32_t big-endian)
     * offset 4-7: vers/padding
     * offset 8: keyInfo.dataSize (uint32_t)
     * offset 12: keyInfo.dataType (uint32_t)
     * offset 16: result (uint8_t)
     * offset 17: status (uint8_t)
     * offset 18: data8 (uint8_t) -- THIS IS THE COMMAND BYTE
     * offset 19: padding
     * offset 20: data32 (uint32_t)
     * offset 24-55: bytes[32]
     * or some variation
     *
     * Let's systematically place cmd byte at each offset.
     */
    
    uint32_t key = s2k("#KEY");
    
    printf("=== Finding command byte offset (sel 0, 80 bytes) ===\n");
    for (int cmd_off = 4; cmd_off < 40; cmd_off++) {
        for (uint8_t cmd = 5; cmd <= 9; cmd++) {
            uint8_t in[80] = {0};
            uint8_t out[80] = {0};
            size_t outsz = sizeof(out);
            
            /* Key at offset 0, big-endian */
            in[0] = (key >> 24) & 0xFF;
            in[1] = (key >> 16) & 0xFF;
            in[2] = (key >> 8) & 0xFF;
            in[3] = key & 0xFF;
            
            /* Command at variable offset */
            in[cmd_off] = cmd;
            
            kr = IOConnectCallStructMethod(conn, 0, in, 80, out, &outsz);
            if (kr == 0) {
                /* Check for non-zero output */
                int has_data = 0;
                for (int i = 0; i < 80; i++)
                    if (out[i] != 0) { has_data = 1; break; }
                if (has_data) {
                    printf("  cmd_off=%d cmd=%d -> DATA: ", cmd_off, cmd);
                    for (int i = 0; i < 40; i++) printf("%02x", out[i]);
                    printf("\n");
                }
            }
        }
    }
    
    printf("\n=== Finding command byte offset (sel 1, 80 bytes) ===\n");
    for (int cmd_off = 4; cmd_off < 40; cmd_off++) {
        for (uint8_t cmd = 5; cmd <= 9; cmd++) {
            uint8_t in[80] = {0};
            uint8_t out[80] = {0};
            size_t outsz = sizeof(out);
            
            in[0] = (key >> 24) & 0xFF;
            in[1] = (key >> 16) & 0xFF;
            in[2] = (key >> 8) & 0xFF;
            in[3] = key & 0xFF;
            in[cmd_off] = cmd;
            
            kr = IOConnectCallStructMethod(conn, 1, in, 80, out, &outsz);
            if (kr == 0) {
                int has_data = 0;
                for (int i = 0; i < 80; i++)
                    if (out[i] != 0) { has_data = 1; break; }
                if (has_data) {
                    printf("  cmd_off=%d cmd=%d -> DATA: ", cmd_off, cmd);
                    for (int i = 0; i < 40; i++) printf("%02x", out[i]);
                    printf("\n");
                }
            }
        }
    }
    
    /* Also try with key at different endianness */
    printf("\n=== Key as little-endian ===\n");
    uint32_t key_le = s2k("YEK#"); /* reversed */
    for (int cmd_off = 4; cmd_off < 24; cmd_off++) {
        uint8_t in[80] = {0};
        uint8_t out[80] = {0};
        size_t outsz = sizeof(out);
        
        memcpy(in, &key_le, 4);
        in[cmd_off] = 5; /* READ */
        
        kr = IOConnectCallStructMethod(conn, 0, in, 80, out, &outsz);
        if (kr == 0) {
            int has_data = 0;
            for (int i = 0; i < 80; i++)
                if (out[i] != 0) { has_data = 1; break; }
            if (has_data) {
                printf("  LE cmd_off=%d -> DATA: ", cmd_off);
                for (int i = 0; i < 40; i++) printf("%02x", out[i]);
                printf("\n");
            }
        }
    }
    
    /* One more: try passing the command as a separate field */
    printf("\n=== Trying key in struct, command as first byte ===\n");
    {
        /* Layout: byte 0 = cmd, bytes 1-4 = key */
        uint8_t in[80] = {0};
        uint8_t out[80] = {0};
        size_t outsz = sizeof(out);
        
        in[0] = 5; /* READ */
        in[1] = '#'; in[2] = 'K'; in[3] = 'E'; in[4] = 'Y';
        
        kr = IOConnectCallStructMethod(conn, 0, in, 80, out, &outsz);
        int has_data = 0;
        for (int i = 0; i < 80; i++)
            if (out[i] != 0) { has_data = 1; break; }
        printf("  cmd-first layout: kr=0x%08x has_data=%d\n", kr, has_data);
        if (has_data) {
            printf("    ");
            for (int i = 0; i < 40; i++) printf("%02x", out[i]);
            printf("\n");
        }
    }
    
    IOServiceClose(conn);
    printf("\nDone.\n");
    return 0;
}
