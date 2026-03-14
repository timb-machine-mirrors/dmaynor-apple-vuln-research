// mkb_deep_probe.m — Deep MobileKeyBag probing: password verify, grace period, keybag create, notifications
// Tests from Phase 11.3 recommendations
// Usage: clang -framework Foundation -framework MobileKeyBag -F/System/Library/PrivateFrameworks -o mkb_deep_probe mkb_deep_probe.m && ./mkb_deep_probe

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <notify.h>
#include <dispatch/dispatch.h>

// MobileKeyBag function types
typedef int32_t (*MKBGetDeviceLockState_t)(CFDictionaryRef);
typedef CFDictionaryRef (*MKBGetDeviceConfigurations_t)(CFDictionaryRef);
typedef CFDictionaryRef (*MKBGetDeviceLockStateInfo_t)(CFDictionaryRef);
typedef int32_t (*MKBDeviceFormattedForContentProtection_t)(CFDictionaryRef);
typedef int32_t (*MKBScreenLockEnabled_t)(CFDictionaryRef);
typedef int32_t (*MKBDeviceUnlockedSinceBoot_t)(CFDictionaryRef);
typedef int32_t (*MKBUserUnlockedSinceBoot_t)(CFDictionaryRef);
typedef int32_t (*MKBKeyBagKeyStashSupport_t)(CFDictionaryRef);
typedef int32_t (*MKBGetPolicyStatus_t)(CFDictionaryRef);
typedef int32_t (*MKBDeviceSetGracePeriod_t)(CFDictionaryRef);
typedef int32_t (*MKBKeyBagCreateWithData_t)(CFDataRef, CFDictionaryRef, void*);
typedef int32_t (*MKBVerifyPasswordWithContext_t)(CFDictionaryRef);
typedef int32_t (*MKBEventsRegister_t)(void*);
typedef int32_t (*MKBKeyBagCopySytemSecurityState_t)(CFDictionaryRef);
typedef int32_t (*MKBKeyBagGetSystemSecurityState_t)(CFDictionaryRef, void*);

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MobileKeyBag Deep Probe ===\n");
        printf("UID: %d\n\n", getuid());

        void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_LAZY);
        if (!mkb) {
            printf("[!] Cannot load MobileKeyBag: %s\n", dlerror());
            return 1;
        }
        printf("[+] MobileKeyBag loaded\n\n");

        CFDictionaryRef emptyDict = CFDictionaryCreate(NULL, NULL, NULL, 0, NULL, NULL);

        // ===== Test 1: MKBDeviceSetGracePeriod =====
        printf("=== Test 1: MKBDeviceSetGracePeriod ===\n");
        MKBDeviceSetGracePeriod_t setGP = dlsym(mkb, "MKBDeviceSetGracePeriod");
        if (setGP) {
            // Try to set grace period to 0 (immediate lock) and large value
            int32_t r;

            // Try with empty dict
            r = setGP(emptyDict);
            printf("  SetGracePeriod(empty): %d (0x%x)\n", r, r);

            // Try with GracePeriod key
            CFStringRef key = CFSTR("GracePeriod");
            int val0 = 0;
            CFNumberRef num0 = CFNumberCreate(NULL, kCFNumberIntType, &val0);
            CFDictionaryRef d0 = CFDictionaryCreate(NULL, (const void**)&key, (const void**)&num0, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
            r = setGP(d0);
            printf("  SetGracePeriod({GracePeriod:0}): %d (0x%x)\n", r, r);
            CFRelease(num0);
            CFRelease(d0);

            int val_big = 999999;
            CFNumberRef num_big = CFNumberCreate(NULL, kCFNumberIntType, &val_big);
            CFDictionaryRef d_big = CFDictionaryCreate(NULL, (const void**)&key, (const void**)&num_big, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
            r = setGP(d_big);
            printf("  SetGracePeriod({GracePeriod:999999}): %d (0x%x)\n", r, r);
            CFRelease(num_big);
            CFRelease(d_big);
        } else {
            printf("  Function not found\n");
        }

        // ===== Test 2: MKBVerifyPasswordWithContext =====
        printf("\n=== Test 2: MKBVerifyPasswordWithContext ===\n");
        MKBVerifyPasswordWithContext_t verifyPW = dlsym(mkb, "MKBVerifyPasswordWithContext");
        if (verifyPW) {
            int32_t r = verifyPW(emptyDict);
            printf("  VerifyPasswordWithContext(empty): %d (0x%x)\n", r, r);
        } else {
            printf("  Not found, trying alternative names...\n");
        }

        // Try alternate password verification functions
        const char *pw_funcs[] = {
            "MKBVerifyPassword",
            "MKBVerifyPasswordWithOptions",
            "MKBChangePassword",
            "MKBUnlockDevice",
            "MKBDeviceUnlockWithPasscode",
            "MKBKeyBagUnlock",
            "MKBKeyBagUnlockWithPasscode",
            "MKBVerifyPasscode",
            NULL
        };
        for (int i = 0; pw_funcs[i]; i++) {
            void *fn = dlsym(mkb, pw_funcs[i]);
            if (fn) {
                printf("  %s: FOUND at %p\n", pw_funcs[i], fn);
                // Don't call — might have side effects
            }
        }

        // ===== Test 3: MKBKeyBagCreateWithData =====
        printf("\n=== Test 3: MKBKeyBagCreateWithData ===\n");
        MKBKeyBagCreateWithData_t createBag = dlsym(mkb, "MKBKeyBagCreateWithData");
        if (createBag) {
            printf("  Function found at %p\n", createBag);
            // Create a minimal keybag data blob
            uint8_t fake_bag[64] = {0};
            CFDataRef data = CFDataCreate(NULL, fake_bag, sizeof(fake_bag));
            int32_t handle = 0;
            int32_t r = createBag(data, emptyDict, &handle);
            printf("  CreateWithData(64 zero bytes): %d (0x%x), handle=%d\n", r, r, handle);
            CFRelease(data);
        } else {
            printf("  Not found\n");
        }

        // ===== Test 4: Additional MKB functions =====
        printf("\n=== Test 4: Additional MKB function scan ===\n");
        const char *extra_funcs[] = {
            "MKBKeyBagCopySystemSecurityState",
            "MKBKeyBagGetSystemSecurityState",
            "MKBKeyBagCopyBackupBag",
            "MKBKeyBagCopyData",
            "MKBKeyBagCopyDataFromFileDescriptor",
            "MKBKeyBagCopyUUID",
            "MKBKeyBagGetAKSHandle",
            "MKBKeyBagGetDevice",
            "MKBGetDevicePasscodeType",
            "MKBGetDevicePasscodeComplexity",
            "MKBKeyBagBindKEK",
            "MKBKeyBagSetSystem",
            "MKBKeyBagUnlockWithPasscode",
            "MKBObliterateClassDKey",
            "MKBObliterateAllClassDKeys",
            "MKBKeyBagCreateBackupBag",
            "MKBKeyBagCreateEscrowBag",
            "MKBDeviceObliterateClassDKey",
            "MKBDeviceLockAssertion",
            "MKBDeviceLockAssertionCreate",
            "MKBDeviceLockAssertionConsume",
            "MKBDeviceLockAssertionRelease",
            "MKBEventsRegister",
            "MKBEventsUnregister",
            "MKBGetDeviceStatus",
            "MKBKeyBagChangeSystemSecurityPhase",
            "MKBKeyBagDelete",
            "MKBKeyBagItemWipe",
            "MKBKeyBagLock",
            "MKBKeyBagGenerateEscrowPasscode",
            "MKBKeyBagCopySytemSecurityState",
            NULL
        };

        for (int i = 0; extra_funcs[i]; i++) {
            void *fn = dlsym(mkb, extra_funcs[i]);
            if (fn) {
                printf("  [FOUND] %s at %p\n", extra_funcs[i], fn);
            }
        }

        // ===== Test 5: Call safe-looking found functions =====
        printf("\n=== Test 5: Calling safe info functions ===\n");

        // MKBGetDevicePasscodeType
        typedef int32_t (*MKBGetDevicePasscodeType_t)(CFDictionaryRef);
        MKBGetDevicePasscodeType_t getPCType = dlsym(mkb, "MKBGetDevicePasscodeType");
        if (getPCType) {
            int32_t r = getPCType(emptyDict);
            printf("  GetDevicePasscodeType: %d (0x%x)\n", r, r);
        }

        // MKBGetDevicePasscodeComplexity
        typedef int32_t (*MKBGetDevicePasscodeComplexity_t)(CFDictionaryRef);
        MKBGetDevicePasscodeComplexity_t getPCComplexity = dlsym(mkb, "MKBGetDevicePasscodeComplexity");
        if (getPCComplexity) {
            int32_t r = getPCComplexity(emptyDict);
            printf("  GetDevicePasscodeComplexity: %d (0x%x)\n", r, r);
        }

        // MKBGetDeviceStatus
        typedef CFDictionaryRef (*MKBGetDeviceStatus_t)(CFDictionaryRef);
        MKBGetDeviceStatus_t getStatus = dlsym(mkb, "MKBGetDeviceStatus");
        if (getStatus) {
            CFDictionaryRef status = getStatus(emptyDict);
            if (status && CFGetTypeID(status) == CFDictionaryGetTypeID()) {
                printf("  GetDeviceStatus: ");
                NSLog(@"%@", (__bridge NSDictionary *)status);
            } else {
                printf("  GetDeviceStatus: %p (not a dict or NULL)\n", status);
            }
        }

        // MKBKeyBagCopySystemSecurityState
        typedef CFDictionaryRef (*MKBKeyBagCopySystemSecurityState_t)(CFDictionaryRef);
        MKBKeyBagCopySystemSecurityState_t copySS = dlsym(mkb, "MKBKeyBagCopySystemSecurityState");
        if (copySS) {
            CFDictionaryRef ss = copySS(emptyDict);
            if (ss && CFGetTypeID(ss) == CFDictionaryGetTypeID()) {
                printf("  CopySystemSecurityState: ");
                NSLog(@"%@", (__bridge NSDictionary *)ss);
                CFRelease(ss);
            } else {
                printf("  CopySystemSecurityState: %p (not dict or NULL)\n", ss);
            }
        }

        // Also try the typo version
        typedef CFDictionaryRef (*MKBKeyBagCopySytemSecurityState_t)(CFDictionaryRef);
        MKBKeyBagCopySytemSecurityState_t copySS2 = dlsym(mkb, "MKBKeyBagCopySytemSecurityState");
        if (copySS2) {
            CFDictionaryRef ss = copySS2(emptyDict);
            if (ss && CFGetTypeID(ss) == CFDictionaryGetTypeID()) {
                printf("  CopySytemSecurityState (typo): ");
                NSLog(@"%@", (__bridge NSDictionary *)ss);
                CFRelease(ss);
            } else {
                printf("  CopySytemSecurityState (typo): %p\n", ss);
            }
        }

        // MKBDeviceLockAssertionCreate
        typedef void* (*MKBDeviceLockAssertionCreate_t)(CFDictionaryRef);
        MKBDeviceLockAssertionCreate_t lockAssert = dlsym(mkb, "MKBDeviceLockAssertionCreate");
        if (lockAssert) {
            void *assertion = lockAssert(emptyDict);
            printf("  DeviceLockAssertionCreate: %p\n", assertion);
            // If non-NULL, we got a lock assertion from unprivileged!
        }

        // ===== Test 6: Darwin Notification Monitoring =====
        printf("\n=== Test 6: Darwin Notification Monitoring (3s) ===\n");
        const char *tokens[] = {
            "com.apple.mobile.keybagd.lock_status",
            "com.apple.mobile.keybagd.passcode_threshold",
            "com.apple.mobile.keybagd.user_changed",
            "com.apple.mobile.keybagd.user_started",
            "com.apple.mobile.keybagd.first_unlock",
            NULL
        };

        for (int i = 0; tokens[i]; i++) {
            int token = 0;
            uint32_t status = notify_register_check(tokens[i], &token);
            if (status == NOTIFY_STATUS_OK) {
                int check = 0;
                notify_check(token, &check);
                printf("  [%s] registered OK, check=%d\n", tokens[i], check);

                // Get current state
                uint64_t state = 0;
                notify_get_state(token, &state);
                printf("    state=%llu\n", state);

                notify_cancel(token);
            } else {
                printf("  [%s] register failed: %u\n", tokens[i], status);
            }
        }

        // ===== Test 7: MKBKeyBagCopyUUID =====
        printf("\n=== Test 7: Keybag UUID ===\n");
        typedef CFDataRef (*MKBKeyBagCopyUUID_t)(int32_t);
        MKBKeyBagCopyUUID_t copyUUID = dlsym(mkb, "MKBKeyBagCopyUUID");
        if (copyUUID) {
            // Try handle 0 (system keybag)
            for (int h = 0; h < 5; h++) {
                CFDataRef uuid = copyUUID(h);
                if (uuid && CFGetTypeID(uuid) == CFDataGetTypeID()) {
                    const uint8_t *bytes = CFDataGetBytePtr(uuid);
                    CFIndex len = CFDataGetLength(uuid);
                    printf("  Keybag %d UUID (%ld bytes): ", h, len);
                    for (CFIndex j = 0; j < len && j < 16; j++) {
                        printf("%02x", bytes[j]);
                    }
                    printf("\n");
                    CFRelease(uuid);
                } else {
                    printf("  Keybag %d UUID: NULL\n", h);
                }
            }
        }

        CFRelease(emptyDict);
        printf("\n=== Deep probe complete ===\n");
    }
    return 0;
}
