// mkb_verify_nonempty.m — Test with non-empty password data
// The crash at +204 is CFDataGetBytePtr on the pw arg
// With non-empty data, bytes pointer should be valid

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MKB Verify Non-Empty Password ===\n");
        printf("UID: %d, PID: %d\n", getuid(), getpid());

        void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_LAZY);
        if (!mkb) { printf("[!] Cannot load\n"); return 1; }

        typedef int32_t (*verify_fn_t)(CFDictionaryRef, CFDataRef);
        verify_fn_t verifyPw = dlsym(mkb, "MKBVerifyPasswordWithContext");
        if (!verifyPw) { printf("[!] Not found\n"); return 1; }

        // Non-empty password — 4 bytes "1234" as UTF-8
        uint8_t pw_bytes[] = {0x31, 0x32, 0x33, 0x34}; // "1234"
        CFDataRef pwData = CFDataCreate(NULL, pw_bytes, sizeof(pw_bytes));

        // Context with a key that should_use_memento might check
        NSDictionary *ctx = @{@"MementoEnabled": @NO};

        printf("ctx={MementoEnabled:NO}, pw='1234' (4 bytes)\n");
        printf("Calling MKBVerifyPasswordWithContext...\n");
        fflush(stdout);

        int32_t ret = verifyPw((__bridge CFDictionaryRef)ctx, pwData);
        printf("ret=%d (0x%x)\n", ret, ret);

        CFRelease(pwData);
    }
    return 0;
}
