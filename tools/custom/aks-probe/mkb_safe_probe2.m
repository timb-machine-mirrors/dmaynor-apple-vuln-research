// mkb_safe_probe2.m — Phase 2: test remaining MKB functions, skip SetGracePeriod (crashes)

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <notify.h>

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MKB Safe Probe Phase 2 ===\n");
        printf("UID: %d\n\n", getuid());
        fflush(stdout);

        void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_LAZY);
        if (!mkb) { printf("[!] Cannot load\n"); return 1; }

        CFDictionaryRef emptyDict = CFDictionaryCreate(NULL, NULL, NULL, 0, NULL, NULL);

        // SetGracePeriod CRASHES with empty dict. Try with proper dict.
        printf("--- MKBDeviceSetGracePeriod (with GracePeriod key) ---\n");
        fflush(stdout);
        {
            typedef int32_t (*fn_t)(int32_t);
            fn_t fn = dlsym(mkb, "MKBDeviceSetGracePeriod");
            if (fn) {
                // Maybe it takes an int32_t, not a dict?
                printf("  Trying with int32_t arg=300... ");
                fflush(stdout);
                int32_t r = fn(300);
                printf("returned %d (0x%x)\n", r, r);
                fflush(stdout);
            }
        }

        // Function availability scan
        printf("\n--- Full function scan ---\n");
        fflush(stdout);
        const char *funcs[] = {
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
            NULL
        };

        for (int i = 0; funcs[i]; i++) {
            void *fn = dlsym(mkb, funcs[i]);
            printf("  %s: %s\n", funcs[i], fn ? "FOUND" : "not found");
        }
        fflush(stdout);

        // Test safe-looking found functions
        printf("\n--- Calling safe found functions ---\n");
        fflush(stdout);

        // MKBDeviceGetGracePeriod - likely returns current grace period
        {
            typedef int32_t (*fn_t)(CFDictionaryRef);
            void *fn = dlsym(mkb, "MKBDeviceGetGracePeriod");
            if (fn) {
                printf("  MKBDeviceGetGracePeriod: ");
                fflush(stdout);
                int32_t r = ((fn_t)fn)(emptyDict);
                printf("%d (0x%x)\n", r, r);
                fflush(stdout);
            }
        }

        // MKBDeviceHasPasscode
        {
            typedef int32_t (*fn_t)(CFDictionaryRef);
            void *fn = dlsym(mkb, "MKBDeviceHasPasscode");
            if (fn) {
                printf("  MKBDeviceHasPasscode: ");
                fflush(stdout);
                int32_t r = ((fn_t)fn)(emptyDict);
                printf("%d (0x%x)\n", r, r);
                fflush(stdout);
            }
        }

        // MKBDevicePINLength
        {
            typedef int32_t (*fn_t)(CFDictionaryRef);
            void *fn = dlsym(mkb, "MKBDevicePINLength");
            if (fn) {
                printf("  MKBDevicePINLength: ");
                fflush(stdout);
                int32_t r = ((fn_t)fn)(emptyDict);
                printf("%d (0x%x)\n", r, r);
                fflush(stdout);
            }
        }

        // MKBDeviceLockAssertionCreate - creates a lock assertion
        {
            typedef void* (*fn_t)(CFDictionaryRef);
            void *fn = dlsym(mkb, "MKBDeviceLockAssertionCreate");
            if (fn) {
                printf("  MKBDeviceLockAssertionCreate: ");
                fflush(stdout);
                void *assertion = ((fn_t)fn)(emptyDict);
                printf("%p\n", assertion);
                fflush(stdout);

                if (assertion) {
                    // Try to consume it
                    typedef int32_t (*consume_t)(void*);
                    consume_t consume = dlsym(mkb, "MKBDeviceLockAssertionConsume");
                    if (consume) {
                        printf("  MKBDeviceLockAssertionConsume: ");
                        fflush(stdout);
                        int32_t r = consume(assertion);
                        printf("%d (0x%x)\n", r, r);
                        fflush(stdout);
                    }
                }
            }
        }

        // MKBKeyBagCopyUUID - try handle 0
        {
            typedef CFDataRef (*fn_t)(int32_t);
            void *fn = dlsym(mkb, "MKBKeyBagCopyUUID");
            if (fn) {
                printf("  MKBKeyBagCopyUUID(0): ");
                fflush(stdout);
                CFDataRef uuid = ((fn_t)fn)(0);
                if (uuid && CFGetTypeID(uuid) == CFDataGetTypeID()) {
                    const uint8_t *bytes = CFDataGetBytePtr(uuid);
                    CFIndex len = CFDataGetLength(uuid);
                    printf("(%ld bytes) ", len);
                    for (CFIndex j = 0; j < len && j < 16; j++) printf("%02x", bytes[j]);
                    printf("\n");
                    CFRelease(uuid);
                } else {
                    printf("NULL\n");
                }
                fflush(stdout);
            }
        }

        // MKBKeyBagCopySEPKeyStoreUUID
        {
            typedef CFDataRef (*fn_t)(int32_t);
            void *fn = dlsym(mkb, "MKBKeyBagCopySEPKeyStoreUUID");
            if (fn) {
                printf("  MKBKeyBagCopySEPKeyStoreUUID(0): ");
                fflush(stdout);
                CFDataRef uuid = ((fn_t)fn)(0);
                if (uuid && CFGetTypeID(uuid) == CFDataGetTypeID()) {
                    const uint8_t *bytes = CFDataGetBytePtr(uuid);
                    CFIndex len = CFDataGetLength(uuid);
                    printf("(%ld bytes) ", len);
                    for (CFIndex j = 0; j < len && j < 16; j++) printf("%02x", bytes[j]);
                    printf("\n");
                    CFRelease(uuid);
                } else {
                    printf("NULL\n");
                }
                fflush(stdout);
            }
        }

        // Darwin notifications - check state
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
                printf("  %s: state=%llu\n", tokens[i], state);
                notify_cancel(token);
            } else {
                printf("  %s: failed (%u)\n", tokens[i], status);
            }
            fflush(stdout);
        }

        // Real-time monitoring test (1 second)
        printf("\n--- Lock state monitoring (1s) ---\n");
        fflush(stdout);
        {
            int token = 0;
            uint32_t status = notify_register_dispatch("com.apple.mobile.keybagd.lock_status",
                &token, dispatch_get_main_queue(), ^(int t) {
                    uint64_t state = 0;
                    notify_get_state(t, &state);
                    printf("  NOTIFICATION: lock_status changed! state=%llu\n", state);
                    fflush(stdout);
                });
            if (status == NOTIFY_STATUS_OK) {
                printf("  Registered for lock_status notifications (token=%d)\n", token);
                // Run for 1 second
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 1 * NSEC_PER_SEC),
                    dispatch_get_main_queue(), ^{
                        printf("  (monitoring complete, no events)\n");
                        exit(0);
                    });
                dispatch_main();
            }
        }

        CFRelease(emptyDict);
        printf("\n=== Probe complete ===\n");
    }
    return 0;
}
