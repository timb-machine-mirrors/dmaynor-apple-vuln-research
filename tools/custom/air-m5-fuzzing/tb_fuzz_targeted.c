#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>

int main() {
    io_service_t svc = IOServiceGetMatchingService(
        kIOMainPortDefault, IOServiceMatching("IOThunderboltController"));
    if (!svc) return 1;
    
    io_connect_t conn;
    if (IOServiceOpen(svc, mach_task_self(), 0, &conn)) return 1;
    IOObjectRelease(svc);
    
    printf("=== Thunderbolt Targeted Probe ===\n\n");
    
    // For sel 4 (BadArg): try different scalar counts to find expected args
    printf("--- Selector 4: Argument Count Discovery ---\n");
    for (int sc = 0; sc <= 16; sc++) {
        uint64_t sin[16] = {0};
        uint64_t sout[16] = {0};
        uint32_t soutcnt = 16;
        kern_return_t kr = IOConnectCallScalarMethod(conn, 4, sin, sc, sout, &soutcnt);
        printf("  scalar_count=%2d -> 0x%08x outcnt=%u", sc, kr, soutcnt);
        if (kr == 0 && soutcnt > 0) printf(" out[0]=0x%llx", sout[0]);
        printf("\n");
    }
    
    // For sel 10-19: try to find expected args
    printf("\n--- Selectors 10-19: Argument Discovery ---\n");
    for (uint32_t sel = 10; sel <= 19; sel++) {
        for (int sc = 0; sc <= 8; sc++) {
            uint64_t sin[16];
            memset(sin, 0, sizeof(sin));
            sin[0] = 1; // try non-zero first arg
            uint64_t sout[16] = {0};
            uint32_t soutcnt = 16;
            kern_return_t kr = IOConnectCallScalarMethod(conn, sel, sin, sc, sout, &soutcnt);
            if (kr != 0xe00002c2) { // not BadArg = interesting
                printf("  sel=%u sc=%d sin[0]=1 -> 0x%08x outcnt=%u\n", sel, sc, kr, soutcnt);
            }
        }
    }
    
    // Sel 4 with various first-arg values (might be a command type)
    printf("\n--- Selector 4: First Arg Sweep ---\n");
    for (uint64_t val = 0; val < 32; val++) {
        uint64_t sin[4] = {val, 0, 0, 0};
        uint64_t sout[16] = {0};
        uint32_t soutcnt = 16;
        kern_return_t kr = IOConnectCallScalarMethod(conn, 4, sin, 4, sout, &soutcnt);
        if (kr != 0xe00002c2) {
            printf("  sin[0]=%llu -> 0x%08x outcnt=%u", val, kr, soutcnt);
            if (kr == 0) printf(" out[0]=0x%llx", sout[0]);
            printf("\n");
        }
    }
    
    // Test struct input on interesting selectors
    printf("\n--- Struct Input on Sel 4,10-20 ---\n");
    for (uint32_t sel = 4; sel <= 20; sel++) {
        if (sel > 4 && sel < 10) continue;
        for (size_t sz = 4; sz <= 256; sz *= 2) {
            uint8_t strin[256] = {0};
            uint8_t strout[4096] = {0};
            size_t stroutsz = 4096;
            
            // Fill first 8 bytes as a potential command ID
            uint64_t cmd = sel;
            memcpy(strin, &cmd, 8);
            
            kern_return_t kr = IOConnectCallStructMethod(conn, sel, strin, sz, strout, &stroutsz);
            if (kr != 0xe00002c2) {
                printf("  sel=%u struct_sz=%zu -> 0x%08x outsz=%zu\n", sel, sz, kr, stroutsz);
                if (kr == 0 && stroutsz > 0 && stroutsz < 256) {
                    printf("    output: ");
                    for (size_t i = 0; i < stroutsz && i < 32; i++)
                        printf("%02x ", strout[i]);
                    printf("\n");
                }
            }
        }
    }
    
    // Try different UserClient types on sel 0 and 4
    printf("\n--- UserClient Types x Selectors ---\n");
    IOServiceClose(conn);
    svc = IOServiceGetMatchingService(kIOMainPortDefault,
        IOServiceMatching("IOThunderboltController"));
    for (uint32_t type = 0; type <= 5; type++) {
        if (IOServiceOpen(svc, mach_task_self(), type, &conn)) continue;
        for (uint32_t sel = 0; sel < 10; sel++) {
            uint64_t sout[16] = {0};
            uint32_t soutcnt = 16;
            kern_return_t kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, sout, &soutcnt);
            if (kr != 0xe00002c2 && kr != 0xe00002c1 && kr != 0xe00002bc) {
                printf("  type=%u sel=%u -> 0x%08x", type, sel, kr);
                if (kr == 0 && soutcnt > 0) printf(" out[0]=0x%llx", sout[0]);
                printf("\n");
            }
        }
        IOServiceClose(conn);
    }
    IOObjectRelease(svc);
    
    printf("\nDone.\n");
    return 0;
}
