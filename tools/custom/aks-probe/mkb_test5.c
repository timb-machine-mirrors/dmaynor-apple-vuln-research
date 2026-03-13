#include <dlfcn.h>
#include <stdio.h>
#include <stdint.h>
#include <CoreFoundation/CoreFoundation.h>

int main(void) {
    void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_NOW);
    if (!mkb) return 1;
    
    CFDictionaryRef emptyDict = CFDictionaryCreate(NULL, NULL, NULL, 0, NULL, NULL);
    
    printf("=== MKB Info Queries (accessible from unprivileged) ===\n\n");
    
    typedef int32_t (*fn_dict_t)(CFDictionaryRef);
    
    fn_dict_t f;
    
    f = (fn_dict_t)dlsym(mkb, "MKBGetDeviceLockState");
    if (f) printf("  Lock state:                  %d (0=unlocked, 1=locked)\n", f(emptyDict));
    
    f = (fn_dict_t)dlsym(mkb, "MKBDeviceFormattedForContentProtection");
    if (f) printf("  Content protection:          %d (1=enabled)\n", f(emptyDict));
    
    f = (fn_dict_t)dlsym(mkb, "MKBDeviceSupportsContentProtection");
    if (f) printf("  Supports content protection: %d\n", f(emptyDict));
    
    f = (fn_dict_t)dlsym(mkb, "MKBDeviceUnlockedSinceBoot");
    if (f) printf("  Device unlocked since boot:  %d\n", f(emptyDict));
    
    f = (fn_dict_t)dlsym(mkb, "MKBScreenLockEnabled");
    if (f) printf("  Screen lock enabled:         %d\n", f(emptyDict));
    
    f = (fn_dict_t)dlsym(mkb, "MKBUserUnlockedSinceBoot");
    if (f) printf("  User unlocked since boot:    %d\n", f(emptyDict));
    
    f = (fn_dict_t)dlsym(mkb, "MKBKeyBagKeyStashSupport");
    if (f) printf("  Key stash support:           %d\n", f(emptyDict));
    
    // Dict-returning functions (return CFDictionaryRef directly)
    printf("\n=== MKB Dict Queries ===\n\n");
    
    typedef CFDictionaryRef (*fn_dict_ret_t)(CFDictionaryRef);
    
    fn_dict_ret_t lockInfo = (fn_dict_ret_t)dlsym(mkb, "MKBGetDeviceLockStateInfo");
    if (lockInfo) {
        CFDictionaryRef info = lockInfo(emptyDict);
        if (info) {
            printf("  MKBGetDeviceLockStateInfo:\n");
            CFShow(info);
            // Don't release — might be internal
        } else {
            printf("  MKBGetDeviceLockStateInfo: NULL\n");
        }
    }
    
    fn_dict_ret_t configFn = (fn_dict_ret_t)dlsym(mkb, "MKBGetDeviceConfigurations");
    if (configFn) {
        CFDictionaryRef config = configFn(emptyDict);
        if (config) {
            printf("\n  MKBGetDeviceConfigurations:\n");
            CFShow(config);
        } else {
            printf("\n  MKBGetDeviceConfigurations: NULL\n");
        }
    }

    // MKBGetDeviceLockStateIndirect
    printf("\n=== MKBGetDeviceLockStateIndirect ===\n");
    typedef int32_t (*fn_dict_intout_t)(CFDictionaryRef, int32_t *);
    fn_dict_intout_t indirect = (fn_dict_intout_t)dlsym(mkb, "MKBGetDeviceLockStateIndirect");
    if (indirect) {
        int32_t state = -1;
        int32_t r = indirect(emptyDict, &state);
        printf("  ret=%d state=%d\n", r, state);
    }

    // MKBDeviceGetGracePeriod — probably takes dict + int* out
    printf("\n=== MKBDeviceGetGracePeriod ===\n");
    fn_dict_intout_t graceFn = (fn_dict_intout_t)dlsym(mkb, "MKBDeviceGetGracePeriod");
    if (graceFn) {
        int32_t period = -1;
        int32_t r = graceFn(emptyDict, &period);
        printf("  ret=%d grace_period=%d\n", r, period);
    }
    
    // MKBKeyBagMementoIsSupported
    printf("\n=== MKBKeyBagMementoIsSupported ===\n");
    f = (fn_dict_t)dlsym(mkb, "MKBKeyBagMementoIsSupported");
    if (f) printf("  memento_supported: %d\n", f(emptyDict));
    
    // Tokens
    printf("\n=== Notification Tokens (Darwin notify) ===\n");
    const char **tok;
    tok = (const char **)dlsym(mkb, "kMobileKeyBagLockStatusNotifyToken");
    if (tok && *tok) printf("  Lock:      %s\n", *tok);
    tok = (const char **)dlsym(mkb, "kMobileKeyBagPasscodeThresholdNotifyToken");
    if (tok && *tok) printf("  Passcode:  %s\n", *tok);
    tok = (const char **)dlsym(mkb, "kMobileKeyBagUserChangedNotificationToken");
    if (tok && *tok) printf("  UserChg:   %s\n", *tok);
    tok = (const char **)dlsym(mkb, "kMobileKeyBagUserStartedNotificationToken");
    if (tok && *tok) printf("  UserStart: %s\n", *tok);

    CFRelease(emptyDict);
    printf("\nDone.\n");
    return 0;
}
