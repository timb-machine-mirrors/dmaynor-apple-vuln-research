/*
 * wifip2pd_xpc_probe.m — WiFi Aware XPC Service Probe
 *
 * Tests unprivileged access to wifip2pd XPC endpoints for WiFiAware/NAN operations.
 * Probes: publish, subscribe, datapath, pairing, telemetry, paired device store.
 *
 * Phase 23.1
 * Build: clang -o wifip2pd_xpc_probe wifip2pd_xpc_probe.m -framework Foundation -framework CoreWLAN -lobjc -fobjc-arc -arch arm64
 */

#import <Foundation/Foundation.h>
#import <CoreWLAN/CoreWLAN.h>
#include <objc/runtime.h>
#include <objc/message.h>
#include <dlfcn.h>
#include <stdio.h>

/* ---- XPC Connection Probe ---- */
static void probeXPCEndpoint(const char *service) {
    printf("  [XPC] %s: ", service);
    NSString *svcName = [NSString stringWithUTF8String:service];

    NSXPCConnection *conn = [[NSXPCConnection alloc] initWithMachServiceName:svcName
                                                                    options:0];
    if (!conn) { printf("FAILED to create\n"); return; }

    __block BOOL gotReply = NO;
    __block BOOL gotError = NO;
    __block NSString *errorStr = nil;

    conn.invalidationHandler = ^{
        if (!gotReply) {
            gotError = YES;
            errorStr = @"INVALIDATED";
        }
    };
    conn.interruptionHandler = ^{
        if (!gotReply) {
            gotError = YES;
            errorStr = @"INTERRUPTED";
        }
    };

    /* Try with empty interface — just test connection acceptance */
    conn.remoteObjectInterface = [NSXPCInterface interfaceWithProtocol:@protocol(NSObject)];
    [conn resume];

    /* Send a basic message to see if connection stays alive */
    id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        gotError = YES;
        errorStr = [error localizedDescription];
    }];

    @try {
        [proxy description]; /* minimal RPC */
        gotReply = YES;
    } @catch (NSException *e) {
        gotError = YES;
        errorStr = [e reason];
    }

    /* Wait briefly for async response */
    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];

    if (gotReply) printf("CONNECTED + reply\n");
    else if (gotError) printf("%s\n", [errorStr UTF8String]);
    else printf("CONNECTED (no reply within 300ms)\n");

    [conn invalidate];
}

/* ---- WiFiAware Publisher XPC Flow ---- */
static void testPublisherXPCFlow(void) {
    printf("\n=== WiFiAwarePublisher XPC Flow ===\n");

    /* Load WiFiPeerToPeer framework */
    void *p2p = dlopen("/System/Library/PrivateFrameworks/WiFiPeerToPeer.framework/WiFiPeerToPeer", RTLD_LAZY);
    if (!p2p) {
        printf("  [-] WiFiPeerToPeer framework not found, trying WiFiAware\n");
        p2p = dlopen("/System/Library/Frameworks/WiFiAware.framework/WiFiAware", RTLD_LAZY);
    }

    /* WiFiAwarePublishConfiguration */
    Class configClass = NSClassFromString(@"WiFiAwarePublishConfiguration");
    if (configClass) {
        printf("  [+] WiFiAwarePublishConfiguration found\n");

        /* Enumerate init methods */
        unsigned int count = 0;
        Method *methods = class_copyMethodList(configClass, &count);
        printf("  Methods (%u):\n", count);
        for (unsigned int i = 0; i < count; i++) {
            NSString *sel = NSStringFromSelector(method_getName(methods[i]));
            printf("    %s\n", [sel UTF8String]);
        }
        free(methods);

        /* Try instantiation */
        @try {
            /* Try initWithServiceName: */
            SEL initSel = NSSelectorFromString(@"initWithServiceName:");
            if ([configClass instancesRespondToSelector:initSel]) {
                id config = [[configClass alloc] performSelector:initSel
                                                     withObject:@"_research_probe"];
                printf("  [+] Config created: %s\n", [[config description] UTF8String]);
            }
        } @catch (NSException *e) {
            printf("  [-] Config init threw: %s\n", [[e reason] UTF8String]);
        }
    } else {
        printf("  [-] WiFiAwarePublishConfiguration NOT found\n");
    }

    /* WiFiAwarePublisher */
    Class pubClass = NSClassFromString(@"WiFiAwarePublisher");
    if (pubClass) {
        printf("\n  [+] WiFiAwarePublisher:\n");

        /* Full method list */
        unsigned int count = 0;
        Method *methods = class_copyMethodList(pubClass, &count);
        for (unsigned int i = 0; i < count; i++) {
            NSString *sel = NSStringFromSelector(method_getName(methods[i]));
            char retType[64] = {0};
            method_getReturnType(methods[i], retType, sizeof(retType));
            printf("    %s (ret: %s)\n", [sel UTF8String], retType);
        }
        free(methods);

        /* Try init + start */
        @try {
            id pub = [[pubClass alloc] init];
            printf("\n  [+] Publisher alloc/init: %s\n", [[pub description] UTF8String]);

            /* Check for start/startPublishing methods */
            SEL startSel = NSSelectorFromString(@"start");
            SEL startPubSel = NSSelectorFromString(@"startPublishing");
            SEL startWithSel = NSSelectorFromString(@"startWithCompletionHandler:");

            if ([pub respondsToSelector:startSel]) {
                printf("  [!] start selector exists\n");
                @try {
                    [pub performSelector:startSel];
                    printf("  [!!!] start SUCCEEDED (no exception)\n");
                } @catch (NSException *e) {
                    printf("  [-] start threw: %s\n", [[e reason] UTF8String]);
                }
            }
            if ([pub respondsToSelector:startPubSel]) {
                printf("  [!] startPublishing selector exists\n");
            }
            if ([pub respondsToSelector:startWithSel]) {
                printf("  [!] startWithCompletionHandler: exists\n");
            }

            /* Check delegate */
            SEL delegateSel = NSSelectorFromString(@"delegate");
            if ([pub respondsToSelector:delegateSel]) {
                printf("  delegate: %s\n",
                       [[[pub performSelector:delegateSel] description] UTF8String] ?: "(nil)");
            }
        } @catch (NSException *e) {
            printf("  [-] Publisher threw: %s\n", [[e reason] UTF8String]);
        }
    }
}

/* ---- WiFiAware Subscriber XPC Flow ---- */
static void testSubscriberXPCFlow(void) {
    printf("\n=== WiFiAwareSubscriber XPC Flow ===\n");

    Class subClass = NSClassFromString(@"WiFiAwareSubscriber");
    if (!subClass) { printf("  [-] Not found\n"); return; }

    unsigned int count = 0;
    Method *methods = class_copyMethodList(subClass, &count);
    printf("  Methods (%u):\n", count);
    for (unsigned int i = 0; i < count; i++) {
        NSString *sel = NSStringFromSelector(method_getName(methods[i]));
        printf("    %s\n", [sel UTF8String]);
    }
    free(methods);

    @try {
        id sub = [[subClass alloc] init];
        printf("  [+] Subscriber alloc/init: %s\n", [[sub description] UTF8String]);

        /* Try subscribe methods */
        SEL startSel = NSSelectorFromString(@"start");
        if ([sub respondsToSelector:startSel]) {
            @try {
                [sub performSelector:startSel];
                printf("  [!!!] start SUCCEEDED\n");
            } @catch (NSException *e) {
                printf("  [-] start threw: %s\n", [[e reason] UTF8String]);
            }
        }
    } @catch (NSException *e) {
        printf("  [-] Subscriber threw: %s\n", [[e reason] UTF8String]);
    }
}

/* ---- WiFiAware Pairing Store ---- */
static void testPairingStore(void) {
    printf("\n=== WiFiAware Pairing Store ===\n");

    Class storeClass = NSClassFromString(@"WiFiAwarePairedDevicesStore");
    if (!storeClass) {
        printf("  [-] WiFiAwarePairedDevicesStore not found\n");
        return;
    }

    unsigned int count = 0;
    Method *methods = class_copyMethodList(storeClass, &count);
    printf("  Methods (%u):\n", count);
    for (unsigned int i = 0; i < count; i++) {
        printf("    %s\n",
               [NSStringFromSelector(method_getName(methods[i])) UTF8String]);
    }
    free(methods);

    /* Try shared instance or alloc */
    @try {
        SEL sharedSel = NSSelectorFromString(@"sharedStore");
        if ([storeClass respondsToSelector:sharedSel]) {
            id store = [storeClass performSelector:sharedSel];
            printf("  [+] sharedStore: %s\n", [[store description] UTF8String]);

            /* Try fetching paired devices */
            SEL devicesSel = NSSelectorFromString(@"pairedDevices");
            if ([store respondsToSelector:devicesSel]) {
                id devices = [store performSelector:devicesSel];
                printf("  [+] pairedDevices: %s\n", [[devices description] UTF8String]);
            }
        } else {
            id store = [[storeClass alloc] init];
            printf("  [+] alloc/init: %s\n", [[store description] UTF8String]);
        }
    } @catch (NSException *e) {
        printf("  [-] Store threw: %s\n", [[e reason] UTF8String]);
    }
}

/* ---- WiFiAware Monitor Client ---- */
static void testMonitorClient(void) {
    printf("\n=== WiFiAwareMonitorClient ===\n");

    Class monClass = NSClassFromString(@"WiFiAwareMonitorClient");
    if (!monClass) { printf("  [-] Not found\n"); return; }

    unsigned int count = 0;
    Method *methods = class_copyMethodList(monClass, &count);
    printf("  Methods (%u):\n", count);
    for (unsigned int i = 0; i < count; i++) {
        printf("    %s\n",
               [NSStringFromSelector(method_getName(methods[i])) UTF8String]);
    }
    free(methods);

    @try {
        id mon = [[monClass alloc] init];
        printf("  [+] alloc/init: %s\n", [[mon description] UTF8String]);

        /* Try start/activate */
        SEL activateSel = NSSelectorFromString(@"activate");
        if ([mon respondsToSelector:activateSel]) {
            printf("  [!] activate selector exists\n");
            @try {
                [mon performSelector:activateSel];
                printf("  [!!!] activate SUCCEEDED\n");
                /* Wait for any events */
                [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:1.0]];
            } @catch (NSException *e) {
                printf("  [-] activate threw: %s\n", [[e reason] UTF8String]);
            }
        }
    } @catch (NSException *e) {
        printf("  [-] Monitor threw: %s\n", [[e reason] UTF8String]);
    }
}

/* ---- WiFiAware Telemetry ---- */
static void testTelemetry(void) {
    printf("\n=== WiFiAware Telemetry/Statistics ===\n");

    const char *statClasses[] = {
        "WiFiAwareDataSessionStatisticsReport",
        "NANWiFiAwareAppStatistics",
        "NANWiFiAwareSystemStatistics",
        "NANWiFiAwareStatistics",
        NULL
    };

    for (int i = 0; statClasses[i]; i++) {
        Class cls = NSClassFromString([NSString stringWithUTF8String:statClasses[i]]);
        if (!cls) continue;

        printf("  %s:\n", statClasses[i]);
        unsigned int count = 0;
        Method *methods = class_copyMethodList(cls, &count);
        for (unsigned int j = 0; j < count; j++) {
            printf("    %s\n",
                   [NSStringFromSelector(method_getName(methods[j])) UTF8String]);
        }
        free(methods);

        @try {
            id stat = [[cls alloc] init];
            if (stat) {
                printf("  [+] Instantiated\n");
                /* Try reading properties */
                SEL descSel = @selector(description);
                printf("  desc: %s\n", [[stat performSelector:descSel] UTF8String]);
            }
        } @catch (NSException *e) {
            printf("  [-] threw: %s\n", [[e reason] UTF8String]);
        }
    }
}

/* ---- WiFiAware DatapathXPC ---- */
static void testDatapathXPC(void) {
    printf("\n=== WiFiAwareDatapathXPC ===\n");

    Class dpClass = NSClassFromString(@"WiFiAwareDatapathXPC");
    if (!dpClass) { printf("  [-] Not found\n"); return; }

    unsigned int count = 0;
    Method *methods = class_copyMethodList(dpClass, &count);
    printf("  Methods (%u):\n", count);
    for (unsigned int i = 0; i < count; i++) {
        printf("    %s\n",
               [NSStringFromSelector(method_getName(methods[i])) UTF8String]);
    }
    free(methods);

    @try {
        id dp = [[dpClass alloc] init];
        printf("  [+] alloc/init: %s\n", [[dp description] UTF8String]);
    } @catch (NSException *e) {
        printf("  [-] DatapathXPC threw: %s\n", [[e reason] UTF8String]);
    }
}

/* ---- WiFiAware DeviceCapabilities ---- */
static void testDeviceCapabilities(void) {
    printf("\n=== WiFiAwareDeviceCapabilities ===\n");

    Class capClass = NSClassFromString(@"WiFiAwareDeviceCapabilities");
    if (!capClass) { printf("  [-] Not found\n"); return; }

    unsigned int count = 0;
    Method *methods = class_copyMethodList(capClass, &count);
    printf("  Methods (%u):\n", count);
    for (unsigned int i = 0; i < count; i++) {
        printf("    %s\n",
               [NSStringFromSelector(method_getName(methods[i])) UTF8String]);
    }
    free(methods);

    @try {
        id caps = [[capClass alloc] init];
        printf("  [+] alloc/init: %s\n", [[caps description] UTF8String]);

        /* Check supported features */
        SEL supportedSel = NSSelectorFromString(@"isSupported");
        if ([caps respondsToSelector:supportedSel]) {
            BOOL supported = (BOOL)(uintptr_t)[caps performSelector:supportedSel];
            printf("  isSupported: %s\n", supported ? "YES" : "NO");
        }
    } @catch (NSException *e) {
        printf("  [-] threw: %s\n", [[e reason] UTF8String]);
    }
}

/* ---- Direct XPC to wifip2pd ---- */
static void testDirectXPC(void) {
    printf("\n=== Direct XPC to wifip2pd ===\n");

    /* Build raw XPC message */
    const char *services[] = {
        "com.apple.wifip2pd",
        "com.apple.wifip2pd.nan_transaction",
        "com.apple.wifip2pd.nan_bonjour",
        "com.apple.wifip2pd.awdl_transaction",
        "com.apple.wifip2pd.CoreWiFi",
        "com.apple.wifip2pd.endpoint_listener",
        "com.apple.wifip2pd.UserNotification",
        "com.apple.nan",
        "com.apple.awdl",
        "com.apple.wifip2p",
        "com.apple.wifip2p.wifiAwarePairingService",
        "com.apple.wifip2p.wifiAwarePairedDevicesStore.cleanup",
        NULL
    };

    for (int i = 0; services[i]; i++) {
        probeXPCEndpoint(services[i]);
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("WiFi Aware XPC Service Probe — Phase 23.1\n");
        printf("PID: %d  UID: %d\n\n", getpid(), getuid());

        testDirectXPC();
        testPublisherXPCFlow();
        testSubscriberXPCFlow();
        testPairingStore();
        testMonitorClient();
        testTelemetry();
        testDatapathXPC();
        testDeviceCapabilities();

        printf("\n=== Complete ===\n");
    }
    return 0;
}
