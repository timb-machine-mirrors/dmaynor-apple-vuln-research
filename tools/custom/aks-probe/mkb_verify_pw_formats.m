// mkb_verify_pw_formats.m — Test MKBVerifyPasswordWithContext with different password formats
// KEY FINDING: Empty password (0 bytes) returns -2, non-empty crashes with SIGTRAP
// Phase 14.2

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <setjmp.h>
#include <signal.h>
#include <string.h>

static jmp_buf jump_buffer;
static volatile sig_atomic_t got_signal = 0;

static void signal_handler(int sig) {
    got_signal = sig;
    longjmp(jump_buffer, 1);
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MKB Verify Password Format Tests ===\n");
        printf("UID: %d, PID: %d\n\n", getuid(), getpid());

        void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_LAZY);
        if (!mkb) { printf("[!] Cannot load\n"); return 1; }

        typedef int32_t (*verify_fn_t)(CFDictionaryRef, CFDataRef);
        verify_fn_t verifyPw = dlsym(mkb, "MKBVerifyPasswordWithContext");
        if (!verifyPw) { printf("[!] Not found\n"); return 1; }

        struct sigaction sa;
        sa.sa_handler = signal_handler;
        sigemptyset(&sa.sa_mask);
        sa.sa_flags = 0;
        sigaction(SIGSEGV, &sa, NULL);
        sigaction(SIGBUS, &sa, NULL);
        sigaction(SIGTRAP, &sa, NULL);

        NSDictionary *ctx = @{@"MementoEnabled": @NO};

        // Test various password data formats
        struct {
            const char *label;
            CFDataRef data;
        } tests[] = {
            {"NULL password", NULL},
            {"empty (0 bytes)", CFDataCreate(NULL, NULL, 0)},
            {"1 zero byte", CFDataCreate(NULL, (uint8_t[]){0x00}, 1)},
            {"4 zero bytes", CFDataCreate(NULL, (uint8_t[]){0,0,0,0}, 4)},
            {"UTF-8 '0000'", CFDataCreate(NULL, (uint8_t[]){0x30,0x30,0x30,0x30}, 4)},
            {"UTF-8 '000000'", CFDataCreate(NULL, (uint8_t[]){0x30,0x30,0x30,0x30,0x30,0x30}, 6)},
            {"1 byte 0x01", CFDataCreate(NULL, (uint8_t[]){0x01}, 1)},
            {"UTF-8 'a'", CFDataCreate(NULL, (uint8_t[]){0x61}, 1)},
            {"UTF-8 'password'", CFDataCreate(NULL, (uint8_t*)"password", 8)},
            {"4-byte int 0", CFDataCreate(NULL, (uint8_t[]){0,0,0,0}, 4)},
            {"4-byte int 1234", CFDataCreate(NULL, (uint8_t[]){0xD2,0x04,0x00,0x00}, 4)},
            {"8-byte zeros", CFDataCreate(NULL, (uint8_t[]){0,0,0,0,0,0,0,0}, 8)},
            {"32 zero bytes", CFDataCreate(NULL, (uint8_t[32]){0}, 32)},
            {"64 zero bytes", CFDataCreate(NULL, (uint8_t[64]){0}, 64)},
            {"256 zero bytes", CFDataCreate(NULL, (uint8_t[256]){0}, 256)},
            {NULL, NULL}
        };

        printf("Context: {MementoEnabled: NO}\n\n");

        for (int i = 0; tests[i].label; i++) {
            printf("Test %d: pw=%s", i, tests[i].label);
            if (tests[i].data) {
                printf(" (%ld bytes)", CFDataGetLength(tests[i].data));
            }
            printf("\n");
            fflush(stdout);

            got_signal = 0;
            if (setjmp(jump_buffer) == 0) {
                int32_t ret = verifyPw((__bridge CFDictionaryRef)ctx, tests[i].data);
                printf("  → ret=%d (0x%x)\n", ret, ret);
            } else {
                printf("  → CRASHED (signal %d: %s)\n", (int)got_signal,
                       got_signal == 11 ? "SIGSEGV" :
                       got_signal == 10 ? "SIGBUS" :
                       got_signal == 5 ? "SIGTRAP" : "unknown");
            }
            fflush(stdout);
        }

        // Test different contexts with empty password
        printf("\n=== Empty Password with Different Contexts ===\n");
        CFDataRef emptyPw = CFDataCreate(NULL, NULL, 0);

        NSDictionary *ctxTests[] = {
            @{},
            @{@"MementoEnabled": @NO},
            @{@"MementoEnabled": @YES},
            @{@"uid": @501},
            @{@"uid": @0},
            @{@"uid": @501, @"MementoEnabled": @NO},
            @{@"keybag": @(-1)},
            @{@"keybag_handle": @0},
            nil
        };
        const char *ctxLabels[] = {
            "empty", "MementoEnabled=NO", "MementoEnabled=YES",
            "uid=501", "uid=0", "uid+memento", "keybag=-1", "keybag_handle=0"
        };

        for (int i = 0; ctxTests[i]; i++) {
            printf("Context %d: %s, pw=empty\n", i, ctxLabels[i]);
            fflush(stdout);
            got_signal = 0;
            if (setjmp(jump_buffer) == 0) {
                int32_t ret = verifyPw((__bridge CFDictionaryRef)ctxTests[i], emptyPw);
                printf("  → ret=%d (0x%x)\n", ret, ret);
            } else {
                printf("  → CRASHED (signal %d)\n", (int)got_signal);
            }
            fflush(stdout);
        }

        // Test MKBVerifyACMPasswordWithContext with empty password
        printf("\n=== MKBVerifyACMPasswordWithContext with Empty Password ===\n");
        typedef int32_t (*verify_acm_fn_t)(CFDictionaryRef, CFDataRef);
        verify_acm_fn_t verifyACM = dlsym(mkb, "MKBVerifyACMPasswordWithContext");
        if (verifyACM) {
            for (int i = 0; ctxTests[i]; i++) {
                printf("ACM Context %d: %s, pw=empty\n", i, ctxLabels[i]);
                fflush(stdout);
                got_signal = 0;
                if (setjmp(jump_buffer) == 0) {
                    int32_t ret = verifyACM((__bridge CFDictionaryRef)ctxTests[i], emptyPw);
                    printf("  → ACM ret=%d (0x%x)\n", ret, ret);
                } else {
                    printf("  → CRASHED (signal %d)\n", (int)got_signal);
                }
                fflush(stdout);
            }
        }

        // Key test: Does non-empty password ALWAYS crash? Binary search boundary
        printf("\n=== Password Length Boundary Test ===\n");
        for (int len = 0; len <= 8; len++) {
            uint8_t buf[8] = {0x41, 0x41, 0x41, 0x41, 0x41, 0x41, 0x41, 0x41}; // 'AAAAAAAA'
            CFDataRef pw = CFDataCreate(NULL, buf, len);
            printf("pw_len=%d: ", len);
            fflush(stdout);
            got_signal = 0;
            if (setjmp(jump_buffer) == 0) {
                int32_t ret = verifyPw((__bridge CFDictionaryRef)ctx, pw);
                printf("ret=%d (0x%x)\n", ret, ret);
            } else {
                printf("CRASHED (signal %d)\n", (int)got_signal);
            }
            CFRelease(pw);
            fflush(stdout);
        }

        CFRelease(emptyPw);
        printf("\n=== Password format tests complete ===\n");
    }
    return 0;
}
