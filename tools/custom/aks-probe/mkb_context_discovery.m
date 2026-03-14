// mkb_context_discovery.m — Discover MKBVerifyPasswordWithContext context dict keys
// Uses crash recovery (fork + signal) to probe different context dictionaries
// Phase 14.2

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

// Run a test in a forked child to survive crashes
typedef struct {
    const char *label;
    int result;
    int crashed;
    int signal_num;
} test_result_t;

static test_result_t run_in_fork(const char *label, void (^block)(void)) {
    test_result_t res = {label, -1, 0, 0};
    pid_t pid = fork();
    if (pid == 0) {
        // Child — run test
        block();
        _exit(0);
    } else if (pid > 0) {
        int status;
        waitpid(pid, &status, 0);
        if (WIFSIGNALED(status)) {
            res.crashed = 1;
            res.signal_num = WTERMSIG(status);
        } else if (WIFEXITED(status)) {
            res.result = WEXITSTATUS(status);
        }
    }
    return res;
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MKB Context Key Discovery ===\n");
        printf("UID: %d, PID: %d\n\n", getuid(), getpid());

        void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_LAZY);
        if (!mkb) { printf("[!] Cannot load MobileKeyBag\n"); return 1; }

        // First: check if MKBKeyBagMementoIsSupported works
        typedef int32_t (*memento_fn_t)(void);
        memento_fn_t mementoSupported = dlsym(mkb, "MKBKeyBagMementoIsSupported");
        printf("=== Test 0: MKBKeyBagMementoIsSupported ===\n");
        if (mementoSupported) {
            test_result_t r = run_in_fork("MementoIsSupported", ^{
                int32_t ret = mementoSupported();
                printf("  MKBKeyBagMementoIsSupported() = %d (0x%x)\n", ret, ret);
            });
            if (r.crashed) printf("  CRASHED (signal %d)\n", r.signal_num);
        } else {
            printf("  Not found\n");
        }

        // MKBKeyBagMementoGetBlobState
        typedef int32_t (*memento_state_fn_t)(void);
        memento_state_fn_t mementoState = dlsym(mkb, "MKBKeyBagMementoGetBlobState");
        printf("\n=== Test 0b: MKBKeyBagMementoGetBlobState ===\n");
        if (mementoState) {
            test_result_t r = run_in_fork("MementoGetBlobState", ^{
                int32_t ret = mementoState();
                printf("  MKBKeyBagMementoGetBlobState() = %d (0x%x)\n", ret, ret);
            });
            if (r.crashed) printf("  CRASHED (signal %d)\n", r.signal_num);
        } else {
            printf("  Not found\n");
        }

        // Now try MKBVerifyPasswordWithContext with various context dicts
        typedef int32_t (*verify_fn_t)(CFDictionaryRef, CFDataRef);
        verify_fn_t verifyPw = dlsym(mkb, "MKBVerifyPasswordWithContext");

        if (!verifyPw) {
            printf("[!] MKBVerifyPasswordWithContext not found\n");
            return 1;
        }

        const char *test_pw = "test_password_123";
        CFDataRef pwData = CFDataCreate(NULL, (const uint8_t*)test_pw, strlen(test_pw));

        // Test context dictionaries with different key combinations
        struct {
            const char *label;
            NSDictionary *context;
        } tests[] = {
            // Test 1: Empty dict (known crash baseline)
            {"empty dict", @{}},

            // Test 2: kMementoEnabled-style keys
            {"MementoEnabled=NO", @{@"MementoEnabled": @NO}},
            {"MementoEnabled=YES", @{@"MementoEnabled": @YES}},

            // Test 3: Various key naming conventions Apple uses
            {"memento=0", @{@"memento": @0}},
            {"useMemento=NO", @{@"useMemento": @NO}},
            {"kMementoEnabled=NO", @{@"kMementoEnabled": @NO}},

            // Test 4: Authentication type keys
            {"AuthenticationType=password", @{@"AuthenticationType": @"password"}},
            {"AuthType=0", @{@"AuthType": @0}},
            {"authentication_type=0", @{@"authentication_type": @0}},

            // Test 5: Passcode type keys
            {"PasscodeType=0", @{@"PasscodeType": @0}},
            {"passcodeType=0", @{@"passcodeType": @0}},
            {"kPasscodeType=0", @{@"kPasscodeType": @0}},

            // Test 6: Keybag handle keys
            {"keybag=0", @{@"keybag": @0}},
            {"KeyBagHandle=0", @{@"KeyBagHandle": @0}},
            {"handle=0", @{@"handle": @0}},
            {"bag_id=0", @{@"bag_id": @0}},

            // Test 7: Combined likely keys
            {"MementoEnabled+PasscodeType", @{@"MementoEnabled": @NO, @"PasscodeType": @0}},
            {"useMemento+keybag", @{@"useMemento": @NO, @"keybag": @0}},

            // Test 8: iOS-style keys from lockdownd/keybagd
            {"kMKBKeyBagSystem=0", @{@"kMKBKeyBagSystem": @0}},
            {"LockStateInfo=dict", @{@"LockStateInfo": @{}}},

            // Test 9: ACM-related keys
            {"acm_context=data", @{@"acm_context": [@"test" dataUsingEncoding:NSUTF8StringEncoding]}},
            {"ACMContext=data", @{@"ACMContext": [@"test" dataUsingEncoding:NSUTF8StringEncoding]}},
            {"credential_set=data", @{@"credential_set": [@"test" dataUsingEncoding:NSUTF8StringEncoding]}},

            // Test 10: should_use_memento examines dict — maybe it checks for specific key PRESENCE
            {"shouldUseMemento=NO", @{@"shouldUseMemento": @NO}},
            {"use_memento=NO", @{@"use_memento": @NO}},
            {"UseMementoBlob=NO", @{@"UseMementoBlob": @NO}},

            // Test 11: Common Apple dict keys
            {"options=dict", @{@"options": @{}}},
            {"kCFPreferencesCurrentUser=YES", @{@"kCFPreferencesCurrentUser": @YES}},

            // Test 12: MKBVerifyACMPasswordWithContext — might have different sig
            // (skip, different function)

            {NULL, nil}
        };

        printf("\n=== MKBVerifyPasswordWithContext Context Key Tests ===\n");
        printf("Password: \"%s\" (%zu bytes)\n\n", test_pw, strlen(test_pw));

        for (int i = 0; tests[i].label; i++) {
            printf("Test %d: %s\n", i+1, tests[i].label);
            fflush(stdout);

            NSDictionary *ctx = tests[i].context;
            test_result_t r = run_in_fork(tests[i].label, ^{
                // Redirect stderr to suppress crash logs
                int32_t ret = verifyPw((__bridge CFDictionaryRef)ctx, pwData);
                printf("  → ret=%d (0x%x)\n", ret, ret);
                fflush(stdout);
            });

            if (r.crashed) {
                printf("  → CRASHED (signal %d: %s)\n", r.signal_num,
                       r.signal_num == SIGSEGV ? "SIGSEGV" :
                       r.signal_num == SIGBUS ? "SIGBUS" :
                       r.signal_num == SIGABRT ? "SIGABRT" : "other");
            } else if (r.result == 0) {
                printf("  → Child exited 0 (check output above)\n");
            } else {
                printf("  → Child exited %d\n", r.result);
            }
            fflush(stdout);
        }

        // Also try MKBVerifyACMPasswordWithContext
        printf("\n=== MKBVerifyACMPasswordWithContext ===\n");
        typedef int32_t (*verify_acm_fn_t)(CFDictionaryRef, CFDataRef);
        verify_acm_fn_t verifyACM = dlsym(mkb, "MKBVerifyACMPasswordWithContext");
        if (verifyACM) {
            // Try with various contexts
            NSDictionary *acmContexts[] = {
                @{},
                @{@"MementoEnabled": @NO},
                @{@"acm_context": [@"" dataUsingEncoding:NSUTF8StringEncoding]},
                @{@"ACMContext": [@"" dataUsingEncoding:NSUTF8StringEncoding]},
                nil
            };
            const char *acmLabels[] = {"empty", "MementoEnabled=NO", "acm_context=empty", "ACMContext=empty"};

            for (int i = 0; acmContexts[i]; i++) {
                printf("ACM Test %d: %s\n", i+1, acmLabels[i]);
                fflush(stdout);

                NSDictionary *ctx = acmContexts[i];
                test_result_t r = run_in_fork(acmLabels[i], ^{
                    int32_t ret = verifyACM((__bridge CFDictionaryRef)ctx, pwData);
                    printf("  → ACM ret=%d (0x%x)\n", ret, ret);
                    fflush(stdout);
                });
                if (r.crashed) {
                    printf("  → CRASHED (signal %d)\n", r.signal_num);
                }
            }
        } else {
            printf("  Not found\n");
        }

        // Also try: what if the FIRST argument is the password and SECOND is context?
        printf("\n=== Reversed Arg Order Test ===\n");
        {
            typedef int32_t (*verify_rev_fn_t)(CFDataRef, CFDictionaryRef);
            verify_rev_fn_t verifyRev = (verify_rev_fn_t)verifyPw;
            NSDictionary *ctx = @{@"MementoEnabled": @NO};

            test_result_t r = run_in_fork("reversed_args", ^{
                int32_t ret = verifyRev(pwData, (__bridge CFDictionaryRef)ctx);
                printf("  → reversed ret=%d (0x%x)\n", ret, ret);
                fflush(stdout);
            });
            if (r.crashed) {
                printf("  → CRASHED (signal %d)\n", r.signal_num);
            }
        }

        // Try with NULL context
        printf("\n=== NULL Context Test ===\n");
        {
            test_result_t r = run_in_fork("null_context", ^{
                int32_t ret = verifyPw(NULL, pwData);
                printf("  → null_context ret=%d (0x%x)\n", ret, ret);
                fflush(stdout);
            });
            if (r.crashed) {
                printf("  → CRASHED (signal %d)\n", r.signal_num);
            }
        }

        // Try with 3 args (maybe it takes handle, context, password)
        printf("\n=== 3-Arg Variant Test ===\n");
        {
            typedef int32_t (*verify3_fn_t)(int32_t, CFDictionaryRef, CFDataRef);
            verify3_fn_t verify3 = (verify3_fn_t)verifyPw;

            test_result_t r = run_in_fork("3arg_handle0", ^{
                int32_t ret = verify3(0, (__bridge CFDictionaryRef)@{@"MementoEnabled": @NO}, pwData);
                printf("  → 3arg ret=%d (0x%x)\n", ret, ret);
                fflush(stdout);
            });
            if (r.crashed) {
                printf("  → CRASHED (signal %d)\n", r.signal_num);
            }
        }

        CFRelease(pwData);
        printf("\n=== Context discovery complete ===\n");
    }
    return 0;
}
