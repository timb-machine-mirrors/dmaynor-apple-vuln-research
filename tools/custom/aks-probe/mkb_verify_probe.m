// mkb_verify_probe.m — Test MKBVerifyPasswordWithContext and MKBEventsRegister
// DO NOT call MKBDeviceObliterateClassDKey — destructive

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <notify.h>

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MKB Verify & Events Probe ===\n");
        printf("UID: %d\n\n", getuid());
        fflush(stdout);

        void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_LAZY);
        if (!mkb) { printf("[!] Cannot load\n"); return 1; }

        // ===== Test 1: MKBVerifyPasswordWithContext =====
        printf("--- MKBVerifyPasswordWithContext ---\n");
        fflush(stdout);
        {
            // Function signature from headers/RE:
            // int32_t MKBVerifyPasswordWithContext(CFDataRef password, CFDictionaryRef context, CFDictionaryRef *outInfo)
            typedef int32_t (*fn_t)(CFDataRef, CFDictionaryRef, CFDictionaryRef*);
            fn_t fn = dlsym(mkb, "MKBVerifyPasswordWithContext");
            if (!fn) {
                printf("  Not found\n");
            } else {
                CFDictionaryRef emptyDict = CFDictionaryCreate(NULL, NULL, NULL, 0, NULL, NULL);

                // Test 1a: NULL password
                printf("  Test 1a: NULL password... ");
                fflush(stdout);
                CFDictionaryRef outInfo = NULL;
                int32_t r = fn(NULL, emptyDict, &outInfo);
                printf("ret=%d (0x%x)\n", r, r);
                if (outInfo) {
                    NSLog(@"  outInfo: %@", (__bridge NSDictionary*)outInfo);
                }
                fflush(stdout);

                // Test 1b: empty password
                printf("  Test 1b: empty password... ");
                fflush(stdout);
                uint8_t empty[1] = {0};
                CFDataRef emptyPw = CFDataCreate(NULL, empty, 0);
                outInfo = NULL;
                r = fn(emptyPw, emptyDict, &outInfo);
                printf("ret=%d (0x%x)\n", r, r);
                if (outInfo) {
                    NSLog(@"  outInfo: %@", (__bridge NSDictionary*)outInfo);
                }
                CFRelease(emptyPw);
                fflush(stdout);

                // Test 1c: "test" password (obviously wrong)
                printf("  Test 1c: 'test' password... ");
                fflush(stdout);
                const char *pw = "test";
                CFDataRef testPw = CFDataCreate(NULL, (const uint8_t *)pw, strlen(pw));
                outInfo = NULL;
                r = fn(testPw, emptyDict, &outInfo);
                printf("ret=%d (0x%x)\n", r, r);
                if (outInfo) {
                    NSLog(@"  outInfo: %@", (__bridge NSDictionary*)outInfo);
                }
                CFRelease(testPw);
                fflush(stdout);

                // Check if failed attempts counter changed
                printf("\n  Checking if failed attempts changed...\n");
                fflush(stdout);
                typedef CFDictionaryRef (*info_fn_t)(CFDictionaryRef);
                info_fn_t getInfo = dlsym(mkb, "MKBGetDeviceLockStateInfo");
                if (getInfo) {
                    CFDictionaryRef info = getInfo(emptyDict);
                    if (info) {
                        NSLog(@"  Lock state after verify: %@", (__bridge NSDictionary*)info);
                    }
                }
                fflush(stdout);

                CFRelease(emptyDict);
            }
        }

        // ===== Test 2: MKBKeyBagCreateWithData =====
        printf("\n--- MKBKeyBagCreateWithData ---\n");
        fflush(stdout);
        {
            // int32_t MKBKeyBagCreateWithData(CFDataRef data, CFDictionaryRef options, int32_t *handle)
            typedef int32_t (*fn_t)(CFDataRef, CFDictionaryRef, int32_t*);
            fn_t fn = dlsym(mkb, "MKBKeyBagCreateWithData");
            if (!fn) {
                printf("  Not found\n");
            } else {
                CFDictionaryRef emptyDict = CFDictionaryCreate(NULL, NULL, NULL, 0, NULL, NULL);

                // Try with minimal data
                printf("  Creating with 64 zero bytes... ");
                fflush(stdout);
                uint8_t zeros[64] = {0};
                CFDataRef data = CFDataCreate(NULL, zeros, sizeof(zeros));
                int32_t handle = -1;
                int32_t r = fn(data, emptyDict, &handle);
                printf("ret=%d (0x%x), handle=%d\n", r, r, handle);
                CFRelease(data);
                fflush(stdout);

                // Try with NULL data
                printf("  Creating with NULL data... ");
                fflush(stdout);
                handle = -1;
                r = fn(NULL, emptyDict, &handle);
                printf("ret=%d (0x%x), handle=%d\n", r, r, handle);
                fflush(stdout);

                CFRelease(emptyDict);
            }
        }

        // ===== Test 3: MKBKeyBagUnlock =====
        printf("\n--- MKBKeyBagUnlock ---\n");
        fflush(stdout);
        {
            // int32_t MKBKeyBagUnlock(int32_t handle, CFDataRef passcode)
            typedef int32_t (*fn_t)(int32_t, CFDataRef);
            fn_t fn = dlsym(mkb, "MKBKeyBagUnlock");
            if (!fn) {
                printf("  Not found\n");
            } else {
                printf("  Unlock handle 0 with NULL passcode... ");
                fflush(stdout);
                int32_t r = fn(0, NULL);
                printf("ret=%d (0x%x)\n", r, r);
                fflush(stdout);
            }
        }

        // ===== Test 4: MKBEventsRegister =====
        printf("\n--- MKBEventsRegister ---\n");
        fflush(stdout);
        {
            // Likely: int32_t MKBEventsRegister(void *callback_block)
            // Too risky without knowing exact signature, skip calling
            void *fn = dlsym(mkb, "MKBEventsRegister");
            printf("  Found: %s at %p\n", fn ? "YES" : "NO", fn);

            void *fn2 = dlsym(mkb, "MKBEventsUnregister");
            printf("  Unregister found: %s at %p\n", fn2 ? "YES" : "NO", fn2);
            fflush(stdout);
        }

        // ===== Test 5: DeviceObliterateClassDKey — DO NOT CALL, just check existence =====
        printf("\n--- MKBDeviceObliterateClassDKey ---\n");
        fflush(stdout);
        {
            void *fn = dlsym(mkb, "MKBDeviceObliterateClassDKey");
            printf("  Found: %s (NOT CALLING — destructive)\n", fn ? "YES" : "NO");
            fflush(stdout);
        }

        // ===== Summary: Monitor lock state via Darwin notifications =====
        printf("\n--- Darwin notification monitoring (2s) ---\n");
        fflush(stdout);

        int token = 0;
        uint32_t status = notify_register_dispatch("com.apple.mobile.keybagd.lock_status",
            &token, dispatch_get_main_queue(), ^(int t) {
                uint64_t state = 0;
                notify_get_state(t, &state);
                printf("  EVENT: lock_status changed to %llu\n", state);
                fflush(stdout);
            });

        if (status == NOTIFY_STATUS_OK) {
            printf("  Registered for lock events (token=%d)\n", token);
            fflush(stdout);

            dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC),
                dispatch_get_main_queue(), ^{
                    printf("  (no events in 2s)\n\n=== Probe complete ===\n");
                    exit(0);
                });
            dispatch_main();
        } else {
            printf("  Registration failed: %u\n", status);
        }

        printf("\n=== Probe complete ===\n");
    }
    return 0;
}
