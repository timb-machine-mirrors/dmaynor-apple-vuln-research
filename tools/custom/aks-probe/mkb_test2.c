#include <dlfcn.h>
#include <stdio.h>
#include <stdint.h>
#include <CoreFoundation/CoreFoundation.h>

int main(void) {
    printf("Loading MobileKeyBag...\n");
    void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_NOW);
    if (!mkb) { printf("FAIL: %s\n", dlerror()); return 1; }
    
    // Most MKB functions take a CFDictionaryRef options param
    CFDictionaryRef emptyDict = CFDictionaryCreate(NULL, NULL, NULL, 0, NULL, NULL);
    
    // Test MKBGetDeviceLockState with empty dict
    typedef int32_t (*fn_dict_t)(CFDictionaryRef);
    
    printf("\n=== MKBGetDeviceLockState(emptyDict) ===\n");
    fn_dict_t lockState = (fn_dict_t)dlsym(mkb, "MKBGetDeviceLockState");
    if (lockState) {
        int32_t r = lockState(emptyDict);
        printf("  Result: %d (0x%x)\n", r, r);
    }

    printf("\n=== MKBDeviceFormattedForContentProtection(emptyDict) ===\n");
    fn_dict_t fmtCP = (fn_dict_t)dlsym(mkb, "MKBDeviceFormattedForContentProtection");
    if (fmtCP) {
        int32_t r = fmtCP(emptyDict);
        printf("  Result: %d (0x%x)\n", r, r);
    }
    
    printf("\n=== MKBDeviceSupportsContentProtection(emptyDict) ===\n");
    fn_dict_t supCP = (fn_dict_t)dlsym(mkb, "MKBDeviceSupportsContentProtection");
    if (supCP) {
        int32_t r = supCP(emptyDict);
        printf("  Result: %d (0x%x)\n", r, r);
    }

    printf("\n=== MKBDeviceUnlockedSinceBoot(emptyDict) ===\n");
    fn_dict_t unlocked = (fn_dict_t)dlsym(mkb, "MKBDeviceUnlockedSinceBoot");
    if (unlocked) {
        int32_t r = unlocked(emptyDict);
        printf("  Result: %d (0x%x)\n", r, r);
    }

    printf("\n=== MKBScreenLockEnabled(emptyDict) ===\n");
    fn_dict_t screenLock = (fn_dict_t)dlsym(mkb, "MKBScreenLockEnabled");
    if (screenLock) {
        int32_t r = screenLock(emptyDict);
        printf("  Result: %d (0x%x)\n", r, r);
    }

    printf("\n=== MKBDeviceGetGracePeriod(emptyDict) ===\n");
    fn_dict_t grace = (fn_dict_t)dlsym(mkb, "MKBDeviceGetGracePeriod");
    if (grace) {
        int32_t r = grace(emptyDict);
        printf("  Result: %d (0x%x)\n", r, r);
    }

    printf("\n=== MKBUserUnlockedSinceBoot(emptyDict) ===\n");
    fn_dict_t userUnlocked = (fn_dict_t)dlsym(mkb, "MKBUserUnlockedSinceBoot");
    if (userUnlocked) {
        int32_t r = userUnlocked(emptyDict);
        printf("  Result: %d (0x%x)\n", r, r);
    }
    
    printf("\n=== MKBKeyBagKeyStashSupport(emptyDict) ===\n");
    fn_dict_t stash = (fn_dict_t)dlsym(mkb, "MKBKeyBagKeyStashSupport");
    if (stash) {
        int32_t r = stash(emptyDict);
        printf("  Result: %d (0x%x)\n", r, r);
    }

    // Functions that return dict via out-param
    printf("\n=== MKBGetDeviceLockStateInfo(emptyDict, &outDict) ===\n");
    typedef int32_t (*fn_dict_dictout_t)(CFDictionaryRef, CFDictionaryRef *);
    fn_dict_dictout_t lockInfo = (fn_dict_dictout_t)dlsym(mkb, "MKBGetDeviceLockStateInfo");
    if (lockInfo) {
        CFDictionaryRef info = NULL;
        int32_t r = lockInfo(emptyDict, &info);
        printf("  Result: %d (0x%x)\n", r, r);
        if (info) {
            CFShow(info);
            CFRelease(info);
        }
    }

    printf("\n=== MKBGetDeviceConfigurations(emptyDict, &outDict) ===\n");
    fn_dict_dictout_t configs = (fn_dict_dictout_t)dlsym(mkb, "MKBGetDeviceConfigurations");
    if (configs) {
        CFDictionaryRef config = NULL;
        int32_t r = configs(emptyDict, &config);
        printf("  Result: %d (0x%x)\n", r, r);
        if (config) {
            CFShow(config);
            CFRelease(config);
        }
    }

    printf("\n=== MKBGetPolicyStatus(emptyDict, &outDict) ===\n");
    fn_dict_dictout_t policy = (fn_dict_dictout_t)dlsym(mkb, "MKBGetPolicyStatus");
    if (policy) {
        CFDictionaryRef pol = NULL;
        int32_t r = policy(emptyDict, &pol);
        printf("  Result: %d (0x%x)\n", r, r);
        if (pol) {
            CFShow(pol);
            CFRelease(pol);
        }
    }

    // MKBSeshatDebug
    printf("\n=== MKBSeshatDebug() ===\n");
    typedef int32_t (*fn_void_t)(void);
    fn_void_t seshat = (fn_void_t)dlsym(mkb, "MKBSeshatDebug");
    if (seshat) {
        int32_t r = seshat();
        printf("  Result: %d (0x%x)\n", r, r);
    }

    // MKBKeyBagGetAKSHandle
    printf("\n=== MKBKeyBagGetAKSHandle ===\n");
    typedef int32_t (*fn_int32out_t)(int32_t *);
    fn_int32out_t aksHandle = (fn_int32out_t)dlsym(mkb, "MKBKeyBagGetAKSHandle");
    if (aksHandle) {
        int32_t handle = -1;
        int32_t r = aksHandle(&handle);
        printf("  Result: %d, handle: %d (0x%x)\n", r, handle, handle);
    }

    // Notification tokens
    printf("\n=== Notification Tokens ===\n");
    CFStringRef *tokens[] = {
        dlsym(mkb, "kMobileKeyBagLockStatusNotifyToken"),
        dlsym(mkb, "kMobileKeyBagPasscodeThresholdNotifyToken"),
        dlsym(mkb, "kMobileKeyBagUserChangedNotificationToken"),
        dlsym(mkb, "kMobileKeyBagUserStartedNotificationToken"),
    };
    const char *names[] = {
        "LockStatus", "PasscodeThreshold", "UserChanged", "UserStarted"
    };
    for (int i = 0; i < 4; i++) {
        if (tokens[i] && *tokens[i]) {
            char buf[256] = {};
            CFStringGetCString(*tokens[i], buf, sizeof(buf), kCFStringEncodingUTF8);
            printf("  %-25s = %s\n", names[i], buf);
        }
    }
    
    CFRelease(emptyDict);
    printf("\n=== Done ===\n");
    return 0;
}
