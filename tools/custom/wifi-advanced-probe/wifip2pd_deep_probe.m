/*
 * wifip2pd_deep_probe.m — WiFi Aware Deep XPC Probe
 *
 * Tests whether WiFiAwarePublisher/Subscriber actually reach operational state
 * by configuring valid service names and monitoring delegate callbacks.
 *
 * Phase 23.1
 * Build: clang -o wifip2pd_deep_probe wifip2pd_deep_probe.m -framework Foundation -framework CoreWLAN -lobjc -fobjc-arc -arch arm64
 */

#import <Foundation/Foundation.h>
#include <objc/runtime.h>
#include <objc/message.h>
#include <dlfcn.h>
#include <stdio.h>

/* ---- Dynamic delegate class to capture callbacks ---- */
static void publishStartedIMP(id self, SEL _cmd, ...) {
    printf("  [CALLBACK] publishStartedWithInstanceID called!\n");
}
static void publishFailedIMP1(id self, SEL _cmd, id error) {
    printf("  [CALLBACK] publishFailedToStartWithError: %s (class: %s)\n",
           [[error description] UTF8String],
           [NSStringFromClass([error class]) UTF8String]);
}
static void publishFailedIMP2(id self, SEL _cmd, id publisher, id error) {
    printf("  [CALLBACK] publisher:failedToStartWithError:\n");
    printf("    publisher: %s\n", [[publisher description] UTF8String]);
    printf("    error: %s (class: %s)\n", [[error description] UTF8String],
           [NSStringFromClass([error class]) UTF8String]);
}
static void publishTerminatedIMP(id self, SEL _cmd, id reason) {
    printf("  [CALLBACK] publishTerminatedWithReason: %s\n",
           [[reason description] UTF8String]);
}
static void subscribeStartedIMP(id self, SEL _cmd, id instanceID) {
    printf("  [CALLBACK] subscribeStartedWithInstanceID: %s\n",
           [[instanceID description] UTF8String]);
}
static void subscribeFailedIMP1(id self, SEL _cmd, id error) {
    printf("  [CALLBACK] subscribeFailedToStartWithError: %s (class: %s)\n",
           [[error description] UTF8String],
           [NSStringFromClass([error class]) UTF8String]);
}
static void subscribeFailedIMP2(id self, SEL _cmd, id subscriber, id error) {
    printf("  [CALLBACK] subscriber:failedToStartWithError:\n");
    printf("    subscriber: %s\n", [[subscriber description] UTF8String]);
    printf("    error: %s (class: %s)\n", [[error description] UTF8String],
           [NSStringFromClass([error class]) UTF8String]);
}
static void subscribeReceivedIMP(id self, SEL _cmd, id result) {
    printf("  [CALLBACK] subscribeReceivedDiscoveryResult: %s\n",
           [[result description] UTF8String]);
}
static void subscribeTerminatedIMP(id self, SEL _cmd, id reason) {
    printf("  [CALLBACK] subscribeTerminatedWithReason: %s\n",
           [[reason description] UTF8String]);
}
static void handleErrorIMP(id self, SEL _cmd, id error) {
    printf("  [CALLBACK] handleError: %s\n", [[error description] UTF8String]);
}
static void subscribeLostIMP(id self, SEL _cmd, id pubID, id addr) {
    printf("  [CALLBACK] subscribeLostDiscoveryResult: pubID=%s addr=%s\n",
           [[pubID description] UTF8String], [[addr description] UTF8String]);
}
static void subscribeReceivedMsgIMP(id self, SEL _cmd, id msg, id pubID, id addr) {
    printf("  [CALLBACK] subscribeReceivedMessage: msg=%s pubID=%s addr=%s\n",
           [[msg description] UTF8String], [[pubID description] UTF8String],
           [[addr description] UTF8String]);
}
static void publishReceivedMsgIMP(id self, SEL _cmd, id msg, id subID, id addr) {
    printf("  [CALLBACK] publishReceivedMessage: msg=%s subID=%s addr=%s\n",
           [[msg description] UTF8String], [[subID description] UTF8String],
           [[addr description] UTF8String]);
}

static Class createDelegateClass(const char *className) {
    Class existing = NSClassFromString([NSString stringWithUTF8String:className]);
    if (existing) return existing;
    Class cls = objc_allocateClassPair([NSObject class], className, 0);
    if (!cls) return nil;

    /* Publisher delegate methods — selector format is publisher:eventName: */
    class_addMethod(cls, NSSelectorFromString(@"publishStartedWithInstanceID:maximumNANDataPath:"),
                    (IMP)publishStartedIMP, "v@:@@");
    class_addMethod(cls, NSSelectorFromString(@"publishFailedToStartWithError:"),
                    (IMP)publishFailedIMP1, "v@:@");
    /* publisher:failedToStartWithError: — error might be tagged pointer or sentinel */
    class_addMethod(cls, NSSelectorFromString(@"publisher:failedToStartWithError:"),
                    imp_implementationWithBlock(^(id self, id pub, void *errorPtr) {
                        printf("  [CALLBACK] publisher:failedToStartWithError:\n");
                        printf("    publisher: %s\n", pub ? [[pub description] UTF8String] : "(nil)");
                        printf("    error ptr: %p\n", errorPtr);
                        if ((uintptr_t)errorPtr > 0x1000) {
                            id error = (__bridge id)errorPtr;
                            printf("    error: %s\n", [[error description] UTF8String]);
                            if ([error isKindOfClass:[NSError class]]) {
                                printf("    domain: %s code: %ld\n",
                                       [[(NSError*)error domain] UTF8String],
                                       (long)[(NSError*)error code]);
                            }
                        }
                    }), "v@:@@");
    /* publisher:startedWithInstanceID:maximumNANDataPath: is a 3-arg delegate method */
    class_addMethod(cls, NSSelectorFromString(@"publisher:startedWithInstanceID:maximumNANDataPath:"),
                    (IMP)publishStartedIMP, "v@:@@@");
    class_addMethod(cls, NSSelectorFromString(@"publishTerminatedWithReason:"),
                    (IMP)publishTerminatedIMP, "v@:@");
    class_addMethod(cls, NSSelectorFromString(@"publisher:terminatedWithReason:"),
                    imp_implementationWithBlock(^(id self, id pub, id reason) {
                        printf("  [CALLBACK] publisher:terminatedWithReason: %s\n",
                               reason ? [[reason description] UTF8String] : "(nil)");
                    }), "v@:@@");
    class_addMethod(cls, NSSelectorFromString(@"publishReceivedMessage:fromSubscriberID:subscriberAddress:"),
                    (IMP)publishReceivedMsgIMP, "v@:@@@");

    /* Subscriber delegate methods — try both naming conventions */
    class_addMethod(cls, NSSelectorFromString(@"subscribeStartedWithInstanceID:"),
                    (IMP)subscribeStartedIMP, "v@:@");
    class_addMethod(cls, NSSelectorFromString(@"subscriber:startedWithInstanceID:"),
                    imp_implementationWithBlock(^(id self, id sub, id instID) {
                        printf("  [CALLBACK] subscriber:startedWithInstanceID: %s\n",
                               instID ? [[instID description] UTF8String] : "(nil)");
                    }), "v@:@@");
    class_addMethod(cls, NSSelectorFromString(@"subscribeFailedToStartWithError:"),
                    (IMP)subscribeFailedIMP1, "v@:@");
    class_addMethod(cls, NSSelectorFromString(@"subscriber:failedToStartWithError:"),
                    imp_implementationWithBlock(^(id self, id sub, void *errorPtr) {
                        printf("  [CALLBACK] subscriber:failedToStartWithError:\n");
                        printf("    subscriber: %s\n", sub ? [[sub description] UTF8String] : "(nil)");
                        printf("    error ptr: %p\n", errorPtr);
                        if ((uintptr_t)errorPtr > 0x1000) {
                            id error = (__bridge id)errorPtr;
                            printf("    error: %s\n", [[error description] UTF8String]);
                        }
                    }), "v@:@@");
    class_addMethod(cls, NSSelectorFromString(@"subscribeReceivedDiscoveryResult:"),
                    (IMP)subscribeReceivedIMP, "v@:@");
    class_addMethod(cls, NSSelectorFromString(@"subscriber:receivedDiscoveryResult:"),
                    imp_implementationWithBlock(^(id self, id sub, id result) {
                        printf("  [CALLBACK] subscriber:receivedDiscoveryResult: %s\n",
                               result ? [[result description] UTF8String] : "(nil)");
                    }), "v@:@@");
    class_addMethod(cls, NSSelectorFromString(@"subscribeTerminatedWithReason:"),
                    (IMP)subscribeTerminatedIMP, "v@:@");
    class_addMethod(cls, NSSelectorFromString(@"subscriber:terminatedWithReason:"),
                    imp_implementationWithBlock(^(id self, id sub, id reason) {
                        printf("  [CALLBACK] subscriber:terminatedWithReason: %s\n",
                               reason ? [[reason description] UTF8String] : "(nil)");
                    }), "v@:@@");
    class_addMethod(cls, NSSelectorFromString(@"subscribeLostDiscoveryResultForPublishID:address:"),
                    (IMP)subscribeLostIMP, "v@:@@");
    class_addMethod(cls, NSSelectorFromString(@"subscribeReceivedMessage:fromPublishID:address:"),
                    (IMP)subscribeReceivedMsgIMP, "v@:@@@");
    class_addMethod(cls, NSSelectorFromString(@"handleError:"),
                    (IMP)handleErrorIMP, "v@:@");

    objc_registerClassPair(cls);
    return cls;
}

/* ---- Test Publisher with valid configuration ---- */
static void testPublisherWithConfig(void) {
    printf("=== WiFiAwarePublisher with Configuration ===\n");

    Class configClass = NSClassFromString(@"WiFiAwarePublishConfiguration");
    Class pubClass = NSClassFromString(@"WiFiAwarePublisher");
    if (!configClass || !pubClass) {
        printf("  [-] Required classes not found\n");
        return;
    }

    /* Create configuration */
    SEL initConfigSel = NSSelectorFromString(@"initWithServiceName:");
    id config = [[configClass alloc] performSelector:initConfigSel
                                          withObject:@"_researchprobe"];
    printf("  Config: %s\n", [[config description] UTF8String]);

    /* Create publisher with config */
    SEL initPubSel = NSSelectorFromString(@"initWithConfiguration:");
    id pub = [[pubClass alloc] performSelector:initPubSel withObject:config];
    printf("  Publisher: %s\n", [[pub description] UTF8String]);

    /* Set delegate */
    Class delClass = createDelegateClass("PubDelegate");
    id delegate = [[delClass alloc] init];
    SEL setDelSel = NSSelectorFromString(@"setDelegate:");
    [pub performSelector:setDelSel withObject:delegate];
    printf("  Delegate set\n");

    /* Start */
    printf("  Calling start...\n");
    @try {
        SEL startSel = NSSelectorFromString(@"start");
        [pub performSelector:startSel];
        printf("  start returned (no exception)\n");
    } @catch (NSException *e) {
        printf("  [-] start threw: %s\n", [[e reason] UTF8String]);
    }

    /* Run loop for callbacks */
    printf("  Waiting 3s for callbacks...\n");
    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:3.0]];

    /* Stop */
    @try {
        SEL stopSel = NSSelectorFromString(@"stop");
        [pub performSelector:stopSel];
        printf("  Stopped\n");
    } @catch (NSException *e) {
        printf("  [-] stop threw: %s\n", [[e reason] UTF8String]);
    }

    /* Brief pause for final callbacks */
    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.5]];
}

/* ---- Test Subscriber with configuration ---- */
static void testSubscriberWithConfig(void) {
    printf("\n=== WiFiAwareSubscriber with Configuration ===\n");

    Class configClass = NSClassFromString(@"WiFiAwareSubscribeConfiguration");
    Class subClass = NSClassFromString(@"WiFiAwareSubscriber");

    if (!configClass) {
        printf("  [-] WiFiAwareSubscribeConfiguration not found\n");
        return;
    }
    if (!subClass) {
        printf("  [-] WiFiAwareSubscriber not found\n");
        return;
    }

    /* List config methods */
    unsigned int count = 0;
    Method *methods = class_copyMethodList(configClass, &count);
    printf("  SubscribeConfiguration methods (%u):\n", count);
    for (unsigned int i = 0; i < count; i++) {
        printf("    %s\n",
               [NSStringFromSelector(method_getName(methods[i])) UTF8String]);
    }
    free(methods);

    /* Create configuration */
    SEL initConfigSel = NSSelectorFromString(@"initWithServiceName:");
    id config = nil;
    @try {
        config = [[configClass alloc] performSelector:initConfigSel
                                           withObject:@"_researchprobe"];
        printf("  Config: %s\n", [[config description] UTF8String]);
    } @catch (NSException *e) {
        printf("  [-] Config init threw: %s\n", [[e reason] UTF8String]);
        return;
    }

    /* Create subscriber with config */
    SEL initSubSel = NSSelectorFromString(@"initWithConfiguration:");
    id sub = [[subClass alloc] performSelector:initSubSel withObject:config];
    printf("  Subscriber: %s\n", [[sub description] UTF8String]);

    /* Set delegate */
    Class delClass = createDelegateClass("SubDelegate");
    id delegate = [[delClass alloc] init];
    SEL setDelSel = NSSelectorFromString(@"setDelegate:");
    [sub performSelector:setDelSel withObject:delegate];

    /* Start */
    printf("  Calling start...\n");
    @try {
        SEL startSel = NSSelectorFromString(@"start");
        [sub performSelector:startSel];
        printf("  start returned (no exception)\n");
    } @catch (NSException *e) {
        printf("  [-] start threw: %s\n", [[e reason] UTF8String]);
    }

    /* Run loop for callbacks */
    printf("  Waiting 3s for callbacks...\n");
    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:3.0]];

    /* Stop */
    @try {
        [sub performSelector:NSSelectorFromString(@"stop")];
        printf("  Stopped\n");
    } @catch (NSException *e) {
        printf("  [-] stop threw: %s\n", [[e reason] UTF8String]);
    }

    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.5]];
}

/* ---- Test WiFiAwarePairingClient ---- */
static void testPairingClient(void) {
    printf("\n=== WiFiAwarePairingClient ===\n");

    Class pairClass = NSClassFromString(@"WiFiAwarePairingClient");
    if (!pairClass) { printf("  [-] Not found\n"); return; }

    unsigned int count = 0;
    Method *methods = class_copyMethodList(pairClass, &count);
    printf("  Methods (%u):\n", count);
    for (unsigned int i = 0; i < count; i++) {
        printf("    %s\n",
               [NSStringFromSelector(method_getName(methods[i])) UTF8String]);
    }
    free(methods);

    @try {
        id client = [[pairClass alloc] init];
        printf("  [+] alloc/init: %s\n", [[client description] UTF8String]);

        /* Check pairedDevices */
        SEL pairedSel = NSSelectorFromString(@"pairedDevices");
        if ([client respondsToSelector:pairedSel]) {
            id devices = [client performSelector:pairedSel];
            printf("  [!] pairedDevices: %s\n", [[devices description] UTF8String]);
        }
    } @catch (NSException *e) {
        printf("  [-] threw: %s\n", [[e reason] UTF8String]);
    }
}

/* ---- Test WiFiAwareDataSession ---- */
static void testDataSession(void) {
    printf("\n=== WiFiAwareDataSession ===\n");

    Class dsClass = NSClassFromString(@"WiFiAwareDataSession");
    if (!dsClass) { printf("  [-] Not found\n"); return; }

    unsigned int count = 0;
    Method *methods = class_copyMethodList(dsClass, &count);
    printf("  Methods (%u):\n", count);
    for (unsigned int i = 0; i < count; i++) {
        printf("    %s\n",
               [NSStringFromSelector(method_getName(methods[i])) UTF8String]);
    }
    free(methods);
}

/* ---- Test WiFiAwareInternetSharingConfiguration ---- */
static void testInternetSharing(void) {
    printf("\n=== WiFiAwareInternetSharingConfiguration ===\n");

    Class isClass = NSClassFromString(@"WiFiAwareInternetSharingConfiguration");
    if (!isClass) { printf("  [-] Not found\n"); return; }

    unsigned int count = 0;
    Method *methods = class_copyMethodList(isClass, &count);
    printf("  Methods (%u):\n", count);
    for (unsigned int i = 0; i < count; i++) {
        printf("    %s\n",
               [NSStringFromSelector(method_getName(methods[i])) UTF8String]);
    }
    free(methods);

    @try {
        id config = [[isClass alloc] init];
        printf("  [+] alloc/init: %s\n", [[config description] UTF8String]);
    } @catch (NSException *e) {
        printf("  [-] threw: %s\n", [[e reason] UTF8String]);
    }
}

/* ---- NAN-level classes ---- */
static void testNANClasses(void) {
    printf("\n=== NAN Low-Level Classes ===\n");

    const char *nanClasses[] = {
        "NANDatapath", "NANDatapathInitiator", "NANDatapathInstance",
        "NANDatapathResponder", "NANPublish", "NANSubscribe",
        "NANMatchFilter", "NANSecurity",
        NULL
    };

    for (int i = 0; nanClasses[i]; i++) {
        Class cls = NSClassFromString([NSString stringWithUTF8String:nanClasses[i]]);
        if (!cls) continue;

        printf("  %s:\n", nanClasses[i]);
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
        } @catch (NSException *e) {
            printf("    init threw: %s\n", [[e reason] UTF8String]);
        }
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("WiFi Aware Deep XPC Probe — Phase 23.1\n");
        printf("PID: %d  UID: %d\n\n", getpid(), getuid());

        /* Load WiFiPeerToPeer framework */
        dlopen("/System/Library/PrivateFrameworks/WiFiPeerToPeer.framework/WiFiPeerToPeer", RTLD_LAZY);

        testPublisherWithConfig();
        testSubscriberWithConfig();
        testPairingClient();
        testDataSession();
        testInternetSharing();
        testNANClasses();

        printf("\n=== Complete ===\n");
    }
    return 0;
}
