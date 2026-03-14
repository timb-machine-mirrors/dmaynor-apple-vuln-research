// iopm_assertion_probe.m — Test IOPMAssertion sleep/lock prevention from unprivileged
// Usage: ./iopm_assertion_probe [--hold SECONDS] [--enumerate] [--limits]
// Compile: clang -framework IOKit -framework Foundation iopm_assertion_probe.m -o iopm_assertion_probe

#import <Foundation/Foundation.h>
#import <IOKit/pwr_mgt/IOPMLib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>

static volatile int g_running = 1;

void sighandler(int sig) { g_running = 0; }

// All known IOPMAssertion types
static CFStringRef assertionTypes[] = {
    CFSTR("PreventUserIdleSystemSleep"),      // kIOPMAssertionTypePreventUserIdleSystemSleep
    CFSTR("PreventUserIdleDisplaySleep"),      // kIOPMAssertionTypePreventUserIdleDisplaySleep
    CFSTR("PreventSystemSleep"),               // kIOPMAssertionTypePreventSystemSleep (usually root-only)
    CFSTR("NoIdleSleepAssertion"),             // legacy
    CFSTR("NoDisplaySleepAssertion"),          // legacy
    CFSTR("PreventDiskIdle"),                  // disk sleep prevention
    CFSTR("ExternalMedia"),                    // external media assertion
    CFSTR("InternalPreventSleep"),             // internal
    CFSTR("InternalPreventDisplaySleep"),      // internal
    CFSTR("BackgroundTask"),                   // background task assertion
    CFSTR("ApplePushServiceTask"),             // push service
    CFSTR("UserIsActive"),                     // user activity simulation
    CFSTR("InteractivePushServiceTask"),       // interactive push
    CFSTR("DenySystemSleep"),                  // deny system sleep (private)
    CFSTR("NetworkClientActive"),              // network active
    CFSTR("AwakeOnReservePower"),              // reserve power
    CFSTR("PreventAutoPowerOff"),              // auto power off
};
static const int NUM_TYPES = sizeof(assertionTypes) / sizeof(assertionTypes[0]);

void enumerate_assertions(void) {
    printf("=== Enumerating IOPMAssertion Types ===\n\n");

    for (int i = 0; i < NUM_TYPES; i++) {
        IOPMAssertionID assertionID = 0;
        IOReturn ret = IOPMAssertionCreateWithName(
            assertionTypes[i],
            kIOPMAssertionLevelOn,
            CFSTR("SecurityResearchProbe"),
            &assertionID
        );

        char typeBuf[128];
        CFStringGetCString(assertionTypes[i], typeBuf, sizeof(typeBuf), kCFStringEncodingUTF8);

        if (ret == kIOReturnSuccess) {
            printf("[SUCCESS] %-40s  assertionID=%u\n", typeBuf, assertionID);
            // Release immediately
            IOPMAssertionRelease(assertionID);
        } else {
            printf("[FAILED]  %-40s  err=0x%x\n", typeBuf, ret);
        }
    }

    // Also check current system assertions
    printf("\n=== Current System Assertions ===\n");
    CFDictionaryRef assertions = NULL;
    IOReturn ret = IOPMCopyAssertionsStatus(&assertions);
    if (ret == kIOReturnSuccess && assertions) {
        CFIndex count = CFDictionaryGetCount(assertions);
        const void *keys[count], *values[count];
        CFDictionaryGetKeysAndValues(assertions, keys, values);
        for (CFIndex i = 0; i < count; i++) {
            char keyBuf[128];
            CFStringGetCString((CFStringRef)keys[i], keyBuf, sizeof(keyBuf), kCFStringEncodingUTF8);
            int level = 0;
            CFNumberGetValue((CFNumberRef)values[i], kCFNumberIntType, &level);
            printf("  %-45s level=%d\n", keyBuf, level);
        }
        CFRelease(assertions);
    }

    // Detailed assertion info
    printf("\n=== Detailed Active Assertions ===\n");
    CFDictionaryRef detailedInfo = NULL;
    ret = IOPMCopyAssertionsByProcess(&detailedInfo);
    if (ret == kIOReturnSuccess && detailedInfo) {
        CFIndex count = CFDictionaryGetCount(detailedInfo);
        const void *keys[count], *values[count];
        CFDictionaryGetKeysAndValues(detailedInfo, keys, values);
        int totalAssertions = 0;
        for (CFIndex i = 0; i < count; i++) {
            int pid = 0;
            CFNumberGetValue((CFNumberRef)keys[i], kCFNumberIntType, &pid);
            CFArrayRef arr = (CFArrayRef)values[i];
            CFIndex arrCount = CFArrayGetCount(arr);
            if (arrCount > 0) {
                totalAssertions += arrCount;
                printf("  PID %5d: %ld assertions\n", pid, arrCount);
                for (CFIndex j = 0; j < arrCount && j < 3; j++) {
                    CFDictionaryRef a = CFArrayGetValueAtIndex(arr, j);
                    CFStringRef type = CFDictionaryGetValue(a, CFSTR("AssertType"));
                    CFStringRef name = CFDictionaryGetValue(a, CFSTR("AssertName"));
                    if (type && name) {
                        char tBuf[64], nBuf[128];
                        CFStringGetCString(type, tBuf, sizeof(tBuf), kCFStringEncodingUTF8);
                        CFStringGetCString(name, nBuf, sizeof(nBuf), kCFStringEncodingUTF8);
                        printf("    -> %-35s  \"%s\"\n", tBuf, nBuf);
                    }
                }
                if (arrCount > 3) printf("    ... +%ld more\n", arrCount - 3);
            }
        }
        printf("  Total active assertions: %d\n", totalAssertions);
        CFRelease(detailedInfo);
    }
}

void hold_assertions(int seconds) {
    printf("=== Holding Sleep Prevention Assertions for %ds ===\n\n", seconds);

    signal(SIGINT, sighandler);
    signal(SIGTERM, sighandler);

    // Create the three most impactful assertions
    struct {
        CFStringRef type;
        const char *desc;
        IOPMAssertionID id;
        IOReturn ret;
    } holds[] = {
        { CFSTR("PreventUserIdleSystemSleep"), "Prevent idle system sleep", 0, 0 },
        { CFSTR("PreventUserIdleDisplaySleep"), "Prevent idle display sleep", 0, 0 },
        { CFSTR("UserIsActive"), "Simulate user activity", 0, 0 },
        { CFSTR("PreventSystemSleep"), "Prevent system sleep (root?)", 0, 0 },
        { CFSTR("BackgroundTask"), "Background task", 0, 0 },
        { CFSTR("DenySystemSleep"), "Deny system sleep (private)", 0, 0 },
    };
    int numHolds = sizeof(holds) / sizeof(holds[0]);

    int created = 0;
    for (int i = 0; i < numHolds; i++) {
        holds[i].ret = IOPMAssertionCreateWithName(
            holds[i].type,
            kIOPMAssertionLevelOn,
            CFSTR("SecurityResearch-SleepPrevention"),
            &holds[i].id
        );
        char tBuf[64];
        CFStringGetCString(holds[i].type, tBuf, sizeof(tBuf), kCFStringEncodingUTF8);
        if (holds[i].ret == kIOReturnSuccess) {
            printf("[HELD] %-40s id=%u\n", tBuf, holds[i].id);
            created++;
        } else {
            printf("[FAIL] %-40s err=0x%x\n", tBuf, holds[i].ret);
        }
    }

    printf("\n%d assertions held. System should not sleep.\n", created);
    printf("Monitoring assertion status...\n\n");

    // Monitor — check if system honors assertions
    time_t start = time(NULL);
    while (g_running && (time(NULL) - start) < seconds) {
        // Check thermal state
        NSProcessInfo *pi = [NSProcessInfo processInfo];
        printf("[%3lds] thermalState=%ld, lowPower=%d, pid=%d\n",
               time(NULL) - start,
               (long)pi.thermalState,
               pi.isLowPowerModeEnabled,
               getpid());
        sleep(5);
    }

    // Release all
    printf("\nReleasing assertions...\n");
    for (int i = 0; i < numHolds; i++) {
        if (holds[i].ret == kIOReturnSuccess) {
            IOPMAssertionRelease(holds[i].id);
            char tBuf[64];
            CFStringGetCString(holds[i].type, tBuf, sizeof(tBuf), kCFStringEncodingUTF8);
            printf("[RELEASED] %s\n", tBuf);
        }
    }
}

void test_limits(void) {
    printf("=== Testing Assertion Limits ===\n\n");

    // Test how many assertions can be created
    IOPMAssertionID ids[10001];
    int count = 0;
    IOReturn ret;

    printf("Creating PreventUserIdleDisplaySleep assertions...\n");
    for (int i = 0; i < 10001; i++) {
        char name[64];
        snprintf(name, sizeof(name), "LimitTest-%d", i);
        CFStringRef cfName = CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8);
        ret = IOPMAssertionCreateWithName(
            CFSTR("PreventUserIdleDisplaySleep"),
            kIOPMAssertionLevelOn,
            cfName,
            &ids[i]
        );
        CFRelease(cfName);
        if (ret != kIOReturnSuccess) {
            printf("  LIMIT HIT at %d assertions (err=0x%x)\n", i, ret);
            break;
        }
        count = i + 1;
        if (count % 1000 == 0) printf("  %d created...\n", count);
    }
    printf("  Total created: %d\n", count);

    // Release all
    printf("Releasing %d assertions...\n", count);
    for (int i = 0; i < count; i++) {
        IOPMAssertionRelease(ids[i]);
    }
    printf("Released.\n");

    // Test assertion properties — can we set timeout, can we modify?
    printf("\n=== Testing Assertion Properties ===\n");
    IOPMAssertionID testID = 0;
    ret = IOPMAssertionCreateWithName(
        CFSTR("PreventUserIdleDisplaySleep"),
        kIOPMAssertionLevelOn,
        CFSTR("PropertyTest"),
        &testID
    );
    if (ret == kIOReturnSuccess) {
        // Try to set properties
        CFNumberRef timeout = NULL;
        int val = 0;
        timeout = CFNumberCreate(NULL, kCFNumberIntType, &val);

        // Set timeout to 0 (infinite)
        ret = IOPMAssertionSetProperty(testID, CFSTR("AssertTimeoutInterval"), timeout);
        printf("  SetProperty(TimeoutInterval=0): 0x%x\n", ret);

        // Set human-readable reason
        ret = IOPMAssertionSetProperty(testID, CFSTR("AssertionHumanReadableReason"), CFSTR("test"));
        printf("  SetProperty(HumanReadableReason): 0x%x\n", ret);

        // Try to change level
        int levelOff = kIOPMAssertionLevelOff;
        CFNumberRef offNum = CFNumberCreate(NULL, kCFNumberIntType, &levelOff);
        ret = IOPMAssertionSetProperty(testID, CFSTR("AssertLevel"), offNum);
        printf("  SetProperty(Level=Off): 0x%x\n", ret);
        CFRelease(offNum);

        // Set it back on
        int levelOn = kIOPMAssertionLevelOn;
        CFNumberRef onNum = CFNumberCreate(NULL, kCFNumberIntType, &levelOn);
        ret = IOPMAssertionSetProperty(testID, CFSTR("AssertLevel"), onNum);
        printf("  SetProperty(Level=On): 0x%x\n", ret);
        CFRelease(onNum);

        CFRelease(timeout);
        IOPMAssertionRelease(testID);
    }

    // Test: do assertions survive across process with declared activity?
    printf("\n=== Process Activity Assertion ===\n");
    id activity = [[NSProcessInfo processInfo] beginActivityWithOptions:
        (NSActivityUserInitiated | NSActivityIdleSystemSleepDisabled | NSActivityIdleDisplaySleepDisabled)
        reason:@"SecurityResearch"];
    printf("  NSProcessInfo activity: %s\n", activity ? "CREATED" : "FAILED");
    if (activity) {
        [[NSProcessInfo processInfo] endActivity:activity];
        printf("  Activity ended.\n");
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        if (argc > 1 && strcmp(argv[1], "--enumerate") == 0) {
            enumerate_assertions();
        } else if (argc > 1 && strcmp(argv[1], "--hold") == 0) {
            int secs = 30;
            if (argc > 2) secs = atoi(argv[2]);
            hold_assertions(secs);
        } else if (argc > 1 && strcmp(argv[1], "--limits") == 0) {
            test_limits();
        } else {
            printf("IOPMAssertion Sleep Prevention Probe\n");
            printf("Usage:\n");
            printf("  %s --enumerate   List all assertion types and current system state\n", argv[0]);
            printf("  %s --hold [SEC]  Hold sleep prevention assertions for SEC seconds (default 30)\n", argv[0]);
            printf("  %s --limits      Test assertion creation limits\n", argv[0]);

            // Default: run enumerate
            printf("\n--- Running enumerate mode ---\n\n");
            enumerate_assertions();
        }
    }
    return 0;
}
