#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>

static const char *err_name(kern_return_t kr) {
    switch (kr) {
        case 0x0: return "SUCCESS";
        case 0xe00002bc: return "MIG_BAD_ID";
        case 0xe00002c1: return "Unsupported";
        case 0xe00002c2: return "BadArg";
        case 0xe00002c9: return "NotPrivileged";
        case 0xe00002e2: return "NotPermitted";
        case 0xe00002e3: return "Offline";
        case 0xe00002eb: return "NoResources";
        case 0xe00002f0: return "NotReadable";
        default: return "Other";
    }
}

int main() {
    io_service_t svc = IOServiceGetMatchingService(
        kIOMainPortDefault, IOServiceMatching("IOThunderboltController"));
    if (!svc) { printf("IOThunderboltController NOT FOUND\n"); return 1; }
    
    io_connect_t conn;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);
    if (kr) { printf("Open failed: 0x%x\n", kr); return 1; }
    
    printf("=== IOThunderboltController Deep Probe (M5/T8142) ===\n\n");
    
    // Probe selectors 0-100 with multiple input shapes
    printf("%-5s %-14s %-14s %-14s %-14s %-14s\n",
           "Sel", "no-args", "scalar-1(0)", "scalar-4(0)", "struct-64z", "combined");
    
    int active = 0;
    for (uint32_t sel = 0; sel < 100; sel++) {
        uint64_t sin[16] = {0};
        uint64_t sout[16];
        uint32_t soutcnt;
        uint8_t strin[64] = {0};
        uint8_t strout[4096];
        size_t stroutsz;
        
        // no-args
        soutcnt = 16;
        kern_return_t kr0 = IOConnectCallScalarMethod(conn, sel, NULL, 0, sout, &soutcnt);
        
        // Quick skip for dead selectors
        if (kr0 == 0xe00002bc) continue; // MIG_BAD_ID = not implemented
        
        active++;
        
        // scalar-1
        soutcnt = 16;
        kern_return_t kr1 = IOConnectCallScalarMethod(conn, sel, sin, 1, sout, &soutcnt);
        
        // scalar-4
        soutcnt = 16;
        kern_return_t kr2 = IOConnectCallScalarMethod(conn, sel, sin, 4, sout, &soutcnt);
        
        // struct-64z
        stroutsz = 4096;
        kern_return_t kr3 = IOConnectCallStructMethod(conn, sel, strin, 64, strout, &stroutsz);
        
        // combined
        soutcnt = 16;
        stroutsz = 4096;
        kern_return_t kr4 = IOConnectCallMethod(conn, sel, sin, 2, strin, 64, sout, &soutcnt, strout, &stroutsz);
        
        printf("%-5u %-14s %-14s %-14s %-14s %-14s",
               sel, err_name(kr0), err_name(kr1), err_name(kr2), err_name(kr3), err_name(kr4));
        
        // Flag interesting: SUCCESS, NotPermitted, or unexpected
        if (kr0 == 0 || kr1 == 0 || kr2 == 0 || kr3 == 0 || kr4 == 0)
            printf("  [SUCCESS]");
        if (kr0 == 0xe00002e2 || kr1 == 0xe00002e2)
            printf("  [NOTPERMITTED]");
        if (kr0 != 0 && kr0 != 0xe00002c1 && kr0 != 0xe00002c2 && 
            kr0 != 0xe00002c9 && kr0 != 0xe00002e2 && kr0 != 0xe00002e3 &&
            kr0 != 0xe00002bc)
            printf("  [UNUSUAL:0x%x]", kr0);
            
        printf("\n");
        
        // If SUCCESS, check output values
        if (kr0 == 0) {
            soutcnt = 16;
            memset(sout, 0, sizeof(sout));
            IOConnectCallScalarMethod(conn, sel, NULL, 0, sout, &soutcnt);
            if (soutcnt > 0) {
                printf("      output: outcnt=%u", soutcnt);
                for (uint32_t j = 0; j < soutcnt && j < 4; j++)
                    printf(" [%u]=0x%llx", j, sout[j]);
                printf("\n");
            }
        }
    }
    
    printf("\nActive selectors: %d / 100 probed\n", active);
    
    // Now try different UserClient types
    printf("\n=== UserClient Type Enumeration ===\n");
    IOServiceClose(conn);
    svc = IOServiceGetMatchingService(kIOMainPortDefault, 
        IOServiceMatching("IOThunderboltController"));
    for (uint32_t type = 0; type < 16; type++) {
        kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
        printf("Type %u: %s (0x%x)\n", type, kr == 0 ? "OPEN" : "BLOCKED", kr);
        if (kr == 0) IOServiceClose(conn);
    }
    IOObjectRelease(svc);
    
    return 0;
}
