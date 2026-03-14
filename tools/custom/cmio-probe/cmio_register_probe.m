/*
 * cmio_register_probe.m — CMIO registerassistantservice XPC Probe
 *
 * Tests unprivileged access to CoreMediaIO registration service XPC endpoints.
 * Probes: device registration, extension management, camera history, preferences.
 *
 * Phase 23.3
 * Build: clang -o cmio_register_probe cmio_register_probe.m -framework Foundation -framework CoreMediaIO -lobjc -fobjc-arc -arch arm64
 */

#import <Foundation/Foundation.h>
#include <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>
#include <xpc/xpc.h>

/* ---- XPC Connection Probe ---- */
static NSString *probeXPCEndpoint(const char *service) {
    printf("  [XPC] %s: ", service);
    NSString *svcName = [NSString stringWithUTF8String:service];

    NSXPCConnection *conn = [[NSXPCConnection alloc] initWithMachServiceName:svcName
                                                                    options:0];
    if (!conn) { printf("FAILED to create\n"); return @"FAILED"; }

    __block NSString *result = @"TIMEOUT";
    __block BOOL done = NO;

    conn.invalidationHandler = ^{ if (!done) { result = @"INVALIDATED"; done = YES; } };
    conn.interruptionHandler = ^{ if (!done) { result = @"INTERRUPTED"; done = YES; } };

    conn.remoteObjectInterface = [NSXPCInterface interfaceWithProtocol:@protocol(NSObject)];
    [conn resume];

    /* Minimal probe */
    id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        result = [NSString stringWithFormat:@"ERROR: %@", [error localizedDescription]];
        done = YES;
    }];

    @try {
        (void)[proxy description];
        result = @"CONNECTED+reply";
        done = YES;
    } @catch (NSException *e) {
        result = [NSString stringWithFormat:@"EXCEPTION: %@", [e reason]];
        done = YES;
    }

    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.5]];

    printf("%s\n", [result UTF8String]);
    [conn invalidate];
    return result;
}

/* ---- CMIO Registration Classes ---- */
static void testCMIOClasses(void) {
    printf("\n=== CMIO Registration Classes ===\n");

    const char *classNames[] = {
        "CMIOExtensionProvider",
        "CMIOExtensionDevice",
        "CMIOExtensionStream",
        "CMIOExtensionDeviceSource",
        "CMIOExtensionStreamSource",
        "CMIOExtensionClient",
        "CMIOExtensionDeviceProperties",
        "CMIOExtensionStreamProperties",
        "CMIOExtensionStreamFormat",
        "CMIOExtensionProviderProperties",
        "CMIOExtensionScheduledOutput",
        "CMIOExtensionMachPortSource",
        NULL
    };

    for (int i = 0; classNames[i]; i++) {
        Class cls = NSClassFromString([NSString stringWithUTF8String:classNames[i]]);
        if (!cls) continue;

        printf("\n  %s:\n", classNames[i]);
        unsigned int count = 0;
        Method *methods = class_copyMethodList(cls, &count);
        for (unsigned int j = 0; j < count && j < 20; j++) {
            printf("    %s\n",
                   [NSStringFromSelector(method_getName(methods[j])) UTF8String]);
        }
        if (count > 20) printf("    ... +%u more\n", count - 20);
        free(methods);
    }
}

/* ---- CMIOObjectCreate / CMIOHardware APIs ---- */
static void testCMIOHardwareAPIs(void) {
    printf("\n=== CMIO Hardware APIs ===\n");

    /* Check if CMIOObjectShow is available */
    void *cmio = dlopen("/System/Library/Frameworks/CoreMediaIO.framework/CoreMediaIO", RTLD_LAZY);
    if (!cmio) {
        printf("  [-] CoreMediaIO framework not loaded\n");
        return;
    }

    /* CMIOObjectShow(objectID) — dumps object tree */
    typedef void (*CMIOObjectShowFunc)(uint32_t);
    CMIOObjectShowFunc CMIOObjectShow = dlsym(cmio, "CMIOObjectShow");
    if (CMIOObjectShow) {
        printf("  [+] CMIOObjectShow available\n");
        printf("  Showing system object (ID 1):\n");
        @try {
            CMIOObjectShow(1); /* kCMIOObjectSystemObject = 1 */
            printf("  [+] CMIOObjectShow(1) succeeded\n");
        } @catch (NSException *e) {
            printf("  [-] threw: %s\n", [[e reason] UTF8String]);
        }
    }

    /* CMIOObjectGetPropertyDataSize */
    typedef int (*CMIOObjGetPropDataSizeFunc)(uint32_t, const void*, uint32_t, const void*, uint32_t*);
    CMIOObjGetPropDataSizeFunc getPropDataSize = dlsym(cmio, "CMIOObjectGetPropertyDataSize");
    if (getPropDataSize) {
        printf("  [+] CMIOObjectGetPropertyDataSize available\n");

        /* Query system object for owned devices */
        /* Address: { selector, scope, element } */
        struct {
            uint32_t mSelector;
            uint32_t mScope;
            uint32_t mElement;
        } addr;
        addr.mSelector = 'dev#'; /* kCMIOHardwarePropertyDevices */
        addr.mScope = 'glob';    /* kCMIOObjectPropertyScopeGlobal */
        addr.mElement = 0;       /* kCMIOObjectPropertyElementMain */

        uint32_t dataSize = 0;
        int err = getPropDataSize(1, &addr, 0, NULL, &dataSize);
        printf("  Devices property size: err=%d size=%u\n", err, dataSize);

        if (err == 0 && dataSize > 0) {
            /* Get device IDs */
            typedef int (*CMIOObjGetPropDataFunc)(uint32_t, const void*, uint32_t, const void*, uint32_t, uint32_t*, void*);
            CMIOObjGetPropDataFunc getPropData = dlsym(cmio, "CMIOObjectGetPropertyData");
            if (getPropData) {
                uint32_t *deviceIDs = malloc(dataSize);
                uint32_t actualSize = 0;
                err = getPropData(1, &addr, 0, NULL, dataSize, &actualSize, deviceIDs);
                printf("  GetPropertyData(devices): err=%d actual=%u\n", err, actualSize);

                int numDevices = actualSize / sizeof(uint32_t);
                printf("  Number of devices: %d\n", numDevices);

                for (int d = 0; d < numDevices; d++) {
                    printf("    Device ID: %u\n", deviceIDs[d]);

                    /* Get device name */
                    addr.mSelector = 'name'; /* kCMIOObjectPropertyName */
                    uint32_t nameSize = 0;
                    err = getPropDataSize(deviceIDs[d], &addr, 0, NULL, &nameSize);
                    if (err == 0 && nameSize > 0) {
                        void *nameData = malloc(nameSize);
                        uint32_t actualNameSize = 0;
                        err = getPropData(deviceIDs[d], &addr, 0, NULL, nameSize, &actualNameSize, nameData);
                        if (err == 0) {
                            CFStringRef name = *(CFStringRef*)nameData;
                            if (name && CFGetTypeID(name) == CFStringGetTypeID()) {
                                printf("      Name: %s\n", [(__bridge NSString*)name UTF8String]);
                            }
                        }
                        free(nameData);
                    }

                    /* Get device UID */
                    addr.mSelector = 'uid '; /* kCMIODevicePropertyDeviceUID */
                    uint32_t uidSize = 0;
                    err = getPropDataSize(deviceIDs[d], &addr, 0, NULL, &uidSize);
                    if (err == 0 && uidSize > 0) {
                        void *uidData = malloc(uidSize);
                        uint32_t actualUidSize = 0;
                        err = getPropData(deviceIDs[d], &addr, 0, NULL, uidSize, &actualUidSize, uidData);
                        if (err == 0) {
                            CFStringRef uid = *(CFStringRef*)uidData;
                            if (uid && CFGetTypeID(uid) == CFStringGetTypeID()) {
                                printf("      UID: %s\n", [(__bridge NSString*)uid UTF8String]);
                            }
                        }
                        free(uidData);
                    }

                    /* Get device model UID / linked CoreDevice UID */
                    addr.mSelector = 'muid'; /* kCMIODevicePropertyModelUID */
                    uint32_t muidSize = 0;
                    err = getPropDataSize(deviceIDs[d], &addr, 0, NULL, &muidSize);
                    if (err == 0 && muidSize > 0) {
                        void *muidData = malloc(muidSize);
                        uint32_t actualMuidSize = 0;
                        err = getPropData(deviceIDs[d], &addr, 0, NULL, muidSize, &actualMuidSize, muidData);
                        if (err == 0) {
                            CFStringRef muid = *(CFStringRef*)muidData;
                            if (muid && CFGetTypeID(muid) == CFStringGetTypeID()) {
                                printf("      ModelUID: %s\n", [(__bridge NSString*)muid UTF8String]);
                            }
                        }
                        free(muidData);
                    }
                }
                free(deviceIDs);
            }
        }
    }

    /* CMIOObjectsPublishedAndDied */
    void (*CMIOObjPubDied)(uint32_t, uint32_t, const uint32_t*, uint32_t, const uint32_t*) =
        dlsym(cmio, "CMIOObjectsPublishedAndDied");
    if (CMIOObjPubDied) {
        printf("\n  [+] CMIOObjectsPublishedAndDied available\n");
        printf("  (Not calling — would need valid object IDs)\n");
    }

    /* CMIOObjectCreate */
    typedef int (*CMIOObjectCreateFunc)(uint32_t, uint32_t, uint32_t*);
    CMIOObjectCreateFunc CMIOObjectCreate = dlsym(cmio, "CMIOObjectCreate");
    if (CMIOObjectCreate) {
        printf("  [+] CMIOObjectCreate available\n");
        uint32_t newID = 0;
        @try {
            int err = CMIOObjectCreate(0, 1, &newID); /* ownerPID=0, parent=system */
            printf("  CMIOObjectCreate(0, 1): err=%d newID=%u\n", err, newID);
        } @catch (NSException *e) {
            printf("  CMIOObjectCreate threw: %s\n", [[e reason] UTF8String]);
        }
    }
}

/* ---- Test CMIOExtensionProvider registration ---- */
static void testExtensionProvider(void) {
    printf("\n=== CMIOExtensionProvider Registration ===\n");

    Class providerClass = NSClassFromString(@"CMIOExtensionProvider");
    if (!providerClass) {
        printf("  [-] CMIOExtensionProvider not found\n");
        return;
    }

    /* List all methods */
    unsigned int count = 0;
    Method *methods = class_copyMethodList(providerClass, &count);
    printf("  Methods (%u):\n", count);
    for (unsigned int i = 0; i < count; i++) {
        printf("    %s\n",
               [NSStringFromSelector(method_getName(methods[i])) UTF8String]);
    }
    free(methods);

    /* Check for class methods */
    unsigned int classCount = 0;
    Method *classMethods = class_copyMethodList(object_getClass(providerClass), &classCount);
    printf("  Class methods (%u):\n", classCount);
    for (unsigned int i = 0; i < classCount; i++) {
        printf("    +%s\n",
               [NSStringFromSelector(method_getName(classMethods[i])) UTF8String]);
    }
    free(classMethods);

    /* Check startExtensionProvider */
    SEL startSel = NSSelectorFromString(@"startExtensionProviderWithSource:machServiceName:");
    if ([providerClass respondsToSelector:startSel]) {
        printf("\n  [!] startExtensionProviderWithSource:machServiceName: EXISTS (class method)\n");
        printf("  Would register a virtual camera — not calling (requires System Extension)\n");
    }

    /* Check startExtensionProvider:completionHandler: */
    SEL startSel2 = NSSelectorFromString(@"startExtensionProvider:completionHandler:");
    if ([providerClass respondsToSelector:startSel2]) {
        printf("  [!] startExtensionProvider:completionHandler: EXISTS\n");
    }
}

/* ---- Continuity Audio XPC ---- */
static void testContinuityAudio(void) {
    printf("\n=== Continuity Audio XPC ===\n");

    const char *audioServices[] = {
        "com.apple.continuitycaptureaudio.receiverhelper.xpc",
        "com.apple.continuitycaptureaudio.providerhelper.xpc",
        NULL
    };

    for (int i = 0; audioServices[i]; i++) {
        probeXPCEndpoint(audioServices[i]);
    }
}

/* ---- Camera History Preferences ---- */
static void testCameraPreferences(void) {
    printf("\n=== Camera Preferences & History ===\n");

    /* Read CMIO preferences */
    NSDictionary *cmioPrefs = (__bridge_transfer NSDictionary *)CFPreferencesCopyMultiple(
        NULL, CFSTR("com.apple.cmio"), kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    printf("  com.apple.cmio prefs: %lu keys\n", (unsigned long)[cmioPrefs count]);
    if (cmioPrefs.count > 0 && cmioPrefs.count < 20) {
        for (NSString *key in cmioPrefs) {
            printf("    %s = %s\n", [key UTF8String],
                   [[cmioPrefs[key] description] UTF8String]);
        }
    }

    /* Read registerassistantservice prefs */
    NSDictionary *regPrefs = (__bridge_transfer NSDictionary *)CFPreferencesCopyMultiple(
        NULL, CFSTR("com.apple.cmio.registerassistantservice"),
        kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    printf("  com.apple.cmio.registerassistantservice prefs: %lu keys\n",
           (unsigned long)[regPrefs count]);
    if (regPrefs.count > 0 && regPrefs.count < 20) {
        for (NSString *key in regPrefs) {
            printf("    %s = %s\n", [key UTF8String],
                   [[regPrefs[key] description] UTF8String]);
        }
    }

    /* Check secure control center preferences */
    NSDictionary *sccPrefs = (__bridge_transfer NSDictionary *)CFPreferencesCopyMultiple(
        NULL, CFSTR("group.com.apple.secure-control-center-preferences.av"),
        kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    printf("  control-center-preferences.av: %lu keys\n",
           (unsigned long)[sccPrefs count]);

    /* Try writing to cmio prefs */
    CFPreferencesSetValue(CFSTR("_research_probe_test"), CFSTR("1"),
                          CFSTR("com.apple.cmio"),
                          kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    BOOL synced = CFPreferencesSynchronize(CFSTR("com.apple.cmio"),
                                           kCFPreferencesCurrentUser,
                                           kCFPreferencesAnyHost);
    printf("  Write test to com.apple.cmio: %s\n", synced ? "SYNCED" : "FAILED");

    /* Read back */
    CFPropertyListRef val = CFPreferencesCopyValue(CFSTR("_research_probe_test"),
                                                    CFSTR("com.apple.cmio"),
                                                    kCFPreferencesCurrentUser,
                                                    kCFPreferencesAnyHost);
    printf("  Read back: %s\n", val ? [(__bridge NSString*)val UTF8String] : "(nil)");
    if (val) CFRelease(val);

    /* Clean up */
    CFPreferencesSetValue(CFSTR("_research_probe_test"), NULL,
                          CFSTR("com.apple.cmio"),
                          kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPreferencesSynchronize(CFSTR("com.apple.cmio"),
                             kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("CMIO registerassistantservice XPC Probe — Phase 23.3\n");
        printf("PID: %d  UID: %d\n\n", getpid(), getuid());

        printf("=== XPC Endpoint Scan ===\n");
        const char *services[] = {
            "com.apple.cmio.registerassistantservice",
            "com.apple.cmio.registerassistantservice.system-extensions",
            "com.apple.cmio.registerassistantservice.usernotification",
            "com.apple.cmio.system-extensions",
            NULL
        };
        for (int i = 0; services[i]; i++) {
            probeXPCEndpoint(services[i]);
        }

        testCMIOClasses();
        testCMIOHardwareAPIs();
        testExtensionProvider();
        testContinuityAudio();
        testCameraPreferences();

        printf("\n=== Complete ===\n");
    }
    return 0;
}
