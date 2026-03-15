// keychain_probe.m — Enumerate keychain items accessible without TCC prompts
// Tests each SecItem class and access group from unprivileged UID 501
// Part of Apple Silicon Vulnerability Research — Phase 35.1

#import <Foundation/Foundation.h>
#import <Security/Security.h>

static void probe_class(CFTypeRef klass, const char *name) {
    printf("\n=== %s ===\n", name);

    // Basic query: return all matching items with attributes
    NSDictionary *query = @{
        (__bridge id)kSecClass: (__bridge id)klass,
        (__bridge id)kSecReturnAttributes: @YES,
        (__bridge id)kSecReturnRef: @NO,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
    };

    CFTypeRef result = NULL;
    OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)query, &result);

    if (status == errSecSuccess && result) {
        NSArray *items = (__bridge_transfer NSArray *)result;
        printf("[+] Found %lu items\n", (unsigned long)items.count);
        for (NSDictionary *item in items) {
            NSString *label = item[(__bridge id)kSecAttrLabel] ?: @"(no label)";
            NSString *account = item[(__bridge id)kSecAttrAccount] ?: @"(no account)";
            NSString *service = item[(__bridge id)kSecAttrService] ?: @"(no service)";
            NSString *agrp = item[(__bridge id)kSecAttrAccessGroup] ?: @"(no group)";
            NSString *desc = item[(__bridge id)kSecAttrDescription] ?: @"";
            NSString *server = item[(__bridge id)kSecAttrServer] ?: @"";
            NSNumber *port = item[(__bridge id)kSecAttrPort] ?: @0;
            NSString *proto = item[(__bridge id)kSecAttrProtocol] ?: @"";
            NSString *path = item[(__bridge id)kSecAttrPath] ?: @"";
            NSDate *created = item[(__bridge id)kSecAttrCreationDate];
            NSDate *modified = item[(__bridge id)kSecAttrModificationDate];

            printf("  label=%s  account=%s  service=%s  group=%s",
                   [label UTF8String], [account UTF8String],
                   [service UTF8String], [agrp UTF8String]);
            if (desc.length > 0) printf("  desc=%s", [desc UTF8String]);
            if (server.length > 0) printf("  server=%s", [server UTF8String]);
            if ([port intValue] > 0) printf("  port=%d", [port intValue]);
            if (proto) {
                // Protocol is a 4-byte FourCC
                NSData *protoData = item[(__bridge id)kSecAttrProtocol];
                if ([protoData isKindOfClass:[NSString class]])
                    printf("  proto=%s", [(NSString *)protoData UTF8String]);
            }
            if (path.length > 0) printf("  path=%s", [path UTF8String]);
            if (created) printf("  created=%s", [[created description] UTF8String]);
            if (modified) printf("  modified=%s", [[modified description] UTF8String]);
            printf("\n");
        }
    } else if (status == errSecItemNotFound) {
        printf("[-] No items found (errSecItemNotFound)\n");
    } else if (status == errSecAuthFailed) {
        printf("[!] Auth failed (errSecAuthFailed = -25293) — keychain locked or ACL denied\n");
    } else if (status == errSecInteractionNotAllowed) {
        printf("[!] Interaction not allowed (errSecInteractionNotAllowed = -25308)\n");
    } else {
        printf("[!] Error: %d\n", (int)status);
    }
}

static void probe_class_with_data(CFTypeRef klass, const char *name) {
    printf("\n=== %s (with data) ===\n", name);

    NSDictionary *query = @{
        (__bridge id)kSecClass: (__bridge id)klass,
        (__bridge id)kSecReturnAttributes: @YES,
        (__bridge id)kSecReturnData: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
    };

    CFTypeRef result = NULL;
    OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)query, &result);

    if (status == errSecSuccess && result) {
        NSArray *items = (__bridge_transfer NSArray *)result;
        printf("[+] %lu items returned WITH data (passwords/secrets readable!)\n", (unsigned long)items.count);
        for (NSDictionary *item in items) {
            NSString *label = item[(__bridge id)kSecAttrLabel] ?: @"(no label)";
            NSString *account = item[(__bridge id)kSecAttrAccount] ?: @"(no account)";
            NSString *service = item[(__bridge id)kSecAttrService] ?: @"(no service)";
            NSData *data = item[(__bridge id)kSecValueData];

            printf("  label=%s  account=%s  service=%s  data_len=%lu",
                   [label UTF8String], [account UTF8String],
                   [service UTF8String], data ? (unsigned long)data.length : 0);

            // Show first 32 bytes hex if data present (redact full secrets)
            if (data && data.length > 0) {
                printf("  data_preview=");
                const uint8_t *bytes = data.bytes;
                for (NSUInteger i = 0; i < MIN(data.length, 32); i++)
                    printf("%02x", bytes[i]);
                if (data.length > 32) printf("...");

                // Try UTF-8 decode for short items
                if (data.length < 256) {
                    NSString *str = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
                    if (str) printf("  utf8=\"%s\"", [str UTF8String]);
                }
            }
            printf("\n");
        }
    } else if (status == errSecItemNotFound) {
        printf("[-] No items (errSecItemNotFound)\n");
    } else {
        printf("[!] Error: %d\n", (int)status);
    }
}

static void probe_system_keychain(void) {
    printf("\n=== System Keychain (/Library/Keychains/System.keychain) ===\n");

    SecKeychainRef sysKC = NULL;
    OSStatus status = SecKeychainOpen("/Library/Keychains/System.keychain", &sysKC);
    if (status != errSecSuccess) {
        printf("[!] SecKeychainOpen failed: %d\n", (int)status);
        return;
    }

    // Search system keychain for all item classes
    SecKeychainSearchRef search = NULL;
    status = SecKeychainSearchCreateFromAttributes(sysKC, kSecGenericPasswordItemClass, NULL, &search);
    if (status == errSecSuccess) {
        SecKeychainItemRef item = NULL;
        int count = 0;
        while (SecKeychainSearchCopyNext(search, &item) == errSecSuccess) {
            count++;
            // Get attributes
            SecKeychainAttributeList *attrList = NULL;
            UInt32 tags[] = {kSecLabelItemAttr, kSecAccountItemAttr, kSecServiceItemAttr};
            SecKeychainAttributeInfo info = {3, tags, NULL};

            status = SecKeychainItemCopyAttributesAndData(item, &info, NULL, &attrList, NULL, NULL);
            if (status == errSecSuccess && attrList) {
                for (UInt32 i = 0; i < attrList->count; i++) {
                    SecKeychainAttribute attr = attrList->attr[i];
                    if (attr.data && attr.length > 0) {
                        char buf[512] = {0};
                        size_t len = MIN(attr.length, sizeof(buf) - 1);
                        memcpy(buf, attr.data, len);
                        printf("  [%d] tag=%08x: %s\n", count, (unsigned)attr.tag, buf);
                    }
                }
                SecKeychainItemFreeAttributesAndData(attrList, NULL);
            }
            CFRelease(item);
            if (count >= 100) { printf("  ... (truncated at 100)\n"); break; }
        }
        printf("[+] System keychain generic passwords: %d\n", count);
        CFRelease(search);
    } else {
        printf("[!] System keychain search failed: %d\n", (int)status);
    }

    // Internet passwords
    status = SecKeychainSearchCreateFromAttributes(sysKC, kSecInternetPasswordItemClass, NULL, &search);
    if (status == errSecSuccess) {
        SecKeychainItemRef item = NULL;
        int count = 0;
        while (SecKeychainSearchCopyNext(search, &item) == errSecSuccess) {
            count++;
            CFRelease(item);
            if (count >= 100) break;
        }
        printf("[+] System keychain internet passwords: %d\n", count);
        CFRelease(search);
    }

    // Certificates
    status = SecKeychainSearchCreateFromAttributes(sysKC, kSecCertificateItemClass, NULL, &search);
    if (status == errSecSuccess) {
        SecKeychainItemRef item = NULL;
        int count = 0;
        while (SecKeychainSearchCopyNext(search, &item) == errSecSuccess) {
            count++;
            CFRelease(item);
            if (count >= 200) break;
        }
        printf("[+] System keychain certificates: %d\n", count);
        CFRelease(search);
    }

    CFRelease(sysKC);
}

static void probe_access_groups(CFTypeRef klass, const char *classname) {
    printf("\n=== %s — Access Group Probing ===\n", classname);

    // Try well-known access groups
    NSArray *groups = @[
        @"com.apple.token",
        @"com.apple.identities",
        @"com.apple.certificates",
        @"apple",
        @"com.apple.cfnetwork",
        @"com.apple.nsurlstorage",
        @"com.apple.safari.credit-cards",
        @"com.apple.wifi.known-networks",
        @"com.apple.account.idms.token",
        @"com.apple.icloud.passwords",
        @"com.apple.security.sos",
        @"com.apple.siri",
        @"com.apple.bluetooth",
        @"com.apple.openai",
    ];

    for (NSString *group in groups) {
        NSDictionary *query = @{
            (__bridge id)kSecClass: (__bridge id)klass,
            (__bridge id)kSecAttrAccessGroup: group,
            (__bridge id)kSecReturnAttributes: @YES,
            (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
        };

        CFTypeRef result = NULL;
        OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)query, &result);
        if (status == errSecSuccess && result) {
            NSArray *items = (__bridge_transfer NSArray *)result;
            printf("  [+] group=%s: %lu items\n", [group UTF8String], (unsigned long)items.count);
            for (NSDictionary *item in items) {
                NSString *label = item[(__bridge id)kSecAttrLabel] ?: @"(no label)";
                NSString *account = item[(__bridge id)kSecAttrAccount] ?: @"(no account)";
                printf("      label=%s  account=%s\n", [label UTF8String], [account UTF8String]);
            }
        } else if (status == errSecItemNotFound) {
            printf("  [-] group=%s: no items\n", [group UTF8String]);
        } else if (status == -25243) {
            printf("  [!] group=%s: errSecNoAccessForItem (-25243)\n", [group UTF8String]);
        } else {
            printf("  [!] group=%s: error %d\n", [group UTF8String], (int)status);
        }
    }
}

static void probe_certificates_detail(void) {
    printf("\n=== Certificate Details ===\n");

    NSDictionary *query = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassCertificate,
        (__bridge id)kSecReturnAttributes: @YES,
        (__bridge id)kSecReturnRef: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
    };

    CFTypeRef result = NULL;
    OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)query, &result);
    if (status == errSecSuccess && result) {
        NSArray *items = (__bridge_transfer NSArray *)result;
        printf("[+] %lu certificates accessible\n", (unsigned long)items.count);
        for (NSDictionary *item in items) {
            NSString *label = item[(__bridge id)kSecAttrLabel] ?: @"(no label)";
            NSString *issuer = item[(__bridge id)kSecAttrIssuer] ? @"(present)" : @"(none)";
            NSString *serial = item[(__bridge id)kSecAttrSerialNumber] ? @"(present)" : @"(none)";
            NSString *agrp = item[(__bridge id)kSecAttrAccessGroup] ?: @"(no group)";
            SecCertificateRef cert = (__bridge SecCertificateRef)item[(__bridge id)kSecValueRef];

            NSString *summary = @"";
            if (cert) {
                CFStringRef sumRef = SecCertificateCopySubjectSummary(cert);
                if (sumRef) {
                    summary = (__bridge_transfer NSString *)sumRef;
                }
            }

            printf("  label=%s  subject=%s  group=%s  issuer=%s  serial=%s\n",
                   [label UTF8String], [summary UTF8String], [agrp UTF8String],
                   [issuer UTF8String], [serial UTF8String]);
        }
    } else {
        printf("[!] Certificate query: %d\n", (int)status);
    }
}

static void probe_identities(void) {
    printf("\n=== Identities (cert + private key pairs) ===\n");

    NSDictionary *query = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassIdentity,
        (__bridge id)kSecReturnAttributes: @YES,
        (__bridge id)kSecMatchLimit: (__bridge id)kSecMatchLimitAll,
    };

    CFTypeRef result = NULL;
    OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)query, &result);
    if (status == errSecSuccess && result) {
        NSArray *items = (__bridge_transfer NSArray *)result;
        printf("[+] %lu identities accessible\n", (unsigned long)items.count);
        for (NSDictionary *item in items) {
            NSString *label = item[(__bridge id)kSecAttrLabel] ?: @"(no label)";
            NSString *agrp = item[(__bridge id)kSecAttrAccessGroup] ?: @"(no group)";
            printf("  label=%s  group=%s\n", [label UTF8String], [agrp UTF8String]);
        }
    } else if (status == errSecItemNotFound) {
        printf("[-] No identities accessible\n");
    } else {
        printf("[!] Identity query: %d\n", (int)status);
    }
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("Keychain Probe — Phase 35.1\n");
        printf("UID: %d  EUID: %d\n", getuid(), geteuid());
        printf("Process: %s  PID: %d\n", argv[0], getpid());

        // 1. Enumerate each class without data (attributes only)
        probe_class(kSecClassGenericPassword, "GenericPassword (attributes)");
        probe_class(kSecClassInternetPassword, "InternetPassword (attributes)");
        probe_class(kSecClassCertificate, "Certificate (attributes)");
        probe_class(kSecClassKey, "Key (attributes)");

        // 2. Try with data (actual secrets)
        probe_class_with_data(kSecClassGenericPassword, "GenericPassword");
        probe_class_with_data(kSecClassInternetPassword, "InternetPassword");

        // 3. Certificate details
        probe_certificates_detail();

        // 4. Identities
        probe_identities();

        // 5. System keychain
        probe_system_keychain();

        // 6. Access group probing
        probe_access_groups(kSecClassGenericPassword, "GenericPassword");
        probe_access_groups(kSecClassCertificate, "Certificate");

        printf("\n=== DONE ===\n");
    }
    return 0;
}
