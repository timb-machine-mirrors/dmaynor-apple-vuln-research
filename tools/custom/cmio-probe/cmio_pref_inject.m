/*
 * cmio_pref_inject.m — CMIO Preference Injection Impact Test
 *
 * Tests what preferences registerassistantservice reads and whether
 * injected preferences affect camera behavior, TCC, or extension loading.
 *
 * Phase 24.2
 * Build: clang -o cmio_pref_inject cmio_pref_inject.m -framework Foundation -framework CoreMediaIO -lobjc -fobjc-arc -arch arm64
 */

#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <dlfcn.h>

/* ---- Enumerate all pref domains consumed by CMIO ---- */
static void testPrefDomains(void) {
    printf("=== CMIO Preference Domains ===\n");

    const char *domains[] = {
        "com.apple.cmio",
        "com.apple.cmio.registerassistantservice",
        "com.apple.coremedia",
        "com.apple.coreaudio",
        "com.apple.avfoundation",
        "com.apple.CoreMediaIOServicesSession",
        "com.apple.cmio.ContinuityCaptureAgent",
        "group.com.apple.secure-control-center-preferences.av",
        "group.com.apple.portrait.BackgroundReplacement",
        NULL
    };

    for (int i = 0; domains[i]; i++) {
        CFStringRef domain = CFStringCreateWithCString(NULL, domains[i], kCFStringEncodingUTF8);

        /* Read all keys */
        CFArrayRef keys = CFPreferencesCopyKeyList(domain,
                                                    kCFPreferencesCurrentUser,
                                                    kCFPreferencesAnyHost);
        int count = keys ? (int)CFArrayGetCount(keys) : 0;

        /* Try system-wide too */
        CFArrayRef sysKeys = CFPreferencesCopyKeyList(domain,
                                                       kCFPreferencesAnyUser,
                                                       kCFPreferencesCurrentHost);
        int sysCount = sysKeys ? (int)CFArrayGetCount(sysKeys) : 0;

        printf("  %s: user=%d system=%d keys\n", domains[i], count, sysCount);

        if (keys && count > 0 && count < 30) {
            for (int j = 0; j < count; j++) {
                CFStringRef key = CFArrayGetValueAtIndex(keys, j);
                CFPropertyListRef val = CFPreferencesCopyValue(key, domain,
                                                               kCFPreferencesCurrentUser,
                                                               kCFPreferencesAnyHost);
                printf("    %s = %s\n",
                       [(__bridge NSString*)key UTF8String],
                       val ? [[(__bridge id)val description] UTF8String] : "(nil)");
                if (val) CFRelease(val);
            }
        }
        if (sysKeys && sysCount > 0 && sysCount < 30) {
            printf("    System keys:\n");
            for (int j = 0; j < sysCount; j++) {
                CFStringRef key = CFArrayGetValueAtIndex(sysKeys, j);
                printf("      %s\n", [(__bridge NSString*)key UTF8String]);
            }
        }

        if (keys) CFRelease(keys);
        if (sysKeys) CFRelease(sysKeys);

        /* Test write */
        CFPreferencesSetValue(CFSTR("_probe_write_test"), CFSTR("1"),
                              domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
        BOOL synced = CFPreferencesSynchronize(domain,
                                               kCFPreferencesCurrentUser,
                                               kCFPreferencesAnyHost);
        CFPropertyListRef readback = CFPreferencesCopyValue(CFSTR("_probe_write_test"),
                                                             domain,
                                                             kCFPreferencesCurrentUser,
                                                             kCFPreferencesAnyHost);
        BOOL writable = (readback != NULL);
        printf("    Writable: %s\n", writable ? "YES" : "NO");

        /* Clean up */
        CFPreferencesSetValue(CFSTR("_probe_write_test"), NULL,
                              domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
        CFPreferencesSynchronize(domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);

        if (readback) CFRelease(readback);
        CFRelease(domain);
    }
}

/* ---- Test camera history preference keys ---- */
static void testCameraHistoryPrefs(void) {
    printf("\n=== Camera History Preference Keys ===\n");

    /* Keys found in registerassistantservice binary */
    const char *historyKeys[] = {
        "camera-override-history-set-override",
        "camera-override-history-set-eligibility",
        "get-camera-history-downplay-override-list-key",
        "update-camera-override-history-key",
        "camera-history-override-list",
        "CameraOverrideHistoryEnabled",
        "CameraHistoryEnabled",
        "CameraOverrideEligibility",
        NULL
    };

    CFStringRef domain = CFSTR("com.apple.cmio.registerassistantservice");

    for (int i = 0; historyKeys[i]; i++) {
        CFStringRef key = CFStringCreateWithCString(NULL, historyKeys[i], kCFStringEncodingUTF8);

        /* Read current value */
        CFPropertyListRef val = CFPreferencesCopyValue(key, domain,
                                                       kCFPreferencesCurrentUser,
                                                       kCFPreferencesAnyHost);
        printf("  %s: %s\n", historyKeys[i],
               val ? [[(__bridge id)val description] UTF8String] : "(not set)");
        if (val) CFRelease(val);

        /* Try writing */
        CFPreferencesSetValue(key, CFSTR("research_probe"),
                              domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
        CFPreferencesSynchronize(domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);

        CFPropertyListRef readback = CFPreferencesCopyValue(key, domain,
                                                             kCFPreferencesCurrentUser,
                                                             kCFPreferencesAnyHost);
        printf("    After write: %s\n",
               readback ? [[(__bridge id)readback description] UTF8String] : "(not set)");

        /* Clean up */
        CFPreferencesSetValue(key, NULL,
                              domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
        CFPreferencesSynchronize(domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);

        if (readback) CFRelease(readback);
        CFRelease(key);
    }
}

/* ---- Test secure control center preferences ---- */
static void testControlCenterPrefs(void) {
    printf("\n=== Secure Control Center AV Preferences ===\n");

    CFStringRef domain = CFSTR("group.com.apple.secure-control-center-preferences.av");

    /* Known keys from registerassistantservice */
    const char *ccKeys[] = {
        "SelectedMicrophoneMode",
        "SelectedCameraEffect",
        "PortraitModeEnabled",
        "StudioLightEnabled",
        "CenterStageEnabled",
        "ReactionEffectsEnabled",
        "BackgroundReplacementEnabled",
        "SelectedBackgroundImage",
        NULL
    };

    for (int i = 0; ccKeys[i]; i++) {
        CFStringRef key = CFStringCreateWithCString(NULL, ccKeys[i], kCFStringEncodingUTF8);

        CFPropertyListRef val = CFPreferencesCopyValue(key, domain,
                                                       kCFPreferencesCurrentUser,
                                                       kCFPreferencesAnyHost);
        printf("  %s: %s\n", ccKeys[i],
               val ? [[(__bridge id)val description] UTF8String] : "(not set)");

        /* Try writing */
        CFPreferencesSetValue(key, CFSTR("injected_value"),
                              domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
        CFPreferencesSynchronize(domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);

        CFPropertyListRef readback = CFPreferencesCopyValue(key, domain,
                                                             kCFPreferencesCurrentUser,
                                                             kCFPreferencesAnyHost);
        BOOL writable = (readback != NULL && CFEqual(readback, CFSTR("injected_value")));
        printf("    Writable: %s\n", writable ? "YES" : "NO");

        /* Clean up */
        CFPreferencesSetValue(key, val, /* restore original */
                              domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
        CFPreferencesSynchronize(domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);

        if (val) CFRelease(val);
        if (readback) CFRelease(readback);
        CFRelease(key);
    }
}

/* ---- Test CMIO debug/internal preferences ---- */
static void testDebugPrefs(void) {
    printf("\n=== CMIO Debug/Internal Preferences ===\n");

    CFStringRef domain = CFSTR("com.apple.cmio");

    /* Debug keys found in CMIO framework strings */
    const char *debugKeys[] = {
        "CMIO_Debug",
        "CMIO_LogLevel",
        "CMIODebugFlags",
        "CMIO_Unit_Tests",
        "CMIO_DAL_Debug",
        "CMIOLogLevel",
        "CMIOAllowScreenCaptureDevices",
        "AllowScreenCaptureDevices",
        "kCMIOHardwarePropertyAllowScreenCaptureDevices",
        NULL
    };

    for (int i = 0; debugKeys[i]; i++) {
        CFStringRef key = CFStringCreateWithCString(NULL, debugKeys[i], kCFStringEncodingUTF8);

        CFPropertyListRef val = CFPreferencesCopyValue(key, domain,
                                                       kCFPreferencesCurrentUser,
                                                       kCFPreferencesAnyHost);
        printf("  %s: %s", debugKeys[i],
               val ? [[(__bridge id)val description] UTF8String] : "(not set)");

        /* Try writing */
        CFPreferencesSetValue(key, kCFBooleanTrue,
                              domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
        CFPreferencesSynchronize(domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);

        CFPropertyListRef readback = CFPreferencesCopyValue(key, domain,
                                                             kCFPreferencesCurrentUser,
                                                             kCFPreferencesAnyHost);
        BOOL writable = (readback != NULL);
        printf(" → writable: %s\n", writable ? "YES" : "NO");

        /* Clean up */
        if (val) {
            CFPreferencesSetValue(key, val, domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
        } else {
            CFPreferencesSetValue(key, NULL, domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
        }
        CFPreferencesSynchronize(domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);

        if (val) CFRelease(val);
        if (readback) CFRelease(readback);
        CFRelease(key);
    }

    /* Test CMIOExtensionProvider.proprietaryDefaultsDomainForAuditToken: */
    printf("\n  CMIOExtensionProvider proprietary defaults:\n");
    Class provClass = NSClassFromString(@"CMIOExtensionProvider");
    if (provClass) {
        SEL propSel = NSSelectorFromString(@"proprietaryDefaultsDomainForAuditToken:");
        if ([provClass respondsToSelector:propSel]) {
            printf("    [+] proprietaryDefaultsDomainForAuditToken: available\n");
            /* Can't call without valid audit token */
        }
    }
}

/* ---- Test NSUserDefaults for CMIO ---- */
static void testNSUserDefaults(void) {
    printf("\n=== NSUserDefaults CMIO Suite ===\n");

    NSUserDefaults *cmioDefaults = [[NSUserDefaults alloc] initWithSuiteName:@"com.apple.cmio"];
    NSDictionary *all = [cmioDefaults dictionaryRepresentation];
    printf("  com.apple.cmio total keys: %lu\n", (unsigned long)all.count);

    /* Look for any camera/video related keys */
    for (NSString *key in all) {
        NSString *lower = [key lowercaseString];
        if ([lower containsString:@"camera"] || [lower containsString:@"video"] ||
            [lower containsString:@"capture"] || [lower containsString:@"screen"] ||
            [lower containsString:@"debug"] || [lower containsString:@"override"]) {
            printf("    %s = %s\n", [key UTF8String],
                   [[all[key] description] UTF8String]);
        }
    }

    /* Check registerassistantservice suite */
    NSUserDefaults *regDefaults = [[NSUserDefaults alloc] initWithSuiteName:@"com.apple.cmio.registerassistantservice"];
    NSDictionary *regAll = [regDefaults dictionaryRepresentation];
    printf("  com.apple.cmio.registerassistantservice total keys: %lu\n",
           (unsigned long)regAll.count);
    for (NSString *key in regAll) {
        NSString *lower = [key lowercaseString];
        if ([lower containsString:@"camera"] || [lower containsString:@"override"] ||
            [lower containsString:@"history"] || [lower containsString:@"eligible"]) {
            printf("    %s = %s\n", [key UTF8String],
                   [[regAll[key] description] UTF8String]);
        }
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("CMIO Preference Injection Impact Test — Phase 24.2\n");
        printf("PID: %d  UID: %d\n\n", getpid(), getuid());

        testPrefDomains();
        testCameraHistoryPrefs();
        testControlCenterPrefs();
        testDebugPrefs();
        testNSUserDefaults();

        printf("\n=== Complete ===\n");
    }
    return 0;
}
