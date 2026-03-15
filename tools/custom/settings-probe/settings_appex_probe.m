// settings_appex_probe.m — Probe Settings .appex extensions for confused deputy analysis
// Tests: URL scheme activation, NSExtension discovery, LaunchServices, XPC reachability
// Build: clang -framework Foundation -framework AppKit -framework ExtensionKit -o settings_appex_probe settings_appex_probe.m

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>

// ============================================================================
// Test 1: URL scheme activation via x-apple.systempreferences:
// ============================================================================

typedef struct {
    const char *name;
    const char *bundleId;
    const char *legacyBundleId;
    const char *urlSuffix;
} SettingsTarget;

static SettingsTarget highValueTargets[] = {
    {"SecurityPrivacy", "com.apple.settings.PrivacySecurity.extension", "com.apple.preference.security", "com.apple.settings.PrivacySecurity"},
    {"Sharing", "com.apple.Sharing-Settings.extension", "com.apple.preferences.sharing", "com.apple.Sharing-Settings"},
    {"UsersGroups", "com.apple.Users-Groups-Settings.extension", "com.apple.preferences.users", "com.apple.Users-Groups-Settings"},
    {"Network", "com.apple.Network-Settings.extension", "com.apple.preference.network", "com.apple.Network-Settings"},
    {"WiFi", "com.apple.wifi-settings-extension", "com.apple.preference.network", "com.apple.wifi-settings-extension"},
    {"TouchID", "com.apple.Touch-ID-Settings.extension", NULL, "com.apple.Touch-ID-Settings"},
    {"StartupDisk", "com.apple.Startup-Disk-Settings.extension", "com.apple.preference.startupdisk", "com.apple.Startup-Disk-Settings"},
    {"TimeMachine", "com.apple.Time-Machine-Settings.extension", "com.apple.prefs.backup", "com.apple.Time-Machine-Settings"},
    {"LockScreen", "com.apple.Lock-Screen-Settings.extension", NULL, "com.apple.Lock-Screen-Settings"},
    {"Firewall(Network)", "com.apple.Network-Settings.extension", NULL, "com.apple.Network-Settings"},
    {NULL, NULL, NULL, NULL}
};

void testURLSchemeActivation(void) {
    NSLog(@"=== TEST 1: URL Scheme Activation ===");

    // Test various URL scheme formats
    NSArray *schemeFormats = @[
        @"x-apple.systempreferences:%@",
        @"x-apple.systempreferences:%@?tab=%@",
    ];

    // Don't actually open - just check if the URL is valid
    for (int i = 0; highValueTargets[i].name != NULL; i++) {
        SettingsTarget t = highValueTargets[i];
        NSString *bundleId = [NSString stringWithUTF8String:t.bundleId];
        NSString *urlSuffix = [NSString stringWithUTF8String:t.urlSuffix];

        // Test primary URL format
        NSString *urlStr = [NSString stringWithFormat:@"x-apple.systempreferences:%@", urlSuffix];
        NSURL *url = [NSURL URLWithString:urlStr];

        // Check if System Settings can handle this URL
        NSURL *appURL = [[NSWorkspace sharedWorkspace] URLForApplicationToOpenURL:url];

        NSLog(@"[%s] URL: %@ -> Handler: %@", t.name, urlStr,
              appURL ? [appURL lastPathComponent] : @"NONE");

        // Also test legacy bundle ID format
        if (t.legacyBundleId) {
            NSString *legacyUrl = [NSString stringWithFormat:@"x-apple.systempreferences:%s", t.legacyBundleId];
            NSURL *legacyURL = [NSURL URLWithString:legacyUrl];
            NSURL *legacyHandler = [[NSWorkspace sharedWorkspace] URLForApplicationToOpenURL:legacyURL];
            NSLog(@"  Legacy URL: %@ -> Handler: %@", legacyUrl,
                  legacyHandler ? [legacyHandler lastPathComponent] : @"NONE");
        }
    }
}

// ============================================================================
// Test 2: Extension Discovery via EXAppExtensionBrowserViewController (if available)
// ============================================================================

void testExtensionDiscovery(void) {
    NSLog(@"\n=== TEST 2: Extension Discovery ===");

    // Try to find extensions via NSExtension API (deprecated but may still work)
    // Also try ExtensionKit discovery

    Class ekBrowser = NSClassFromString(@"EXAppExtensionBrowserViewController");
    NSLog(@"EXAppExtensionBrowserViewController available: %@", ekBrowser ? @"YES" : @"NO");

    Class ekHost = NSClassFromString(@"EXHostViewController");
    NSLog(@"EXHostViewController available: %@", ekHost ? @"YES" : @"NO");

    // Check if we can query the extension point
    Class ekQuery = NSClassFromString(@"EXExtensionPointIdentifier");
    NSLog(@"EXExtensionPointIdentifier available: %@", ekQuery ? @"YES" : @"NO");
}

// ============================================================================
// Test 3: LaunchServices query for Settings extensions
// ============================================================================

void testLaunchServicesDiscovery(void) {
    NSLog(@"\n=== TEST 3: LaunchServices Discovery ===");

    // Check if we can discover the extensions via LS
    for (int i = 0; highValueTargets[i].name != NULL; i++) {
        SettingsTarget t = highValueTargets[i];
        NSString *bundleId = [NSString stringWithUTF8String:t.bundleId];

        // Try to find app by bundle ID
        NSString *path = [[NSWorkspace sharedWorkspace] absolutePathForAppBundleWithIdentifier:bundleId];
        NSLog(@"[%s] LS lookup '%@': %@", t.name, bundleId,
              path ? path : @"NOT FOUND");
    }

    // Also check System Settings app itself
    NSString *settingsPath = [[NSWorkspace sharedWorkspace] absolutePathForAppBundleWithIdentifier:@"com.apple.systempreferences"];
    NSLog(@"System Settings app: %@", settingsPath ? settingsPath : @"NOT FOUND");
}

// ============================================================================
// Test 4: Direct XPC connection attempt to extensions
// ============================================================================

void testXPCConnections(void) {
    NSLog(@"\n=== TEST 4: XPC Connection Attempts ===");

    // Try connecting to the writeconfig XPC service directly
    NSLog(@"--- Attempting writeconfig XPC connection ---");

    NSXPCConnection *conn = [[NSXPCConnection alloc] initWithServiceName:@"com.apple.writeconfig"];
    if (conn) {
        NSLog(@"NSXPCConnection created for com.apple.writeconfig");
        // Set a dummy interface just to test if connection is accepted
        conn.remoteObjectInterface = [NSXPCInterface interfaceWithProtocol:@protocol(NSObject)];
        conn.invalidationHandler = ^{
            NSLog(@"writeconfig connection INVALIDATED");
        };
        conn.interruptionHandler = ^{
            NSLog(@"writeconfig connection INTERRUPTED");
        };
        [conn resume];

        // Try to get proxy - will likely fail but tells us about reachability
        id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
            NSLog(@"writeconfig proxy error: %@", error);
        }];
        NSLog(@"writeconfig proxy obtained: %@", proxy ? @"YES" : @"NO");

        // Wait briefly for async callbacks
        [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:1.0]];
        [conn invalidate];
    }

    // Try connecting to extension bundle IDs as XPC services
    NSLog(@"\n--- Attempting extension XPC connections ---");
    for (int i = 0; highValueTargets[i].name != NULL; i++) {
        SettingsTarget t = highValueTargets[i];
        NSString *bundleId = [NSString stringWithUTF8String:t.bundleId];

        @try {
            NSXPCConnection *extConn = [[NSXPCConnection alloc] initWithServiceName:bundleId];
            if (extConn) {
                extConn.remoteObjectInterface = [NSXPCInterface interfaceWithProtocol:@protocol(NSObject)];
                __block BOOL gotCallback = NO;
                extConn.invalidationHandler = ^{
                    NSLog(@"  [%s] XPC connection INVALIDATED", t.name);
                    gotCallback = YES;
                };
                [extConn resume];
                [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.5]];
                [extConn invalidate];
                if (!gotCallback) {
                    NSLog(@"  [%s] XPC connection: no immediate rejection", t.name);
                }
            }
        } @catch (NSException *e) {
            NSLog(@"  [%s] XPC exception: %@", t.name, e.reason);
        }
    }
}

// ============================================================================
// Test 5: Check Mach service registration
// ============================================================================

void testMachServiceDiscovery(void) {
    NSLog(@"\n=== TEST 5: Mach Service Discovery ===");

    // Try bootstrap_look_up for writeconfig-related services
    NSArray *services = @[
        @"com.apple.writeconfig",
        @"com.apple.SystemAdministration.writeconfig",
        @"com.apple.systempreferences",
        @"com.apple.settings.PrivacySecurity.extension",
        @"com.apple.Sharing-Settings.extension",
        @"com.apple.Network-Settings.extension",
    ];

    for (NSString *svc in services) {
        // Use xpc_connection to test
        @try {
            NSXPCConnection *c = [[NSXPCConnection alloc] initWithMachServiceName:svc options:0];
            if (c) {
                c.remoteObjectInterface = [NSXPCInterface interfaceWithProtocol:@protocol(NSObject)];
                __block NSString *result = @"PENDING";
                c.invalidationHandler = ^{ result = @"INVALIDATED"; };
                c.interruptionHandler = ^{ result = @"INTERRUPTED"; };
                [c resume];
                [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];
                NSLog(@"  Mach service '%@': %@", svc, result);
                [c invalidate];
            }
        } @catch (NSException *e) {
            NSLog(@"  Mach service '%@': EXCEPTION - %@", svc, e.reason);
        }
    }
}

// ============================================================================
// Test 6: Open URL to trigger specific settings panes (non-destructive)
// ============================================================================

void testOpenURLTriggers(void) {
    NSLog(@"\n=== TEST 6: URL Trigger Tests (check only, no actual open) ===");

    // These are the URL formats that could activate specific extensions
    NSArray *testURLs = @[
        @"x-apple.systempreferences:com.apple.settings.PrivacySecurity",
        @"x-apple.systempreferences:com.apple.preference.security",
        @"x-apple.systempreferences:com.apple.preferences.sharing",
        @"x-apple.systempreferences:com.apple.preferences.users",
        @"x-apple.systempreferences:com.apple.preference.network",
        @"x-apple.systempreferences:com.apple.preference.startupdisk",
        @"x-apple.systempreferences:com.apple.Network-Settings",
        @"x-apple.systempreferences:com.apple.Sharing-Settings",
        @"x-apple.systempreferences:com.apple.wifi-settings-extension",
        // With anchor parameters (to target specific sub-sections)
        @"x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility",
        @"x-apple.systempreferences:com.apple.preference.security?Privacy_AllFiles",
        @"x-apple.systempreferences:com.apple.preference.security?General",
        @"x-apple.systempreferences:com.apple.preferences.sharing?Services_ARDService",
        @"x-apple.systempreferences:com.apple.preferences.sharing?Services_sshd",
        @"x-apple.systempreferences:com.apple.preference.security?Privacy_ScreenCapture",
        @"x-apple.systempreferences:com.apple.preference.security?FDE",
    ];

    for (NSString *urlStr in testURLs) {
        NSURL *url = [NSURL URLWithString:urlStr];
        NSURL *handler = [[NSWorkspace sharedWorkspace] URLForApplicationToOpenURL:url];
        NSLog(@"  URL: %-70s Handler: %@", [urlStr UTF8String],
              handler ? [handler lastPathComponent] : @"NONE");
    }
}

// ============================================================================
// Main
// ============================================================================

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        NSLog(@"Settings .appex Confused Deputy Probe");
        NSLog(@"PID: %d, UID: %d, EUID: %d", getpid(), getuid(), geteuid());
        NSLog(@"Process: %@", [[NSProcessInfo processInfo] processName]);
        NSLog(@"");

        testURLSchemeActivation();
        testExtensionDiscovery();
        testLaunchServicesDiscovery();
        testXPCConnections();
        testMachServiceDiscovery();
        testOpenURLTriggers();

        NSLog(@"\n=== PROBE COMPLETE ===");
    }
    return 0;
}
