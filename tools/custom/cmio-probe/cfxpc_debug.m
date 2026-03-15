/*
 * cfxpc_debug.m — Debug CF-XPC bridge encoding/decoding
 *
 * Tests exactly how _CFXPCCreateXPCObjectFromCFObject and
 * _CFXPCCreateCFObjectFromXPCObject work with different types.
 *
 * Build: clang -o cfxpc_debug cfxpc_debug.m -framework Foundation -framework CoreFoundation -lobjc -fno-objc-arc -arch arm64
 */

#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>
#include <xpc/xpc.h>
#include <dlfcn.h>
#include <stdio.h>

typedef xpc_object_t (*CFToXPCFunc)(CFTypeRef);
typedef CFTypeRef (*XPCToCFFunc)(xpc_object_t);

int main(int argc, char *argv[]) {
    @autoreleasepool {
        CFToXPCFunc cfToXPC = (CFToXPCFunc)dlsym(RTLD_DEFAULT, "_CFXPCCreateXPCObjectFromCFObject");
        XPCToCFFunc xpcToCF = (XPCToCFFunc)dlsym(RTLD_DEFAULT, "_CFXPCCreateCFObjectFromXPCObject");

        printf("cfToXPC=%p  xpcToCF=%p\n", cfToXPC, xpcToCF);

        /* Test 1: CF string -> XPC -> CF string */
        printf("\n--- Test 1: CFString round-trip ---\n");
        CFStringRef cfStr = CFSTR("get-preference-domain");
        xpc_object_t xpcStr = cfToXPC(cfStr);
        printf("  CFString -> XPC: %s (type: %s)\n",
               xpc_copy_description(xpcStr),
               xpc_type_get_name(xpc_get_type(xpcStr)));

        CFTypeRef decoded = xpcToCF(xpcStr);
        if (decoded) {
            CFStringRef desc = CFCopyDescription(decoded);
            char buf[256];
            CFStringGetCString(desc, buf, sizeof(buf), kCFStringEncodingUTF8);
            printf("  XPC -> CF: %s (typeID=%lu, CFStringTypeID=%lu)\n",
                   buf, CFGetTypeID(decoded), CFStringGetTypeID());
            CFRelease(desc);
            CFRelease(decoded);
        }

        /* Test 2: Raw XPC string -> CF */
        printf("\n--- Test 2: Raw XPC string -> CF ---\n");
        xpc_object_t rawStr = xpc_string_create("get-preference-domain");
        printf("  Raw XPC string: %s\n", xpc_copy_description(rawStr));

        CFTypeRef rawDecoded = xpcToCF(rawStr);
        if (rawDecoded) {
            CFStringRef desc = CFCopyDescription(rawDecoded);
            char buf[256];
            CFStringGetCString(desc, buf, sizeof(buf), kCFStringEncodingUTF8);
            printf("  Raw XPC -> CF: %s (typeID=%lu, CFStringTypeID=%lu)\n",
                   buf, CFGetTypeID(rawDecoded), CFStringGetTypeID());
            CFRelease(desc);
            CFRelease(rawDecoded);
        } else {
            printf("  Raw XPC -> CF: NULL (!) \n");
        }

        /* Test 3: Compare XPC types */
        printf("\n--- Test 3: Type comparison ---\n");
        printf("  CF-encoded type: %s\n", xpc_type_get_name(xpc_get_type(xpcStr)));
        printf("  Raw XPC type:    %s\n", xpc_type_get_name(xpc_get_type(rawStr)));
        printf("  Same type: %s\n",
               xpc_get_type(xpcStr) == xpc_get_type(rawStr) ? "YES" : "NO");

        /* Test 4: Put in dictionary and extract */
        printf("\n--- Test 4: Dictionary get_value + CF decode ---\n");
        xpc_object_t dict1 = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_value(dict1, "MessageType", xpcStr);  /* CF-encoded */

        xpc_object_t dict2 = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(dict2, "MessageType", "get-preference-domain");  /* Raw */

        xpc_object_t v1 = xpc_dictionary_get_value(dict1, "MessageType");
        xpc_object_t v2 = xpc_dictionary_get_value(dict2, "MessageType");

        printf("  CF-encoded value: type=%s desc=%s\n",
               xpc_type_get_name(xpc_get_type(v1)), xpc_copy_description(v1));
        printf("  Raw value:        type=%s desc=%s\n",
               xpc_type_get_name(xpc_get_type(v2)), xpc_copy_description(v2));

        CFTypeRef cf1 = xpcToCF(v1);
        CFTypeRef cf2 = xpcToCF(v2);

        printf("  CF-encoded -> CF: %s\n", cf1 ? "SUCCESS" : "NULL");
        printf("  Raw -> CF:        %s\n", cf2 ? "SUCCESS" : "NULL");

        if (cf1) {
            char buf[256];
            CFStringGetCString(CFCopyDescription(cf1), buf, sizeof(buf), kCFStringEncodingUTF8);
            printf("    cf1 = %s\n", buf);
            CFRelease(cf1);
        }
        if (cf2) {
            char buf[256];
            CFStringGetCString(CFCopyDescription(cf2), buf, sizeof(buf), kCFStringEncodingUTF8);
            printf("    cf2 = %s\n", buf);
            CFRelease(cf2);
        }

        /* Test 5: Full dict round-trip */
        printf("\n--- Test 5: Full dict CF-XPC round-trip ---\n");
        NSDictionary *nsDict = @{@"MessageType": @"get-preference-domain",
                                  @"preference-key": @"AllowScreenCaptureDevices"};
        xpc_object_t xpcDict = cfToXPC((CFTypeRef)nsDict);
        printf("  NSDictionary -> XPC: %s\n", xpc_copy_description(xpcDict));

        printf("\n");
    }
    return 0;
}
