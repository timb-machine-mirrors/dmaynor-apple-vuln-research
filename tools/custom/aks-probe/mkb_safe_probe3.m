// mkb_safe_probe3.m — Phase 3: skip SetGracePeriod entirely, test all other functions

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <notify.h>

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MKB Safe Probe Phase 3 ===\n");
        printf("UID: %d\n\n", getuid());
        fflush(stdout);

        void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_LAZY);
        if (!mkb) { printf("[!] Cannot load\n"); return 1; }

        CFDictionaryRef emptyDict = CFDictionaryCreate(NULL, NULL, NULL, 0, NULL, NULL);

        // Function scan
        printf("--- Full function scan ---\n");
        fflush(stdout);
        const char *all_funcs[] = {
            "MKBVerifyPassword", "MKBVerifyPasswordWithContext",
            "MKBKeyBagCreateWithData", "MKBKeyBagCopyBackupBag",
            "MKBKeyBagCopyData", "MKBKeyBagCopyUUID",
            "MKBKeyBagGetAKSHandle", "MKBKeyBagGetDevice",
            "MKBKeyBagSetSystem", "MKBObliterateClassDKey",
            "MKBDeviceObliterateClassDKey",
            "MKBDeviceLockAssertionCreate", "MKBDeviceLockAssertionConsume",
            "MKBDeviceLockAssertionRelease",
            "MKBEventsRegister", "MKBEventsUnregister",
            "MKBKeyBagChangeSystemSecurityPhase",
            "MKBKeyBagDelete", "MKBKeyBagLock",
            "MKBKeyBagForceClose", "MKBKeyBagOpen",
            "MKBDeviceHasPasscode", "MKBDevicePINLength",
            "MKBKeyBagCreateEscrowBag",
            "MKBKeyBagGenerateEscrowPasscode",
            "MKBDeviceGetGracePeriod",
            "MKBKeyBagCopySEPKeyStoreUUID",
            "MKBKeyBagUnlock",
            "MKBDevicePasscodeIsEnabled",
            "MKBDeviceGetPasscodeMinLength",
            "MKBDeviceGetPasscodeMaxLength",
            "MKBGetDevicePasscodeInfo",
            "MKBDeviceGetFailedAttempts",
            "MKBDeviceGetBOff",
            "MKBDeviceGetLockState",
            "MKBDeviceSetPasscode",
            "MKBDeviceClearPasscode",
            "MKBDeviceChangePasscode",
            "MKBKeyBagCopyAllKeyBags",
            "MKBGetDevicePasscodeEnabled",
            NULL
        };

        int found_count = 0;
        for (int i = 0; all_funcs[i]; i++) {
            void *fn = dlsym(mkb, all_funcs[i]);
            if (fn) {
                printf("  [FOUND] %s\n", all_funcs[i]);
                found_count++;
            }
        }
        printf("  Total found: %d\n\n", found_count);
        fflush(stdout);

        // Test safe found functions
        printf("--- Testing safe functions ---\n\n");
        fflush(stdout);

        // MKBDeviceGetGracePeriod
        {
            typedef int32_t (*fn_t)(CFDictionaryRef);
            void *fn = dlsym(mkb, "MKBDeviceGetGracePeriod");
            if (fn) {
                printf("MKBDeviceGetGracePeriod(empty): ");
                fflush(stdout);
                int32_t r = ((fn_t)fn)(emptyDict);
                printf("%d\n", r);
                fflush(stdout);
            }
        }

        // MKBDeviceHasPasscode
        {
            typedef int32_t (*fn_t)(CFDictionaryRef);
            void *fn = dlsym(mkb, "MKBDeviceHasPasscode");
            if (fn) {
                printf("MKBDeviceHasPasscode(empty): ");
                fflush(stdout);
                int32_t r = ((fn_t)fn)(emptyDict);
                printf("%d\n", r);
                fflush(stdout);
            }
        }

        // MKBDevicePINLength
        {
            typedef int32_t (*fn_t)(CFDictionaryRef);
            void *fn = dlsym(mkb, "MKBDevicePINLength");
            if (fn) {
                printf("MKBDevicePINLength(empty): ");
                fflush(stdout);
                int32_t r = ((fn_t)fn)(emptyDict);
                printf("%d\n", r);
                fflush(stdout);
            }
        }

        // MKBDevicePasscodeIsEnabled
        {
            typedef int32_t (*fn_t)(CFDictionaryRef);
            void *fn = dlsym(mkb, "MKBDevicePasscodeIsEnabled");
            if (fn) {
                printf("MKBDevicePasscodeIsEnabled(empty): ");
                fflush(stdout);
                int32_t r = ((fn_t)fn)(emptyDict);
                printf("%d\n", r);
                fflush(stdout);
            }
        }

        // MKBKeyBagCopyUUID(0) - system keybag
        {
            typedef CFDataRef (*fn_t)(int32_t);
            void *fn = dlsym(mkb, "MKBKeyBagCopyUUID");
            if (fn) {
                printf("MKBKeyBagCopyUUID(0): ");
                fflush(stdout);
                CFDataRef uuid = ((fn_t)fn)(0);
                if (uuid && CFGetTypeID(uuid) == CFDataGetTypeID()) {
                    const uint8_t *b = CFDataGetBytePtr(uuid);
                    CFIndex len = CFDataGetLength(uuid);
                    printf("(%ld bytes) ", len);
                    for (CFIndex j = 0; j < len && j < 16; j++) printf("%02x", b[j]);
                    printf("\n");
                    CFRelease(uuid);
                } else {
                    printf("NULL or not data\n");
                }
                fflush(stdout);
            }
        }

        // MKBKeyBagCopySEPKeyStoreUUID(0)
        {
            typedef CFDataRef (*fn_t)(int32_t);
            void *fn = dlsym(mkb, "MKBKeyBagCopySEPKeyStoreUUID");
            if (fn) {
                printf("MKBKeyBagCopySEPKeyStoreUUID(0): ");
                fflush(stdout);
                CFDataRef uuid = ((fn_t)fn)(0);
                if (uuid && CFGetTypeID(uuid) == CFDataGetTypeID()) {
                    const uint8_t *b = CFDataGetBytePtr(uuid);
                    CFIndex len = CFDataGetLength(uuid);
                    printf("(%ld bytes) ", len);
                    for (CFIndex j = 0; j < len && j < 16; j++) printf("%02x", b[j]);
                    printf("\n");
                    CFRelease(uuid);
                } else {
                    printf("NULL or not data\n");
                }
                fflush(stdout);
            }
        }

        // MKBDeviceLockAssertionCreate
        {
            typedef void* (*fn_t)(CFDictionaryRef);
            void *fn = dlsym(mkb, "MKBDeviceLockAssertionCreate");
            if (fn) {
                printf("MKBDeviceLockAssertionCreate(empty): ");
                fflush(stdout);
                void *assertion = ((fn_t)fn)(emptyDict);
                printf("%p\n", assertion);
                fflush(stdout);
            }
        }

        // MKBKeyBagGetAKSHandle(0) - system keybag AKS handle
        {
            typedef int32_t (*fn_t)(int32_t, int32_t*);
            void *fn = dlsym(mkb, "MKBKeyBagGetAKSHandle");
            if (fn) {
                int32_t handle = 0;
                printf("MKBKeyBagGetAKSHandle(0): ");
                fflush(stdout);
                int32_t r = ((fn_t)fn)(0, &handle);
                printf("ret=%d handle=%d\n", r, handle);
                fflush(stdout);
            }
        }

        // MKBKeyBagGetDevice(0) - system keybag device
        {
            typedef int32_t (*fn_t)(int32_t, int32_t*);
            void *fn = dlsym(mkb, "MKBKeyBagGetDevice");
            if (fn) {
                int32_t dev = 0;
                printf("MKBKeyBagGetDevice(0): ");
                fflush(stdout);
                int32_t r = ((fn_t)fn)(0, &dev);
                printf("ret=%d dev=%d\n", r, dev);
                fflush(stdout);
            }
        }

        // MKBKeyBagCopyData(0) - system keybag data
        {
            typedef int32_t (*fn_t)(int32_t, CFDataRef*);
            void *fn = dlsym(mkb, "MKBKeyBagCopyData");
            if (fn) {
                CFDataRef data = NULL;
                printf("MKBKeyBagCopyData(0): ");
                fflush(stdout);
                int32_t r = ((fn_t)fn)(0, &data);
                if (data && CFGetTypeID(data) == CFDataGetTypeID()) {
                    printf("ret=%d (%ld bytes)\n", r, CFDataGetLength(data));
                    CFRelease(data);
                } else {
                    printf("ret=%d (NULL)\n", r);
                }
                fflush(stdout);
            }
        }

        // Darwin notifications
        printf("\n--- Darwin notification state ---\n");
        fflush(stdout);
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
                uint64_t state = 0;
                notify_get_state(token, &state);
                printf("  %s: state=%llu\n", tokens[i], state);
                notify_cancel(token);
            }
            fflush(stdout);
        }

        CFRelease(emptyDict);
        printf("\n=== Probe complete ===\n");
    }
    return 0;
}
