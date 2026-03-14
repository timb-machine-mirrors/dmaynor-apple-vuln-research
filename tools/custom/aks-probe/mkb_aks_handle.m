// mkb_aks_handle.m — Get AKS keybag handle and test verify with it
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== AKS Handle + Verify Test ===\n");
        printf("UID: %d\n\n", getuid());

        void *aks = dlopen("/System/Library/PrivateFrameworks/AppleKeyStore.framework/AppleKeyStore", RTLD_LAZY);
        if (!aks) { printf("[!] Cannot load AKS\n"); return 1; }

        // Get system keybag handle
        typedef int32_t (*sys_handle_fn_t)(int32_t *);
        sys_handle_fn_t getSysHandle = dlsym(aks, "aks_get_system_keybag_handle");
        if (!getSysHandle) { printf("[!] aks_get_system_keybag_handle not found\n"); return 1; }

        int32_t handle = -1;
        int32_t r = getSysHandle(&handle);
        printf("aks_get_system_keybag_handle: ret=%d, handle=%d (0x%x)\n", r, handle, handle);

        // Get lock state
        typedef int32_t (*lock_fn_t)(int32_t, int32_t *);
        lock_fn_t getLock = dlsym(aks, "aks_get_lock_state");
        if (getLock) {
            int32_t state = -1;
            r = getLock(handle, &state);
            printf("aks_get_lock_state(%d): ret=%d, state=%d (0x%x)\n", handle, r, state, state);
        }

        // List AKS exports related to verification
        printf("\nAKS verification exports:\n");
        const char *syms[] = {
            "aks_verify_secret", "aks_verify_passcode", "aks_verify_secret_with_options",
            "aks_verify_password", "aks_change_secret", "aks_unlock",
            "aks_unlock_with_options", "aks_stash_escrow",
            "aks_operation_optional_params", "aks_get_device",
            "aks_set_device", "aks_get_device_info",
            NULL
        };
        for (int i = 0; syms[i]; i++) {
            void *s = dlsym(aks, syms[i]);
            printf("  %s: %s (%p)\n", syms[i], s ? "FOUND" : "not found", s);
        }

        // Now try MKBVerifyPasswordWithContext with the keybag handle in context
        void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_LAZY);
        if (!mkb) { printf("\n[!] Cannot load MKB\n"); return 1; }

        typedef int32_t (*verify_fn_t)(CFDictionaryRef, CFDataRef);
        verify_fn_t verifyPw = dlsym(mkb, "MKBVerifyPasswordWithContext");

        if (verifyPw && handle >= 0) {
            printf("\n=== Attempting verify with keybag handle %d ===\n", handle);
            uint8_t pw[] = {0x31, 0x32, 0x33, 0x34}; // "1234"
            CFDataRef pwData = CFDataCreate(NULL, pw, sizeof(pw));

            // Try with handle in context
            NSDictionary *ctx = @{
                @"keybag": @(handle),
                @"MementoEnabled": @NO
            };
            printf("ctx=%s\n", [ctx description].UTF8String);
            printf("Calling verify...\n");
            fflush(stdout);

            r = verifyPw((__bridge CFDictionaryRef)ctx, pwData);
            printf("ret=%d (0x%x)\n", r, r);
            CFRelease(pwData);
        } else {
            printf("\nSkipping verify (handle=%d, verifyPw=%p)\n", handle, verifyPw);
        }

        printf("\n=== Done ===\n");
    }
    return 0;
}
