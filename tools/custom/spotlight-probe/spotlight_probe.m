// spotlight_probe.m — Test Spotlight metadata extraction from unprivileged
// Can we read file metadata (names, paths, content) for files we can't directly access?
// Part of Apple Silicon Vulnerability Research — Phase 35.3

#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>

static void run_query(NSString *queryStr, NSString *scope, const char *desc, int limit) {
    printf("\n=== %s ===\n", desc);
    printf("  query: %s\n", [queryStr UTF8String]);
    if (scope) printf("  scope: %s\n", [scope UTF8String]);

    MDQueryRef query = MDQueryCreate(kCFAllocatorDefault,
                                     (__bridge CFStringRef)queryStr,
                                     NULL, NULL);
    if (!query) {
        printf("  [!] MDQueryCreate failed\n");
        return;
    }

    if (scope) {
        MDQuerySetSearchScope(query,
                              (__bridge CFArrayRef)@[scope],
                              0);
    }

    if (!MDQueryExecute(query, kMDQuerySynchronous)) {
        printf("  [!] MDQueryExecute failed\n");
        CFRelease(query);
        return;
    }

    CFIndex count = MDQueryGetResultCount(query);
    printf("  [+] Results: %ld\n", (long)count);

    CFIndex showCount = MIN(count, limit);
    for (CFIndex i = 0; i < showCount; i++) {
        MDItemRef item = (MDItemRef)MDQueryGetResultAtIndex(query, i);
        if (!item) continue;

        CFStringRef path = MDItemCopyAttribute(item, kMDItemPath);
        CFStringRef name = MDItemCopyAttribute(item, kMDItemFSName);
        CFStringRef contentType = MDItemCopyAttribute(item, kMDItemContentType);
        CFNumberRef fileSize = MDItemCopyAttribute(item, kMDItemFSSize);
        CFDateRef created = MDItemCopyAttribute(item, kMDItemFSCreationDate);
        CFDateRef modified = MDItemCopyAttribute(item, kMDItemFSContentChangeDate);

        // Try to get text content
        CFStringRef textContent = MDItemCopyAttribute(item, kMDItemTextContent);

        printf("  [%ld] path=%s", (long)i,
               path ? [(__bridge NSString *)path UTF8String] : "(null)");
        if (name) printf("  name=%s", [(__bridge NSString *)name UTF8String]);
        if (contentType) printf("  type=%s", [(__bridge NSString *)contentType UTF8String]);
        if (fileSize) {
            long long size;
            CFNumberGetValue(fileSize, kCFNumberLongLongType, &size);
            printf("  size=%lld", size);
        }
        if (created) printf("  created=%s", [[(__bridge NSDate *)created description] UTF8String]);
        if (textContent) {
            NSString *text = (__bridge NSString *)textContent;
            NSString *preview = text.length > 80 ? [NSString stringWithFormat:@"%@...", [text substringToIndex:80]] : text;
            printf("\n       TEXT_CONTENT=\"%s\"", [preview UTF8String]);
        }
        printf("\n");

        if (path) CFRelease(path);
        if (name) CFRelease(name);
        if (contentType) CFRelease(contentType);
        if (fileSize) CFRelease(fileSize);
        if (created) CFRelease(created);
        if (modified) CFRelease(modified);
        if (textContent) CFRelease(textContent);
    }

    if (count > showCount) {
        printf("  ... (%ld more results)\n", (long)(count - showCount));
    }

    CFRelease(query);
}

static void test_sensitive_queries(void) {
    printf("\n=== Sensitive File Queries ===\n");

    // Try to find password/credential files
    run_query(@"kMDItemFSName == '*.pem' || kMDItemFSName == '*.key' || kMDItemFSName == '*.p12'",
              nil, "Private key files (.pem/.key/.p12)", 20);

    // SSH keys
    run_query(@"kMDItemFSName == 'id_rsa' || kMDItemFSName == 'id_ed25519' || kMDItemFSName == 'id_ecdsa'",
              nil, "SSH private keys", 20);

    // Config files with passwords
    run_query(@"kMDItemFSName == '.env' || kMDItemFSName == '.env.local' || kMDItemFSName == 'credentials'",
              nil, "Environment/credential files", 20);

    // Database files
    run_query(@"kMDItemFSName == '*.sqlite' || kMDItemFSName == '*.db'",
              nil, "Database files", 20);

    // Keychain files
    run_query(@"kMDItemFSName == '*keychain*'",
              nil, "Keychain files", 20);

    // Other users' files
    run_query(@"kMDItemFSName == '*'",
              @"/Users", "All files under /Users", 20);

    // Documents with text content
    run_query(@"kMDItemTextContent == 'password'",
              nil, "Documents containing 'password'", 10);

    run_query(@"kMDItemTextContent == 'secret'",
              nil, "Documents containing 'secret'", 10);

    run_query(@"kMDItemTextContent == 'api_key'",
              nil, "Documents containing 'api_key'", 10);
}

static void test_scope_boundaries(void) {
    printf("\n=== Scope Boundary Testing ===\n");

    // Can we see other users' home directories?
    run_query(@"kMDItemContentType == 'public.folder'",
              @"/Users", "Folders under /Users", 30);

    // /Library — system-level
    run_query(@"kMDItemFSName == '*'",
              @"/Library", "Files under /Library", 20);

    // /System
    run_query(@"kMDItemFSName == '*.plist'",
              @"/System/Library/LaunchDaemons", "LaunchDaemon plists", 20);

    // /private/var — daemon data
    run_query(@"kMDItemFSName == '*'",
              @"/private/var", "Files under /private/var", 20);
}

static void test_metadata_attributes(void) {
    printf("\n=== Metadata Attribute Extraction Test ===\n");

    // Find a known document and extract all available attributes
    MDQueryRef query = MDQueryCreate(kCFAllocatorDefault,
                                     CFSTR("kMDItemContentType == 'com.apple.application-bundle'"),
                                     NULL, NULL);
    if (!query) return;

    MDQuerySetSearchScope(query,
                          (__bridge CFArrayRef)@[@"/Applications"],
                          0);

    if (!MDQueryExecute(query, kMDQuerySynchronous)) {
        CFRelease(query);
        return;
    }

    CFIndex count = MDQueryGetResultCount(query);
    printf("  Applications found: %ld\n", (long)count);

    if (count > 0) {
        MDItemRef item = (MDItemRef)MDQueryGetResultAtIndex(query, 0);
        if (item) {
            CFArrayRef attrNames = MDItemCopyAttributeNames(item);
            if (attrNames) {
                printf("  Attributes on first app (%ld total):\n", CFArrayGetCount(attrNames));
                for (CFIndex i = 0; i < MIN(CFArrayGetCount(attrNames), 50); i++) {
                    CFStringRef attrName = CFArrayGetValueAtIndex(attrNames, i);
                    CFTypeRef value = MDItemCopyAttribute(item, attrName);
                    printf("    %s = ", [(__bridge NSString *)attrName UTF8String]);
                    if (value) {
                        NSString *desc = [(__bridge id)value description];
                        if (desc.length > 100) desc = [NSString stringWithFormat:@"%@...", [desc substringToIndex:100]];
                        printf("%s", [desc UTF8String]);
                        CFRelease(value);
                    } else {
                        printf("(null)");
                    }
                    printf("\n");
                }
                CFRelease(attrNames);
            }
        }
    }

    CFRelease(query);
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("Spotlight Probe — Phase 35.3\n");
        printf("UID: %d  PID: %d\n", getuid(), getpid());

        // 1. Basic: can we query at all?
        run_query(@"kMDItemFSName == '*.md'",
                  [NSHomeDirectory() stringByAppendingPathComponent:@"code"],
                  "Markdown files in ~/code", 20);

        // 2. Sensitive file queries
        test_sensitive_queries();

        // 3. Scope boundary testing
        test_scope_boundaries();

        // 4. Attribute extraction
        test_metadata_attributes();

        printf("\n=== DONE ===\n");
    }
    return 0;
}
