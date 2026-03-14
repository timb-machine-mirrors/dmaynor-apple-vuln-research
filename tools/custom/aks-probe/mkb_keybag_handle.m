// mkb_keybag_handle.m — Get keybag handle before calling verify
// The 0x120a8 crash suggests a NULL keybag structure
// Need to get a valid handle from keybagd/AKS first

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MKB Keybag Handle Discovery ===\n");
        printf("UID: %d, PID: %d\n\n", getuid(), getpid());

        void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_LAZY);
        if (!mkb) { printf("[!] Cannot load\n"); return 1; }

        // Try various functions to get a valid keybag handle

        // 1. MKBGetDeviceConfigurations — this worked in Phase 11.3
        typedef CFDictionaryRef (*config_fn_t)(CFDictionaryRef);
        config_fn_t getConfig = dlsym(mkb, "MKBGetDeviceConfigurations");
        if (getConfig) {
            CFDictionaryRef cfg = getConfig((__bridge CFDictionaryRef)@{@"uid": @501});
            if (cfg) {
                printf("DeviceConfigurations: %s\n",
                       [(__bridge NSDictionary*)cfg description].UTF8String);
                CFRelease(cfg);
            } else {
                printf("DeviceConfigurations: NULL\n");
            }
        }

        // 2. MKBGetDeviceLockStateInfo
        typedef CFDictionaryRef (*info_fn_t)(CFDictionaryRef);
        info_fn_t getInfo = dlsym(mkb, "MKBGetDeviceLockStateInfo");
        if (getInfo) {
            CFDictionaryRef info = getInfo((__bridge CFDictionaryRef)@{@"uid": @501});
            if (info) {
                printf("\nLockStateInfo: %s\n",
                       [(__bridge NSDictionary*)info description].UTF8String);
                CFRelease(info);
            }
        }

        // 3. MKBDeviceGetGracePeriod
        typedef int32_t (*grace_fn_t)(CFDictionaryRef);
        grace_fn_t getGrace = dlsym(mkb, "MKBDeviceGetGracePeriod");
        if (getGrace) {
            printf("\nGetGracePeriod: ");
            fflush(stdout);
            int32_t r = getGrace((__bridge CFDictionaryRef)@{@"uid": @501});
            printf("%d (0x%x)\n", r, r);
        }

        // 4. MKBGetPolicyStatus
        typedef int32_t (*policy_fn_t)(void);
        policy_fn_t getPol = dlsym(mkb, "MKBGetPolicyStatus");
        if (getPol) {
            printf("\nGetPolicyStatus: ");
            fflush(stdout);
            int32_t r = getPol();
            printf("%d (0x%x)\n", r, r);
        }

        // 5. Try to get the system keybag handle
        // MKBKeyBagGetAKSHandle(int keybag_handle) → returns AKS handle
        typedef int32_t (*aks_handle_fn_t)(int32_t);
        aks_handle_fn_t getAKS = dlsym(mkb, "MKBKeyBagGetAKSHandle");
        if (getAKS) {
            printf("\nAKS handles for keybag IDs 0-5:\n");
            for (int i = 0; i <= 5; i++) {
                int32_t h = getAKS(i);
                printf("  keybag %d → AKS handle %d (0x%x)\n", i, h, h);
            }
        }

        // 6. Direct AKS via AppleKeyStore.framework
        void *aks = dlopen("/System/Library/PrivateFrameworks/AppleKeyStore.framework/AppleKeyStore", RTLD_LAZY);
        if (aks) {
            printf("\n=== AppleKeyStore Framework ===\n");

            // aks_get_system_keybag_handle
            typedef int32_t (*sys_handle_fn_t)(int32_t *);
            sys_handle_fn_t getSysHandle = dlsym(aks, "aks_get_system_keybag_handle");
            if (getSysHandle) {
                int32_t handle = -1;
                int32_t r = getSysHandle(&handle);
                printf("aks_get_system_keybag_handle: ret=%d handle=%d\n", r, handle);
            }

            // aks_get_lock_state
            typedef int32_t (*lock_fn_t)(int32_t, int32_t *);
            lock_fn_t getLock = dlsym(aks, "aks_get_lock_state");
            if (getLock) {
                int32_t state = -1;
                int32_t r = getLock(0, &state);
                printf("aks_get_lock_state(0): ret=%d state=%d\n", r, state);
            }

            // Try to verify via AKS directly
            // aks_verify_secret
            typedef int32_t (*verify_secret_fn_t)(int32_t, const void*, int32_t, const void*, int32_t);
            verify_secret_fn_t verifySec = dlsym(aks, "aks_verify_secret");
            if (verifySec) {
                printf("\naks_verify_secret found at %p\n", verifySec);
                // DON'T call it — just report that it exists
                printf("  (not calling — need correct keybag handle)\n");
            }

            // List available AKS exports
            printf("\nAKS password-related exports:\n");
            const char *syms[] = {
                "aks_verify_secret", "aks_verify_passcode",
                "aks_verify_secret_with_options", "aks_verify_password",
                "aks_change_secret", "aks_change_passcode",
                "aks_unlock", "aks_unlock_with_options",
                "aks_get_system_keybag_handle", "aks_get_lock_state",
                "aks_stash_escrow", "aks_operation_optional_params",
                NULL
            };
            for (int i = 0; syms[i]; i++) {
                void *s = dlsym(aks, syms[i]);
                printf("  %s: %s\n", syms[i], s ? "FOUND" : "not found");
            }
        }

        printf("\n=== Discovery complete ===\n");
    }
    return 0;
}
