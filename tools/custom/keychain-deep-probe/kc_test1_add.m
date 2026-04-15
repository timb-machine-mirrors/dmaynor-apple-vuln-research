/*
 * kc_test1_add.m — Test SecItemAdd from unprivileged
 * Build: clang -framework Foundation -framework Security -o kc_test1_add kc_test1_add.m
 */
#import <Foundation/Foundation.h>
#import <Security/Security.h>
#include <stdio.h>

static const char* ss(OSStatus s) {
    switch(s) { case 0: return "SUCCESS"; case -25293: return "AUTH_FAILED";
    case -25299: return "DUPLICATE"; case -25300: return "NOT_FOUND";
    case -25308: return "INTERACTION_NOT_ALLOWED"; case -34018: return "MISSING_ENTITLEMENT";
    default: return "OTHER"; }
}

int main(void) {
    setbuf(stdout, NULL);
    setbuf(stderr, NULL);
    @autoreleasepool {
        fprintf(stderr, "TEST1: SecItemAdd/Delete/Update\n");
        fprintf(stderr, "PID=%d UID=%d\n", getpid(), getuid());

        // Clean
        NSDictionary *d = @{
            (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
            (__bridge id)kSecAttrService: @"com.research.kc-test",
            (__bridge id)kSecAttrAccount: @"probe",
        };
        SecItemDelete((__bridge CFDictionaryRef)d);

        // Add
        NSDictionary *a = @{
            (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
            (__bridge id)kSecAttrService: @"com.research.kc-test",
            (__bridge id)kSecAttrAccount: @"probe",
            (__bridge id)kSecValueData: [@"secret123" dataUsingEncoding:NSUTF8StringEncoding],
        };
        OSStatus s = SecItemAdd((__bridge CFDictionaryRef)a, NULL);
        fprintf(stderr, "SecItemAdd: %d (%s)\n", (int)s, ss(s));

        // Read back
        if (s == 0) {
            NSDictionary *r = @{
                (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
                (__bridge id)kSecAttrService: @"com.research.kc-test",
                (__bridge id)kSecAttrAccount: @"probe",
                (__bridge id)kSecReturnData: @YES,
            };
            CFTypeRef res = NULL;
            s = SecItemCopyMatching((__bridge CFDictionaryRef)r, &res);
            fprintf(stderr, "Read: %d (%s)\n", (int)s, ss(s));
            if (s == 0 && res) {
                NSString *v = [[NSString alloc] initWithData:(NSData*)res encoding:NSUTF8StringEncoding];
                fprintf(stderr, "Value: %s\n", v ? v.UTF8String : "(null)");
                CFRelease(res);
            }

            // Update
            NSDictionary *uq = @{
                (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
                (__bridge id)kSecAttrService: @"com.research.kc-test",
                (__bridge id)kSecAttrAccount: @"probe",
            };
            NSDictionary *ua = @{ (__bridge id)kSecValueData: [@"updated456" dataUsingEncoding:NSUTF8StringEncoding] };
            s = SecItemUpdate((__bridge CFDictionaryRef)uq, (__bridge CFDictionaryRef)ua);
            fprintf(stderr, "Update: %d (%s)\n", (int)s, ss(s));

            // Delete
            s = SecItemDelete((__bridge CFDictionaryRef)d);
            fprintf(stderr, "Delete: %d (%s)\n", (int)s, ss(s));
        }

        // Try modify system item
        fprintf(stderr, "\nModify system item (MetadataKeychain):\n");
        NSDictionary *sq = @{
            (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
            (__bridge id)kSecAttrService: @"MetadataKeychain",
        };
        NSDictionary *su = @{ (__bridge id)kSecAttrComment: @"PROBED" };
        s = SecItemUpdate((__bridge CFDictionaryRef)sq, (__bridge CFDictionaryRef)su);
        fprintf(stderr, "Update system item: %d (%s)\n", (int)s, ss(s));
        if (s == 0) {
            fprintf(stderr, "[!] MODIFIED SYSTEM ITEM - reverting\n");
            NSDictionary *rev = @{ (__bridge id)kSecAttrComment: @"" };
            SecItemUpdate((__bridge CFDictionaryRef)sq, (__bridge CFDictionaryRef)rev);
        }

        fprintf(stderr, "DONE\n");
    }
    return 0;
}
