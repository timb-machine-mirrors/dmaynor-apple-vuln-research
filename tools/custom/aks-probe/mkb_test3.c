#include <dlfcn.h>
#include <stdio.h>
#include <stdint.h>
#include <CoreFoundation/CoreFoundation.h>

int main(void) {
    void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_NOW);
    if (!mkb) { printf("FAIL\n"); return 1; }
    
    CFDictionaryRef emptyDict = CFDictionaryCreate(NULL, NULL, NULL, 0, NULL, NULL);
    typedef int32_t (*fn_dict_t)(CFDictionaryRef);
    
    // Info queries
    struct { const char *name; } funcs[] = {
        {"MKBGetDeviceLockState"},
        {"MKBDeviceFormattedForContentProtection"},
        {"MKBDeviceSupportsContentProtection"},
        {"MKBDeviceUnlockedSinceBoot"},
        {"MKBScreenLockEnabled"},
        {"MKBDeviceGetGracePeriod"},
        {"MKBUserUnlockedSinceBoot"},
        {"MKBKeyBagKeyStashSupport"},
        {NULL}
    };
    
    printf("=== MKB Info Queries (dict param) ===\n");
    for (int i = 0; funcs[i].name; i++) {
        fn_dict_t f = (fn_dict_t)dlsym(mkb, funcs[i].name);
        if (f) {
            int32_t r = f(emptyDict);
            printf("  %-45s = %d (0x%x)\n", funcs[i].name, r, r);
        }
    }

    // Dict out-param functions
    printf("\n=== MKB Dict Output Functions ===\n");
    typedef int32_t (*fn_dd_t)(CFDictionaryRef, CFDictionaryRef *);
    
    fn_dd_t lockInfo = (fn_dd_t)dlsym(mkb, "MKBGetDeviceLockStateInfo");
    if (lockInfo) {
        CFDictionaryRef info = NULL;
        int32_t r = lockInfo(emptyDict, &info);
        printf("  MKBGetDeviceLockStateInfo: %d\n", r);
        if (info && r == 0) { CFShow(info); CFRelease(info); }
    }
    
    fn_dd_t configFn = (fn_dd_t)dlsym(mkb, "MKBGetDeviceConfigurations");
    if (configFn) {
        CFDictionaryRef config = NULL;
        int32_t r = configFn(emptyDict, &config);
        printf("  MKBGetDeviceConfigurations: %d\n", r);
        if (config && r == 0) { CFShow(config); CFRelease(config); }
    }

    fn_dd_t policyFn = (fn_dd_t)dlsym(mkb, "MKBGetPolicyStatus");
    if (policyFn) {
        CFDictionaryRef pol = NULL;
        int32_t r = policyFn(emptyDict, &pol);
        printf("  MKBGetPolicyStatus: %d\n", r);
        if (pol && r == 0) { CFShow(pol); CFRelease(pol); }
    }
    
    // MKBSeshatDebug (takes no args based on name)
    printf("\n=== MKBSeshatDebug ===\n");
    typedef int32_t (*fn_void_t)(void);
    fn_void_t seshat = (fn_void_t)dlsym(mkb, "MKBSeshatDebug");
    if (seshat) {
        int32_t r = seshat();
        printf("  MKBSeshatDebug: %d\n", r);
    }

    // Tokens
    printf("\n=== Notification Tokens ===\n");
    CFStringRef *lockToken = dlsym(mkb, "kMobileKeyBagLockStatusNotifyToken");
    if (lockToken && *lockToken) {
        char buf[256];
        CFStringGetCString(*lockToken, buf, sizeof(buf), kCFStringEncodingUTF8);
        printf("  LockStatus: %s\n", buf);
    }
    
    CFRelease(emptyDict);
    printf("\nDone.\n");
    return 0;
}
