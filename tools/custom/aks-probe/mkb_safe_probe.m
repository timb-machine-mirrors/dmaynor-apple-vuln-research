// mkb_safe_probe.m — Safe MobileKeyBag probing: test each function carefully
// Flush stdout before each call to capture output even on crash

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <notify.h>
#include <signal.h>
#include <setjmp.h>

static void *mkb = NULL;
static CFDictionaryRef emptyDict = NULL;

// Call a void->int32 function with empty dict, safely
static void try_int_func(const char *name) {
    typedef int32_t (*fn_t)(CFDictionaryRef);
    fn_t fn = dlsym(mkb, name);
    if (!fn) {
        printf("  %s: not found\n", name);
        fflush(stdout);
        return;
    }
    printf("  %s: found, calling... ", name);
    fflush(stdout);
    int32_t r = fn(emptyDict);
    printf("returned %d (0x%x)\n", r, r);
    fflush(stdout);
}

// Call a void->CFDictionaryRef function with empty dict, safely
static void try_dict_func(const char *name) {
    typedef CFDictionaryRef (*fn_t)(CFDictionaryRef);
    fn_t fn = dlsym(mkb, name);
    if (!fn) {
        printf("  %s: not found\n", name);
        fflush(stdout);
        return;
    }
    printf("  %s: found, calling... ", name);
    fflush(stdout);
    CFDictionaryRef result = fn(emptyDict);
    if (result && CFGetTypeID(result) == CFDictionaryGetTypeID()) {
        printf("returned dict:\n");
        NSLog(@"    %@", (__bridge NSDictionary *)result);
    } else if (result) {
        printf("returned non-dict: %p (typeID=%lu)\n", result, CFGetTypeID(result));
    } else {
        printf("returned NULL\n");
    }
    fflush(stdout);
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MKB Safe Probe ===\n");
        printf("UID: %d, PID: %d\n\n", getuid(), getpid());
        fflush(stdout);

        mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_LAZY);
        if (!mkb) { printf("[!] Cannot load\n"); return 1; }

        emptyDict = CFDictionaryCreate(NULL, NULL, NULL, 0, NULL, NULL);

        // Phase 1: int32 functions
        printf("--- Int32 return functions ---\n");
        fflush(stdout);

        try_int_func("MKBGetDeviceLockState");
        try_int_func("MKBDeviceFormattedForContentProtection");
        try_int_func("MKBDeviceSupportsContentProtection");
        try_int_func("MKBScreenLockEnabled");
        try_int_func("MKBDeviceUnlockedSinceBoot");
        try_int_func("MKBUserUnlockedSinceBoot");
        try_int_func("MKBKeyBagKeyStashSupport");
        try_int_func("MKBKeyBagMementoIsSupported");
        try_int_func("MKBGetPolicyStatus");
        try_int_func("MKBGetDevicePasscodeType");
        try_int_func("MKBGetDevicePasscodeComplexity");

        // Phase 2: Dict return functions
        printf("\n--- Dict return functions ---\n");
        fflush(stdout);

        try_dict_func("MKBGetDeviceConfigurations");
        try_dict_func("MKBGetDeviceLockStateInfo");
        try_dict_func("MKBGetDeviceStatus");
        try_dict_func("MKBKeyBagCopySystemSecurityState");
        try_dict_func("MKBKeyBagCopySytemSecurityState");

        // Phase 3: MKBDeviceSetGracePeriod
        printf("\n--- MKBDeviceSetGracePeriod ---\n");
        fflush(stdout);
        {
            typedef int32_t (*fn_t)(CFDictionaryRef);
            fn_t fn = dlsym(mkb, "MKBDeviceSetGracePeriod");
            if (fn) {
                printf("  Found, calling with empty dict... ");
                fflush(stdout);
                int32_t r = fn(emptyDict);
                printf("returned %d (0x%x)\n", r, r);
                fflush(stdout);
            } else {
                printf("  Not found\n");
            }
        }

        // Phase 4: Scan for all MKB exports
        printf("\n--- Function availability scan ---\n");
        fflush(stdout);
        const char *funcs[] = {
            "MKBVerifyPassword", "MKBVerifyPasswordWithContext", "MKBVerifyPasswordWithOptions",
            "MKBChangePassword", "MKBUnlockDevice", "MKBDeviceUnlockWithPasscode",
            "MKBKeyBagUnlock", "MKBKeyBagUnlockWithPasscode", "MKBVerifyPasscode",
            "MKBKeyBagCreateWithData", "MKBKeyBagCopyBackupBag", "MKBKeyBagCopyData",
            "MKBKeyBagCopyUUID", "MKBKeyBagGetAKSHandle", "MKBKeyBagGetDevice",
            "MKBKeyBagBindKEK", "MKBKeyBagSetSystem", "MKBObliterateClassDKey",
            "MKBObliterateAllClassDKeys", "MKBKeyBagCreateBackupBag",
            "MKBKeyBagCreateEscrowBag", "MKBDeviceObliterateClassDKey",
            "MKBDeviceLockAssertion", "MKBDeviceLockAssertionCreate",
            "MKBDeviceLockAssertionConsume", "MKBDeviceLockAssertionRelease",
            "MKBEventsRegister", "MKBEventsUnregister",
            "MKBKeyBagChangeSystemSecurityPhase", "MKBKeyBagDelete",
            "MKBKeyBagItemWipe", "MKBKeyBagLock",
            "MKBKeyBagGenerateEscrowPasscode",
            "MKBKeyBagForceClose", "MKBKeyBagOpen",
            "MKBDevicePINLength", "MKBDeviceHasPasscode",
            NULL
        };

        for (int i = 0; funcs[i]; i++) {
            void *fn = dlsym(mkb, funcs[i]);
            if (fn) printf("  [FOUND] %s\n", funcs[i]);
        }
        fflush(stdout);

        // Phase 5: Darwin notifications
        printf("\n--- Darwin notification state ---\n");
        fflush(stdout);
        const char *tokens[] = {
            "com.apple.mobile.keybagd.lock_status",
            "com.apple.mobile.keybagd.passcode_threshold",
            "com.apple.mobile.keybagd.user_changed",
            "com.apple.mobile.keybagd.user_started",
            "com.apple.mobile.keybagd.first_unlock",
            "com.apple.mobile.keybagd.device_locked",
            NULL
        };

        for (int i = 0; tokens[i]; i++) {
            int token = 0;
            uint32_t status = notify_register_check(tokens[i], &token);
            if (status == NOTIFY_STATUS_OK) {
                uint64_t state = 0;
                notify_get_state(token, &state);
                int check = 0;
                notify_check(token, &check);
                printf("  %s: state=%llu, check=%d\n", tokens[i], state, check);
                notify_cancel(token);
            } else {
                printf("  %s: failed (%u)\n", tokens[i], status);
            }
            fflush(stdout);
        }

        CFRelease(emptyDict);
        printf("\n=== Probe complete ===\n");
    }
    return 0;
}
