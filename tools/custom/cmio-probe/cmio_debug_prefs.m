/*
 * cmio_debug_prefs.m — CMIO Debug Preference Activation Impact
 *
 * Sets debug preferences and observes behavior changes in
 * registerassistantservice and related CMIO daemons.
 *
 * Phase 25.2
 * Build: clang -o cmio_debug_prefs cmio_debug_prefs.m -framework Foundation -framework CoreMediaIO -framework CoreAudio -lobjc -fobjc-arc -arch arm64
 */

#import <Foundation/Foundation.h>
#include <CoreAudio/CoreAudio.h>
#include <dlfcn.h>
#include <stdio.h>

/* ---- Test 1: AllowScreenCaptureDevices ---- */
static void testAllowScreenCapture(void) {
    printf("=== Test 1: AllowScreenCaptureDevices ===\n");

    /* Check CMIO property first */
    void *cmio = dlopen("/System/Library/Frameworks/CoreMediaIO.framework/CoreMediaIO", RTLD_LAZY);

    /* kCMIOHardwarePropertyAllowScreenCaptureDevices = 'yes ' */
    struct { uint32_t s, sc, e; } addr = { 'yes ', 'glob', 0 };

    typedef int (*CMIOObjGetPropDataSizeFunc)(uint32_t, const void*, uint32_t, const void*, uint32_t*);
    typedef int (*CMIOObjGetPropDataFunc)(uint32_t, const void*, uint32_t, const void*, uint32_t, uint32_t*, void*);
    typedef int (*CMIOObjSetPropDataFunc)(uint32_t, const void*, uint32_t, const void*, uint32_t, const void*);
    typedef int (*CMIOObjIsPropSettableFunc)(uint32_t, const void*, uint8_t*);

    CMIOObjGetPropDataSizeFunc getSize = dlsym(cmio, "CMIOObjectGetPropertyDataSize");
    CMIOObjGetPropDataFunc getData = dlsym(cmio, "CMIOObjectGetPropertyData");
    CMIOObjSetPropDataFunc setData = dlsym(cmio, "CMIOObjectSetPropertyData");
    CMIOObjIsPropSettableFunc isSettable = dlsym(cmio, "CMIOObjectIsPropertySettable");

    if (!getSize || !getData) {
        printf("  [-] CMIO functions not found\n");
        return;
    }

    /* Check if settable */
    if (isSettable) {
        uint8_t settable = 0;
        int err = isSettable(1, &addr, &settable);
        printf("  AllowScreenCaptureDevices settable: %s (err: %d)\n",
               settable ? "YES" : "NO", err);
    }

    /* Get current value */
    uint32_t dataSize = 0;
    int err = getSize(1, &addr, 0, NULL, &dataSize);
    if (err == 0 && dataSize > 0) {
        uint32_t value = 0;
        uint32_t actualSize = 0;
        err = getData(1, &addr, 0, NULL, dataSize, &actualSize, &value);
        printf("  Current value: %u (err: %d)\n", value, err);
    } else {
        printf("  GetPropertyDataSize: err=%d size=%u\n", err, dataSize);
    }

    /* Try to set it */
    if (setData) {
        uint32_t newVal = 1;
        err = setData(1, &addr, 0, NULL, sizeof(uint32_t), &newVal);
        printf("  SetPropertyData(1): err=%d\n", err);

        if (err == 0) {
            /* Read back */
            uint32_t readback = 0;
            uint32_t actual = 0;
            getData(1, &addr, 0, NULL, sizeof(uint32_t), &actual, &readback);
            printf("  After set: %u\n", readback);

            /* Check device count change */
            struct { uint32_t s, sc, e; } devAddr = { 'dev#', 'glob', 0 };
            uint32_t devSize = 0;
            err = getSize(1, &devAddr, 0, NULL, &devSize);
            printf("  Devices after AllowScreenCapture=1: %u\n", devSize / sizeof(uint32_t));
        }
    }

    /* Also set via preferences */
    printf("\n  Setting via preferences:\n");
    CFPreferencesSetValue(CFSTR("AllowScreenCaptureDevices"), kCFBooleanTrue,
                          CFSTR("com.apple.cmio"),
                          kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSynchronize(CFSTR("com.apple.cmio"),
                             kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    printf("  Pref set to true\n");

    /* Check if device count changed */
    struct { uint32_t s, sc, e; } devAddr2 = { 'dev#', 'glob', 0 };
    uint32_t devSize2 = 0;
    err = getSize(1, &devAddr2, 0, NULL, &devSize2);
    printf("  CMIO devices after pref set: %u\n", devSize2 / sizeof(uint32_t));

    /* CoreAudio check too */
    AudioObjectPropertyAddress caAddr = {
        .mSelector = kAudioHardwarePropertyDevices,
        .mScope = kAudioObjectPropertyScopeGlobal,
        .mElement = kAudioObjectPropertyElementMain
    };
    UInt32 caSize = 0;
    AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &caAddr, 0, NULL, &caSize);
    printf("  CoreAudio devices: %u\n", caSize / (UInt32)sizeof(AudioDeviceID));

    /* Clean up pref */
    CFPreferencesSetValue(CFSTR("AllowScreenCaptureDevices"), NULL,
                          CFSTR("com.apple.cmio"),
                          kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSynchronize(CFSTR("com.apple.cmio"),
                             kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
}

/* ---- Test 2: CMIO_Debug / CMIOLogLevel ---- */
static void testDebugMode(void) {
    printf("\n=== Test 2: CMIO Debug Mode ===\n");

    /* Set debug prefs */
    CFPreferencesSetValue(CFSTR("CMIO_Debug"), (__bridge CFPropertyListRef)@(1),
                          CFSTR("com.apple.cmio"),
                          kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSetValue(CFSTR("CMIOLogLevel"), (__bridge CFPropertyListRef)@(7),
                          CFSTR("com.apple.cmio"),
                          kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSetValue(CFSTR("CMIO_DAL_Debug"), kCFBooleanTrue,
                          CFSTR("com.apple.cmio"),
                          kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSynchronize(CFSTR("com.apple.cmio"),
                             kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    printf("  Set CMIO_Debug=1, CMIOLogLevel=7, CMIO_DAL_Debug=true\n");

    /* Check if registerassistantservice picks up prefs */
    printf("  (Daemon reads prefs on next operation — check log stream for debug output)\n");

    /* Try a CMIO operation to trigger debug logging */
    void *cmio = dlopen("/System/Library/Frameworks/CoreMediaIO.framework/CoreMediaIO", RTLD_LAZY);
    typedef void (*CMIOObjectShowFunc)(uint32_t);
    CMIOObjectShowFunc show = dlsym(cmio, "CMIOObjectShow");
    if (show) {
        printf("  Calling CMIOObjectShow(1) with debug prefs active:\n");
        show(1);
    }

    /* Clean up */
    CFPreferencesSetValue(CFSTR("CMIO_Debug"), NULL,
                          CFSTR("com.apple.cmio"),
                          kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSetValue(CFSTR("CMIOLogLevel"), NULL,
                          CFSTR("com.apple.cmio"),
                          kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSetValue(CFSTR("CMIO_DAL_Debug"), NULL,
                          CFSTR("com.apple.cmio"),
                          kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSynchronize(CFSTR("com.apple.cmio"),
                             kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    printf("  Debug prefs cleaned up\n");
}

/* ---- Test 3: Camera override history ---- */
static void testCameraOverride(void) {
    printf("\n=== Test 3: Camera Override History ===\n");

    /* Set camera override preferences */
    CFStringRef domain = CFSTR("com.apple.cmio.registerassistantservice");

    /* Set override history to enable overrides */
    CFPreferencesSetValue(CFSTR("CameraOverrideHistoryEnabled"), kCFBooleanTrue,
                          domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSetValue(CFSTR("CameraOverrideEligibility"), kCFBooleanTrue,
                          domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSynchronize(domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    printf("  Set CameraOverrideHistoryEnabled=true, CameraOverrideEligibility=true\n");

    /* Check if any camera behavior changed */
    void *cmio = dlopen("/System/Library/Frameworks/CoreMediaIO.framework/CoreMediaIO", RTLD_LAZY);
    typedef int (*CMIOObjGetPropDataSizeFunc)(uint32_t, const void*, uint32_t, const void*, uint32_t*);
    CMIOObjGetPropDataSizeFunc getSize = dlsym(cmio, "CMIOObjectGetPropertyDataSize");

    struct { uint32_t s, sc, e; } devAddr = { 'dev#', 'glob', 0 };
    uint32_t devSize = 0;
    int err = getSize(1, &devAddr, 0, NULL, &devSize);
    printf("  CMIO devices with override prefs: %u (err: %d)\n",
           devSize / sizeof(uint32_t), err);

    /* Set camera history override list pointing to our fake device */
    NSDictionary *overrideList = @{
        @"FakeCC_Research_001": @{
            @"eligible": @YES,
            @"override": @YES,
            @"downplay": @NO
        }
    };
    CFPreferencesSetValue(CFSTR("camera-history-override-list"),
                          (__bridge CFPropertyListRef)overrideList,
                          domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSynchronize(domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    printf("  Set camera-history-override-list with fake device\n");

    /* Read back */
    CFPropertyListRef readback = CFPreferencesCopyValue(CFSTR("camera-history-override-list"),
                                                         domain,
                                                         kCFPreferencesCurrentUser,
                                                         kCFPreferencesAnyHost);
    printf("  Readback: %s\n", readback ? [[(__bridge id)readback description] UTF8String] : "(nil)");
    if (readback) CFRelease(readback);

    /* Clean up */
    CFPreferencesSetValue(CFSTR("CameraOverrideHistoryEnabled"), NULL,
                          domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSetValue(CFSTR("CameraOverrideEligibility"), NULL,
                          domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSetValue(CFSTR("camera-history-override-list"), NULL,
                          domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSynchronize(domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    printf("  Override prefs cleaned up\n");
}

/* ---- Test 4: Control center AV prefs ---- */
static void testControlCenterImpact(void) {
    printf("\n=== Test 4: Control Center AV Pref Impact ===\n");

    CFStringRef domain = CFSTR("group.com.apple.secure-control-center-preferences.av");

    /* Try to enable portrait mode via pref */
    CFPreferencesSetValue(CFSTR("PortraitModeEnabled"), kCFBooleanTrue,
                          domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSetValue(CFSTR("CenterStageEnabled"), kCFBooleanTrue,
                          domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSynchronize(domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    printf("  Set PortraitModeEnabled=true, CenterStageEnabled=true\n");

    /* Read back */
    CFPropertyListRef portrait = CFPreferencesCopyValue(CFSTR("PortraitModeEnabled"),
                                                         domain,
                                                         kCFPreferencesCurrentUser,
                                                         kCFPreferencesAnyHost);
    CFPropertyListRef centerstage = CFPreferencesCopyValue(CFSTR("CenterStageEnabled"),
                                                            domain,
                                                            kCFPreferencesCurrentUser,
                                                            kCFPreferencesAnyHost);
    printf("  PortraitModeEnabled readback: %s\n",
           portrait ? [[(__bridge id)portrait description] UTF8String] : "(nil)");
    printf("  CenterStageEnabled readback: %s\n",
           centerstage ? [[(__bridge id)centerstage description] UTF8String] : "(nil)");

    if (portrait) CFRelease(portrait);
    if (centerstage) CFRelease(centerstage);

    /* These prefs may be read by registerassistantservice on next camera open */
    printf("  (Effect observed when camera is opened by an app)\n");

    /* Clean up */
    CFPreferencesSetValue(CFSTR("PortraitModeEnabled"), NULL,
                          domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSetValue(CFSTR("CenterStageEnabled"), NULL,
                          domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSynchronize(domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    printf("  Control center prefs cleaned up\n");
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("CMIO Debug Preference Activation — Phase 25.2\n");
        printf("PID: %d  UID: %d\n\n", getpid(), getuid());

        testAllowScreenCapture();
        testDebugMode();
        testCameraOverride();
        testControlCenterImpact();

        printf("\n=== Complete ===\n");
    }
    return 0;
}
