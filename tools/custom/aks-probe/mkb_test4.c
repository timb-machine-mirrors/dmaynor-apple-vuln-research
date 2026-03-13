#include <dlfcn.h>
#include <stdio.h>
#include <stdint.h>
#include <CoreFoundation/CoreFoundation.h>

int main(void) {
    void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_NOW);
    if (!mkb) { printf("FAIL\n"); return 1; }
    
    CFDictionaryRef emptyDict = CFDictionaryCreate(NULL, NULL, NULL, 0, NULL, NULL);
    typedef int32_t (*fn_dict_t)(CFDictionaryRef);
    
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
    
    printf("=== MKB Info Queries ===\n");
    for (int i = 0; funcs[i].name; i++) {
        fn_dict_t f = (fn_dict_t)dlsym(mkb, funcs[i].name);
        if (f) {
            int32_t r = f(emptyDict);
            printf("  %-45s = %d (0x%x)\n", funcs[i].name, r, r);
        }
    }

    printf("\n=== MKB Dict Output Functions ===\n");
    typedef int32_t (*fn_dd_t)(CFDictionaryRef, CFDictionaryRef *);
    
    fn_dd_t lockInfo = (fn_dd_t)dlsym(mkb, "MKBGetDeviceLockStateInfo");
    if (lockInfo) {
        CFDictionaryRef info = NULL;
        int32_t r = lockInfo(emptyDict, &info);
        printf("  MKBGetDeviceLockStateInfo: %d\n", r);
        if (info) { CFShow(info); CFRelease(info); }
    }
    
    fn_dd_t configFn = (fn_dd_t)dlsym(mkb, "MKBGetDeviceConfigurations");
    if (configFn) {
        CFDictionaryRef config = NULL;
        int32_t r = configFn(emptyDict, &config);
        printf("  MKBGetDeviceConfigurations: %d\n", r);
        if (config) { CFShow(config); CFRelease(config); }
    }

    fn_dd_t policyFn = (fn_dd_t)dlsym(mkb, "MKBGetPolicyStatus");
    if (policyFn) {
        CFDictionaryRef pol = NULL;
        int32_t r = policyFn(emptyDict, &pol);
        printf("  MKBGetPolicyStatus: %d\n", r);
        if (pol) { CFShow(pol); CFRelease(pol); }
    }

    // Notification tokens - try as const char**
    printf("\n=== Notification Tokens ===\n");
    const char **tok1 = (const char **)dlsym(mkb, "kMobileKeyBagLockStatusNotifyToken");
    if (tok1 && *tok1) printf("  LockStatus: %s\n", *tok1);
    const char **tok2 = (const char **)dlsym(mkb, "kMobileKeyBagPasscodeThresholdNotifyToken");
    if (tok2 && *tok2) printf("  PasscodeThreshold: %s\n", *tok2);

    CFRelease(emptyDict);
    printf("\nDone.\n");
    return 0;
}
