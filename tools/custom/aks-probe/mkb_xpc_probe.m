// mkb_xpc_probe.m — Probe MobileKeyBag framework from unprivileged process
// Authorized security research on MacBook Neo (A18 Pro)
// Tests which MKB functions work without entitlements

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <sys/time.h>

// MKB function typedefs (all return CFDictionaryRef or int32_t)
typedef int32_t (*MKBGetDeviceLockState_t)(void);
typedef CFDictionaryRef (*MKBGetDeviceLockStateInfo_t)(void);
typedef int32_t (*MKBDeviceFormattedForContentProtection_t)(void);
typedef int32_t (*MKBDeviceSupportsContentProtection_t)(void);
typedef int32_t (*MKBDeviceUnlockedSinceBoot_t)(void);
typedef int32_t (*MKBUserUnlockedSinceBoot_t)(void);
typedef int32_t (*MKBScreenLockEnabled_t)(void);
typedef CFDictionaryRef (*MKBGetDeviceConfigurations_t)(void);
typedef int32_t (*MKBGetDeviceLockStateIndirect_t)(void);
typedef int32_t (*MKBKeyBagKeyStashSupport_t)(void);
typedef int32_t (*MKBKeyBagMementoIsSupported_t)(void);
typedef int32_t (*MKBKeyBagMementoGetBlobState_t)(void);
typedef int32_t (*MKBDeviceGetGracePeriod_t)(void);
typedef CFDictionaryRef (*MKBGetPolicyStatus_t)(void);

// MKB functions that take args
typedef int32_t (*MKBLockDevice_t)(void);
typedef int32_t (*MKBLockDeviceNow_t)(void);
typedef int32_t (*MKBSetLogFunction_t)(void *);
typedef int32_t (*MKBDeviceObliterateClassDKey_t)(void);
typedef int32_t (*MKBSeshatDebug_t)(void);

static double now_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MobileKeyBag XPC Probe ===\n");
        printf("PID: %d, UID: %d\n\n", getpid(), getuid());

        void *mkb = dlopen("/System/Library/PrivateFrameworks/MobileKeyBag.framework/MobileKeyBag", RTLD_NOW);
        if (!mkb) {
            printf("[FATAL] Cannot load MobileKeyBag.framework\n");
            return 1;
        }

        // === Information Query Functions ===
        printf("=== Information Query Functions (no args) ===\n\n");

        #define TEST_FUNC_INT(name) do { \
            name##_t func = (name##_t)dlsym(mkb, #name); \
            if (func) { \
                double t0 = now_ms(); \
                int32_t r = func(); \
                double t1 = now_ms(); \
                printf("  %-45s = %d (%.1fms)\n", #name, r, t1-t0); \
            } else { \
                printf("  %-45s = NOT FOUND\n", #name); \
            } \
        } while(0)

        TEST_FUNC_INT(MKBGetDeviceLockState);
        TEST_FUNC_INT(MKBDeviceFormattedForContentProtection);
        TEST_FUNC_INT(MKBDeviceSupportsContentProtection);
        TEST_FUNC_INT(MKBDeviceUnlockedSinceBoot);
        TEST_FUNC_INT(MKBUserUnlockedSinceBoot);
        TEST_FUNC_INT(MKBScreenLockEnabled);
        TEST_FUNC_INT(MKBGetDeviceLockStateIndirect);
        TEST_FUNC_INT(MKBKeyBagKeyStashSupport);
        TEST_FUNC_INT(MKBKeyBagMementoIsSupported);
        TEST_FUNC_INT(MKBKeyBagMementoGetBlobState);
        TEST_FUNC_INT(MKBDeviceGetGracePeriod);

        // Functions returning CFDictionaryRef (may be out-param pattern)
        printf("\n=== Functions returning CFDictionary ===\n\n");

        // Try as direct return first, then as out-param if crash
        // MKBGetDeviceLockStateInfo likely takes CFDictionaryRef* out param
        typedef int32_t (*MKBGetDeviceLockStateInfoV2_t)(CFDictionaryRef *info);
        MKBGetDeviceLockStateInfoV2_t lockInfoFuncV2 = (MKBGetDeviceLockStateInfoV2_t)dlsym(mkb, "MKBGetDeviceLockStateInfo");
        if (lockInfoFuncV2) {
            CFDictionaryRef info = NULL;
            double t0 = now_ms();
            int32_t r = lockInfoFuncV2(&info);
            double t1 = now_ms();
            printf("  MKBGetDeviceLockStateInfo: ret=%d (%.1fms)\n", r, t1-t0);
            if (info) {
                NSString *desc = [(__bridge NSDictionary *)info description];
                printf("    %s\n", [desc UTF8String]);
                CFRelease(info);
            }
        }

        typedef int32_t (*MKBGetDeviceConfigurationsV2_t)(CFDictionaryRef *config);
        MKBGetDeviceConfigurationsV2_t configFuncV2 = (MKBGetDeviceConfigurationsV2_t)dlsym(mkb, "MKBGetDeviceConfigurations");
        if (configFuncV2) {
            CFDictionaryRef config = NULL;
            double t0 = now_ms();
            int32_t r = configFuncV2(&config);
            double t1 = now_ms();
            printf("\n  MKBGetDeviceConfigurations: ret=%d (%.1fms)\n", r, t1-t0);
            if (config) {
                NSString *desc = [(__bridge NSDictionary *)config description];
                printf("    %s\n", [desc UTF8String]);
                CFRelease(config);
            }
        }

        typedef int32_t (*MKBGetPolicyStatusV2_t)(CFDictionaryRef *policy);
        MKBGetPolicyStatusV2_t policyFuncV2 = (MKBGetPolicyStatusV2_t)dlsym(mkb, "MKBGetPolicyStatus");
        if (policyFuncV2) {
            CFDictionaryRef policy = NULL;
            double t0 = now_ms();
            int32_t r = policyFuncV2(&policy);
            double t1 = now_ms();
            printf("\n  MKBGetPolicyStatus: ret=%d (%.1fms)\n", r, t1-t0);
            if (policy) {
                NSString *desc = [(__bridge NSDictionary *)policy description];
                printf("    %s\n", [desc UTF8String]);
                CFRelease(policy);
            }
        }

        // === Sensitive Functions (expect failure) ===
        printf("\n=== Sensitive Functions (expect access denied) ===\n\n");

        // MKBSeshatDebug — mysterious debug function
        MKBSeshatDebug_t seshatFunc = (MKBSeshatDebug_t)dlsym(mkb, "MKBSeshatDebug");
        if (seshatFunc) {
            double t0 = now_ms();
            int32_t r = seshatFunc();
            double t1 = now_ms();
            printf("  MKBSeshatDebug                              = %d (%.1fms)\n", r, t1-t0);
        }

        // MKBDeviceObliterateClassDKey — dangerous: destroys class D encryption key
        // DO NOT CALL — just verify symbol exists
        void *oblitFunc = dlsym(mkb, "MKBDeviceObliterateClassDKey");
        printf("  MKBDeviceObliterateClassDKey                = %s (NOT CALLED - destructive)\n",
               oblitFunc ? "FOUND" : "NOT FOUND");

        // MKBLockDevice / MKBLockDeviceNow — would lock the screen
        // DO NOT CALL in autonomous mode
        void *lockFunc = dlsym(mkb, "MKBLockDevice");
        void *lockNowFunc = dlsym(mkb, "MKBLockDeviceNow");
        printf("  MKBLockDevice                               = %s (NOT CALLED)\n",
               lockFunc ? "FOUND" : "NOT FOUND");
        printf("  MKBLockDeviceNow                            = %s (NOT CALLED)\n",
               lockNowFunc ? "FOUND" : "NOT FOUND");

        // === XPC Connection Tests ===
        printf("\n=== XPC Service Connection Tests ===\n\n");

        NSArray *services = @[
            @"com.apple.mobile.keybagd.xpc",
            @"com.apple.mobile.keybagd.mach",
            @"com.apple.applekeystored",
            @"com.apple.applekeystored.notification",
        ];

        for (NSString *svc in services) {
            @try {
                NSXPCConnection *conn = [[NSXPCConnection alloc]
                    initWithMachServiceName:svc options:0];
                conn.remoteObjectInterface = [NSXPCInterface interfaceWithProtocol:@protocol(NSObject)];

                __block NSString *status = @"timeout";
                dispatch_semaphore_t sem = dispatch_semaphore_create(0);

                conn.interruptionHandler = ^{
                    status = @"interrupted (accepted then dropped)";
                    dispatch_semaphore_signal(sem);
                };
                conn.invalidationHandler = ^{
                    dispatch_semaphore_signal(sem);
                };

                [conn resume];
                // Don't call proxy methods — just see if connection stays alive
                dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC));
                [conn invalidate];

                printf("  %-45s %s\n", [svc UTF8String], [status UTF8String]);
            } @catch (NSException *e) {
                printf("  %-45s EXCEPTION: %s\n", [svc UTF8String], [[e reason] UTF8String]);
            }
        }

        // === AKS Handle Test ===
        printf("\n=== AKS Handle Test ===\n\n");
        typedef int32_t (*MKBKeyBagGetAKSHandle_t)(int32_t *handle);
        MKBKeyBagGetAKSHandle_t aksHandleFunc = (MKBKeyBagGetAKSHandle_t)dlsym(mkb, "MKBKeyBagGetAKSHandle");
        if (aksHandleFunc) {
            int32_t handle = -1;
            int32_t r = aksHandleFunc(&handle);
            printf("  MKBKeyBagGetAKSHandle: ret=%d handle=%d\n", r, handle);
        }

        // === Events Registration Test ===
        printf("\n=== Events Registration ===\n\n");
        typedef int32_t (*MKBEventsRegister_t)(void *callback, void *context);
        MKBEventsRegister_t eventsFunc = (MKBEventsRegister_t)dlsym(mkb, "MKBEventsRegister");
        if (eventsFunc) {
            // Don't actually register — just confirm symbol exists
            printf("  MKBEventsRegister: FOUND (not calling — would register callback)\n");
        }

        // === Notification Tokens ===
        printf("\n=== Notification Tokens ===\n\n");
        const char *tokenNames[] = {
            "kMobileKeyBagLockStatusNotification",
            "kMobileKeyBagLockStatusNotifyToken",
            "kMobileKeyBagPasscodeThresholdNotifyToken",
            "kMobileKeyBagUserChangedNotificationToken",
            "kMobileKeyBagUserStartedNotificationToken",
            "kUMForegroundUserChangedNotificationToken",
            NULL
        };
        for (int i = 0; tokenNames[i]; i++) {
            CFStringRef *tokenPtr = (CFStringRef *)dlsym(mkb, tokenNames[i]);
            if (tokenPtr && *tokenPtr) {
                printf("  %-50s = %s\n", tokenNames[i],
                       CFStringGetCStringPtr(*tokenPtr, kCFStringEncodingUTF8) ?: "(non-ASCII)");
            } else {
                printf("  %-50s = NOT FOUND\n", tokenNames[i]);
            }
        }

        printf("\n=== Probe complete ===\n");
    }
    return 0;
}
