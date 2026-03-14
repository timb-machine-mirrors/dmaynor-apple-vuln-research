// mkb_verify_probe2.m — Test MKBVerifyPasswordWithContext with correct calling convention
// Crash analysis: function calls [arg bytes] on second arg, meaning it expects CFDataRef

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MKB Verify Probe v2 ===\n");
        printf("UID: %d\n\n", getuid());
        fflush(stdout);

        void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_LAZY);
        if (!mkb) { printf("[!] Cannot load\n"); return 1; }

        // Check lock state before
        typedef CFDictionaryRef (*info_fn_t)(CFDictionaryRef);
        info_fn_t getInfo = dlsym(mkb, "MKBGetDeviceLockStateInfo");
        CFDictionaryRef emptyDict = CFDictionaryCreate(NULL, NULL, NULL, 0, NULL, NULL);

        printf("Lock state BEFORE verify:\n");
        fflush(stdout);
        if (getInfo) {
            CFDictionaryRef info = getInfo(emptyDict);
            if (info) NSLog(@"  %@", (__bridge NSDictionary*)info);
        }
        fflush(stdout);

        // Try MKBVerifyPasswordWithContext with different signatures
        // Hypothesis 1: (CFDataRef password, CFDataRef context)
        printf("\n--- Hypothesis: (CFDataRef pw, CFDataRef ctx) ---\n");
        fflush(stdout);
        {
            typedef int32_t (*fn_t)(CFDataRef, CFDataRef);
            fn_t fn = dlsym(mkb, "MKBVerifyPasswordWithContext");

            const char *pw = "wrong_password";
            CFDataRef pwData = CFDataCreate(NULL, (const uint8_t*)pw, strlen(pw));
            CFDataRef ctxData = CFDataCreate(NULL, (const uint8_t*)"", 0);

            printf("  VerifyPassword('wrong_password', empty_ctx): ");
            fflush(stdout);
            int32_t r = fn(pwData, ctxData);
            printf("ret=%d (0x%x)\n", r, r);
            fflush(stdout);

            CFRelease(pwData);
            CFRelease(ctxData);
        }

        // Check lock state after
        printf("\nLock state AFTER verify:\n");
        fflush(stdout);
        if (getInfo) {
            CFDictionaryRef info = getInfo(emptyDict);
            if (info) NSLog(@"  %@", (__bridge NSDictionary*)info);
        }
        fflush(stdout);

        // Test keybag create/unlock
        printf("\n--- MKBKeyBagCreateWithData ---\n");
        fflush(stdout);
        {
            typedef int32_t (*fn_t)(CFDataRef, int32_t*);
            fn_t fn = dlsym(mkb, "MKBKeyBagCreateWithData");
            if (fn) {
                uint8_t zeros[64] = {0};
                CFDataRef data = CFDataCreate(NULL, zeros, sizeof(zeros));
                int32_t handle = -1;
                printf("  CreateWithData(64 zeros): ");
                fflush(stdout);
                int32_t r = fn(data, &handle);
                printf("ret=%d (0x%x), handle=%d\n", r, r, handle);
                CFRelease(data);
                fflush(stdout);
            }
        }

        printf("\n--- MKBKeyBagUnlock ---\n");
        fflush(stdout);
        {
            typedef int32_t (*fn_t)(int32_t, CFDataRef);
            fn_t fn = dlsym(mkb, "MKBKeyBagUnlock");
            if (fn) {
                printf("  Unlock(0, NULL): ");
                fflush(stdout);
                int32_t r = fn(0, NULL);
                printf("ret=%d (0x%x)\n", r, r);
                fflush(stdout);

                const char *pw = "";
                CFDataRef emptyPw = CFDataCreate(NULL, (const uint8_t*)pw, 0);
                printf("  Unlock(0, empty): ");
                fflush(stdout);
                r = fn(0, emptyPw);
                printf("ret=%d (0x%x)\n", r, r);
                CFRelease(emptyPw);
                fflush(stdout);
            }
        }

        // Final lock state check
        printf("\nFinal lock state:\n");
        fflush(stdout);
        if (getInfo) {
            CFDictionaryRef info = getInfo(emptyDict);
            if (info) NSLog(@"  %@", (__bridge NSDictionary*)info);
        }

        CFRelease(emptyDict);
        printf("\n=== Probe complete ===\n");
    }
    return 0;
}
