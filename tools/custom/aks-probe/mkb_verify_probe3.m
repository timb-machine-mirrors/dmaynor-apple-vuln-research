// mkb_verify_probe3.m — Correct signature: (CFDataRef pw, CFDictionaryRef context)
// Crash trace: _MKBVerifyPasswordWithContext → should_use_memento → [context objectForKey:]

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MKB Verify Probe v3 ===\n");
        printf("UID: %d\n\n", getuid());
        fflush(stdout);

        void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_LAZY);
        if (!mkb) { printf("[!] Cannot load\n"); return 1; }

        CFDictionaryRef emptyDict = CFDictionaryCreate(NULL, NULL, NULL, 0, NULL, NULL);

        // Check lock state before
        typedef CFDictionaryRef (*info_fn_t)(CFDictionaryRef);
        info_fn_t getInfo = dlsym(mkb, "MKBGetDeviceLockStateInfo");

        printf("Lock state BEFORE:\n");
        fflush(stdout);
        if (getInfo) {
            CFDictionaryRef info = getInfo(emptyDict);
            if (info) NSLog(@"  %@", (__bridge NSDictionary*)info);
        }
        fflush(stdout);

        // Correct signature: (CFDataRef password, CFDictionaryRef context)
        typedef int32_t (*verify_fn_t)(CFDataRef, CFDictionaryRef);
        verify_fn_t verifyPw = dlsym(mkb, "MKBVerifyPasswordWithContext");

        if (verifyPw) {
            // Test with wrong password and empty context dict
            const char *pw = "wrong_password";
            CFDataRef pwData = CFDataCreate(NULL, (const uint8_t*)pw, strlen(pw));

            printf("\nVerifyPassword('wrong_password', {}): ");
            fflush(stdout);
            int32_t r = verifyPw(pwData, emptyDict);
            printf("ret=%d (0x%x)\n", r, r);
            fflush(stdout);

            CFRelease(pwData);

            // Check lock state after — did failed attempts increment?
            printf("\nLock state AFTER wrong password:\n");
            fflush(stdout);
            if (getInfo) {
                CFDictionaryRef info = getInfo(emptyDict);
                if (info) NSLog(@"  %@", (__bridge NSDictionary*)info);
            }
            fflush(stdout);

            // Test with empty password
            CFDataRef emptyPw = CFDataCreate(NULL, (const uint8_t*)"", 0);
            printf("\nVerifyPassword('', {}): ");
            fflush(stdout);
            r = verifyPw(emptyPw, emptyDict);
            printf("ret=%d (0x%x)\n", r, r);
            fflush(stdout);
            CFRelease(emptyPw);

            // Final state
            printf("\nFinal lock state:\n");
            fflush(stdout);
            if (getInfo) {
                CFDictionaryRef info = getInfo(emptyDict);
                if (info) NSLog(@"  %@", (__bridge NSDictionary*)info);
            }
            fflush(stdout);
        } else {
            printf("  Function not found\n");
        }

        // Also test MKBKeyBagUnlock and MKBKeyBagCreateWithData
        printf("\n--- MKBKeyBagUnlock(0, NULL) ---\n");
        fflush(stdout);
        {
            typedef int32_t (*fn_t)(int32_t, CFDataRef);
            fn_t fn = dlsym(mkb, "MKBKeyBagUnlock");
            if (fn) {
                int32_t r = fn(0, NULL);
                printf("  ret=%d (0x%x)\n", r, r);
            }
        }

        printf("\n--- MKBKeyBagCreateWithData(zeros) ---\n");
        fflush(stdout);
        {
            // Try: (CFDataRef data, int32_t *handle)
            typedef int32_t (*fn_t)(CFDataRef, int32_t*);
            fn_t fn = dlsym(mkb, "MKBKeyBagCreateWithData");
            if (fn) {
                uint8_t zeros[64] = {0};
                CFDataRef data = CFDataCreate(NULL, zeros, sizeof(zeros));
                int32_t handle = -1;
                int32_t r = fn(data, &handle);
                printf("  ret=%d (0x%x), handle=%d\n", r, r, handle);
                CFRelease(data);
            }
        }

        CFRelease(emptyDict);
        printf("\n=== Probe complete ===\n");
    }
    return 0;
}
