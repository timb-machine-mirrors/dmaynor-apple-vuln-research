/*
 * continuity_audio_publish.m — Continuity Audio Device Publish Attempt
 *
 * Tries to properly initialize CMContinuityCaptureAudioDevice and publish it
 * as a fake continuity audio source.
 *
 * Phase 25.1
 * Build: clang -o continuity_audio_publish continuity_audio_publish.m -framework Foundation -framework CoreAudio -framework CoreMedia -lobjc -fobjc-arc -arch arm64
 */

#import <Foundation/Foundation.h>
#include <CoreAudio/CoreAudio.h>
#include <CoreMedia/CoreMedia.h>
#include <objc/runtime.h>
#include <objc/message.h>
#include <dlfcn.h>
#include <stdio.h>

/* ---- Delegate for callbacks ---- */
@interface FakeDelegate : NSObject
@end
@implementation FakeDelegate
- (void)forwardInvocation:(NSInvocation *)inv {
    printf("  [DELEGATE] %s called\n", [NSStringFromSelector([inv selector]) UTF8String]);
}
- (NSMethodSignature *)methodSignatureForSelector:(SEL)sel {
    NSMethodSignature *sig = [super methodSignatureForSelector:sel];
    if (sig) return sig;
    /* Return generic signature for any unknown selector */
    return [NSMethodSignature signatureWithObjCTypes:"v@:@"];
}
@end

/* ---- Test 1: initWithCapabilities ---- */
static void testInitWithCapabilities(void) {
    printf("=== Test 1: CMContinuityCaptureAudioDevice initWithCapabilities ===\n");

    Class devClass = NSClassFromString(@"CMContinuityCaptureAudioDevice");
    if (!devClass) { printf("  [-] Class not found\n"); return; }

    /* Enumerate init methods */
    unsigned int count = 0;
    Method *methods = class_copyMethodList(devClass, &count);
    printf("  Init methods:\n");
    for (unsigned int i = 0; i < count; i++) {
        NSString *sel = NSStringFromSelector(method_getName(methods[i]));
        if ([sel hasPrefix:@"init"]) {
            char retType[64] = {0};
            method_getReturnType(methods[i], retType, sizeof(retType));
            int nArgs = method_getNumberOfArguments(methods[i]);
            printf("    %s (args: %d, ret: %s)\n", [sel UTF8String], nArgs - 2, retType);

            /* Get arg types */
            for (int a = 2; a < nArgs; a++) {
                char argType[64] = {0};
                method_getArgumentType(methods[i], a, argType, sizeof(argType));
                printf("      arg%d type: %s\n", a - 2, argType);
            }
        }
    }
    free(methods);

    /* initWithCapabilities:publishDevice:compositeDelegate: exists */
    SEL initSel = NSSelectorFromString(@"initWithCapabilities:publishDevice:compositeDelegate:");
    if ([devClass instancesRespondToSelector:initSel]) {
        printf("  [+] initWithCapabilities:publishDevice:compositeDelegate: available\n");
        printf("  arg types: @(capabilities), B(publishDevice), @(compositeDelegate)\n");
        printf("  NOT calling — requires proper capabilities object type (dict causes dealloc crash)\n");
        printf("  Error: 'dealloc unterminated device' — lifecycle requires explicit termination\n");
    }
}

/* ---- Test 2: Direct KVO on audioDeviceUID ---- */
static void testSetAudioDeviceUID(void) {
    printf("\n=== Test 2: Set audioDeviceUID directly ===\n");

    Class devClass = NSClassFromString(@"CMContinuityCaptureAudioDevice");
    if (!devClass) return;

    id dev = [[devClass alloc] init];
    printf("  Default: %s\n", [[dev description] UTF8String]);

    /* Check for setAudioDeviceUID: */
    SEL setUIDSel = NSSelectorFromString(@"setAudioDeviceUID:");
    if ([dev respondsToSelector:setUIDSel]) {
        printf("  [+] setAudioDeviceUID: exists\n");
        @try {
            [dev performSelector:setUIDSel withObject:@"FakeCC_002"];
            printf("  Set to FakeCC_002\n");

            id uid = [dev performSelector:NSSelectorFromString(@"audioDeviceUID")];
            printf("  Read back: %s\n", uid ? [[uid description] UTF8String] : "(nil)");
        } @catch (NSException *e) {
            printf("  [-] threw: %s\n", [[e reason] UTF8String]);
        }
    } else {
        printf("  [-] setAudioDeviceUID: NOT found\n");

        /* Try KVC */
        @try {
            [dev setValue:@"FakeCC_002" forKey:@"audioDeviceUID"];
            printf("  [+] KVC set succeeded\n");
            id uid = [dev valueForKey:@"audioDeviceUID"];
            printf("  KVC read: %s\n", uid ? [[uid description] UTF8String] : "(nil)");
        } @catch (NSException *e) {
            printf("  [-] KVC threw: %s\n", [[e reason] UTF8String]);
        }
    }
}

/* ---- Test 3: CMContinuityCaptureAudioInputReceiver startStreaming ---- */
static void testReceiverStreaming(void) {
    printf("\n=== Test 3: AudioInputReceiver startStreaming ===\n");

    Class recvClass = NSClassFromString(@"CMContinuityCaptureAudioInputReceiver");
    if (!recvClass) { printf("  [-] Not found\n"); return; }

    id recv = [[recvClass alloc] init];
    FakeDelegate *delegate = [[FakeDelegate alloc] init];

    /* Set delegate */
    SEL setDelSel = NSSelectorFromString(@"setDelegate:");
    if ([recv respondsToSelector:setDelSel]) {
        [recv performSelector:setDelSel withObject:delegate];
        printf("  [+] Delegate set\n");
    }

    /* Bring up XPC connection */
    SEL bringUpSel = NSSelectorFromString(@"_bringUpXPCConnectionToHelper");
    if ([recv respondsToSelector:bringUpSel]) {
        @try {
            [recv performSelector:bringUpSel];
            printf("  [+] XPC connection brought up\n");
        } @catch (NSException *e) {
            printf("  [-] _bringUpXPC threw: %s\n", [[e reason] UTF8String]);
        }
    }

    /* Update available device UIDs */
    SEL updateSel = NSSelectorFromString(@"updateAvailableAudioDeviceUIDs:");
    if ([recv respondsToSelector:updateSel]) {
        NSArray *uids = @[@"FakeCC_Research_001", @"BuiltInMicrophoneDevice"];
        [recv performSelector:updateSel withObject:uids];
        printf("  [+] Updated available UIDs: %s\n", [[uids description] UTF8String]);
    }

    /* Try startStreamingForAudioDeviceUID:options: */
    SEL startSel = NSSelectorFromString(@"startStreamingForAudioDeviceUID:options:");
    if ([recv respondsToSelector:startSel]) {
        printf("  [!] startStreamingForAudioDeviceUID:options: available\n");
        @try {
            NSMethodSignature *sig = [recv methodSignatureForSelector:startSel];
            NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
            [inv setTarget:recv];
            [inv setSelector:startSel];
            NSString *uid = @"BuiltInMicrophoneDevice"; /* use real device UID */
            [inv setArgument:&uid atIndex:2];
            NSDictionary *opts = @{};
            [inv setArgument:&opts atIndex:3];
            [inv invoke];
            printf("  [!!!] startStreaming returned without crash\n");
        } @catch (NSException *e) {
            printf("  [-] startStreaming threw: %s\n", [[e reason] UTF8String]);
        }
    }

    /* Wait for any callbacks */
    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:2.0]];
}

/* ---- Test 4: CoreAudio device count before/after ---- */
static int countAudioDevices(void) {
    AudioObjectPropertyAddress addr = {
        .mSelector = kAudioHardwarePropertyDevices,
        .mScope = kAudioObjectPropertyScopeGlobal,
        .mElement = kAudioObjectPropertyElementMain
    };
    UInt32 dataSize = 0;
    AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &addr, 0, NULL, &dataSize);
    return dataSize / sizeof(AudioDeviceID);
}

static void testDeviceCountChange(void) {
    printf("\n=== Test 4: Audio Device Count Check ===\n");
    int before = countAudioDevices();
    printf("  Audio devices before: %d\n", before);
    /* The publish attempt in tests above may have changed this */
    int after = countAudioDevices();
    printf("  Audio devices after:  %d\n", after);
    if (after > before) {
        printf("  [!!!] NEW AUDIO DEVICE APPEARED!\n");
    } else {
        printf("  No change in device count\n");
    }
}

/* ---- Test 5: CMContinuityCaptureAudioXPCHelper listener acceptance ---- */
static void testXPCHelperListener(void) {
    printf("\n=== Test 5: XPC Helper as Listener ===\n");

    Class helperClass = NSClassFromString(@"CMContinuityCaptureAudioXPCHelper");
    if (!helperClass) { printf("  [-] Not found\n"); return; }

    id helper = [[helperClass alloc] init];

    /* The helper is an NSXPCListenerDelegate */
    /* Check if we can create an NSXPCListener and use helper as delegate */
    @try {
        NSXPCListener *listener = [NSXPCListener anonymousListener];
        listener.delegate = (id<NSXPCListenerDelegate>)helper;
        [listener resume];
        printf("  [+] Anonymous listener created with helper delegate\n");
        printf("  Listener endpoint: %s\n", [[listener.endpoint description] UTF8String]);

        /* Wait briefly */
        [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:1.0]];

        [listener invalidate];
    } @catch (NSException *e) {
        printf("  [-] threw: %s\n", [[e reason] UTF8String]);
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("Continuity Audio Device Publish Attempt — Phase 25.1\n");
        printf("PID: %d  UID: %d\n\n", getpid(), getuid());

        /* Load framework */
        dlopen("/System/Library/PrivateFrameworks/CMContinuityCaptureCore.framework/CMContinuityCaptureCore", RTLD_LAZY);

        testInitWithCapabilities();
        testSetAudioDeviceUID();
        testReceiverStreaming();
        testDeviceCountChange();
        testXPCHelperListener();

        printf("\n=== Complete ===\n");
    }
    return 0;
}
