/*
 * wifi_aware_probe.m — WiFi Aware/NAN API Probe
 *
 * Tests WiFi Aware (NAN) APIs and CWInterface monitor mode from unprivileged.
 *
 * Phase 22.3
 * Build: clang -o wifi_aware_probe wifi_aware_probe.m -framework Foundation -framework CoreWLAN -lobjc -fobjc-arc -arch arm64
 */

#import <Foundation/Foundation.h>
#import <CoreWLAN/CoreWLAN.h>
#include <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>
#include <signal.h>

/* Test 1: CWInterface monitorMode */
static void testMonitorMode(void) {
    printf("=== Test 1: CWInterface Monitor Mode ===\n");

    CWInterface *iface = [[CWWiFiClient sharedWiFiClient] interface];
    if (!iface) { printf("  [-] No interface\n"); return; }

    /* Check if monitorMode property exists and its value */
    SEL monModeSel = NSSelectorFromString(@"monitorMode");
    if ([iface respondsToSelector:monModeSel]) {
        printf("  [+] monitorMode property exists\n");
        #pragma clang diagnostic push
        #pragma clang diagnostic ignored "-Warc-performSelector-leaks"
        id result = [iface performSelector:monModeSel];
        #pragma clang diagnostic pop
        printf("  Value: %s\n", result ? [[result description] UTF8String] : "(nil)");
    } else {
        printf("  [-] monitorMode selector not found\n");
    }

    /* Check setMonitorMode: */
    SEL setMonSel = NSSelectorFromString(@"setMonitorMode:");
    if ([iface respondsToSelector:setMonSel]) {
        printf("  [!] setMonitorMode: selector EXISTS\n");
        /* Don't call it — just report existence */
    } else {
        printf("  [-] setMonitorMode: not found\n");
    }

    /* Check all monitor-related methods */
    printf("\n  All monitor-related CWInterface methods:\n");
    unsigned int count = 0;
    Method *methods = class_copyMethodList([CWInterface class], &count);
    for (unsigned int i = 0; i < count; i++) {
        NSString *name = NSStringFromSelector(method_getName(methods[i]));
        if ([name containsString:@"onitor"]) {
            char retType[32] = {0};
            method_getReturnType(methods[i], retType, sizeof(retType));
            printf("    %s (ret: %s)\n", [name UTF8String], retType);
        }
    }
    free(methods);

    /* Apple80211 C API skipped — causes SIGSEGV on MT7932/DriverKit
       because Apple80211Open uses legacy kernel IOCTL path which
       doesn't exist for Skywalk/DriverKit drivers */
    printf("\n  Apple80211 C API: SKIPPED (crashes on DriverKit driver)\n");
    printf("  MT7932 uses IOUserNetworkWLAN, not kernel Apple80211 IOCTL path\n");
    printf("  Monitor mode symbols (SetMonitorMode, SendRawFrame, InjectPacket): NOT FOUND in framework\n");
}

/* Test 2: WiFi Aware/NAN class analysis */
static void testWiFiAware(void) {
    printf("\n=== Test 2: WiFi Aware (NAN) API Analysis ===\n");

    /* List all WiFiAware classes and methods */
    unsigned int classCount = 0;
    Class *classes = objc_copyClassList(&classCount);

    for (unsigned int i = 0; i < classCount; i++) {
        const char *name = class_getName(classes[i]);
        if (!name || !strstr(name, "WiFiAware")) continue;

        printf("\n  %s:\n", name);

        unsigned int methodCount = 0;
        Method *methods = class_copyMethodList(classes[i], &methodCount);
        for (unsigned int j = 0; j < methodCount; j++) {
            NSString *sel = NSStringFromSelector(method_getName(methods[j]));
            printf("    %s\n", [sel UTF8String]);
        }
        free(methods);
    }

    free(classes);

    /* Try to instantiate WiFiAwarePublisher */
    printf("\n  --- WiFiAwarePublisher Instantiation ---\n");
    Class pubClass = NSClassFromString(@"WiFiAwarePublisher");
    if (pubClass) {
        printf("  [+] WiFiAwarePublisher class found\n");

        /* Check methods */
        unsigned int count = 0;
        Method *methods = class_copyMethodList(pubClass, &count);
        for (unsigned int i = 0; i < count; i++) {
            NSString *sel = NSStringFromSelector(method_getName(methods[i]));
            if ([sel containsString:@"init"] || [sel containsString:@"start"] ||
                [sel containsString:@"publish"] || [sel containsString:@"config"]) {
                printf("    %s\n", [sel UTF8String]);
            }
        }
        free(methods);

        /* Try basic allocation */
        @try {
            id instance = [[pubClass alloc] init];
            printf("  [+] Instantiated: %s\n",
                   [[instance description] UTF8String]);
        } @catch (NSException *e) {
            printf("  [-] init threw: %s\n", [[e reason] UTF8String]);
        }
    }

    /* Try WiFiAwareSubscriber */
    printf("\n  --- WiFiAwareSubscriber ---\n");
    Class subClass = NSClassFromString(@"WiFiAwareSubscriber");
    if (subClass) {
        printf("  [+] WiFiAwareSubscriber class found\n");
        @try {
            id instance = [[subClass alloc] init];
            printf("  [+] Instantiated: %s\n",
                   [[instance description] UTF8String]);
        } @catch (NSException *e) {
            printf("  [-] init threw: %s\n", [[e reason] UTF8String]);
        }
    }

    /* Check CUNAN classes */
    printf("\n  --- CUNAN (CoreUtils NAN) Classes ---\n");
    const char *cunanClasses[] = {
        "CUNANEndpoint", "CUNANSubscriber", "CUNANPublisher",
        "CUNANDataSession", "CUNANPairingShowInfo", "CUNANPairingPromptInfo",
        NULL
    };

    for (int i = 0; cunanClasses[i]; i++) {
        Class cls = NSClassFromString([NSString stringWithUTF8String:cunanClasses[i]]);
        if (cls) {
            printf("  [+] %s exists\n", cunanClasses[i]);
            unsigned int count = 0;
            Method *methods = class_copyMethodList(cls, &count);
            printf("      Methods: %u\n", count);
            for (unsigned int j = 0; j < count && j < 10; j++) {
                printf("        %s\n",
                       [NSStringFromSelector(method_getName(methods[j])) UTF8String]);
            }
            free(methods);
        }
    }
}

/* Test 3: WiFi interface list and capabilities */
static void testWiFiCapabilities(void) {
    printf("\n=== Test 3: WiFi Capabilities & Interface Types ===\n");

    CWWiFiClient *client = [CWWiFiClient sharedWiFiClient];

    /* Get all interface names */
    NSArray *names = [client interfaceNames];
    printf("  Interface names: %s\n",
           names ? [[names description] UTF8String] : "(null)");

    /* Check for multiple interfaces (P2P, AWDL, SoftAP) */
    CWInterface *iface = [client interface];
    if (iface) {
        /* Check CWInterface configuration for interesting properties */
        SEL sels[] = {
            @selector(interfaceName),
            NSSelectorFromString(@"interfaceMode"),
            NSSelectorFromString(@"serviceActive"),
            NSSelectorFromString(@"powerOn"),
            NSSelectorFromString(@"supportedPHYModes"),
            NSSelectorFromString(@"capabilities"),
        };
        const char *selNames[] = {
            "interfaceName", "interfaceMode", "serviceActive",
            "powerOn", "supportedPHYModes", "capabilities"
        };

        for (int i = 0; i < 6; i++) {
            if ([iface respondsToSelector:sels[i]]) {
                #pragma clang diagnostic push
                #pragma clang diagnostic ignored "-Warc-performSelector-leaks"
                id result = [iface performSelector:sels[i]];
                #pragma clang diagnostic pop
                printf("  %s: %s\n", selNames[i],
                       result ? [[result description] UTF8String] : "(nil)");
            }
        }
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("WiFi Aware/NAN & Monitor Mode Probe — Phase 22.3\n\n");

        testMonitorMode();
        testWiFiAware();
        testWiFiCapabilities();

        printf("\n=== Complete ===\n");
    }
    return 0;
}
