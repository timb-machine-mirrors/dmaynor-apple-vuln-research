/*
 * keychain_probe_safe.m — VS66.4 Safe Keychain Probe (no auth dialogs)
 *
 * Tests: SecItemAdd, SecItemDelete, SecItemUpdate, cross-app reads,
 *        attribute enumeration, persistent refs. Skips trust settings
 *        modification (blocks on auth dialog).
 *
 * Build: clang -framework Foundation -framework Security -o keychain_probe_safe keychain_probe_safe.m
 */

#import <Foundation/Foundation.h>
#import <Security/Security.h>

static void test_secitem_add(void) {
    printf("\n=== TEST 1: SecItemAdd (unprivileged) ===\n");

    NSString *service = @"com.research.keychain-probe-test";
    NSString *account = @"test-account";
    NSData *password = [@"test-password-12345" dataUsingEncoding:NSUTF8StringEncoding];

    NSDictionary *deleteQuery = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecAttrService: service,
        (__bridge id)kSecAttrAccount: account,
    };
    SecItemDelete((__bridge CFDictionaryRef)deleteQuery);

    NSDictionary *addQuery = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecAttrService: service,
        (__bridge id)kSecAttrAccount: account,
        (__bridge id)kSecValueData: password,
        (__bridge id)kSecAttrLabel: @"Research Probe Test Item",
    };

    OSStatus status = SecItemAdd((__bridge CFDictionaryRef)addQuery, NULL);
    printf("  SecItemAdd status: %d (%s)\n", (int)status,
           status == errSecSuccess ? "SUCCESS" :
           status == errSecAuthFailed ? "AUTH_FAILED" :
           status == errSecDuplicateItem ? "DUPLICATE" :
           status == errSecInteractionNotAllowed ? "INTERACTION_NOT_ALLOWED" : "OTHER");

    if (status == errSecSuccess) {
        printf("  [!] UNPRIVILEGED PROCESS CAN WRITE KEYCHAIN ITEMS\n");

        NSDictionary *readQuery = @{
            (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
            (__bridge id)kSecAttrService: service,
            (__bridge id)kSecAttrAccount: account,
            (__bridge id)kSecReturnData: @YES,
        };
        CFTypeRef result = NULL;
        OSStatus readStatus = SecItemCopyMatching((__bridge CFDictionaryRef)readQuery, &result);
        if (readStatus == errSecSuccess && result) {
            NSData *readPassword = (NSData *)result;
            NSString *readStr = [[NSString alloc] initWithData:readPassword encoding:NSUTF8StringEncoding];
            printf("  Read back: '%s' (matches: %s)\n",
                   readStr ? readStr.UTF8String : "(null)",
                   (readStr && [readStr isEqualToString:@"test-password-12345"]) ? "YES" : "NO");
            CFRelease(result);
        } else {
            printf("  Read back failed: %d\n", (int)readStatus);
        }
    }
}

static void test_secitem_delete(void) {
    printf("\n=== TEST 2: SecItemDelete (unprivileged) ===\n");

    NSDictionary *deleteQuery = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecAttrService: @"com.research.keychain-probe-test",
        (__bridge id)kSecAttrAccount: @"test-account",
    };

    OSStatus status = SecItemDelete((__bridge CFDictionaryRef)deleteQuery);
    printf("  SecItemDelete status: %d (%s)\n", (int)status,
           status == errSecSuccess ? "SUCCESS" :
           status == errSecItemNotFound ? "NOT_FOUND" :
           status == errSecAuthFailed ? "AUTH_FAILED" : "OTHER");

    if (status == errSecSuccess) {
        printf("  [!] UNPRIVILEGED PROCESS CAN DELETE KEYCHAIN ITEMS\n");
    }
}

static void test_cross_app_value_read(void) {
    printf("\n=== TEST 3: Cross-App Keychain Value Read ===\n");
    printf("  Testing if we can read actual PASSWORD VALUES (not just metadata)\n\n");

    NSArray *targets = @[
        @[@"com.apple.assistant", @"Siri credentials"],
        @[@"ProtectedCloudStorage", @"iCloud protected storage"],
        @[@"com.apple.scopedbookmarksagent.xpc.encrypted", @"Scoped bookmarks"],
        @[@"MetadataKeychain", @"Spotlight metadata"],
    ];

    for (NSArray *target in targets) {
        NSString *service = target[0];
        NSString *desc = target[1];

        NSDictionary *query = @{
            (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
            (__bridge id)kSecAttrService: service,
            (__bridge id)kSecReturnData: @YES,
            (__bridge id)kSecReturnAttributes: @YES,
            (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
        };

        CFTypeRef result = NULL;
        OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)query, &result);
        printf("  [%s] %s\n", desc.UTF8String, service.UTF8String);
        printf("    Status: %d (%s)\n", (int)status,
               status == errSecSuccess ? "SUCCESS" :
               status == errSecItemNotFound ? "NOT_FOUND" :
               status == errSecAuthFailed ? "AUTH_FAILED" :
               status == errSecInteractionNotAllowed ? "INTERACTION_NOT_ALLOWED" : "OTHER");

        if (status == errSecSuccess && result) {
            NSArray *items = (__bridge NSArray *)result;
            for (NSDictionary *item in items) {
                NSData *valueData = item[(__bridge id)kSecValueData];
                NSString *account = item[(__bridge id)kSecAttrAccount];
                NSString *label = item[(__bridge id)kSecAttrLabel];
                NSString *accessGroup = item[(__bridge id)kSecAttrAccessGroup];

                printf("    Account: %s | Label: %s | AccessGroup: %s\n",
                       account ? account.UTF8String : "(null)",
                       label ? label.UTF8String : "(null)",
                       accessGroup ? accessGroup.UTF8String : "(null)");

                if (valueData) {
                    printf("    [!] GOT VALUE DATA: %lu bytes", (unsigned long)valueData.length);
                    const uint8_t *bytes = valueData.bytes;
                    printf(" | hex: ");
                    for (NSUInteger i = 0; i < MIN(32, valueData.length); i++) {
                        printf("%02x", bytes[i]);
                    }
                    if (valueData.length > 32) printf("...");
                    printf("\n");

                    NSString *str = [[NSString alloc] initWithData:valueData encoding:NSUTF8StringEncoding];
                    if (str && str.length > 0 && str.length < 200) {
                        printf("    [!] AS STRING: '%s'\n", str.UTF8String);
                    }
                } else {
                    printf("    Value: (null — not returned)\n");
                }
            }
            CFRelease(result);
        }
    }

    printf("\n  --- Internet Password Values ---\n");
    NSDictionary *inetQuery = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassInternetPassword,
        (__bridge id)kSecReturnData: @YES,
        (__bridge id)kSecReturnAttributes: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
    };

    CFTypeRef inetResult = NULL;
    OSStatus inetStatus = SecItemCopyMatching((__bridge CFDictionaryRef)inetQuery, &inetResult);
    printf("  Status: %d\n", (int)inetStatus);
    if (inetStatus == errSecSuccess && inetResult) {
        NSArray *items = (__bridge NSArray *)inetResult;
        for (NSDictionary *item in items) {
            NSString *server = item[(__bridge id)kSecAttrServer];
            NSString *account = item[(__bridge id)kSecAttrAccount];
            NSData *valueData = item[(__bridge id)kSecValueData];

            printf("  Server: %s | Account: %s\n",
                   server ? server.UTF8String : "(null)",
                   account ? account.UTF8String : "(null)");
            if (valueData) {
                printf("  [!] GOT PASSWORD VALUE: %lu bytes (value redacted)\n", (unsigned long)valueData.length);
            } else {
                printf("  Value: (null)\n");
            }
        }
        CFRelease(inetResult);
    }
}

static void test_secitem_update(void) {
    printf("\n=== TEST 4: SecItemUpdate ===\n");

    // Add test item
    NSString *service = @"com.research.update-test";
    NSDictionary *cleanQuery = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecAttrService: service,
        (__bridge id)kSecAttrAccount: @"update-test",
    };
    SecItemDelete((__bridge CFDictionaryRef)cleanQuery);

    NSDictionary *addQuery = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecAttrService: service,
        (__bridge id)kSecAttrAccount: @"update-test",
        (__bridge id)kSecValueData: [@"original" dataUsingEncoding:NSUTF8StringEncoding],
    };
    OSStatus addStatus = SecItemAdd((__bridge CFDictionaryRef)addQuery, NULL);
    printf("  Add test item: %d\n", (int)addStatus);

    if (addStatus == errSecSuccess) {
        NSDictionary *updateQuery = @{
            (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
            (__bridge id)kSecAttrService: service,
            (__bridge id)kSecAttrAccount: @"update-test",
        };
        NSDictionary *updateAttrs = @{
            (__bridge id)kSecValueData: [@"modified" dataUsingEncoding:NSUTF8StringEncoding],
        };

        OSStatus updateStatus = SecItemUpdate(
            (__bridge CFDictionaryRef)updateQuery,
            (__bridge CFDictionaryRef)updateAttrs
        );
        printf("  Update own item: %d (%s)\n", (int)updateStatus,
               updateStatus == errSecSuccess ? "SUCCESS" : "FAILED");

        // Verify update
        if (updateStatus == errSecSuccess) {
            NSDictionary *readQ = @{
                (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
                (__bridge id)kSecAttrService: service,
                (__bridge id)kSecAttrAccount: @"update-test",
                (__bridge id)kSecReturnData: @YES,
            };
            CFTypeRef readResult = NULL;
            OSStatus rStatus = SecItemCopyMatching((__bridge CFDictionaryRef)readQ, &readResult);
            if (rStatus == errSecSuccess && readResult) {
                NSString *val = [[NSString alloc] initWithData:(NSData *)readResult encoding:NSUTF8StringEncoding];
                printf("  Updated value: '%s'\n", val ? val.UTF8String : "(null)");
                CFRelease(readResult);
            }
        }

        SecItemDelete((__bridge CFDictionaryRef)cleanQuery);
    }

    // Try to modify a SYSTEM keychain item
    printf("\n  --- Attempting to modify system keychain item ---\n");
    NSDictionary *sysQuery = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecAttrService: @"MetadataKeychain",
    };
    NSDictionary *sysUpdate = @{
        (__bridge id)kSecAttrLabel: @"MODIFIED_BY_PROBE",
    };

    OSStatus sysStatus = SecItemUpdate(
        (__bridge CFDictionaryRef)sysQuery,
        (__bridge CFDictionaryRef)sysUpdate
    );
    printf("  Update MetadataKeychain label: %d (%s)\n", (int)sysStatus,
           sysStatus == errSecSuccess ? "[!] SUCCESS — MODIFIED SYSTEM ITEM" :
           sysStatus == errSecAuthFailed ? "AUTH_FAILED (expected)" :
           sysStatus == errSecItemNotFound ? "NOT_FOUND" : "OTHER");

    if (sysStatus == errSecSuccess) {
        // Revert!
        NSDictionary *revertUpdate = @{
            (__bridge id)kSecAttrLabel: @"MetadataKeychain",
        };
        SecItemUpdate((__bridge CFDictionaryRef)sysQuery, (__bridge CFDictionaryRef)revertUpdate);
        printf("  [!] REVERTED label change\n");
    }
}

static void test_trust_evaluation_readonly(void) {
    printf("\n=== TEST 5: Certificate Trust (read-only) ===\n");

    CFArrayRef certs = NULL;
    OSStatus s;

    s = SecTrustSettingsCopyCertificates(kSecTrustSettingsDomainUser, &certs);
    printf("  User domain: status=%d, certs=%ld\n", (int)s, certs ? CFArrayGetCount(certs) : 0);
    if (certs) { CFRelease(certs); certs = NULL; }

    s = SecTrustSettingsCopyCertificates(kSecTrustSettingsDomainAdmin, &certs);
    printf("  Admin domain: status=%d, certs=%ld\n", (int)s, certs ? CFArrayGetCount(certs) : 0);
    if (certs) { CFRelease(certs); certs = NULL; }

    s = SecTrustSettingsCopyCertificates(kSecTrustSettingsDomainSystem, &certs);
    printf("  System domain: status=%d, certs=%ld\n", (int)s, certs ? CFArrayGetCount(certs) : 0);

    if (s == errSecSuccess && certs) {
        long count = CFArrayGetCount(certs);
        printf("  First 5 system root CAs:\n");
        for (long i = 0; i < MIN(5, count); i++) {
            SecCertificateRef cert = (SecCertificateRef)CFArrayGetValueAtIndex(certs, i);
            CFStringRef name = SecCertificateCopySubjectSummary(cert);
            if (name) {
                char buf[256] = {0};
                CFStringGetCString(name, buf, sizeof(buf), kCFStringEncodingUTF8);
                printf("    [%ld] %s\n", i, buf);
                CFRelease(name);
            }

            // Get trust settings for this cert
            CFArrayRef trustSettings = NULL;
            OSStatus ts = SecTrustSettingsCopyTrustSettings(cert, kSecTrustSettingsDomainSystem, &trustSettings);
            if (ts == errSecSuccess && trustSettings) {
                long tsCount = CFArrayGetCount(trustSettings);
                printf("         Trust settings: %ld entries\n", tsCount);
                CFRelease(trustSettings);
            } else {
                printf("         Trust settings: status=%d (empty=system default)\n", (int)ts);
            }
        }
        CFRelease(certs);
    }

    // Check if any certs have user-domain overrides
    printf("\n  --- Checking for user-domain trust overrides ---\n");
    s = SecTrustSettingsCopyCertificates(kSecTrustSettingsDomainUser, &certs);
    if (s == errSecSuccess && certs) {
        long count = CFArrayGetCount(certs);
        printf("  [!] %ld certificates with user-domain trust overrides\n", count);
        for (long i = 0; i < count; i++) {
            SecCertificateRef cert = (SecCertificateRef)CFArrayGetValueAtIndex(certs, i);
            CFStringRef name = SecCertificateCopySubjectSummary(cert);
            if (name) {
                char buf[256] = {0};
                CFStringGetCString(name, buf, sizeof(buf), kCFStringEncodingUTF8);
                printf("    [%ld] %s\n", i, buf);
                CFRelease(name);
            }
        }
        CFRelease(certs);
    } else {
        printf("  No user-domain trust overrides (status=%d)\n", (int)s);
    }
}

static void test_attribute_depth(void) {
    printf("\n=== TEST 6: Deep Attribute Enumeration ===\n");

    NSDictionary *query = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecReturnAttributes: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
    };

    CFTypeRef result = NULL;
    OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)query, &result);
    printf("  Query status: %d\n", (int)status);

    if (status == errSecSuccess && result) {
        NSArray *items = (__bridge NSArray *)result;
        printf("  Total items: %lu\n\n", (unsigned long)items.count);

        NSUInteger limit = MIN(5, items.count);
        for (NSUInteger i = 0; i < limit; i++) {
            NSDictionary *item = items[i];
            printf("  --- Item %lu ---\n", (unsigned long)i);
            for (NSString *key in [item allKeys]) {
                id value = item[key];
                if ([value isKindOfClass:[NSData class]]) {
                    NSData *data = (NSData *)value;
                    printf("    %s: <data %lu bytes>\n", key.UTF8String, (unsigned long)data.length);
                } else if ([value isKindOfClass:[NSDate class]]) {
                    printf("    %s: %s\n", key.UTF8String, [[value description] UTF8String]);
                } else if ([value isKindOfClass:[NSNumber class]]) {
                    printf("    %s: %s\n", key.UTF8String, [[value stringValue] UTF8String]);
                } else {
                    printf("    %s: %s\n", key.UTF8String,
                           [[value description] UTF8String] ?: "(null)");
                }
            }
            printf("\n");
        }
        CFRelease(result);
    }
}

static void test_cross_user_access(void) {
    printf("\n=== TEST 7: Cross-User Keychain Access ===\n");

    NSArray *sensitiveGroups = @[
        @"com.apple.security",
        @"com.apple.keystore",
        @"com.apple.token",
        @"apple",
        @"com.apple.security.sos",
        @"com.apple.security.octagon",
        @"com.apple.cfnetwork",
        @"com.apple.identities",
    ];

    for (NSString *group in sensitiveGroups) {
        NSDictionary *query = @{
            (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
            (__bridge id)kSecAttrAccessGroup: group,
            (__bridge id)kSecReturnAttributes: @YES,
            (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
        };

        CFTypeRef result = NULL;
        OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)query, &result);

        int count = 0;
        if (status == errSecSuccess && result) {
            count = (int)CFArrayGetCount(result);
            CFRelease(result);
        }

        printf("  Group %-40s : status=%d, items=%d%s\n",
               group.UTF8String, (int)status, count,
               (count > 0 && status == errSecSuccess) ? " [!] ACCESSIBLE" : "");
    }
}

static void test_persistent_ref(void) {
    printf("\n=== TEST 8: Persistent References ===\n");

    NSDictionary *query = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecReturnPersistentRef: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
    };

    CFTypeRef result = NULL;
    OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)query, &result);
    printf("  Persistent ref query: status=%d\n", (int)status);

    if (status == errSecSuccess && result) {
        NSArray *refs = (__bridge NSArray *)result;
        printf("  Got %lu persistent references\n", (unsigned long)refs.count);
        if (refs.count > 0) {
            NSData *firstRef = refs[0];
            printf("  First ref size: %lu bytes\n", (unsigned long)firstRef.length);

            // Try to resolve via persistent ref
            NSDictionary *resolveQuery = @{
                (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
                (__bridge id)kSecValuePersistentRef: firstRef,
                (__bridge id)kSecReturnAttributes: @YES,
            };
            CFTypeRef resolved = NULL;
            OSStatus rStatus = SecItemCopyMatching((__bridge CFDictionaryRef)resolveQuery, &resolved);
            if (rStatus == errSecSuccess && resolved) {
                NSDictionary *attrs = (__bridge NSDictionary *)resolved;
                printf("  Resolved: service=%s account=%s\n",
                       [attrs[(__bridge id)kSecAttrService] UTF8String] ?: "(null)",
                       [attrs[(__bridge id)kSecAttrAccount] UTF8String] ?: "(null)");
                CFRelease(resolved);
            }
        }
        CFRelease(result);
    }
}

// Test 9: Try to access keychain items with specific access control flags
static void test_access_control_bypass(void) {
    printf("\n=== TEST 9: Access Control & Synchronizable Items ===\n");

    // Try to enumerate items with kSecAttrSynchronizable = kSecAttrSynchronizableAny
    // This bypasses the default filter that hides iCloud Keychain items
    NSDictionary *syncQuery = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecAttrSynchronizable: (__bridge id)kSecAttrSynchronizableAny,
        (__bridge id)kSecReturnAttributes: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
    };

    CFTypeRef result = NULL;
    OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)syncQuery, &result);
    printf("  Synchronizable=Any query: status=%d\n", (int)status);

    if (status == errSecSuccess && result) {
        NSArray *items = (__bridge NSArray *)result;
        printf("  Total items (including iCloud sync): %lu\n", (unsigned long)items.count);

        // Count sync vs non-sync
        int syncCount = 0, nonSyncCount = 0;
        for (NSDictionary *item in items) {
            NSNumber *sync = item[(__bridge id)kSecAttrSynchronizable];
            if ([sync boolValue]) syncCount++;
            else nonSyncCount++;
        }
        printf("  Synchronizable: %d | Local-only: %d\n", syncCount, nonSyncCount);

        if (syncCount > 0) {
            printf("  [!] iCloud Keychain items accessible from unprivileged!\n");
            // Show first few sync items
            int shown = 0;
            for (NSDictionary *item in items) {
                NSNumber *sync = item[(__bridge id)kSecAttrSynchronizable];
                if ([sync boolValue]) {
                    printf("    SYNC: service=%s account=%s agrp=%s\n",
                           [item[(__bridge id)kSecAttrService] UTF8String] ?: "(null)",
                           [item[(__bridge id)kSecAttrAccount] UTF8String] ?: "(null)",
                           [item[(__bridge id)kSecAttrAccessGroup] UTF8String] ?: "(null)");
                    if (++shown >= 5) break;
                }
            }
        }
        CFRelease(result);
    }

    // Also check internet passwords with sync flag
    NSDictionary *inetSyncQuery = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassInternetPassword,
        (__bridge id)kSecAttrSynchronizable: (__bridge id)kSecAttrSynchronizableAny,
        (__bridge id)kSecReturnAttributes: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
    };

    result = NULL;
    status = SecItemCopyMatching((__bridge CFDictionaryRef)inetSyncQuery, &result);
    printf("\n  Internet passwords (Sync=Any): status=%d\n", (int)status);
    if (status == errSecSuccess && result) {
        NSArray *items = (__bridge NSArray *)result;
        printf("  Total internet passwords: %lu\n", (unsigned long)items.count);
        int shown = 0;
        for (NSDictionary *item in items) {
            NSNumber *sync = item[(__bridge id)kSecAttrSynchronizable];
            printf("    server=%s account=%s sync=%s\n",
                   [item[(__bridge id)kSecAttrServer] UTF8String] ?: "(null)",
                   [item[(__bridge id)kSecAttrAccount] UTF8String] ?: "(null)",
                   [sync boolValue] ? "YES" : "NO");
            if (++shown >= 10) { printf("    ... (%lu more)\n", items.count - 10); break; }
        }
        CFRelease(result);
    }
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("=== VS66.4 Keychain Deep Probe (Safe) ===\n");
        printf("PID: %d | UID: %d | EUID: %d\n", getpid(), getuid(), geteuid());
        printf("Date: %s\n", [[[NSDate date] description] UTF8String]);

        test_secitem_add();
        test_secitem_delete();
        test_cross_app_value_read();
        test_secitem_update();
        test_trust_evaluation_readonly();
        test_attribute_depth();
        test_cross_user_access();
        test_persistent_ref();
        test_access_control_bypass();

        printf("\n=== DONE ===\n");
    }
    return 0;
}
