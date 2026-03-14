/*
 * continuity_audio_probe.m — Continuity Capture Audio XPC Probe
 *
 * Tests unprivileged access to continuity audio receiver/provider XPC services.
 * Probes: audio device enumeration, stream injection, session state.
 *
 * Phase 24.1
 * Build: clang -o continuity_audio_probe continuity_audio_probe.m -framework Foundation -framework CoreAudio -framework AudioToolbox -lobjc -fobjc-arc -arch arm64
 */

#import <Foundation/Foundation.h>
#include <CoreAudio/CoreAudio.h>
#include <AudioToolbox/AudioToolbox.h>
#include <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>

/* ---- XPC raw message probing ---- */
static void probeXPCWithMessages(const char *service) {
    printf("\n=== Probing %s ===\n", service);

    NSString *svcName = [NSString stringWithUTF8String:service];
    NSXPCConnection *conn = [[NSXPCConnection alloc] initWithMachServiceName:svcName
                                                                    options:0];
    if (!conn) { printf("  [-] Failed to create connection\n"); return; }

    __block BOOL gotResponse = NO;
    __block NSString *responseInfo = @"";

    conn.invalidationHandler = ^{
        if (!gotResponse) {
            responseInfo = @"INVALIDATED";
            gotResponse = YES;
        }
    };
    conn.interruptionHandler = ^{
        if (!gotResponse) {
            responseInfo = @"INTERRUPTED";
            gotResponse = YES;
        }
    };

    /* Try with NSObject protocol first */
    conn.remoteObjectInterface = [NSXPCInterface interfaceWithProtocol:@protocol(NSObject)];
    [conn resume];

    id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        responseInfo = [NSString stringWithFormat:@"ERROR: code=%ld %@",
                        (long)error.code, error.localizedDescription];
        gotResponse = YES;
    }];

    @try {
        (void)[proxy description];
        responseInfo = @"CONNECTED";
        gotResponse = YES;
    } @catch (NSException *e) {
        responseInfo = [NSString stringWithFormat:@"EXCEPTION: %@", e.reason];
        gotResponse = YES;
    }

    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.5]];
    printf("  Result: %s\n", [responseInfo UTF8String]);
    [conn invalidate];
}

/* ---- CoreAudio device enumeration ---- */
static void testCoreAudioDevices(void) {
    printf("\n=== CoreAudio Device Enumeration ===\n");

    /* Get all audio devices */
    AudioObjectPropertyAddress addr = {
        .mSelector = kAudioHardwarePropertyDevices,
        .mScope = kAudioObjectPropertyScopeGlobal,
        .mElement = kAudioObjectPropertyElementMain
    };

    UInt32 dataSize = 0;
    OSStatus err = AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &addr, 0, NULL, &dataSize);
    if (err != noErr) {
        printf("  [-] GetPropertyDataSize error: %d\n", (int)err);
        return;
    }

    int numDevices = dataSize / sizeof(AudioDeviceID);
    printf("  Total audio devices: %d\n", numDevices);

    AudioDeviceID *devices = malloc(dataSize);
    err = AudioObjectGetPropertyData(kAudioObjectSystemObject, &addr, 0, NULL, &dataSize, devices);
    if (err != noErr) {
        printf("  [-] GetPropertyData error: %d\n", (int)err);
        free(devices);
        return;
    }

    for (int i = 0; i < numDevices; i++) {
        /* Get device name */
        CFStringRef name = NULL;
        UInt32 nameSize = sizeof(CFStringRef);
        AudioObjectPropertyAddress nameAddr = {
            .mSelector = kAudioObjectPropertyName,
            .mScope = kAudioObjectPropertyScopeGlobal,
            .mElement = kAudioObjectPropertyElementMain
        };
        AudioObjectGetPropertyData(devices[i], &nameAddr, 0, NULL, &nameSize, &name);

        /* Get device UID */
        CFStringRef uid = NULL;
        UInt32 uidSize = sizeof(CFStringRef);
        AudioObjectPropertyAddress uidAddr = {
            .mSelector = kAudioDevicePropertyDeviceUID,
            .mScope = kAudioObjectPropertyScopeGlobal,
            .mElement = kAudioObjectPropertyElementMain
        };
        AudioObjectGetPropertyData(devices[i], &uidAddr, 0, NULL, &uidSize, &uid);

        /* Get manufacturer */
        CFStringRef mfr = NULL;
        UInt32 mfrSize = sizeof(CFStringRef);
        AudioObjectPropertyAddress mfrAddr = {
            .mSelector = kAudioObjectPropertyManufacturer,
            .mScope = kAudioObjectPropertyScopeGlobal,
            .mElement = kAudioObjectPropertyElementMain
        };
        AudioObjectGetPropertyData(devices[i], &mfrAddr, 0, NULL, &mfrSize, &mfr);

        /* Get transport type */
        UInt32 transport = 0;
        UInt32 transSize = sizeof(UInt32);
        AudioObjectPropertyAddress transAddr = {
            .mSelector = kAudioDevicePropertyTransportType,
            .mScope = kAudioObjectPropertyScopeGlobal,
            .mElement = kAudioObjectPropertyElementMain
        };
        AudioObjectGetPropertyData(devices[i], &transAddr, 0, NULL, &transSize, &transport);

        /* Get input/output stream counts */
        UInt32 inputStreams = 0;
        UInt32 isSize = sizeof(UInt32);
        AudioObjectPropertyAddress isAddr = {
            .mSelector = kAudioDevicePropertyStreams,
            .mScope = kAudioObjectPropertyScopeInput,
            .mElement = kAudioObjectPropertyElementMain
        };
        AudioObjectGetPropertyDataSize(devices[i], &isAddr, 0, NULL, &isSize);
        inputStreams = isSize / sizeof(AudioStreamID);

        UInt32 outputStreams = 0;
        UInt32 osSize = sizeof(UInt32);
        AudioObjectPropertyAddress osAddr = {
            .mSelector = kAudioDevicePropertyStreams,
            .mScope = kAudioObjectPropertyScopeOutput,
            .mElement = kAudioObjectPropertyElementMain
        };
        AudioObjectGetPropertyDataSize(devices[i], &osAddr, 0, NULL, &osSize);
        outputStreams = osSize / sizeof(AudioStreamID);

        /* Check if it's a Continuity Capture device */
        char transStr[5] = {0};
        transStr[0] = (transport >> 24) & 0xFF;
        transStr[1] = (transport >> 16) & 0xFF;
        transStr[2] = (transport >> 8) & 0xFF;
        transStr[3] = transport & 0xFF;

        printf("  Device %u: %s\n", devices[i],
               name ? [(__bridge NSString*)name UTF8String] : "(null)");
        printf("    UID: %s\n", uid ? [(__bridge NSString*)uid UTF8String] : "(null)");
        printf("    Manufacturer: %s\n", mfr ? [(__bridge NSString*)mfr UTF8String] : "(null)");
        printf("    Transport: '%s' (0x%08x)\n", transStr, transport);
        printf("    Input streams: %u, Output streams: %u\n", inputStreams, outputStreams);

        /* Check for Continuity-related properties */
        if (name) {
            NSString *nameStr = (__bridge NSString*)name;
            if ([nameStr containsString:@"ontinuity"] || [nameStr containsString:@"iPhone"] ||
                [nameStr containsString:@"iPad"]) {
                printf("    [!] CONTINUITY CAPTURE DEVICE DETECTED\n");
            }
        }

        if (name) CFRelease(name);
        if (uid) CFRelease(uid);
        if (mfr) CFRelease(mfr);
    }
    free(devices);
}

/* ---- CMContinuityCaptureCore classes ---- */
static void testContinuityCaptureClasses(void) {
    printf("\n=== Continuity Capture Classes ===\n");

    /* Load framework */
    dlopen("/System/Library/PrivateFrameworks/CMContinuityCaptureCore.framework/CMContinuityCaptureCore", RTLD_LAZY);

    const char *classNames[] = {
        "CMContinuityCaptureAudioXPCHelper",
        "CMContinuityCaptureXPCServerActionCCA",
        "CMContinuityCaptureAgentXPCClient",
        "CMContinuityCaptureAudioPlugin",
        "CMContinuityCaptureAudioDevice",
        "CMContinuityCaptureAudioStream",
        "CMContinuityCaptureAudioInputReceiver",
        "CMContinuityCaptureAudioInputReceiverDelegate",
        "CMContinuityCapturePairingClient",
        "CMContinuityCaptureSession",
        "CMContinuityCaptureManager",
        "CMContinuityCaptureDevice",
        NULL
    };

    for (int i = 0; classNames[i]; i++) {
        Class cls = NSClassFromString([NSString stringWithUTF8String:classNames[i]]);
        if (!cls) continue;

        printf("  %s:\n", classNames[i]);
        unsigned int count = 0;
        Method *methods = class_copyMethodList(cls, &count);
        for (unsigned int j = 0; j < count && j < 15; j++) {
            printf("    %s\n",
                   [NSStringFromSelector(method_getName(methods[j])) UTF8String]);
        }
        if (count > 15) printf("    ... +%u more\n", count - 15);
        free(methods);

        @try {
            id inst = [[cls alloc] init];
            printf("    Instantiated: %s\n",
                   inst ? "YES" : "NO");
            if (inst) {
                printf("    desc: %s\n", [[inst description] UTF8String]);
            }
        } @catch (NSException *e) {
            printf("    init threw: %s\n", [[e reason] UTF8String]);
        }
    }
}

/* ---- ContinuityCaptureAgent XPC ---- */
static void testAgentXPC(void) {
    printf("\n=== ContinuityCaptureAgent XPC ===\n");

    const char *agentServices[] = {
        "com.apple.cmio.ContinuityCaptureAgent",
        "com.apple.cmio.ContinuityCaptureAgent.notifications",
        "com.apple.continuitycaptureagent.xpc",
        NULL
    };

    for (int i = 0; agentServices[i]; i++) {
        probeXPCWithMessages(agentServices[i]);
    }
}

/* ---- HAL plugin property queries ---- */
static void testHALPluginProperties(void) {
    printf("\n=== HAL Plugin Properties ===\n");

    /* Check if ContinuityCaptureAudioPlugin is loaded */
    AudioObjectPropertyAddress plugAddr = {
        .mSelector = kAudioHardwarePropertyPlugInList,
        .mScope = kAudioObjectPropertyScopeGlobal,
        .mElement = kAudioObjectPropertyElementMain
    };

    UInt32 plugSize = 0;
    OSStatus err = AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &plugAddr, 0, NULL, &plugSize);
    if (err == noErr) {
        int numPlugins = plugSize / sizeof(AudioObjectID);
        printf("  Loaded HAL plugins: %d\n", numPlugins);

        AudioObjectID *plugins = malloc(plugSize);
        err = AudioObjectGetPropertyData(kAudioObjectSystemObject, &plugAddr, 0, NULL, &plugSize, plugins);
        if (err == noErr) {
            for (int i = 0; i < numPlugins; i++) {
                /* Get plugin bundle ID */
                CFStringRef bundleID = NULL;
                UInt32 bidSize = sizeof(CFStringRef);
                AudioObjectPropertyAddress bidAddr = {
                    .mSelector = kAudioPlugInPropertyBundleID,
                    .mScope = kAudioObjectPropertyScopeGlobal,
                    .mElement = kAudioObjectPropertyElementMain
                };
                err = AudioObjectGetPropertyData(plugins[i], &bidAddr, 0, NULL, &bidSize, &bundleID);
                if (err == noErr && bundleID) {
                    NSString *bid = (__bridge NSString*)bundleID;
                    printf("  Plugin %u: %s\n", plugins[i], [bid UTF8String]);
                    if ([bid containsString:@"ontinuity"] || [bid containsString:@"CCA"]) {
                        printf("    [!] CONTINUITY AUDIO PLUGIN\n");
                    }
                    CFRelease(bundleID);
                }
            }
        }
        free(plugins);
    }
}

/* ---- Audio aggregate device creation test ---- */
static void testAggregateDevice(void) {
    printf("\n=== Aggregate Device Creation Test ===\n");

    /* Can we create an aggregate device from unprivileged? */
    /* This would be the mechanism to combine real + fake audio */
    AudioObjectPropertyAddress aggAddr = {
        .mSelector = kAudioHardwarePropertyDevices,
        .mScope = kAudioObjectPropertyScopeGlobal,
        .mElement = kAudioObjectPropertyElementMain
    };

    /* Just check if the property is settable */
    Boolean settable = false;
    OSStatus err = AudioObjectIsPropertySettable(kAudioObjectSystemObject, &aggAddr, &settable);
    printf("  Devices property settable: %s (err: %d)\n",
           settable ? "YES" : "NO", (int)err);

    /* Check aggregate device creation */
    AudioObjectPropertyAddress createAddr = {
        .mSelector = 'cagg', /* kAudioHardwarePropertyPlugInForBundleID */
        .mScope = kAudioObjectPropertyScopeGlobal,
        .mElement = kAudioObjectPropertyElementMain
    };
    settable = false;
    err = AudioObjectIsPropertySettable(kAudioObjectSystemObject, &createAddr, &settable);
    printf("  Aggregate creation settable: %s (err: %d)\n",
           settable ? "YES" : "NO", (int)err);
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("Continuity Capture Audio XPC Probe — Phase 24.1\n");
        printf("PID: %d  UID: %d\n\n", getpid(), getuid());

        /* Probe the two continuity audio XPC services */
        probeXPCWithMessages("com.apple.continuitycaptureaudio.receiverhelper.xpc");
        probeXPCWithMessages("com.apple.continuitycaptureaudio.providerhelper.xpc");

        testCoreAudioDevices();
        testContinuityCaptureClasses();
        testAgentXPC();
        testHALPluginProperties();
        testAggregateDevice();

        printf("\n=== Complete ===\n");
    }
    return 0;
}
