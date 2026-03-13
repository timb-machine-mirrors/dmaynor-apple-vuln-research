// mkb_minimal_probe.m — Minimal MKB probe, one function at a time
// Authorized security research on MacBook Neo (A18 Pro)

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MKB Minimal Probe ===\n");
        printf("PID: %d, UID: %d\n\n", getpid(), getuid());

        void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_NOW);
        if (!mkb) {
            printf("[FATAL] Cannot load MobileKeyBag.framework\n");
            return 1;
        }
        printf("Framework loaded\n");

        // First, just list all the symbols to confirm they resolve
        const char *funcNames[] = {
            "MKBGetDeviceLockState",
            "MKBDeviceFormattedForContentProtection",
            "MKBDeviceSupportsContentProtection",
            "MKBDeviceUnlockedSinceBoot",
            "MKBUserUnlockedSinceBoot",
            "MKBScreenLockEnabled",
            "MKBGetDeviceLockStateIndirect",
            "MKBKeyBagKeyStashSupport",
            "MKBKeyBagMementoIsSupported",
            "MKBKeyBagMementoGetBlobState",
            "MKBDeviceGetGracePeriod",
            "MKBGetDeviceLockStateInfo",
            "MKBGetDeviceConfigurations",
            "MKBGetPolicyStatus",
            "MKBSetLogFunction",
            "MKBSeshatDebug",
            "MKBKeyBagGetAKSHandle",
            "MKBEventsRegister",
            "MKBLockDevice",
            "MKBUnlockDevice",
            "MKBDeviceObliterateClassDKey",
            NULL
        };

        printf("\n=== Symbol Resolution ===\n");
        for (int i = 0; funcNames[i]; i++) {
            void *sym = dlsym(mkb, funcNames[i]);
            printf("  %-45s %s\n", funcNames[i], sym ? "FOUND" : "NOT FOUND");
        }

        // Test ONE function at a time, starting with the safest
        printf("\n=== Testing MKBGetDeviceLockState ===\n");
        // Check disassembly first — it might take no args and return int32_t
        // Or it might take a dict out-param
        typedef int32_t (*fn_void_t)(void);
        fn_void_t f1 = (fn_void_t)dlsym(mkb, "MKBGetDeviceLockState");
        if (f1) {
            printf("  Calling MKBGetDeviceLockState()...\n");
            int32_t r = f1();
            printf("  Result: %d (0x%x)\n", r, r);
        }

        printf("\n=== Testing MKBDeviceSupportsContentProtection ===\n");
        fn_void_t f2 = (fn_void_t)dlsym(mkb, "MKBDeviceSupportsContentProtection");
        if (f2) {
            printf("  Calling MKBDeviceSupportsContentProtection()...\n");
            int32_t r = f2();
            printf("  Result: %d (0x%x)\n", r, r);
        }

        printf("\n=== Testing MKBDeviceUnlockedSinceBoot ===\n");
        fn_void_t f3 = (fn_void_t)dlsym(mkb, "MKBDeviceUnlockedSinceBoot");
        if (f3) {
            printf("  Calling MKBDeviceUnlockedSinceBoot()...\n");
            int32_t r = f3();
            printf("  Result: %d (0x%x)\n", r, r);
        }

        printf("\n=== Testing MKBScreenLockEnabled ===\n");
        fn_void_t f4 = (fn_void_t)dlsym(mkb, "MKBScreenLockEnabled");
        if (f4) {
            printf("  Calling MKBScreenLockEnabled()...\n");
            int32_t r = f4();
            printf("  Result: %d (0x%x)\n", r, r);
        }

        printf("\n=== Testing MKBDeviceGetGracePeriod ===\n");
        fn_void_t f5 = (fn_void_t)dlsym(mkb, "MKBDeviceGetGracePeriod");
        if (f5) {
            printf("  Calling MKBDeviceGetGracePeriod()...\n");
            int32_t r = f5();
            printf("  Result: %d (0x%x)\n", r, r);
        }

        printf("\n=== Testing MKBKeyBagKeyStashSupport ===\n");
        fn_void_t f6 = (fn_void_t)dlsym(mkb, "MKBKeyBagKeyStashSupport");
        if (f6) {
            printf("  Calling MKBKeyBagKeyStashSupport()...\n");
            int32_t r = f6();
            printf("  Result: %d (0x%x)\n", r, r);
        }

        printf("\n=== Testing MKBUserUnlockedSinceBoot ===\n");
        fn_void_t f7 = (fn_void_t)dlsym(mkb, "MKBUserUnlockedSinceBoot");
        if (f7) {
            printf("  Calling MKBUserUnlockedSinceBoot()...\n");
            int32_t r = f7();
            printf("  Result: %d (0x%x)\n", r, r);
        }

        printf("\n=== Testing MKBDeviceFormattedForContentProtection ===\n");
        fn_void_t f8 = (fn_void_t)dlsym(mkb, "MKBDeviceFormattedForContentProtection");
        if (f8) {
            printf("  Calling MKBDeviceFormattedForContentProtection()...\n");
            int32_t r = f8();
            printf("  Result: %d (0x%x)\n", r, r);
        }

        // These functions likely need dict out-param
        printf("\n=== Testing MKBGetDeviceLockStateInfo ===\n");
        typedef int32_t (*fn_dictout_t)(CFDictionaryRef *);
        fn_dictout_t f9 = (fn_dictout_t)dlsym(mkb, "MKBGetDeviceLockStateInfo");
        if (f9) {
            CFDictionaryRef info = NULL;
            printf("  Calling MKBGetDeviceLockStateInfo(&info)...\n");
            int32_t r = f9(&info);
            printf("  Result: %d (0x%x)\n", r, r);
            if (info && r == 0) {
                NSString *desc = [(__bridge NSDictionary *)info description];
                printf("  Info: %s\n", [desc UTF8String]);
            }
        }

        printf("\n=== Testing MKBGetDeviceConfigurations ===\n");
        fn_dictout_t f10 = (fn_dictout_t)dlsym(mkb, "MKBGetDeviceConfigurations");
        if (f10) {
            CFDictionaryRef config = NULL;
            printf("  Calling MKBGetDeviceConfigurations(&config)...\n");
            int32_t r = f10(&config);
            printf("  Result: %d (0x%x)\n", r, r);
            if (config && r == 0) {
                NSString *desc = [(__bridge NSDictionary *)config description];
                printf("  Config: %s\n", [desc UTF8String]);
            }
        }

        // Notification tokens
        printf("\n=== Notification Tokens ===\n");
        CFStringRef *lockToken = (CFStringRef *)dlsym(mkb, "kMobileKeyBagLockStatusNotifyToken");
        if (lockToken && *lockToken) {
            printf("  Lock status token: %s\n", CFStringGetCStringPtr(*lockToken, kCFStringEncodingUTF8) ?: "(non-ASCII)");
        }

        printf("\n=== Probe complete ===\n");
    }
    return 0;
}
