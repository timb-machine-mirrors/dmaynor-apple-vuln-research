// framework_api_probe.m — Probe unsandboxed daemons via their framework APIs
// Authorized security research on MacBook Neo (A18 Pro)
// Phase 15.4
//
// Usage: clang -framework Foundation -framework IOKit -framework Security \
//        -framework CoreFoundation -o framework_api_probe framework_api_probe.m && ./framework_api_probe

#import <Foundation/Foundation.h>
#import <LocalAuthentication/LocalAuthentication.h>
#import <objc/runtime.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/pwr_mgt/IOPMLib.h>
#include <IOKit/pwr_mgt/IOPM.h>
#include <IOKit/ps/IOPowerSources.h>
#include <IOKit/ps/IOPSKeys.h>
#include <Security/Security.h>
#include <stdio.h>
#include <dlfcn.h>
#include <sys/stat.h>

#pragma mark — IOPMLib (powerd) probing

static void probe_powerd_framework(void) {
    printf("========================================\n");
    printf("=== powerd via IOPMLib ===\n");
    printf("========================================\n\n");

    // Power assertions status
    CFDictionaryRef assertions = NULL;
    IOReturn ret = IOPMCopyAssertionsStatus(&assertions);
    if (ret == kIOReturnSuccess && assertions) {
        printf("[+] IOPMCopyAssertionsStatus: SUCCESS\n");
        CFIndex count = CFDictionaryGetCount(assertions);
        printf("  Assertion types: %ld\n", count);
        const void **keys = malloc(sizeof(void*) * count);
        const void **vals = malloc(sizeof(void*) * count);
        CFDictionaryGetKeysAndValues(assertions, keys, vals);
        for (CFIndex i = 0; i < count; i++) {
            char kbuf[128];
            CFStringGetCString(keys[i], kbuf, sizeof(kbuf), kCFStringEncodingUTF8);
            int level = 0;
            CFNumberGetValue(vals[i], kCFNumberIntType, &level);
            printf("  %s = %d\n", kbuf, level);
        }
        free(keys); free(vals);
        CFRelease(assertions);
    }

    // Assertions by process (returns dict keyed by PID)
    CFDictionaryRef procAssertions = NULL;
    ret = IOPMCopyAssertionsByProcess(&procAssertions);
    if (ret == kIOReturnSuccess && procAssertions) {
        printf("\n[+] IOPMCopyAssertionsByProcess: %ld PIDs with assertions\n",
               CFDictionaryGetCount(procAssertions));
        CFShow(procAssertions);
        CFRelease(procAssertions);
    }

    // Scheduled events
    CFArrayRef events = IOPMCopyScheduledPowerEvents();
    if (events) {
        printf("\n[+] IOPMCopyScheduledPowerEvents: %ld events\n", CFArrayGetCount(events));
        CFRelease(events);
    } else {
        printf("\n[-] IOPMCopyScheduledPowerEvents: none\n");
    }

    // Battery info
    CFTypeRef battInfo = IOPSCopyPowerSourcesInfo();
    if (battInfo) {
        CFArrayRef sources = IOPSCopyPowerSourcesList(battInfo);
        if (sources) {
            for (CFIndex i = 0; i < CFArrayGetCount(sources); i++) {
                CFDictionaryRef desc = IOPSGetPowerSourceDescription(battInfo,
                    CFArrayGetValueAtIndex(sources, i));
                if (desc) {
                    printf("\n[+] Power Source %ld:\n", i);
                    CFShow(desc);
                }
            }
            CFRelease(sources);
        }
        CFRelease(battInfo);
    }

    // Thermal state
    uint32_t thermalLevel = 0;
    ret = IOPMGetThermalWarningLevel(&thermalLevel);
    printf("\n[+] Thermal warning level: %u (ret: 0x%x)\n", thermalLevel, ret);

    // Try creating power assertions (can unprivileged affect sleep?)
    IOPMAssertionID assertionID = 0;
    ret = IOPMAssertionCreateWithName(
        kIOPMAssertionTypeNoDisplaySleep,
        kIOPMAssertionLevelOn,
        CFSTR("SecurityProbe - testing unprivileged assertion"),
        &assertionID);
    printf("\n[WRITE TEST] IOPMAssertionCreate(NoDisplaySleep): %s (ID: %d)\n",
           ret == kIOReturnSuccess ? "SUCCESS (!)" : "FAILED",
           assertionID);
    if (ret == kIOReturnSuccess) {
        printf("    ^^^ Unprivileged can prevent display sleep!\n");
        IOPMAssertionRelease(assertionID);
    }

    ret = IOPMAssertionCreateWithName(
        kIOPMAssertionTypeNoIdleSleep,
        kIOPMAssertionLevelOn,
        CFSTR("SecurityProbe - testing system sleep prevention"),
        &assertionID);
    printf("[WRITE TEST] IOPMAssertionCreate(NoIdleSleep): %s (ID: %d)\n",
           ret == kIOReturnSuccess ? "SUCCESS (!)" : "FAILED",
           assertionID);
    if (ret == kIOReturnSuccess) {
        printf("    ^^^ Unprivileged can prevent system idle sleep!\n");
        IOPMAssertionRelease(assertionID);
    }
}

#pragma mark — IOKit RootDomain probing

static void probe_rootdomain(void) {
    printf("\n========================================\n");
    printf("=== IOKit RootDomain (powerd target) ===\n");
    printf("========================================\n\n");

    io_registry_entry_t root = IORegistryEntryFromPath(kIOMainPortDefault,
        "IOPower:/IOPowerConnection/IOPMrootDomain");
    if (root) {
        printf("[+] IOPMrootDomain found\n");

        const char *props[] = {
            "IOPMSystemSleepType",
            "IOPMDestroyFVKeyOnStandby",
            "Hibernate File",
            "StandbyEnabled",
            "Wake Type",
            "IOPMRootDomainWakeReasonKey",
            "IOPMLastWakeAbstract",
            "IOPMUserTriggeredFullWake",
            NULL
        };

        for (int i = 0; props[i]; i++) {
            CFTypeRef val = IORegistryEntryCreateCFProperty(root,
                CFStringCreateWithCString(NULL, props[i], kCFStringEncodingUTF8),
                kCFAllocatorDefault, 0);
            if (val) {
                printf("  %s = ", props[i]);
                CFShow(val);
                CFRelease(val);
            }
        }

        // Write test
        kern_return_t kr = IORegistryEntrySetCFProperty(root,
            CFSTR("IOPMTest_SecurityProbe"),
            (__bridge CFTypeRef)@{@"test": @"probe"});
        printf("\n  [WRITE TEST] IORegistryEntrySetCFProperty: %s (0x%x)\n",
               kr == KERN_SUCCESS ? "SUCCESS (!)" : "FAILED (expected)", kr);

        IOObjectRelease(root);
    }

    // SMC access test
    io_service_t smc = IOServiceGetMatchingService(kIOMainPortDefault,
        IOServiceMatching("AppleSMC"));
    if (smc) {
        printf("\n[+] AppleSMC service found\n");
        io_connect_t conn = 0;
        kern_return_t kr = IOServiceOpen(smc, mach_task_self(), 0, &conn);
        printf("  IOServiceOpen: %s (0x%x)\n",
               kr == KERN_SUCCESS ? "SUCCESS" : "FAILED", kr);
        if (kr == KERN_SUCCESS) {
            printf("  ^^^ SMC UserClient opened from unprivileged!\n");

            // Try reading SMC keys
            // SMC selector 5 = readKey (historically)
            uint64_t scalarIn[2] = {0, 0};
            uint64_t scalarOut[2] = {0, 0};
            uint32_t scalarOutCnt = 2;
            kr = IOConnectCallScalarMethod(conn, 5, scalarIn, 2, scalarOut, &scalarOutCnt);
            printf("  SMC readKey(0): %s (0x%x)\n",
                   kr == KERN_SUCCESS ? "SUCCESS" : "FAILED", kr);

            IOServiceClose(conn);
        }
        IOObjectRelease(smc);
    }
}

#pragma mark — eligibilityd via private framework

static void probe_eligibilityd_framework(void) {
    printf("\n========================================\n");
    printf("=== eligibilityd via OSEligibility ===\n");
    printf("========================================\n\n");

    void *handle = dlopen("/System/Library/PrivateFrameworks/OSEligibility.framework/OSEligibility",
                          RTLD_LAZY);
    if (!handle) {
        printf("[-] OSEligibility.framework not loadable: %s\n", dlerror());
        return;
    }
    printf("[+] OSEligibility.framework loaded\n");

    // Enumerate exported symbols
    const char *symbols[] = {
        "os_eligibility_get_domain_answer",
        "os_eligibility_get_domain_answer_with_context",
        "os_eligibility_get_inputs",
        "os_eligibility_reset_domain",
        "os_eligibility_force_domain_set_answer",
        "os_eligibility_get_domain_diagnosis",
        "os_eligibility_copy_domain_answer_xpc",
        NULL
    };

    for (int i = 0; symbols[i]; i++) {
        void *sym = dlsym(handle, symbols[i]);
        printf("  %s: %s\n", symbols[i], sym ? "FOUND" : "not found");
    }

    // Try ObjC classes
    Class eligClass = NSClassFromString(@"EligibilityEngine");
    if (eligClass) {
        printf("\n[+] EligibilityEngine class found\n");
        unsigned int count = 0;
        Method *methods = class_copyMethodList(eligClass, &count);
        printf("  Methods: %u\n", count);
        for (unsigned int i = 0; i < count && i < 20; i++) {
            printf("    %s\n", sel_getName(method_getName(methods[i])));
        }
        free(methods);
    }

    Class domainClass = NSClassFromString(@"OSEligibilityDomain");
    if (domainClass) {
        printf("\n[+] OSEligibilityDomain class found\n");
        unsigned int count = 0;
        Method *methods = class_copyMethodList(domainClass, &count);
        printf("  Methods: %u\n", count);
        for (unsigned int i = 0; i < count && i < 20; i++) {
            printf("    %s\n", sel_getName(method_getName(methods[i])));
        }
        free(methods);
    }

    dlclose(handle);
}

#pragma mark — coreauthd via LocalAuthentication

static void probe_coreauthd_framework(void) {
    printf("\n========================================\n");
    printf("=== coreauthd via LocalAuthentication ===\n");
    printf("========================================\n\n");

    Class LAContextClass = NSClassFromString(@"LAContext");
    if (!LAContextClass) {
        printf("[-] LAContext not available\n");
        return;
    }

    LAContext *context = [[LAContext alloc] init];
    printf("[+] LAContext created\n");

    // Check biometry
    NSError *error = nil;
    BOOL canBio = [context canEvaluatePolicy:1 error:&error]; // 1 = biometrics
    printf("  canEvaluatePolicy(Biometrics): %s\n", canBio ? "YES" : "NO");
    if (error) {
        printf("    Error: %s\n", [[error description] UTF8String]);
        error = nil;
    }

    BOOL canOwner = [context canEvaluatePolicy:2 error:&error]; // 2 = device owner
    printf("  canEvaluatePolicy(DeviceOwner): %s\n", canOwner ? "YES" : "NO");
    if (error) {
        printf("    Error: %s\n", [[error description] UTF8String]);
        error = nil;
    }

    // Biometry type
    if ([context respondsToSelector:@selector(biometryType)]) {
        NSInteger bioType = [context biometryType];
        printf("  biometryType: %ld (%s)\n", (long)bioType,
               bioType == 2 ? "TouchID" : bioType == 3 ? "FaceID" : "unknown");
    }

    // Enumerate interesting methods on LAContext
    unsigned int count = 0;
    Method *methods = class_copyMethodList(LAContextClass, &count);
    printf("\n  LAContext total methods: %u\n", count);
    printf("  Interesting methods:\n");
    for (unsigned int i = 0; i < count; i++) {
        const char *name = sel_getName(method_getName(methods[i]));
        if (strstr(name, "credential") || strstr(name, "password") ||
            strstr(name, "secret") || strstr(name, "key") ||
            strstr(name, "token") || strstr(name, "unlock") ||
            strstr(name, "bypass") || strstr(name, "companion") ||
            strstr(name, "admin") || strstr(name, "privilege") ||
            strstr(name, "setCredential") || strstr(name, "stash")) {
            printf("    %s\n", name);
        }
    }
    free(methods);

    // Check for LAPrivateContext or similar
    Class privContextClass = NSClassFromString(@"LAPrivateContext");
    if (privContextClass) {
        printf("\n[+] LAPrivateContext exists!\n");
        unsigned int privCount = 0;
        Method *privMethods = class_copyMethodList(privContextClass, &privCount);
        printf("  Methods: %u\n", privCount);
        for (unsigned int i = 0; i < privCount; i++) {
            printf("    %s\n", sel_getName(method_getName(privMethods[i])));
        }
        free(privMethods);
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== Framework API Deep Probe ===\n");
        printf("Phase 15.4 — PID: %d, UID: %d\n\n", getpid(), getuid());

        probe_powerd_framework();
        probe_rootdomain();
        probe_eligibilityd_framework();
        probe_coreauthd_framework();

        printf("\n=== Framework Probe Complete ===\n");
    }
    return 0;
}
