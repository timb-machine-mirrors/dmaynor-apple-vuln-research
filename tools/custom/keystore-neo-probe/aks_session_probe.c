#include <stdio.h>
#include <dlfcn.h>
#include <string.h>
#include <stdint.h>
#include <sys/time.h>
#include <mach/mach.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>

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
    
    printf("=== AKS Session and Sel 8/32 Analysis ===\n\n");
    
    // 1. Call sel 0 (init) and capture ALL output
    printf("--- Sel 0 (init) with full output capture ---\n");
    {
        uint64_t so[16] = {0};
        uint32_t soc = 16;
        uint8_t sto[65536] = {0};
        size_t stoc = sizeof(sto);
        kern_return_t kr = IOConnectCallMethod(conn, 0, NULL, 0, NULL, 0,
            so, &soc, sto, &stoc);
        printf("  kr=0x%08x soc=%u stoc=%zu\n", kr, soc, stoc);
        printf("  scalars_out:");
        for (uint32_t i = 0; i < soc; i++) printf(" 0x%llx", so[i]);
        printf("\n");
        if (stoc > 0) {
            printf("  struct_out: ");
            for (size_t i = 0; i < 128 && i < stoc; i++) printf("%02x", sto[i]);
            printf("\n");
        }
    }
    
    // 2. Call sel 1 with scalar 0 and full output
    printf("\n--- Sel 1 (getKeyBagInfo) ---\n");
    {
        uint64_t si[1] = {0};
        uint64_t so[16] = {0};
        uint32_t soc = 16;
        uint8_t sto[65536] = {0};
        size_t stoc = sizeof(sto);
        kern_return_t kr = IOConnectCallMethod(conn, 1, si, 1, NULL, 0,
            so, &soc, sto, &stoc);
        printf("  kr=0x%08x soc=%u stoc=%zu\n", kr, soc, stoc);
        printf("  scalars_out:");
        for (uint32_t i = 0; i < soc; i++) printf(" 0x%llx", so[i]);
        printf("\n");
    }
    
    // 3. Now try sel 8 with different scalar counts and formats
    printf("\n--- Sel 8 systematic probing ---\n");
    // Maybe s[0] isn't a handle but a command, and the struct carries the handle
    
    // Try s[0]=1 with struct that starts with various 4-byte handles
    printf("  s[0]=1, struct with handle prefix:\n");
    for (int h = -1; h <= 3; h++) {
        uint64_t s[1] = {1};
        uint8_t in[16] = {0};
        *(int32_t*)in = h;
        uint8_t out[4096] = {0};
        size_t outSz = sizeof(out);
        uint64_t t0 = time_us();
        kern_return_t kr = IOConnectCallMethod(conn, 8, s, 1, in, 16,
            NULL, NULL, out, &outSz);
        uint64_t t1 = time_us();
        printf("    h=%d: 0x%08x %3llu us\n", h, kr, t1-t0);
    }
    
    // 4. Try calling sel 7 (getLockState) first to establish session, then sel 8
    printf("\n--- Sel 7 then 8 (session-dependent?) ---\n");
    {
        // getLockState establishes SEP session
        typedef int (*fn_t)(int, uint64_t*);
        fn_t gls = dlsym(RTLD_DEFAULT, "aks_get_lock_state");
        if (gls) {
            uint64_t state;
            int r = gls(0, &state);
            printf("  aks_get_lock_state(0) = %d, state=%llu\n", r, state);
        }
        
        // Now try sel 8 again — does behavior change after session init?
        uint64_t s[1] = {0}; // try handle 0 after session is established
        uint8_t out[4096] = {0};
        size_t outSz = sizeof(out);
        uint64_t t0 = time_us();
        kern_return_t kr = IOConnectCallScalarMethod(conn, 8, s, 1, NULL, NULL);
        uint64_t t1 = time_us();
        printf("  sel 8 s[0]=0 post-session: 0x%08x %3llu us\n", kr, t1-t0);
        
        s[0] = 1;
        t0 = time_us();
        kr = IOConnectCallScalarMethod(conn, 8, s, 1, NULL, NULL);
        t1 = time_us();
        printf("  sel 8 s[0]=1 post-session: 0x%08x %3llu us\n", kr, t1-t0);
    }
    
    // 5. Try the aks_ref_key_create path via interposer to see what struct it sends to sel 43
    printf("\n--- aks_ref_key_create struct analysis ---\n");
    {
        typedef int (*fn_t)(int, int, int, const void*, size_t, void**);
        fn_t rkc = dlsym(RTLD_DEFAULT, "aks_ref_key_create");
        if (rkc) {
            // Try with handle 0 (system) and various key classes
            int classes[] = {6, 7, 8, 9, 10, 11}; // classA through classDK
            for (int ci = 0; ci < 6; ci++) {
                void *key = NULL;
                int r = rkc(0, classes[ci], 0, NULL, 0, &key);
                printf("  aks_ref_key_create(0, class=%d, type=0) = %d key=%p\n", 
                       classes[ci], r, key);
                if (r == 0 && key) {
                    printf("    *** KEY CREATED! ***\n");
                    // Get the blob
                    typedef const void* (*fn_gb)(void*);
                    fn_gb gb = dlsym(RTLD_DEFAULT, "aks_ref_key_get_blob");
                    if (gb) {
                        const void *blob = gb(key);
                        printf("    blob=%p\n", blob);
                    }
                }
            }
        }
    }
    
    IOServiceClose(conn);
    return 0;
}
