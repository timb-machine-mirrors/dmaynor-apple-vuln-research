/*
 * secitem_probe.c — SecItem cross-access-group probing
 *
 * Previous research (Phase 10.1) showed:
 * - SecItemCopyMatching works from unprivileged via Security.framework
 * - 62 GenericPassword + 1 InternetPassword + 2 Certificates + 6 Keys readable
 * - All items are access-group-scoped (expected)
 *
 * This probe tests:
 * 1. What access groups are we in? Enumerate all accessible items by access group.
 * 2. Can we specify access groups we shouldn't have? (keychain-access-groups)
 * 3. Can we read items from system access groups?
 * 4. Can we ADD items to privileged access groups?
 * 5. What metadata leaks from items we can read?
 *
 * Authorized security research — MacBook Air M5 (T8142)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <Security/Security.h>
#include <CoreFoundation/CoreFoundation.h>

static void print_cfstring(CFStringRef s) {
    if (!s) { printf("(null)"); return; }
    char buf[512];
    if (CFStringGetCString(s, buf, sizeof(buf), kCFStringEncodingUTF8))
        printf("%s", buf);
    else
        printf("(encoding error)");
}

static void print_cfdate(CFDateRef d) {
    if (!d) { printf("(null)"); return; }
    CFAbsoluteTime t = CFDateGetAbsoluteTime(d);
    /* CF absolute time is seconds since Jan 1, 2001 */
    printf("%.0f (CF epoch)", t);
}

/* Enumerate all items of a class and group by access group */
static void enumerate_class(CFStringRef klass, const char *class_name) {
    printf("\n=== %s ===\n", class_name);

    CFMutableDictionaryRef query = CFDictionaryCreateMutable(NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(query, kSecClass, klass);
    CFDictionarySetValue(query, kSecReturnAttributes, kCFBooleanTrue);
    CFDictionarySetValue(query, kSecReturnData, kCFBooleanFalse);
    CFDictionarySetValue(query, kSecMatchLimit, kSecMatchLimitAll);

    CFArrayRef results = NULL;
    OSStatus status = SecItemCopyMatching(query, (CFTypeRef *)&results);
    CFRelease(query);

    if (status == errSecItemNotFound) {
        printf("  No items\n");
        return;
    }
    if (status != errSecSuccess) {
        printf("  Error: %d\n", (int)status);
        return;
    }

    CFIndex count = CFArrayGetCount(results);
    printf("  Total: %ld items\n\n", count);

    /* Group by access group */
    CFMutableDictionaryRef groups = CFDictionaryCreateMutable(NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

    for (CFIndex i = 0; i < count; i++) {
        CFDictionaryRef item = CFArrayGetValueAtIndex(results, i);
        CFStringRef agrp = CFDictionaryGetValue(item, kSecAttrAccessGroup);
        if (!agrp) agrp = CFSTR("(none)");

        CFMutableArrayRef grp_items = (CFMutableArrayRef)CFDictionaryGetValue(groups, agrp);
        if (!grp_items) {
            grp_items = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
            CFDictionarySetValue(groups, agrp, grp_items);
            CFRelease(grp_items);
        }
        CFArrayAppendValue(grp_items, item);
    }

    /* Print by group */
    CFIndex grp_count = CFDictionaryGetCount(groups);
    CFStringRef *keys = calloc(grp_count, sizeof(CFStringRef));
    CFArrayRef *vals = calloc(grp_count, sizeof(CFArrayRef));
    CFDictionaryGetKeysAndValues(groups, (const void **)keys, (const void **)vals);

    for (CFIndex g = 0; g < grp_count; g++) {
        CFIndex gc = CFArrayGetCount(vals[g]);
        printf("  Access Group: ");
        print_cfstring(keys[g]);
        printf(" (%ld items)\n", gc);

        /* Print first 5 items per group */
        for (CFIndex j = 0; j < gc && j < 5; j++) {
            CFDictionaryRef item = CFArrayGetValueAtIndex(vals[g], j);
            printf("    [%ld] ", j);

            CFStringRef label = CFDictionaryGetValue(item, kSecAttrLabel);
            CFStringRef acct = CFDictionaryGetValue(item, kSecAttrAccount);
            CFStringRef svc = CFDictionaryGetValue(item, kSecAttrService);
            CFStringRef desc = CFDictionaryGetValue(item, kSecAttrDescription);
            CFDateRef cdate = CFDictionaryGetValue(item, kSecAttrCreationDate);
            CFDateRef mdate = CFDictionaryGetValue(item, kSecAttrModificationDate);
            CFBooleanRef sync = CFDictionaryGetValue(item, kSecAttrSynchronizable);
            CFStringRef accctl = CFDictionaryGetValue(item, kSecAttrAccessControl);

            if (label) { printf("label=\""); print_cfstring(label); printf("\" "); }
            if (acct) { printf("acct=\""); print_cfstring(acct); printf("\" "); }
            if (svc) { printf("svc=\""); print_cfstring(svc); printf("\" "); }
            if (desc) { printf("desc=\""); print_cfstring(desc); printf("\" "); }
            if (sync) printf("sync=%s ", CFBooleanGetValue(sync) ? "YES" : "NO");
            if (cdate) { printf("created="); print_cfdate(cdate); printf(" "); }
            printf("\n");
        }
        if (gc > 5) printf("    ... and %ld more\n", gc - 5);
    }

    free(keys);
    free(vals);
    CFRelease(groups);
    CFRelease(results);
}

/* Try to read from specific access groups */
static void probe_access_group(CFStringRef klass, const char *class_name,
    const char *group) {
    printf("\n  Trying group \"%s\" on %s: ", group, class_name);

    CFMutableDictionaryRef query = CFDictionaryCreateMutable(NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(query, kSecClass, klass);
    CFDictionarySetValue(query, kSecReturnAttributes, kCFBooleanTrue);
    CFDictionarySetValue(query, kSecMatchLimit, kSecMatchLimitAll);

    CFStringRef agrp = CFStringCreateWithCString(NULL, group, kCFStringEncodingUTF8);
    CFDictionarySetValue(query, kSecAttrAccessGroup, agrp);

    CFArrayRef results = NULL;
    OSStatus status = SecItemCopyMatching(query, (CFTypeRef *)&results);
    CFRelease(query);
    CFRelease(agrp);

    if (status == errSecSuccess && results) {
        CFIndex count = CFArrayGetCount(results);
        printf("*** %ld items accessible! ***\n", count);
        /* Print first 3 */
        for (CFIndex i = 0; i < count && i < 3; i++) {
            CFDictionaryRef item = CFArrayGetValueAtIndex(results, i);
            printf("    [%ld] ", i);
            CFStringRef label = CFDictionaryGetValue(item, kSecAttrLabel);
            CFStringRef acct = CFDictionaryGetValue(item, kSecAttrAccount);
            if (label) { print_cfstring(label); printf(" "); }
            if (acct) { printf("acct="); print_cfstring(acct); }
            printf("\n");
        }
        CFRelease(results);
    } else if (status == errSecItemNotFound) {
        printf("no items (expected)\n");
    } else if (status == errSecMissingEntitlement) {
        printf("MISSING ENTITLEMENT (blocked)\n");
    } else {
        printf("error %d\n", (int)status);
    }
}

/* Try to ADD an item to a specific access group */
static void test_add_to_group(const char *group) {
    printf("  Add to \"%s\": ", group);

    CFMutableDictionaryRef attrs = CFDictionaryCreateMutable(NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(attrs, kSecClass, kSecClassGenericPassword);

    CFStringRef agrp = CFStringCreateWithCString(NULL, group, kCFStringEncodingUTF8);
    CFDictionarySetValue(attrs, kSecAttrAccessGroup, agrp);

    CFStringRef svc = CFSTR("security-research-test");
    CFStringRef acct = CFSTR("test-account-delete-me");
    CFDictionarySetValue(attrs, kSecAttrService, svc);
    CFDictionarySetValue(attrs, kSecAttrAccount, acct);

    uint8_t data[] = "test-value";
    CFDataRef value = CFDataCreate(NULL, data, sizeof(data) - 1);
    CFDictionarySetValue(attrs, kSecValueData, value);

    OSStatus status = SecItemAdd(attrs, NULL);
    CFRelease(attrs);
    CFRelease(agrp);
    CFRelease(value);

    if (status == errSecSuccess) {
        printf("*** ADDED SUCCESSFULLY! *** (cleaning up)\n");
        /* Delete what we just added */
        CFMutableDictionaryRef del = CFDictionaryCreateMutable(NULL, 0,
            &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFDictionarySetValue(del, kSecClass, kSecClassGenericPassword);
        CFDictionarySetValue(del, kSecAttrService, svc);
        CFDictionarySetValue(del, kSecAttrAccount, acct);
        SecItemDelete(del);
        CFRelease(del);
    } else if (status == errSecMissingEntitlement) {
        printf("MISSING ENTITLEMENT (blocked)\n");
    } else if (status == errSecDuplicateItem) {
        printf("duplicate (already exists?)\n");
    } else {
        printf("error %d\n", (int)status);
    }
}

/* Try to read items WITH their actual data (not just attributes) */
static void test_data_read(void) {
    printf("\n=== Data Read Test (GenericPassword) ===\n");

    CFMutableDictionaryRef query = CFDictionaryCreateMutable(NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(query, kSecReturnAttributes, kCFBooleanTrue);
    CFDictionarySetValue(query, kSecReturnData, kCFBooleanTrue);
    CFDictionarySetValue(query, kSecMatchLimit, kSecMatchLimitAll);

    CFArrayRef results = NULL;
    OSStatus status = SecItemCopyMatching(query, (CFTypeRef *)&results);
    CFRelease(query);

    if (status != errSecSuccess) {
        printf("  Error: %d\n", (int)status);
        return;
    }

    CFIndex count = CFArrayGetCount(results);
    printf("  %ld items with data\n", count);

    int data_readable = 0;
    for (CFIndex i = 0; i < count && i < 10; i++) {
        CFDictionaryRef item = CFArrayGetValueAtIndex(results, i);
        CFDataRef data = CFDictionaryGetValue(item, kSecValueData);
        CFStringRef svc = CFDictionaryGetValue(item, kSecAttrService);

        printf("  [%ld] svc=", i);
        if (svc) print_cfstring(svc);
        else printf("(null)");

        if (data) {
            CFIndex dlen = CFDataGetLength(data);
            printf(" data=%ld bytes", dlen);
            if (dlen <= 64) {
                printf(" \"");
                const uint8_t *bytes = CFDataGetBytePtr(data);
                for (CFIndex j = 0; j < dlen; j++) {
                    if (bytes[j] >= 0x20 && bytes[j] < 0x7f)
                        putchar(bytes[j]);
                    else
                        printf("\\x%02x", bytes[j]);
                }
                printf("\"");
            }
            data_readable++;
        } else {
            printf(" NO DATA");
        }
        printf("\n");
    }
    printf("  Data readable: %d/%ld items\n", data_readable, count);
    CFRelease(results);
}

int main(void) {
    printf("=== securityd SecItem Cross-Access-Group Probe ===\n");
    printf("MacBook Air M5 (T8142), macOS 26.3.1\n");
    printf("PID: %d\n", getpid());

    /* Part 1: Enumerate all accessible items by access group */
    printf("\n========== Part 1: Enumerate Accessible Items ==========\n");
    enumerate_class(kSecClassGenericPassword, "GenericPassword");
    enumerate_class(kSecClassInternetPassword, "InternetPassword");
    enumerate_class(kSecClassCertificate, "Certificate");
    enumerate_class(kSecClassKey, "Key");
    enumerate_class(kSecClassIdentity, "Identity");

    /* Part 2: Try to read from specific access groups */
    printf("\n========== Part 2: Cross-Access-Group Read ==========\n");

    const char *test_groups[] = {
        "com.apple.security",
        "apple",
        "com.apple.keychain",
        "com.apple.token",
        "com.apple.cfnetwork",
        "com.apple.nsurlstorage",
        "com.apple.sbd",
        "com.apple.identities",
        "com.apple.certificates",
        "com.apple.bluetooth",
        "com.apple.wifi",
        "com.apple.security.sos",
        "*",          /* wildcard attempt */
        "",           /* empty group */
    };

    for (int i = 0; i < 14; i++) {
        probe_access_group(kSecClassGenericPassword, "genp", test_groups[i]);
    }

    /* Part 3: Try to ADD items to privileged groups */
    printf("\n========== Part 3: Cross-Access-Group Write ==========\n");

    const char *write_groups[] = {
        "com.apple.security",
        "apple",
        "com.apple.keychain",
        "com.apple.token",
    };
    for (int i = 0; i < 4; i++) {
        test_add_to_group(write_groups[i]);
    }

    /* Part 4: Try to read actual item data */
    test_data_read();

    printf("\n=== Complete ===\n");
    return 0;
}
