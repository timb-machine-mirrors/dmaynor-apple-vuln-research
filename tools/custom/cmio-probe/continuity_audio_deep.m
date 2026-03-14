/*
 * continuity_audio_deep.m — Continuity Audio Deep XPC Probe
 *
 * Tests if CMContinuityCaptureAudioXPCHelper can accept connections,
 * if CMContinuityCaptureAudioDevice can publish, and if audio input
 * receiver can enqueue sample data from unprivileged.
 *
 * Phase 24.1
 * Build: clang -o continuity_audio_deep continuity_audio_deep.m -framework Foundation -framework CoreAudio -framework CoreMedia -lobjc -fobjc-arc -arch arm64
 */

#import <Foundation/Foundation.h>
#include <CoreMedia/CoreMedia.h>
#include <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>

/* ---- Test CMContinuityCaptureAudioXPCHelper ---- */
static void testXPCHelper(void) {
    printf("=== CMContinuityCaptureAudioXPCHelper Deep Test ===\n");

    Class helperClass = NSClassFromString(@"CMContinuityCaptureAudioXPCHelper");
    if (!helperClass) { printf("  [-] Not found\n"); return; }

    id helper = [[helperClass alloc] init];
    printf("  [+] Instantiated: %s\n", [[helper description] UTF8String]);

    /* Check listener:shouldAcceptNewConnection: */
    SEL listenerSel = NSSelectorFromString(@"listener:shouldAcceptNewConnection:");
    if ([helper respondsToSelector:listenerSel]) {
        printf("  [!] listener:shouldAcceptNewConnection: available\n");
    }

    /* receiverConnected requires specific dispatch queue — skip calling */
    SEL recvSel = NSSelectorFromString(@"receiverConnected");
    if ([helper respondsToSelector:recvSel]) {
        printf("  [!] receiverConnected available (dispatch-queue-gated, NOT calling)\n");
    }

    /* Check providerConnectedWithListenerEndpoint: */
    SEL provSel = NSSelectorFromString(@"providerConnectedWithListenerEndpoint:");
    if ([helper respondsToSelector:provSel]) {
        printf("  [!] providerConnectedWithListenerEndpoint: available\n");
    }

    /* _updateRemoteReceiver: likely also queue-gated */
    SEL updateSel = NSSelectorFromString(@"_updateRemoteReceiver:");
    if ([helper respondsToSelector:updateSel]) {
        printf("  [!] _updateRemoteReceiver: available (NOT calling — dispatch-queue-gated)\n");
    }
}

/* ---- Test CMContinuityCaptureAudioDevice ---- */
static void testAudioDevice(void) {
    printf("\n=== CMContinuityCaptureAudioDevice Deep Test ===\n");

    Class devClass = NSClassFromString(@"CMContinuityCaptureAudioDevice");
    if (!devClass) { printf("  [-] Not found\n"); return; }

    /* Full method list */
    unsigned int count = 0;
    Method *methods = class_copyMethodList(devClass, &count);
    printf("  Methods (%u):\n", count);
    for (unsigned int i = 0; i < count; i++) {
        printf("    %s\n",
               [NSStringFromSelector(method_getName(methods[i])) UTF8String]);
    }
    free(methods);

    id dev = [[devClass alloc] init];
    printf("  [+] Instantiated: %s\n", [[dev description] UTF8String]);

    /* Check audioDeviceUID */
    SEL uidSel = NSSelectorFromString(@"audioDeviceUID");
    if ([dev respondsToSelector:uidSel]) {
        #pragma clang diagnostic push
        #pragma clang diagnostic ignored "-Warc-performSelector-leaks"
        id uid = [dev performSelector:uidSel];
        #pragma clang diagnostic pop
        printf("  audioDeviceUID: %s\n", uid ? [[uid description] UTF8String] : "(nil)");
    }

    /* Try publishDevice */
    SEL pubSel = NSSelectorFromString(@"publishDevice");
    if ([dev respondsToSelector:pubSel]) {
        printf("  [!] publishDevice available\n");
        @try {
            #pragma clang diagnostic push
            #pragma clang diagnostic ignored "-Warc-performSelector-leaks"
            [dev performSelector:pubSel];
            #pragma clang diagnostic pop
            printf("  [!!!] publishDevice returned (no crash)\n");
        } @catch (NSException *e) {
            printf("  [-] publishDevice threw: %s\n", [[e reason] UTF8String]);
        }
    }
}

/* ---- Test CMContinuityCaptureAudioInputReceiver ---- */
static void testInputReceiver(void) {
    printf("\n=== CMContinuityCaptureAudioInputReceiver Deep Test ===\n");

    Class recvClass = NSClassFromString(@"CMContinuityCaptureAudioInputReceiver");
    if (!recvClass) { printf("  [-] Not found\n"); return; }

    /* Full method list */
    unsigned int count = 0;
    Method *methods = class_copyMethodList(recvClass, &count);
    printf("  Methods (%u):\n", count);
    for (unsigned int i = 0; i < count; i++) {
        printf("    %s\n",
               [NSStringFromSelector(method_getName(methods[i])) UTF8String]);
    }
    free(methods);

    id recv = [[recvClass alloc] init];
    printf("  [+] Instantiated: %s\n", [[recv description] UTF8String]);

    /* Try updateAvailableAudioDeviceUIDs: */
    SEL updateUIDsSel = NSSelectorFromString(@"updateAvailableAudioDeviceUIDs:");
    if ([recv respondsToSelector:updateUIDsSel]) {
        printf("  [!] updateAvailableAudioDeviceUIDs: available\n");
        @try {
            NSArray *fakeUIDs = @[@"FakeDevice_Research_001"];
            #pragma clang diagnostic push
            #pragma clang diagnostic ignored "-Warc-performSelector-leaks"
            [recv performSelector:updateUIDsSel withObject:fakeUIDs];
            #pragma clang diagnostic pop
            printf("  [+] updateAvailableAudioDeviceUIDs returned\n");
        } @catch (NSException *e) {
            printf("  [-] threw: %s\n", [[e reason] UTF8String]);
        }
    }

    /* Try _bringUpXPCConnectionToHelper */
    SEL bringUpSel = NSSelectorFromString(@"_bringUpXPCConnectionToHelper");
    if ([recv respondsToSelector:bringUpSel]) {
        printf("  [!] _bringUpXPCConnectionToHelper available\n");
        @try {
            #pragma clang diagnostic push
            #pragma clang diagnostic ignored "-Warc-performSelector-leaks"
            [recv performSelector:bringUpSel];
            #pragma clang diagnostic pop
            printf("  [+] _bringUpXPCConnectionToHelper returned\n");
            /* Wait for XPC connection */
            [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:1.0]];
        } @catch (NSException *e) {
            printf("  [-] threw: %s\n", [[e reason] UTF8String]);
        }
    }

    /* Try enqueueAudioData with fake data */
    SEL enqueueSel = NSSelectorFromString(@"enqueueAudioData:numSamples:startingSampleTime:forAudioDeviceUID:");
    if ([recv respondsToSelector:enqueueSel]) {
        printf("  [!] enqueueAudioData:numSamples:startingSampleTime:forAudioDeviceUID: available\n");
        /* Not calling — would need correct types */
    }

    /* Try enqueueSampleBuffer: */
    SEL enqueueSBSel = NSSelectorFromString(@"enqueueSampleBuffer:");
    if ([recv respondsToSelector:enqueueSBSel]) {
        printf("  [!] enqueueSampleBuffer: available\n");
    }
}

/* ---- Test CMContinuityCaptureSession ---- */
static void testSession(void) {
    printf("\n=== CMContinuityCaptureSession ===\n");

    Class sessClass = NSClassFromString(@"CMContinuityCaptureSession");
    if (!sessClass) { printf("  [-] Not found\n"); return; }

    unsigned int count = 0;
    Method *methods = class_copyMethodList(sessClass, &count);
    printf("  Methods (%u):\n", count);
    for (unsigned int i = 0; i < count && i < 30; i++) {
        printf("    %s\n",
               [NSStringFromSelector(method_getName(methods[i])) UTF8String]);
    }
    if (count > 30) printf("    ... +%u more\n", count - 30);
    free(methods);

    @try {
        id sess = [[sessClass alloc] init];
        printf("  [+] Instantiated: %s\n",
               sess ? [[sess description] UTF8String] : "nil");
    } @catch (NSException *e) {
        printf("  [-] init threw: %s\n", [[e reason] UTF8String]);
    }
}

/* ---- Test CMContinuityCaptureManager ---- */
static void testManager(void) {
    printf("\n=== CMContinuityCaptureManager ===\n");

    Class mgrClass = NSClassFromString(@"CMContinuityCaptureManager");
    if (!mgrClass) { printf("  [-] Not found\n"); return; }

    unsigned int count = 0;
    Method *methods = class_copyMethodList(mgrClass, &count);
    printf("  Methods (%u):\n", count);
    for (unsigned int i = 0; i < count && i < 20; i++) {
        printf("    %s\n",
               [NSStringFromSelector(method_getName(methods[i])) UTF8String]);
    }
    if (count > 20) printf("    ... +%u more\n", count - 20);
    free(methods);
}

/* ---- Test HAL plugin private properties ---- */
static void testPluginPrivateProps(void) {
    printf("\n=== ContinuityCaptureAudioPlugin Properties ===\n");

    /* Find the continuity capture plugin (ID 39 from earlier) */
    AudioObjectPropertyAddress plugAddr = {
        .mSelector = kAudioHardwarePropertyPlugInList,
        .mScope = kAudioObjectPropertyScopeGlobal,
        .mElement = kAudioObjectPropertyElementMain
    };

    UInt32 plugSize = 0;
    OSStatus err = AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &plugAddr, 0, NULL, &plugSize);
    if (err != noErr) return;

    AudioObjectID *plugins = malloc(plugSize);
    err = AudioObjectGetPropertyData(kAudioObjectSystemObject, &plugAddr, 0, NULL, &plugSize, plugins);
    if (err != noErr) { free(plugins); return; }

    int numPlugins = plugSize / sizeof(AudioObjectID);
    AudioObjectID ccaPlugin = 0;

    for (int i = 0; i < numPlugins; i++) {
        CFStringRef bundleID = NULL;
        UInt32 bidSize = sizeof(CFStringRef);
        AudioObjectPropertyAddress bidAddr = {
            .mSelector = kAudioPlugInPropertyBundleID,
            .mScope = kAudioObjectPropertyScopeGlobal,
            .mElement = kAudioObjectPropertyElementMain
        };
        err = AudioObjectGetPropertyData(plugins[i], &bidAddr, 0, NULL, &bidSize, &bundleID);
        if (err == noErr && bundleID) {
            if ([(__bridge NSString*)bundleID isEqualToString:@"com.apple.audio.ContinuityCaptureAudioPlugin"]) {
                ccaPlugin = plugins[i];
            }
            CFRelease(bundleID);
        }
    }
    free(plugins);

    if (!ccaPlugin) {
        printf("  [-] ContinuityCaptureAudioPlugin not found in HAL\n");
        return;
    }

    printf("  CCA Plugin ID: %u\n", ccaPlugin);

    /* Try to get owned objects (devices from plugin) */
    AudioObjectPropertyAddress ownedAddr = {
        .mSelector = kAudioObjectPropertyOwnedObjects,
        .mScope = kAudioObjectPropertyScopeGlobal,
        .mElement = kAudioObjectPropertyElementMain
    };

    UInt32 ownedSize = 0;
    err = AudioObjectGetPropertyDataSize(ccaPlugin, &ownedAddr, 0, NULL, &ownedSize);
    printf("  Owned objects: err=%d size=%u (%u objects)\n",
           (int)err, ownedSize, ownedSize / (UInt32)sizeof(AudioObjectID));
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("Continuity Audio Deep Probe — Phase 24.1\n");
        printf("PID: %d  UID: %d\n\n", getpid(), getuid());

        /* Load private frameworks */
        dlopen("/System/Library/PrivateFrameworks/CMContinuityCaptureCore.framework/CMContinuityCaptureCore", RTLD_LAZY);

        testXPCHelper();
        testAudioDevice();
        testInputReceiver();
        testSession();
        testManager();
        testPluginPrivateProps();

        printf("\n=== Complete ===\n");
    }
    return 0;
}
