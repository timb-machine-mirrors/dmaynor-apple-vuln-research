// ============================================================================
// DAL Plugin Registration Test
// Tests if a legacy DAL plugin can be registered with CMIO's
// registerassistantservice on macOS 26, even though auto-scanning is removed.
//
// Key finding from dal_deep_test: dlopen loads the plugin successfully,
// factory function callable, but CFPlugIn/NSBundle fail on library validation.
// CMIO registerassistantservice is running.
//
// Phase 22.1 — Legacy DAL Camera Plugin Injection
// ============================================================================

#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>
#import <CoreMediaIO/CMIOHardware.h>
#include <dlfcn.h>
#include <stdio.h>
#include <sys/stat.h>
#include <mach-o/dyld.h>
#include <objc/runtime.h>
#include <CoreMediaIO/CMIOHardwarePlugIn.h>

// Test 1: After setting kCMIOHardwarePropertyAllowScreenCaptureDevices,
// re-enumerate to see if DAL plugins from ~/Library path are loaded
static void testAllowScreenCaptureAndEnumerate(void) {
    printf("=== Test 1: Allow Screen Capture + Re-enumerate ===\n");

    // First, set the property
    CMIOObjectPropertyAddress addr = {
        .mSelector = 'yes ', // kCMIOHardwarePropertyAllowScreenCaptureDevices
        .mScope = kCMIOObjectPropertyScopeGlobal,
        .mElement = kCMIOObjectPropertyElementMain
    };

    UInt32 allow = 1;
    OSStatus err = CMIOObjectSetPropertyData(
        kCMIOObjectSystemObject, &addr, 0, NULL, sizeof(allow), &allow);
    printf("  Set allowScreenCapture: err=%d\n", err);

    // Small delay for CMIO to process
    usleep(500000);

    // Now enumerate ALL CMIO devices
    CMIOObjectPropertyAddress devAddr = {
        .mSelector = kCMIOHardwarePropertyDevices,
        .mScope = kCMIOObjectPropertyScopeGlobal,
        .mElement = kCMIOObjectPropertyElementMain
    };

    UInt32 dataSize = 0;
    err = CMIOObjectGetPropertyDataSize(kCMIOObjectSystemObject, &devAddr, 0, NULL, &dataSize);
    UInt32 deviceCount = dataSize / sizeof(CMIODeviceID);
    printf("  Devices after allow: %u\n", deviceCount);

    if (deviceCount > 0) {
        CMIODeviceID *devices = malloc(dataSize);
        UInt32 dataUsed = 0;
        CMIOObjectGetPropertyData(kCMIOObjectSystemObject, &devAddr,
                                   0, NULL, dataSize, &dataUsed, devices);
        for (UInt32 i = 0; i < deviceCount; i++) {
            CMIOObjectPropertyAddress nameAddr = {
                .mSelector = kCMIOObjectPropertyName,
                .mScope = kCMIOObjectPropertyScopeGlobal,
                .mElement = kCMIOObjectPropertyElementMain
            };
            CFStringRef name = NULL;
            UInt32 nameSize = sizeof(name);
            CMIOObjectGetPropertyData(devices[i], &nameAddr, 0, NULL,
                                       nameSize, &nameSize, &name);
            printf("    [%u] %s\n", devices[i],
                   name ? [(__bridge NSString *)name UTF8String] : "(null)");
            if (name) CFRelease(name);
        }
        free(devices);
    }
}

// Test 2: Check registerassistantservice XPC connectivity
static void testRegisterAssistantService(void) {
    printf("\n=== Test 2: CMIO Register Assistant Service XPC ===\n");

    // Try connecting to the register assistant service
    NSString *serviceName = @"com.apple.cmio.registerassistantservice";
    NSXPCConnection *conn = [[NSXPCConnection alloc]
        initWithMachServiceName:serviceName options:0];

    if (conn) {
        printf("  XPC connection created to: %s\n", [serviceName UTF8String]);

        // Set a generic interface — we'll see what happens
        conn.remoteObjectInterface = [NSXPCInterface interfaceWithProtocol:@protocol(NSObject)];

        __block BOOL connected = NO;
        __block BOOL interrupted = NO;
        __block BOOL invalidated = NO;

        conn.interruptionHandler = ^{
            interrupted = YES;
            printf("  [!] Connection INTERRUPTED\n");
        };

        conn.invalidationHandler = ^{
            invalidated = YES;
            printf("  [!] Connection INVALIDATED\n");
        };

        [conn resume];
        printf("  Connection resumed\n");

        // Try a basic call
        id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
            printf("  Proxy error: %s (code %ld)\n",
                   [[error localizedDescription] UTF8String], (long)error.code);
        }];

        printf("  Proxy: %p\n", proxy);

        // Wait a bit for connection state
        usleep(500000);

        printf("  Interrupted: %s\n", interrupted ? "YES" : "no");
        printf("  Invalidated: %s\n", invalidated ? "YES" : "no");

        [conn invalidate];
    } else {
        printf("  [-] Could not create XPC connection\n");
    }

    // Also check com.apple.cmio.LaunchCMIOUserExtensionsAgent
    NSString *extAgentService = @"com.apple.cmio.LaunchCMIOUserExtensionsAgent";
    NSXPCConnection *conn2 = [[NSXPCConnection alloc]
        initWithMachServiceName:extAgentService options:0];
    if (conn2) {
        printf("\n  XPC to %s:\n", [extAgentService UTF8String]);
        __block BOOL interrupted2 = NO;
        conn2.remoteObjectInterface = [NSXPCInterface interfaceWithProtocol:@protocol(NSObject)];
        conn2.interruptionHandler = ^{ interrupted2 = YES; };
        [conn2 resume];
        usleep(500000);
        printf("    Interrupted: %s\n", interrupted2 ? "YES" : "no");
        [conn2 invalidate];
    }
}

// Test 3: Check /System/Library/CoreMediaIO for plugin infrastructure
static void testSystemCMIOInfra(void) {
    printf("\n=== Test 3: CMIO System Infrastructure ===\n");

    NSFileManager *fm = [NSFileManager defaultManager];

    NSArray *paths = @[
        @"/System/Library/CoreMediaIO/",
        @"/System/Library/Frameworks/CoreMediaIO.framework/Versions/A/Resources/",
        @"/Library/CoreMediaIO/Plug-Ins/DAL/",
        @"/Library/CoreMediaIO/Plug-Ins/FCP-DAL/",
    ];

    for (NSString *path in paths) {
        BOOL isDir = NO;
        if ([fm fileExistsAtPath:path isDirectory:&isDir] && isDir) {
            NSArray *contents = [fm contentsOfDirectoryAtPath:path error:nil];
            printf("  %s (%lu items)\n", [path UTF8String], (unsigned long)contents.count);
            for (NSString *item in contents) {
                printf("    %s\n", [item UTF8String]);
            }
        } else {
            printf("  %s — NOT FOUND\n", [path UTF8String]);
        }
    }
}

// Test 4: Look at CMIO framework for DAL plugin loading code
static void testCMIOFrameworkAnalysis(void) {
    printf("\n=== Test 4: CMIO Framework DAL Analysis ===\n");

    // Check for CMIO private API symbols related to DAL
    void *cmio = dlopen("/System/Library/Frameworks/CoreMediaIO.framework/CoreMediaIO", RTLD_NOW);
    if (!cmio) return;

    const char *dalSymbols[] = {
        // DAL plugin management
        "CMIODALPlugInCreate",
        "CMIODALPlugInDestroy",
        "CMIOHALPlugin_Create",
        "CMIOHALPlugin_Destroy",
        "CMIOHALPlugin_ObjectCreate",
        "CMIO_Unit_Create",
        // Plugin discovery
        "CMIOHardwareUnload",
        "CMIOHardwareStartUp",
        // HAL system
        "CMIOHALSystemObject",
        "CMIOHALSystem_Create",
        "CMIOObjectCreate",
        "CMIOObjectsPublishedAndDied",
        // Device management
        "CMIODeviceCreate",
        "CMIOStreamCreate",
        NULL
    };

    int found = 0;
    for (int i = 0; dalSymbols[i]; i++) {
        void *sym = dlsym(cmio, dalSymbols[i]);
        if (sym) {
            printf("  [+] %s: %p\n", dalSymbols[i], sym);
            found++;
        }
    }
    printf("  Found %d DAL-related symbols\n", found);

    // Also check class names via ObjC runtime
    printf("\n  CMIO ObjC Classes:\n");
    unsigned int classCount = 0;
    Class *classes = objc_copyClassList(&classCount);
    int cmioCount = 0;
    for (unsigned int i = 0; i < classCount; i++) {
        const char *name = class_getName(classes[i]);
        if (name && (strstr(name, "CMIO") || strstr(name, "DAL"))) {
            printf("    %s\n", name);
            cmioCount++;
        }
    }
    free(classes);
    printf("  Total CMIO/DAL classes: %d\n", cmioCount);

    dlclose(cmio);
}

// Test 5: Test if we can register via CMIOObjectCreate (if it exists)
static void testObjectCreation(void) {
    printf("\n=== Test 5: Direct Device Object Creation ===\n");

    // Try CMIOObjectsPublishedAndDied — this is how DAL plugins register devices
    void *cmio = dlopen("/System/Library/Frameworks/CoreMediaIO.framework/CoreMediaIO", RTLD_NOW);
    if (!cmio) return;

    typedef OSStatus (*CMIOObjectsPublishedAndDiedFunc)(
        CMIOObjectID owningObject,
        UInt32 numberPublishedCMIOObjects,
        const CMIOObjectID *publishedCMIOObjects,
        UInt32 numberDeadCMIOObjects,
        const CMIOObjectID *deadCMIOObjects);

    CMIOObjectsPublishedAndDiedFunc pubDied = dlsym(cmio, "CMIOObjectsPublishedAndDied");
    if (pubDied) {
        printf("  [+] CMIOObjectsPublishedAndDied found at %p\n", (void *)pubDied);
        printf("  This is the mechanism DAL plugins use to register devices.\n");
        printf("  NOT calling it to avoid potential issues.\n");
    } else {
        printf("  CMIOObjectsPublishedAndDied: not found\n");
    }

    // Check for CMIOObjectCreate
    typedef OSStatus (*CMIOObjectCreateFunc)(
        CMIOHardwarePlugInRef plugin,
        CMIOObjectID owningObject,
        CMIOClassID classID,
        CMIOObjectID *objectID);

    CMIOObjectCreateFunc objCreate = dlsym(cmio, "CMIOObjectCreate");
    if (objCreate) {
        printf("  [+] CMIOObjectCreate found at %p\n", (void *)objCreate);
    } else {
        printf("  CMIOObjectCreate: not found\n");
    }

    dlclose(cmio);
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("DAL Plugin Registration Test — Phase 22.1\n\n");

        remove("/tmp/.dal_plugin_probe_result");

        testAllowScreenCaptureAndEnumerate();
        testRegisterAssistantService();
        testSystemCMIOInfra();
        testCMIOFrameworkAnalysis();
        testObjectCreation();

        printf("\n=== Final Summary ===\n");
        struct stat st;
        if (stat("/tmp/.dal_plugin_probe_result", &st) == 0 && st.st_size > 0) {
            printf("  [!!!] PLUGIN WAS LOADED\n");
        } else {
            printf("  Plugin NOT loaded via CMIO registration paths\n");
        }
    }
    return 0;
}
