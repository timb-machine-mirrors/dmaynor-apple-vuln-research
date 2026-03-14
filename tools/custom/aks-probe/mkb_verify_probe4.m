// mkb_verify_probe4.m — Args reversed: (CFDictionaryRef context, CFDataRef password)

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MKB Verify Probe v4 ===\n");
        printf("UID: %d\n\n", getuid());
        fflush(stdout);

        void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_LAZY);
        if (!mkb) { printf("[!] Cannot load\n"); return 1; }

        CFDictionaryRef emptyDict = CFDictionaryCreate(NULL, NULL, NULL, 0, NULL, NULL);

        typedef CFDictionaryRef (*info_fn_t)(CFDictionaryRef);
        info_fn_t getInfo = dlsym(mkb, "MKBGetDeviceLockStateInfo");

        printf("Lock state BEFORE:\n");
        fflush(stdout);
        if (getInfo) {
            CFDictionaryRef info = getInfo(emptyDict);
            if (info) NSLog(@"  %@", (__bridge NSDictionary*)info);
        }
        fflush(stdout);

        // Correct: (CFDictionaryRef context, CFDataRef password)
        typedef int32_t (*verify_fn_t)(CFDictionaryRef, CFDataRef);
        verify_fn_t verifyPw = dlsym(mkb, "MKBVerifyPasswordWithContext");

        if (verifyPw) {
            const char *pw = "wrong_password";
            CFDataRef pwData = CFDataCreate(NULL, (const uint8_t*)pw, strlen(pw));

            printf("\nVerifyPassword({}, 'wrong_password'): ");
            fflush(stdout);
            int32_t r = verifyPw(emptyDict, pwData);
            printf("ret=%d (0x%x)\n", r, r);
            fflush(stdout);

            CFRelease(pwData);

            printf("\nLock state AFTER:\n");
            fflush(stdout);
            if (getInfo) {
                CFDictionaryRef info = getInfo(emptyDict);
                if (info) NSLog(@"  %@", (__bridge NSDictionary*)info);
            }
            fflush(stdout);
        }

        CFRelease(emptyDict);
        printf("\n=== Probe complete ===\n");
    }
    return 0;
}
