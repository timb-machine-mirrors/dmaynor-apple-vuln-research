// mkb_verify_direct.m — Direct MKBVerifyPasswordWithContext test with crash recovery
// Uses posix_spawn to avoid fork+ObjC issues
// Phase 14.2

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <setjmp.h>
#include <signal.h>

static jmp_buf jump_buffer;
static volatile sig_atomic_t got_signal = 0;

static void signal_handler(int sig) {
    got_signal = sig;
    longjmp(jump_buffer, 1);
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MKB Verify Direct Test ===\n");
        printf("UID: %d, PID: %d\n", getuid(), getpid());

        // If called with a test number argument, run just that test
        int test_num = -1;
        if (argc > 1) test_num = atoi(argv[1]);

        void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_LAZY);
        if (!mkb) { printf("[!] Cannot load\n"); return 1; }

        typedef int32_t (*verify_fn_t)(CFDictionaryRef, CFDataRef);
        verify_fn_t verifyPw = dlsym(mkb, "MKBVerifyPasswordWithContext");
        if (!verifyPw) { printf("[!] MKBVerifyPasswordWithContext not found\n"); return 1; }

        const char *pw = "test123";
        CFDataRef pwData = CFDataCreate(NULL, (const uint8_t*)pw, strlen(pw));

        // Install signal handlers for crash recovery
        struct sigaction sa;
        sa.sa_handler = signal_handler;
        sigemptyset(&sa.sa_mask);
        sa.sa_flags = 0;
        sigaction(SIGSEGV, &sa, NULL);
        sigaction(SIGBUS, &sa, NULL);
        sigaction(SIGTRAP, &sa, NULL);

        // Test contexts — each will be tried with longjmp recovery
        struct { int id; const char *label; NSDictionary *ctx; } tests[] = {
            {0, "empty", @{}},
            {1, "MementoEnabled=NO", @{@"MementoEnabled": @NO}},
            {2, "MementoEnabled=YES", @{@"MementoEnabled": @YES}},
            {3, "useMemento=0", @{@"useMemento": @0}},
            {4, "shouldUseMemento=0", @{@"shouldUseMemento": @0}},

            // Try CFPreferences-style key names that Apple uses internally
            {5, "kMKBOptionUseMementoBlob=0", @{@"kMKBOptionUseMementoBlob": @0}},
            {6, "UseMementoBlob=false", @{@"UseMementoBlob": @(NO)}},
            {7, "mementoBlob=null", @{@"mementoBlob": [NSNull null]}},

            // Keys from XNU/libsyscall/keybag code
            {8, "kMKBOptionUserID=501", @{@"kMKBOptionUserID": @501}},
            {9, "UserID=501", @{@"UserID": @501}},
            {10, "uid=501", @{@"uid": @501}},
            {11, "user_id=501", @{@"user_id": @501}},

            // Combined
            {12, "uid+memento", @{@"uid": @501, @"MementoEnabled": @NO}},
            {13, "UserID+useMemento", @{@"UserID": @501, @"useMemento": @NO}},

            // Key from _get_userid_from_options crash trace
            {14, "options_with_uid", @{@"uid": @501, @"options": @{}}},

            // AKS-style keys
            {15, "aks_handle=0", @{@"aks_handle": @0}},
            {16, "keybag_handle=0", @{@"keybag_handle": @0}},
            {17, "system_keybag=1", @{@"system_keybag": @1}},

            // Try with password as empty data
            {18, "memento=NO+empty_pw", @{@"MementoEnabled": @NO}},

            // Boot-arg style
            {19, "msv2=1", @{@"msv2": @1}},
            {20, "msv2=0", @{@"msv2": @0}},

            {-1, NULL, nil}
        };

        for (int i = 0; tests[i].label; i++) {
            if (test_num >= 0 && tests[i].id != test_num) continue;

            printf("\nTest %d: %s\n", tests[i].id, tests[i].label);
            fflush(stdout);

            got_signal = 0;
            if (setjmp(jump_buffer) == 0) {
                CFDataRef pw_arg = pwData;
                if (tests[i].id == 18) {
                    // Empty password
                    pw_arg = CFDataCreate(NULL, NULL, 0);
                }

                int32_t ret = verifyPw((__bridge CFDictionaryRef)tests[i].ctx, pw_arg);
                printf("  → ret=%d (0x%x)\n", ret, ret);

                if (tests[i].id == 18 && pw_arg != pwData) CFRelease(pw_arg);
            } else {
                printf("  → CRASHED (signal %d: %s)\n", (int)got_signal,
                       got_signal == 11 ? "SIGSEGV" :
                       got_signal == 10 ? "SIGBUS" :
                       got_signal == 5 ? "SIGTRAP" : "unknown");
            }
            fflush(stdout);
        }

        // Also try to discover what should_use_memento looks for by checking
        // MKBKeyBagMementoIsSupported with proper options dict
        printf("\n=== MKBKeyBagMementoIsSupported (with uid option) ===\n");
        typedef int32_t (*memento_fn_t)(CFDictionaryRef);
        memento_fn_t mementoSup = dlsym(mkb, "MKBKeyBagMementoIsSupported");
        if (mementoSup) {
            got_signal = 0;
            if (setjmp(jump_buffer) == 0) {
                int32_t ret = mementoSup((__bridge CFDictionaryRef)@{@"uid": @501});
                printf("  MementoIsSupported(uid=501) = %d (0x%x)\n", ret, ret);
            } else {
                printf("  CRASHED (signal %d)\n", (int)got_signal);
            }

            got_signal = 0;
            if (setjmp(jump_buffer) == 0) {
                int32_t ret = mementoSup((__bridge CFDictionaryRef)@{@"UserID": @501});
                printf("  MementoIsSupported(UserID=501) = %d (0x%x)\n", ret, ret);
            } else {
                printf("  CRASHED (signal %d)\n", (int)got_signal);
            }

            got_signal = 0;
            if (setjmp(jump_buffer) == 0) {
                int32_t ret = mementoSup((__bridge CFDictionaryRef)@{@"user_id": @501});
                printf("  MementoIsSupported(user_id=501) = %d (0x%x)\n", ret, ret);
            } else {
                printf("  CRASHED (signal %d)\n", (int)got_signal);
            }
        }

        // Try MKBKeyBagMementoGetBlobState
        printf("\n=== MKBKeyBagMementoGetBlobState ===\n");
        typedef int32_t (*blob_fn_t)(CFDictionaryRef);
        blob_fn_t blobState = dlsym(mkb, "MKBKeyBagMementoGetBlobState");
        if (blobState) {
            got_signal = 0;
            if (setjmp(jump_buffer) == 0) {
                int32_t ret = blobState((__bridge CFDictionaryRef)@{@"uid": @501});
                printf("  BlobState(uid=501) = %d (0x%x)\n", ret, ret);
            } else {
                printf("  CRASHED (signal %d)\n", (int)got_signal);
            }
        }

        CFRelease(pwData);
        printf("\n=== Direct test complete ===\n");
    }
    return 0;
}
