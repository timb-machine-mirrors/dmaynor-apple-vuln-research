// pasteboard_probe.m — Test clipboard/pasteboard access from unprivileged
// Part of Apple Silicon Vulnerability Research — Phase 35.2

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>

static void dump_pasteboard(NSPasteboard *pb, const char *name) {
    printf("\n=== Pasteboard: %s ===\n", name);
    printf("  name=%s  changeCount=%ld\n", [[pb name] UTF8String], (long)[pb changeCount]);

    NSArray *types = [pb types];
    if (!types || types.count == 0) {
        printf("  [-] No types available (empty)\n");
        return;
    }

    printf("  [+] %lu types:\n", (unsigned long)types.count);
    for (NSString *type in types) {
        printf("    type=%s", [type UTF8String]);

        NSData *data = [pb dataForType:type];
        if (data) {
            printf("  len=%lu", (unsigned long)data.length);
            // Preview first 64 bytes
            if (data.length > 0 && data.length < 4096) {
                NSString *str = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
                if (str && str.length < 256) {
                    // Truncate for display
                    NSString *preview = str.length > 80 ? [NSString stringWithFormat:@"%@...", [str substringToIndex:80]] : str;
                    printf("  content=\"%s\"", [preview UTF8String]);
                }
            }
        } else {
            printf("  (no data)");
        }
        printf("\n");
    }
}

static void test_continuous_monitoring(void) {
    printf("\n=== Continuous Monitoring Test (5 seconds) ===\n");
    NSPasteboard *pb = [NSPasteboard generalPasteboard];
    NSInteger lastCount = [pb changeCount];
    printf("  Initial changeCount: %ld\n", (long)lastCount);

    // Check every 100ms for 5 seconds
    for (int i = 0; i < 50; i++) {
        [NSThread sleepForTimeInterval:0.1];
        NSInteger newCount = [pb changeCount];
        if (newCount != lastCount) {
            printf("  [!] Change detected at t=%.1fs: %ld -> %ld\n",
                   (i + 1) * 0.1, (long)lastCount, (long)newCount);

            NSArray *types = [pb types];
            printf("      types: ");
            for (NSString *t in types) printf("%s ", [t UTF8String]);
            printf("\n");

            // Try to read new content
            NSString *str = [pb stringForType:NSPasteboardTypeString];
            if (str) {
                NSString *preview = str.length > 100 ? [NSString stringWithFormat:@"%@...", [str substringToIndex:100]] : str;
                printf("      string content: \"%s\"\n", [preview UTF8String]);
            }

            lastCount = newCount;
        }
    }
    printf("  Monitoring complete. Final changeCount: %ld\n", (long)[pb changeCount]);
}

static void test_named_pasteboards(void) {
    printf("\n=== Named Pasteboards ===\n");

    // Standard named pasteboards
    NSArray *names = @[
        NSPasteboardNameGeneral,
        NSPasteboardNameFont,
        NSPasteboardNameRuler,
        NSPasteboardNameFind,
        NSPasteboardNameDrag,
    ];

    for (NSString *name in names) {
        NSPasteboard *pb = [NSPasteboard pasteboardWithName:name];
        if (pb) {
            printf("  [+] %s: changeCount=%ld types=%lu\n",
                   [name UTF8String], (long)[pb changeCount],
                   (unsigned long)[[pb types] count]);
            for (NSString *type in [pb types]) {
                printf("      type=%s\n", [type UTF8String]);
            }
        }
    }

    // Try custom/well-known names
    NSArray *customNames = @[
        @"com.apple.pasteboard.promised-file-content-type",
        @"Apple CFPasteboard general",
        @"com.apple.accessibility.clipboard",
    ];

    for (NSString *name in customNames) {
        NSPasteboard *pb = [NSPasteboard pasteboardWithName:name];
        if (pb && [pb types].count > 0) {
            printf("  [+] Custom '%s': changeCount=%ld types=%lu\n",
                   [name UTF8String], (long)[pb changeCount],
                   (unsigned long)[[pb types] count]);
        } else {
            printf("  [-] Custom '%s': empty/no types\n", [name UTF8String]);
        }
    }
}

static void test_pasteboard_notifications(void) {
    printf("\n=== Notification Center Pasteboard Observation ===\n");

    // Test distributed notifications
    CFNotificationCenterRef center = CFNotificationCenterGetDistributedCenter();
    printf("  Distributed notification center: %p\n", center);

    // Try to observe pasteboard changes via distributed notifications
    // Note: on modern macOS, clipboard notifications may be restricted
    __block int notifCount = 0;

    // Use NSDistributedNotificationCenter
    [[NSDistributedNotificationCenter defaultCenter]
        addObserverForName:nil
        object:nil
        queue:[NSOperationQueue mainQueue]
        usingBlock:^(NSNotification *note) {
            NSString *name = note.name;
            if ([name containsString:@"pasteboard"] || [name containsString:@"clipboard"] ||
                [name containsString:@"Pasteboard"] || [name containsString:@"Clipboard"]) {
                printf("  [!] Pasteboard notification: %s object=%s\n",
                       [name UTF8String], [[note object] UTF8String] ?: "(nil)");
                notifCount++;
            }
        }];

    // Run loop briefly
    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:2.0]];
    printf("  Pasteboard notifications received: %d\n", notifCount);
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("Pasteboard Probe — Phase 35.2\n");
        printf("UID: %d  PID: %d\n", getuid(), getpid());

        // Must initialize NSApplication for pasteboard access
        [NSApplication sharedApplication];

        // 1. Dump general pasteboard
        dump_pasteboard([NSPasteboard generalPasteboard], "General");

        // 2. Test named pasteboards
        test_named_pasteboards();

        // 3. Test notifications
        test_pasteboard_notifications();

        // 4. Continuous monitoring
        test_continuous_monitoring();

        printf("\n=== DONE ===\n");
    }
    return 0;
}
