/* secitem_data.c - Read actual keychain item data from unprivileged */
#include <stdio.h>
#include <Security/Security.h>
#include <CoreFoundation/CoreFoundation.h>

int main(void) {
    printf("=== Keychain Data Read Test ===\n");
    
    /* SecItemCopyMatching with kSecReturnData AND kSecReturnAttributes
     * requires requesting ONE item at a time, or only data */
    
    /* First: get list of all items (attributes only) */
    CFMutableDictionaryRef q = CFDictionaryCreateMutable(NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(q, kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(q, kSecReturnAttributes, kCFBooleanTrue);
    CFDictionarySetValue(q, kSecMatchLimit, kSecMatchLimitAll);
    
    CFArrayRef items = NULL;
    OSStatus s = SecItemCopyMatching(q, (CFTypeRef *)&items);
    CFRelease(q);
    if (s != errSecSuccess) { printf("List error: %d\n", (int)s); return 1; }
    
    CFIndex count = CFArrayGetCount(items);
    printf("Found %ld GenericPassword items. Reading data for first 10...\n\n", count);
    
    int data_read = 0;
    for (CFIndex i = 0; i < count && i < 10; i++) {
        CFDictionaryRef item = CFArrayGetValueAtIndex(items, i);
        CFStringRef svc = CFDictionaryGetValue(item, kSecAttrService);
        CFStringRef acct = CFDictionaryGetValue(item, kSecAttrAccount);
        
        /* Now read data for this specific item */
        CFMutableDictionaryRef dq = CFDictionaryCreateMutable(NULL, 0,
            &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFDictionarySetValue(dq, kSecClass, kSecClassGenericPassword);
        if (svc) CFDictionarySetValue(dq, kSecAttrService, svc);
        if (acct) CFDictionarySetValue(dq, kSecAttrAccount, acct);
        CFDictionarySetValue(dq, kSecReturnData, kCFBooleanTrue);
        
        CFDataRef data = NULL;
        OSStatus ds = SecItemCopyMatching(dq, (CFTypeRef *)&data);
        CFRelease(dq);
        
        char svc_buf[128] = "(null)";
        char acct_buf[128] = "(null)";
        if (svc) CFStringGetCString(svc, svc_buf, sizeof(svc_buf), kCFStringEncodingUTF8);
        if (acct) CFStringGetCString(acct, acct_buf, sizeof(acct_buf), kCFStringEncodingUTF8);
        
        printf("[%ld] svc=\"%.40s\" acct=\"%.30s\" ", i, svc_buf, acct_buf);
        
        if (ds == errSecSuccess && data) {
            CFIndex dlen = CFDataGetLength(data);
            printf("DATA=%ld bytes", dlen);
            data_read++;
            /* DON'T print actual data values — security research, not theft */
            CFRelease(data);
        } else if (ds == errSecAuthFailed) {
            printf("AUTH_REQUIRED (protected)");
        } else if (ds == errSecInteractionNotAllowed) {
            printf("INTERACTION_NEEDED (locked)");
        } else {
            printf("error=%d", (int)ds);
        }
        printf("\n");
    }
    
    /* Also check InternetPassword (github creds) */
    printf("\n--- InternetPassword data ---\n");
    CFMutableDictionaryRef iq = CFDictionaryCreateMutable(NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(iq, kSecClass, kSecClassInternetPassword);
    CFDictionarySetValue(iq, kSecReturnAttributes, kCFBooleanTrue);
    CFDictionarySetValue(iq, kSecReturnData, kCFBooleanTrue);
    CFDictionarySetValue(iq, kSecMatchLimit, kSecMatchLimitAll);
    
    CFArrayRef inet = NULL;
    s = SecItemCopyMatching(iq, (CFTypeRef *)&inet);
    CFRelease(iq);
    if (s == errSecSuccess && inet) {
        CFIndex ic = CFArrayGetCount(inet);
        for (CFIndex i = 0; i < ic; i++) {
            CFDictionaryRef item = CFArrayGetValueAtIndex(inet, i);
            CFStringRef server = CFDictionaryGetValue(item, kSecAttrServer);
            CFStringRef acct = CFDictionaryGetValue(item, kSecAttrAccount);
            CFDataRef data = CFDictionaryGetValue(item, kSecValueData);
            
            char sbuf[128] = "?", abuf[128] = "?";
            if (server) CFStringGetCString(server, sbuf, sizeof(sbuf), kCFStringEncodingUTF8);
            if (acct) CFStringGetCString(acct, abuf, sizeof(abuf), kCFStringEncodingUTF8);
            
            printf("[%ld] server=\"%s\" acct=\"%s\" ", i, sbuf, abuf);
            if (data) printf("HAS_DATA=%ld bytes (credential accessible!)", CFDataGetLength(data));
            else printf("NO_DATA");
            printf("\n");
        }
        CFRelease(inet);
    }
    
    printf("\n--- Summary ---\n");
    printf("Data readable: %d/%ld GenericPassword items\n", data_read, count < 10 ? count : (CFIndex)10);
    printf("\nNote: On macOS, keychain access is user-based (not app-sandboxed).\n");
    printf("Any process running as UID %d can read all user keychain items.\n", getuid());
    printf("This is by design on macOS. On iOS, app sandbox enforces access groups.\n");
    
    CFRelease(items);
    return 0;
}
