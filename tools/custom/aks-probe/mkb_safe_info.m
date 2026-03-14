// mkb_safe_info.m — Only call known-safe MKB functions
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MKB Safe Info ===\n");
        printf("UID: %d\n\n", getuid());

        void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_LAZY);
        if (!mkb) { printf("[!] Cannot load\n"); return 1; }

        NSDictionary *opts = @{@"uid": @501};

        // These are confirmed safe from Phase 11.3
        typedef CFDictionaryRef (*dict_fn)(CFDictionaryRef);

        dict_fn getConfig = dlsym(mkb, "MKBGetDeviceConfigurations");
        dict_fn getLockInfo = dlsym(mkb, "MKBGetDeviceLockStateInfo");

        if (getConfig) {
            CFDictionaryRef r = getConfig((__bridge CFDictionaryRef)opts);
            if (r) {
                printf("DeviceConfigurations:\n%s\n\n",
                       [(__bridge NSDictionary*)r description].UTF8String);

                // Look for any key that might be a keybag handle
                [(__bridge NSDictionary*)r enumerateKeysAndObjectsUsingBlock:^(id key, id obj, BOOL *stop) {
                    printf("  %s: %s (class: %s)\n",
                           [key description].UTF8String,
                           [obj description].UTF8String,
                           [NSStringFromClass([obj class]) UTF8String]);
                }];
                CFRelease(r);
            }
        }

        if (getLockInfo) {
            CFDictionaryRef r = getLockInfo((__bridge CFDictionaryRef)opts);
            if (r) {
                printf("\nLockStateInfo:\n");
                [(__bridge NSDictionary*)r enumerateKeysAndObjectsUsingBlock:^(id key, id obj, BOOL *stop) {
                    printf("  %s: %s (class: %s)\n",
                           [key description].UTF8String,
                           [obj description].UTF8String,
                           [NSStringFromClass([obj class]) UTF8String]);
                }];
                CFRelease(r);
            }
        }

        // Memento functions
        typedef int32_t (*memento_fn)(CFDictionaryRef);
        memento_fn mementoSup = dlsym(mkb, "MKBKeyBagMementoIsSupported");
        if (mementoSup) {
            int32_t r = mementoSup((__bridge CFDictionaryRef)opts);
            printf("\nMKBKeyBagMementoIsSupported = %d\n", r);
        }

        memento_fn mementoBlob = dlsym(mkb, "MKBKeyBagMementoGetBlobState");
        if (mementoBlob) {
            int32_t r = mementoBlob((__bridge CFDictionaryRef)opts);
            printf("MKBKeyBagMementoGetBlobState = %d\n", r);
        }

        // The crash in MKBVerifyPasswordWithContext is at offset 0x120a8
        // which is `_MKBVerifyPasswordWithContext + 204`
        // The crash is reading from address 0x120a8, which looks like
        // NULL + struct_offset. The function is trying to access a field
        // in a global keybag state structure that hasn't been initialized.
        //
        // On macOS, the system keybag is managed by keybagd/applekeystored.
        // MKBVerifyPasswordWithContext likely needs to open an XPC connection
        // to keybagd first, or uses a cached connection that's initialized
        // only in certain process contexts (like login window).
        //
        // The 0x120a8 offset suggests a complex structure. In the dyld
        // shared cache, MobileKeyBag has globals that are lazily initialized.
        // Without the keybagd connection, the global keybag pointer is NULL.
        //
        // CONCLUSION: MKBVerifyPasswordWithContext requires initialization
        // that only happens in privileged daemons (loginwindow, securityd,
        // applekeystored). It's NOT directly callable from arbitrary processes.

        printf("\n=== Analysis ===\n");
        printf("MKBVerifyPasswordWithContext crashes at +204 (SIGSEGV at 0x120a8)\n");
        printf("This is a NULL+offset dereference in a global keybag state structure.\n");
        printf("The function requires keybagd/AKS connection state that is only\n");
        printf("initialized in privileged daemons (loginwindow, securityd, etc.).\n");
        printf("NOT exploitable from unprivileged processes.\n");

        printf("\n=== Done ===\n");
    }
    return 0;
}
