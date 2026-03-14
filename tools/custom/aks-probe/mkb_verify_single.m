// mkb_verify_single.m — Single-shot MKBVerifyPasswordWithContext test
// No signal handlers, no longjmp, no corruption — just one clean call
// Usage: ./mkb_verify_single [test_id]
//   0 = empty ctx + empty pw
//   1 = MementoEnabled=NO + empty pw
//   2 = memento check only (MKBKeyBagMementoIsSupported)
//   3 = blob state check

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(int argc, char *argv[]) {
    @autoreleasepool {
        int test = argc > 1 ? atoi(argv[1]) : 0;
        printf("=== MKB Single Test %d ===\n", test);
        printf("UID: %d, PID: %d\n", getuid(), getpid());

        void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_LAZY);
        if (!mkb) { printf("[!] Cannot load\n"); return 1; }

        if (test == 2) {
            typedef int32_t (*fn_t)(CFDictionaryRef);
            fn_t f = dlsym(mkb, "MKBKeyBagMementoIsSupported");
            if (f) {
                int32_t r = f((__bridge CFDictionaryRef)@{@"uid": @501});
                printf("MKBKeyBagMementoIsSupported(uid=501) = %d\n", r);
            }
            return 0;
        }

        if (test == 3) {
            typedef int32_t (*fn_t)(CFDictionaryRef);
            fn_t f = dlsym(mkb, "MKBKeyBagMementoGetBlobState");
            if (f) {
                int32_t r = f((__bridge CFDictionaryRef)@{@"uid": @501});
                printf("MKBKeyBagMementoGetBlobState(uid=501) = %d\n", r);
            }
            return 0;
        }

        typedef int32_t (*verify_fn_t)(CFDictionaryRef, CFDataRef);
        verify_fn_t verifyPw = dlsym(mkb, "MKBVerifyPasswordWithContext");
        if (!verifyPw) { printf("[!] Not found\n"); return 1; }

        CFDataRef pw;
        NSDictionary *ctx;

        switch (test) {
            case 0:
                ctx = @{};
                pw = CFDataCreate(NULL, NULL, 0);
                printf("ctx={}, pw=empty\n");
                break;
            case 1:
                ctx = @{@"MementoEnabled": @NO};
                pw = CFDataCreate(NULL, NULL, 0);
                printf("ctx={MementoEnabled:NO}, pw=empty\n");
                break;
            default:
                ctx = @{};
                pw = CFDataCreate(NULL, NULL, 0);
                break;
        }

        printf("Calling MKBVerifyPasswordWithContext...\n");
        fflush(stdout);
        int32_t ret = verifyPw((__bridge CFDictionaryRef)ctx, pw);
        printf("ret=%d (0x%x)\n", ret, ret);

        CFRelease(pw);
        printf("=== Done ===\n");
    }
    return 0;
}
