// aks_ungated_probe.c — Deep probe of sel 17, 31, 35 (ungated SEP access)
// These selectors reach SEP without any entitlement or privilege check
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <sys/time.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>

static uint64_t time_us(void) {
    struct timeval tv; gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

int main(void) {
    dlopen("/System/Library/PrivateFrameworks/AppleKeyStore.framework/AppleKeyStore", RTLD_NOW);
    
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault,
        IOServiceMatching("AppleKeyStore"));
    io_connect_t conn;
    IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);
    printf("=== Ungated SEP Selectors Deep Probe ===\nconn=0x%x\n\n", conn);
    
    uint32_t sels[] = {17, 31, 35};
    
    for (int si = 0; si < 3; si++) {
        uint32_t sel = sels[si];
        printf("==========================================\n");
        printf("  Selector %u — Ungated SEP Access\n", sel);
        printf("==========================================\n\n");
        
        // Phase A: Scalar count sweep
        printf("--- Scalar count sweep ---\n");
        for (uint32_t cnt = 0; cnt <= 8; cnt++) {
            uint64_t scalars[8] = {0};
            uint64_t so[16] = {0};
            uint32_t soc = 16;
            uint8_t sto[4096] = {0};
            size_t stoc = sizeof(sto);
            
            uint64_t t0 = time_us();
            kern_return_t kr = IOConnectCallMethod(conn, sel, scalars, cnt, NULL, 0,
                so, &soc, sto, &stoc);
            uint64_t t1 = time_us();
            
            printf("  %u scalars: kr=0x%08x %3llu us", cnt, kr, t1-t0);
            
            // Check for non-zero output
            int has_scalar_out = 0, has_struct_out = 0;
            for (uint32_t i = 0; i < soc; i++) if (so[i]) { has_scalar_out = 1; break; }
            for (size_t i = 0; i < stoc; i++) if (sto[i]) { has_struct_out = 1; break; }
            if (has_scalar_out) {
                printf(" sout[");
                for (uint32_t i = 0; i < soc; i++) if (so[i]) printf("%u=%llu,", i, so[i]);
                printf("]");
            }
            if (has_struct_out) printf(" STRUCT_DATA!");
            printf("\n");
        }
        
        // Phase B: Value sweep with 1 scalar
        printf("\n--- s[0] value sweep (1 scalar) ---\n");
        uint64_t vals[] = {0, 1, 2, 3, 4, 5, 10, 0xFF, 0xFFFF, 0xFFFFFFFF, 0xFFFFFFFFFFFFFFFFULL};
        for (size_t vi = 0; vi < 11; vi++) {
            uint64_t s[1] = {vals[vi]};
            uint64_t so[16] = {0};
            uint32_t soc = 16;
            uint8_t sto[4096] = {0};
            size_t stoc = sizeof(sto);
            
            uint64_t t0 = time_us();
            kern_return_t kr = IOConnectCallMethod(conn, sel, s, 1, NULL, 0,
                so, &soc, sto, &stoc);
            uint64_t t1 = time_us();
            
            printf("  s[0]=0x%-16llx kr=0x%08x %3llu us", vals[vi], kr, t1-t0);
            
            // Check for value-dependent return code changes
            static kern_return_t first_kr = 0;
            if (vi == 0) first_kr = kr;
            else if (kr != first_kr) printf(" ** DIFFERENT! **");
            printf("\n");
        }
        
        // Phase C: Struct input sweep
        printf("\n--- Struct input sweep (s[0]=1) ---\n");
        uint32_t sizes[] = {4, 8, 16, 32, 64, 128, 132, 256, 512, 1024, 4096};
        for (size_t i = 0; i < 11; i++) {
            uint64_t s[1] = {1};
            uint8_t in[4096] = {0};
            uint8_t out[4096] = {0};
            size_t outSz = sizeof(out);
            
            uint64_t t0 = time_us();
            kern_return_t kr = IOConnectCallMethod(conn, sel, s, 1, in, sizes[i],
                NULL, NULL, out, &outSz);
            uint64_t t1 = time_us();
            
            printf("  struct(%4u): kr=0x%08x %3llu us outSz=%zu\n", sizes[i], kr, t1-t0, outSz);
        }
        
        // Phase D: Timing analysis (20 iterations for consistency)
        printf("\n--- Timing analysis (20 iterations, s[0]=1) ---\n");
        uint64_t times[20];
        for (int i = 0; i < 20; i++) {
            uint64_t s[1] = {1};
            uint64_t t0 = time_us();
            IOConnectCallScalarMethod(conn, sel, s, 1, NULL, NULL);
            uint64_t t1 = time_us();
            times[i] = t1 - t0;
        }
        uint64_t sum = 0, min_t = UINT64_MAX, max_t = 0;
        for (int i = 0; i < 20; i++) {
            sum += times[i];
            if (times[i] < min_t) min_t = times[i];
            if (times[i] > max_t) max_t = times[i];
        }
        printf("  avg=%llu us, min=%llu us, max=%llu us, jitter=%llu us\n",
               sum/20, min_t, max_t, max_t - min_t);
        
        // Phase E: Try different error code patterns
        printf("\n--- Comparison with sel 8 (gated) and sel 7 (known) ---\n");
        {
            // Same call on sel 7 (getLockState, known operation)
            uint64_t s[1] = {1};
            uint64_t t0 = time_us();
            kern_return_t kr7 = IOConnectCallScalarMethod(conn, 7, s, 1, NULL, NULL);
            uint64_t t1 = time_us();
            printf("  sel 7 s[0]=1: kr=0x%08x %3llu us\n", kr7, t1-t0);
            
            // sel 8 with gate bypass
            t0 = time_us();
            kern_return_t kr8 = IOConnectCallScalarMethod(conn, 8, s, 1, NULL, NULL);
            t1 = time_us();
            printf("  sel 8 s[0]=1: kr=0x%08x %3llu us\n", kr8, t1-t0);
        }
        printf("\n");
    }
    
    // Phase F: Rapid-fire test — can we DOS the SEP via these ungated selectors?
    printf("=== Rapid-fire SEP access rate test ===\n");
    for (int si = 0; si < 3; si++) {
        uint32_t sel = sels[si];
        uint64_t s[1] = {1};
        uint64_t t0 = time_us();
        int count = 0;
        while (time_us() - t0 < 100000) { // 100ms window
            IOConnectCallScalarMethod(conn, sel, s, 1, NULL, NULL);
            count++;
        }
        uint64_t elapsed = time_us() - t0;
        printf("  sel %u: %d calls in %llu us = %.0f calls/sec\n",
               sel, count, elapsed, (double)count * 1000000.0 / elapsed);
    }
    
    IOServiceClose(conn);
    return 0;
}
