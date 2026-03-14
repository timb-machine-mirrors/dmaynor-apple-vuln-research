// mkb_get_handle.m — Get system keybag handle via MKBKeyBagGetAKSHandle
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MKB Get Handle ===\n");
        printf("UID: %d\n\n", getuid());

        void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_LAZY);
        if (!mkb) { printf("[!] Cannot load\n"); return 1; }

        // MKBKeyBagGetAKSHandle — try different signatures
        // Might be (int32_t keybag_id) or (CFDictionaryRef options, int32_t *handle)

        // Try as (int32_t) → int32_t
        typedef int32_t (*handle_fn_int)(int32_t);
        handle_fn_int getHandle1 = dlsym(mkb, "MKBKeyBagGetAKSHandle");
        if (getHandle1) {
            printf("MKBKeyBagGetAKSHandle found\n");
            for (int i = -1; i <= 3; i++) {
                int32_t h = getHandle1(i);
                printf("  MKBKeyBagGetAKSHandle(%d) = %d (0x%x)\n", i, h, h);
            }
        }

        // MKBKeyBagCopySystemOpaqueBlob
        typedef CFDataRef (*blob_fn_t)(void);
        blob_fn_t getBlob = dlsym(mkb, "MKBKeyBagCopySystemOpaqueBlob");
        if (getBlob) {
            printf("\nMKBKeyBagCopySystemOpaqueBlob:\n");
            CFDataRef blob = getBlob();
            if (blob) {
                printf("  Got blob: %ld bytes\n", CFDataGetLength(blob));
                const uint8_t *b = CFDataGetBytePtr(blob);
                printf("  First 32: ");
                for (int i = 0; i < 32 && i < CFDataGetLength(blob); i++) printf("%02x", b[i]);
                printf("\n");
                CFRelease(blob);
            } else {
                printf("  NULL (no blob)\n");
            }
        }

        // MKBGetDeviceLockState — returns lock state
        typedef int32_t (*lockstate_fn_t)(void);
        lockstate_fn_t getLockState = dlsym(mkb, "MKBGetDeviceLockState");
        if (getLockState) {
            int32_t ls = getLockState();
            printf("\nMKBGetDeviceLockState() = %d (0x%x)\n", ls, ls);
        }

        // MKBGetDeviceLockStateIndirect
        typedef int32_t (*lockind_fn_t)(int32_t *);
        lockind_fn_t getLockInd = dlsym(mkb, "MKBGetDeviceLockStateIndirect");
        if (getLockInd) {
            int32_t state = -1;
            int32_t r = getLockInd(&state);
            printf("MKBGetDeviceLockStateIndirect: ret=%d, state=%d\n", r, state);
        }

        // MKBFilevaultSystemHasOwners
        typedef int32_t (*fv_fn_t)(void);
        fv_fn_t hasOwners = dlsym(mkb, "MKBFilevaultSystemHasOwners");
        if (hasOwners) {
            int32_t r = hasOwners();
            printf("\nMKBFilevaultSystemHasOwners() = %d\n", r);
        }

        printf("\n=== Done ===\n");
    }
    return 0;
}
