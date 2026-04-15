/*
 * keychain_probe_noui.m — VS66.4 Keychain Probe (no-UI, no auth prompts)
 *
 * Uses kSecUseAuthenticationUI: kSecUseAuthenticationUIFail to suppress
 * all authentication dialogs. Tests what's accessible without user interaction.
 *
 * Build: clang -framework Foundation -framework Security -o keychain_probe_noui keychain_probe_noui.m
 */

#import <Foundation/Foundation.h>
#import <Security/Security.h>
#include <signal.h>

static const char* status_str(OSStatus s) {
    switch (s) {
        case 0: return "SUCCESS";
        case -25291: return "errSecNotAvailable";
        case -25292: return "errSecReadOnly";
        case -25293: return "errSecAuthFailed";
        case -25294: return "errSecNoSuchKeychain";
        case -25299: return "errSecDuplicateItem";
        case -25300: return "errSecItemNotFound";
        case -25308: return "errSecInteractionNotAllowed";
        case -25309: return "errSecInteractionRequired";
        case -34018: return "errSecMissingEntitlement";
        default: return "OTHER";
    }
}

// ============================================================
// Test 1: SecItemAdd/Delete from unprivileged
// ============================================================
static void test_add_delete(void) {
    printf("\n=== TEST 1: SecItemAdd + SecItemDelete ===\n");

    NSString *service = @"com.research.keychain-probe-test";
    NSString *account = @"test-account";
    NSData *password = [@"test-password-12345" dataUsingEncoding:NSUTF8StringEncoding];

    // Clean
    NSDictionary *delQ = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecAttrService: service,
        (__bridge id)kSecAttrAccount: account,
    };
    SecItemDelete((__bridge CFDictionaryRef)delQ);

    // Add
    NSDictionary *addQ = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecAttrService: service,
        (__bridge id)kSecAttrAccount: account,
        (__bridge id)kSecValueData: password,
        (__bridge id)kSecAttrLabel: @"Research Probe Test",
        (__bridge id)kSecUseAuthenticationUI: (__bridge id)kSecUseAuthenticationUIFail,
    };
    OSStatus addStatus = SecItemAdd((__bridge CFDictionaryRef)addQ, NULL);
    printf("  SecItemAdd: %d (%s)\n", (int)addStatus, status_str(addStatus));

    if (addStatus == errSecSuccess) {
        printf("  [!] UNPRIVILEGED ADD SUCCEEDED\n");

        // Read back without UI
        NSDictionary *readQ = @{
            (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
            (__bridge id)kSecAttrService: service,
            (__bridge id)kSecAttrAccount: account,
            (__bridge id)kSecReturnData: @YES,
            (__bridge id)kSecUseAuthenticationUI: (__bridge id)kSecUseAuthenticationUIFail,
        };
        CFTypeRef result = NULL;
        OSStatus readStatus = SecItemCopyMatching((__bridge CFDictionaryRef)readQ, &result);
        printf("  Read back: %d (%s)\n", (int)readStatus, status_str(readStatus));
        if (readStatus == errSecSuccess && result) {
            NSString *val = [[NSString alloc] initWithData:(NSData *)result encoding:NSUTF8StringEncoding];
            printf("  Value: '%s'\n", val ? val.UTF8String : "(null)");
            CFRelease(result);
        }

        // Update
        NSDictionary *updQ = @{
            (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
            (__bridge id)kSecAttrService: service,
            (__bridge id)kSecAttrAccount: account,
            (__bridge id)kSecUseAuthenticationUI: (__bridge id)kSecUseAuthenticationUIFail,
        };
        NSDictionary *updAttrs = @{
            (__bridge id)kSecValueData: [@"updated-value" dataUsingEncoding:NSUTF8StringEncoding],
        };
        OSStatus updStatus = SecItemUpdate((__bridge CFDictionaryRef)updQ, (__bridge CFDictionaryRef)updAttrs);
        printf("  SecItemUpdate (own item): %d (%s)\n", (int)updStatus, status_str(updStatus));

        // Delete
        OSStatus delStatus = SecItemDelete((__bridge CFDictionaryRef)delQ);
        printf("  SecItemDelete: %d (%s)\n", (int)delStatus, status_str(delStatus));
    }
}

// ============================================================
// Test 2: Metadata read (no kSecReturnData — no prompt)
// ============================================================
static void test_metadata_enumeration(void) {
    printf("\n=== TEST 2: Metadata Enumeration (attrs only, no data) ===\n");

    NSArray *classes = @[
        @[(__bridge id)kSecClassGenericPassword, @"GenericPassword"],
        @[(__bridge id)kSecClassInternetPassword, @"InternetPassword"],
        @[(__bridge id)kSecClassCertificate, @"Certificate"],
        @[(__bridge id)kSecClassKey, @"Key"],
        @[(__bridge id)kSecClassIdentity, @"Identity"],
    ];

    for (NSArray *cls in classes) {
        NSDictionary *query = @{
            (__bridge id)kSecClass: cls[0],
            (__bridge id)kSecReturnAttributes: @YES,
            (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
            (__bridge id)kSecUseAuthenticationUI: (__bridge id)kSecUseAuthenticationUIFail,
        };

        CFTypeRef result = NULL;
        OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)query, &result);
        int count = 0;
        if (status == errSecSuccess && result) {
            count = (int)CFArrayGetCount(result);
            CFRelease(result);
        }
        printf("  %-20s: status=%d (%s), count=%d\n",
               [cls[1] UTF8String], (int)status, status_str(status), count);
    }
}

// ============================================================
// Test 3: kSecReturnData for cross-app items (no UI)
// ============================================================
static void test_cross_app_data_read(void) {
    printf("\n=== TEST 3: Cross-App Data Read (noUI) ===\n");

    // First get metadata to find items
    NSDictionary *metaQ = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecReturnAttributes: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
        (__bridge id)kSecUseAuthenticationUI: (__bridge id)kSecUseAuthenticationUIFail,
    };
    CFTypeRef metaResult = NULL;
    OSStatus metaStatus = SecItemCopyMatching((__bridge CFDictionaryRef)metaQ, &metaResult);

    if (metaStatus != errSecSuccess) {
        printf("  Metadata query failed: %d\n", (int)metaStatus);
        return;
    }

    NSArray *items = (__bridge NSArray *)metaResult;
    printf("  Found %lu items, testing data access for each...\n\n", (unsigned long)items.count);

    int accessible = 0, denied = 0, notfound = 0, other = 0;

    for (NSDictionary *item in items) {
        NSString *service = item[(__bridge id)kSecAttrService];
        NSString *account = item[(__bridge id)kSecAttrAccount];
        NSString *agrp = item[(__bridge id)kSecAttrAccessGroup];

        // Try to read the actual value data with noUI
        NSMutableDictionary *dataQ = [NSMutableDictionary dictionary];
        dataQ[(__bridge id)kSecClass] = (__bridge id)kSecClassGenericPassword;
        dataQ[(__bridge id)kSecReturnData] = @YES;
        dataQ[(__bridge id)kSecUseAuthenticationUI] = (__bridge id)kSecUseAuthenticationUIFail;
        dataQ[(__bridge id)kSecMatchLimit] = (__bridge id)kSecMatchLimitOne;
        if (service) dataQ[(__bridge id)kSecAttrService] = service;
        if (account) dataQ[(__bridge id)kSecAttrAccount] = account;

        CFTypeRef dataResult = NULL;
        OSStatus dataStatus = SecItemCopyMatching((__bridge CFDictionaryRef)dataQ, &dataResult);

        if (dataStatus == errSecSuccess && dataResult) {
            NSData *data = (NSData *)dataResult;
            printf("  [!] ACCESSIBLE: service=%-50s account=%-30s agrp=%-30s bytes=%lu\n",
                   service ? service.UTF8String : "(null)",
                   account ? account.UTF8String : "(null)",
                   agrp ? agrp.UTF8String : "(null)",
                   (unsigned long)data.length);
            accessible++;
            CFRelease(dataResult);
        } else if (dataStatus == errSecInteractionNotAllowed) {
            denied++;
        } else if (dataStatus == errSecItemNotFound) {
            notfound++;
        } else {
            other++;
        }
    }

    printf("\n  Summary: %d accessible | %d interaction-required | %d not-found | %d other\n",
           accessible, denied, notfound, other);
    printf("  Total items: %lu\n", (unsigned long)items.count);

    if (accessible > 0) {
        printf("  [!] %d items have data readable WITHOUT any auth prompt!\n", accessible);
    }

    CFRelease(metaResult);

    // Also test internet passwords
    printf("\n  --- Internet Passwords ---\n");
    NSDictionary *inetQ = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassInternetPassword,
        (__bridge id)kSecReturnAttributes: @YES,
        (__bridge id)kSecReturnData: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
        (__bridge id)kSecUseAuthenticationUI: (__bridge id)kSecUseAuthenticationUIFail,
    };
    CFTypeRef inetResult = NULL;
    OSStatus inetStatus = SecItemCopyMatching((__bridge CFDictionaryRef)inetQ, &inetResult);
    printf("  Internet password query (with data, noUI): %d (%s)\n",
           (int)inetStatus, status_str(inetStatus));

    if (inetStatus == errSecSuccess && inetResult) {
        NSArray *inetItems = (__bridge NSArray *)inetResult;
        for (NSDictionary *item in inetItems) {
            NSData *val = item[(__bridge id)kSecValueData];
            printf("  [!] server=%s account=%s data=%s (%lu bytes)\n",
                   [item[(__bridge id)kSecAttrServer] UTF8String] ?: "(null)",
                   [item[(__bridge id)kSecAttrAccount] UTF8String] ?: "(null)",
                   val ? "READABLE" : "null",
                   val ? (unsigned long)val.length : 0);
        }
        CFRelease(inetResult);
    }
}

// ============================================================
// Test 4: Modify system items
// ============================================================
static void test_modify_system_items(void) {
    printf("\n=== TEST 4: Modify System Items ===\n");

    // Try updating MetadataKeychain label
    NSDictionary *sysQ = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecAttrService: @"MetadataKeychain",
        (__bridge id)kSecUseAuthenticationUI: (__bridge id)kSecUseAuthenticationUIFail,
    };
    NSDictionary *sysUpd = @{
        (__bridge id)kSecAttrComment: @"MODIFIED_BY_PROBE",
    };

    OSStatus s = SecItemUpdate((__bridge CFDictionaryRef)sysQ, (__bridge CFDictionaryRef)sysUpd);
    printf("  Update MetadataKeychain comment: %d (%s)\n", (int)s, status_str(s));
    if (s == errSecSuccess) {
        printf("  [!] MODIFIED SYSTEM KEYCHAIN ITEM FROM UNPRIVILEGED\n");
        // Revert
        NSDictionary *revert = @{ (__bridge id)kSecAttrComment: @"" };
        SecItemUpdate((__bridge CFDictionaryRef)sysQ, (__bridge CFDictionaryRef)revert);
        printf("  (reverted)\n");
    }

    // Try deleting a system item (DON'T actually delete, just test)
    // Use SecItemCopyMatching first to verify item exists
    NSDictionary *checkQ = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecAttrService: @"com.apple.scopedbookmarksagent.xpc.encrypted",
        (__bridge id)kSecReturnAttributes: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitOne,
        (__bridge id)kSecUseAuthenticationUI: (__bridge id)kSecUseAuthenticationUIFail,
    };
    CFTypeRef checkResult = NULL;
    OSStatus checkS = SecItemCopyMatching((__bridge CFDictionaryRef)checkQ, &checkResult);
    printf("  scopedbookmarksagent item exists: %d (%s)\n", (int)checkS, status_str(checkS));
    if (checkResult) CFRelease(checkResult);

    // DON'T actually delete system items — just document that we could test it
    printf("  (skipping actual delete of system items — documenting access level only)\n");
}

// ============================================================
// Test 5: iCloud Keychain / Synchronizable items
// ============================================================
static void test_synchronizable(void) {
    printf("\n=== TEST 5: Synchronizable (iCloud Keychain) Items ===\n");

    // Without sync flag
    NSDictionary *noSyncQ = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecReturnAttributes: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
        (__bridge id)kSecUseAuthenticationUI: (__bridge id)kSecUseAuthenticationUIFail,
    };
    CFTypeRef noSyncR = NULL;
    OSStatus noSyncS = SecItemCopyMatching((__bridge CFDictionaryRef)noSyncQ, &noSyncR);
    int noSyncCount = 0;
    if (noSyncS == errSecSuccess && noSyncR) {
        noSyncCount = (int)CFArrayGetCount(noSyncR);
        CFRelease(noSyncR);
    }

    // With sync flag = any
    NSDictionary *syncQ = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecAttrSynchronizable: (__bridge id)kSecAttrSynchronizableAny,
        (__bridge id)kSecReturnAttributes: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
        (__bridge id)kSecUseAuthenticationUI: (__bridge id)kSecUseAuthenticationUIFail,
    };
    CFTypeRef syncR = NULL;
    OSStatus syncS = SecItemCopyMatching((__bridge CFDictionaryRef)syncQ, &syncR);
    int syncCount = 0;
    if (syncS == errSecSuccess && syncR) {
        syncCount = (int)CFArrayGetCount(syncR);
    }

    printf("  Default query:      %d items\n", noSyncCount);
    printf("  Synchronizable=Any: %d items\n", syncCount);
    printf("  Hidden by default:  %d items\n", syncCount - noSyncCount);

    if (syncCount > noSyncCount) {
        printf("\n  [!] %d iCloud Keychain items hidden by default but accessible!\n",
               syncCount - noSyncCount);

        NSArray *allItems = (__bridge NSArray *)syncR;
        int shown = 0;
        for (NSDictionary *item in allItems) {
            NSNumber *sync = item[(__bridge id)kSecAttrSynchronizable];
            if ([sync boolValue]) {
                printf("    SYNC: service=%-40s account=%-20s agrp=%s\n",
                       [item[(__bridge id)kSecAttrService] UTF8String] ?: "(null)",
                       [item[(__bridge id)kSecAttrAccount] UTF8String] ?: "(null)",
                       [item[(__bridge id)kSecAttrAccessGroup] UTF8String] ?: "(null)");
                if (++shown >= 15) {
                    printf("    ... (%d more sync items)\n", syncCount - noSyncCount - shown);
                    break;
                }
            }
        }
    }
    if (syncR) CFRelease(syncR);

    // Internet passwords with sync
    NSDictionary *inetSyncQ = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassInternetPassword,
        (__bridge id)kSecAttrSynchronizable: (__bridge id)kSecAttrSynchronizableAny,
        (__bridge id)kSecReturnAttributes: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
        (__bridge id)kSecUseAuthenticationUI: (__bridge id)kSecUseAuthenticationUIFail,
    };
    CFTypeRef inetR = NULL;
    OSStatus inetS = SecItemCopyMatching((__bridge CFDictionaryRef)inetSyncQ, &inetR);

    NSDictionary *inetNoSyncQ = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassInternetPassword,
        (__bridge id)kSecReturnAttributes: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
        (__bridge id)kSecUseAuthenticationUI: (__bridge id)kSecUseAuthenticationUIFail,
    };
    CFTypeRef inetNR = NULL;
    OSStatus inetNS = SecItemCopyMatching((__bridge CFDictionaryRef)inetNoSyncQ, &inetNR);

    int inetTotal = (inetS == errSecSuccess && inetR) ? (int)CFArrayGetCount(inetR) : 0;
    int inetLocal = (inetNS == errSecSuccess && inetNR) ? (int)CFArrayGetCount(inetNR) : 0;
    printf("\n  Internet passwords: %d total (sync=any), %d local-only, %d iCloud\n",
           inetTotal, inetLocal, inetTotal - inetLocal);

    if (inetTotal > inetLocal && inetR) {
        printf("  [!] iCloud internet passwords:\n");
        NSArray *allInet = (__bridge NSArray *)inetR;
        int shown = 0;
        for (NSDictionary *item in allInet) {
            NSNumber *sync = item[(__bridge id)kSecAttrSynchronizable];
            if ([sync boolValue]) {
                printf("    SYNC: server=%-30s account=%s\n",
                       [item[(__bridge id)kSecAttrServer] UTF8String] ?: "(null)",
                       [item[(__bridge id)kSecAttrAccount] UTF8String] ?: "(null)");
                if (++shown >= 15) break;
            }
        }
    }
    if (inetR) CFRelease(inetR);
    if (inetNR) CFRelease(inetNR);
}

// ============================================================
// Test 6: Trust store enumeration
// ============================================================
static void test_trust_store(void) {
    printf("\n=== TEST 6: Trust Store Read-Only ===\n");

    CFArrayRef certs = NULL;

    OSStatus s = SecTrustSettingsCopyCertificates(kSecTrustSettingsDomainUser, &certs);
    int userCount = (s == errSecSuccess && certs) ? (int)CFArrayGetCount(certs) : 0;
    printf("  User domain: status=%d (%s), certs=%d\n", (int)s, status_str(s), userCount);
    if (certs) { CFRelease(certs); certs = NULL; }

    s = SecTrustSettingsCopyCertificates(kSecTrustSettingsDomainAdmin, &certs);
    int adminCount = (s == errSecSuccess && certs) ? (int)CFArrayGetCount(certs) : 0;
    printf("  Admin domain: status=%d (%s), certs=%d\n", (int)s, status_str(s), adminCount);
    if (certs) { CFRelease(certs); certs = NULL; }

    s = SecTrustSettingsCopyCertificates(kSecTrustSettingsDomainSystem, &certs);
    int sysCount = (s == errSecSuccess && certs) ? (int)CFArrayGetCount(certs) : 0;
    printf("  System domain: status=%d (%s), certs=%d\n", (int)s, status_str(s), sysCount);

    if (s == errSecSuccess && certs) {
        printf("  First 5 system root CAs:\n");
        for (int i = 0; i < MIN(5, sysCount); i++) {
            SecCertificateRef cert = (SecCertificateRef)CFArrayGetValueAtIndex(certs, i);
            CFStringRef name = SecCertificateCopySubjectSummary(cert);
            char buf[256] = {0};
            if (name) {
                CFStringGetCString(name, buf, sizeof(buf), kCFStringEncodingUTF8);
                CFRelease(name);
            }
            printf("    [%d] %s\n", i, buf);
        }
        CFRelease(certs);
    }
}

// ============================================================
// Test 7: Access group enumeration
// ============================================================
static void test_access_groups(void) {
    printf("\n=== TEST 7: Access Group Cross-Reference ===\n");

    // Get all items and collect unique access groups
    NSDictionary *query = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecAttrSynchronizable: (__bridge id)kSecAttrSynchronizableAny,
        (__bridge id)kSecReturnAttributes: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
        (__bridge id)kSecUseAuthenticationUI: (__bridge id)kSecUseAuthenticationUIFail,
    };

    CFTypeRef result = NULL;
    OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)query, &result);

    if (status == errSecSuccess && result) {
        NSArray *items = (__bridge NSArray *)result;
        NSMutableDictionary *groups = [NSMutableDictionary dictionary];

        for (NSDictionary *item in items) {
            NSString *agrp = item[(__bridge id)kSecAttrAccessGroup] ?: @"(null)";
            NSNumber *count = groups[agrp] ?: @0;
            groups[agrp] = @(count.intValue + 1);
        }

        // Sort by count descending
        NSArray *sorted = [groups.allKeys sortedArrayUsingComparator:^(NSString *a, NSString *b) {
            return [groups[b] compare:groups[a]];
        }];

        printf("  Unique access groups: %lu\n", (unsigned long)sorted.count);
        for (NSString *group in sorted) {
            printf("    %-50s : %d items\n", group.UTF8String, [groups[group] intValue]);
        }
        CFRelease(result);
    }
}

// ============================================================
// Test 8: Persistent references
// ============================================================
static void test_persistent_refs(void) {
    printf("\n=== TEST 8: Persistent References ===\n");

    NSDictionary *query = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecReturnPersistentRef: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
        (__bridge id)kSecUseAuthenticationUI: (__bridge id)kSecUseAuthenticationUIFail,
    };

    CFTypeRef result = NULL;
    OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)query, &result);
    printf("  Query: %d (%s)\n", (int)status, status_str(status));

    if (status == errSecSuccess && result) {
        NSArray *refs = (__bridge NSArray *)result;
        printf("  Got %lu persistent references\n", (unsigned long)refs.count);
        if (refs.count > 0) {
            NSData *ref = refs[0];
            printf("  First ref: %lu bytes\n", (unsigned long)ref.length);

            // Resolve it
            NSDictionary *resolveQ = @{
                (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
                (__bridge id)kSecValuePersistentRef: ref,
                (__bridge id)kSecReturnAttributes: @YES,
                (__bridge id)kSecUseAuthenticationUI: (__bridge id)kSecUseAuthenticationUIFail,
            };
            CFTypeRef resolved = NULL;
            OSStatus rStatus = SecItemCopyMatching((__bridge CFDictionaryRef)resolveQ, &resolved);
            if (rStatus == errSecSuccess && resolved) {
                NSDictionary *attrs = (__bridge NSDictionary *)resolved;
                printf("  Resolved: service=%s\n",
                       [attrs[(__bridge id)kSecAttrService] UTF8String] ?: "(null)");
                CFRelease(resolved);
            }
        }
        CFRelease(result);
    }
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        // Handle SIGALRM for safety timeout
        signal(SIGALRM, SIG_DFL);
        alarm(25);

        printf("=== VS66.4 Keychain Deep Probe (NoUI) ===\n");
        printf("PID: %d | UID: %d | EUID: %d\n", getpid(), getuid(), geteuid());
        printf("Date: %s\n", [[[NSDate date] description] UTF8String]);

        test_add_delete();
        test_metadata_enumeration();
        test_cross_app_data_read();
        test_modify_system_items();
        test_synchronizable();
        test_trust_store();
        test_access_groups();
        test_persistent_refs();

        alarm(0); // cancel timeout
        printf("\n=== DONE ===\n");
    }
    return 0;
}
