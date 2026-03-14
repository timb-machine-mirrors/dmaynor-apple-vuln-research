// ============================================================================
// DAL Plugin Load Test
// Triggers camera enumeration via multiple APIs to test if legacy DAL plugins
// are loaded from ~/Library/CoreMediaIO/Plug-Ins/DAL/ on macOS 26.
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

static void checkMarkerFile(const char *label) {
    struct stat st;
    if (stat("/tmp/.dal_plugin_probe_result", &st) == 0 && st.st_size > 0) {
        printf("  [!!!] PLUGIN LOADED — marker file exists (%lld bytes)\n", st.st_size);
        FILE *f = fopen("/tmp/.dal_plugin_probe_result", "r");
        if (f) {
            char buf[1024];
            while (fgets(buf, sizeof(buf), f)) {
                printf("    %s", buf);
            }
            fclose(f);
        }
    } else {
        printf("  [%s] No marker file — plugin NOT loaded by %s\n",
               label, label);
    }
}

// Test 1: AVCaptureDevice enumeration (high-level)
static void testAVFoundationEnumeration(void) {
    printf("=== Test 1: AVFoundation Camera Enumeration ===\n");

    AVCaptureDeviceDiscoverySession *session = [AVCaptureDeviceDiscoverySession
        discoverySessionWithDeviceTypes:@[
            AVCaptureDeviceTypeBuiltInWideAngleCamera,
            AVCaptureDeviceTypeExternal
        ]
        mediaType:AVMediaTypeVideo
        position:AVCaptureDevicePositionUnspecified];

    printf("  Devices found: %lu\n", (unsigned long)session.devices.count);
    for (AVCaptureDevice *dev in session.devices) {
        printf("    - %s (type: %s)\n",
               [[dev localizedName] UTF8String],
               [[dev deviceType] UTF8String]);
    }

    checkMarkerFile("AVFoundation");
}

// Test 2: CMIO Hardware direct enumeration (low-level)
static void testCMIOHardwareEnumeration(void) {
    printf("\n=== Test 2: CMIO Hardware Direct Enumeration ===\n");

    // Get all devices via CMIOObjectGetPropertyData
    CMIOObjectPropertyAddress addr = {
        .mSelector = kCMIOHardwarePropertyDevices,
        .mScope = kCMIOObjectPropertyScopeGlobal,
        .mElement = kCMIOObjectPropertyElementMain
    };

    UInt32 dataSize = 0;
    OSStatus err = CMIOObjectGetPropertyDataSize(
        kCMIOObjectSystemObject, &addr, 0, NULL, &dataSize);

    if (err == 0) {
        UInt32 deviceCount = dataSize / sizeof(CMIODeviceID);
        printf("  CMIO devices: %u\n", deviceCount);

        CMIODeviceID *devices = malloc(dataSize);
        UInt32 dataUsed = 0;
        err = CMIOObjectGetPropertyData(
            kCMIOObjectSystemObject, &addr, 0, NULL, dataSize, &dataUsed, devices);

        if (err == 0) {
            for (UInt32 i = 0; i < deviceCount; i++) {
                // Get device name
                CMIOObjectPropertyAddress nameAddr = {
                    .mSelector = kCMIOObjectPropertyName,
                    .mScope = kCMIOObjectPropertyScopeGlobal,
                    .mElement = kCMIOObjectPropertyElementMain
                };

                CFStringRef name = NULL;
                UInt32 nameSize = sizeof(name);
                CMIOObjectGetPropertyData(devices[i], &nameAddr, 0, NULL,
                                         nameSize, &nameSize, &name);

                printf("    [%u] ID=%u name=%s\n", i, devices[i],
                       name ? [(__bridge NSString *)name UTF8String] : "(unknown)");
                if (name) CFRelease(name);
            }
        }
        free(devices);
    } else {
        printf("  CMIO enumeration error: %d\n", err);
    }

    checkMarkerFile("CMIO");
}

// Test 3: Enable CMIO DAL plugins explicitly
static void testCMIODALAssistants(void) {
    printf("\n=== Test 3: Enable CMIO DAL Assistants (allowDAL) ===\n");

    // Some versions of macOS require this property to be set before DAL plugins are loaded
    CMIOObjectPropertyAddress allowAddr = {
        .mSelector = 'dall', // kCMIOHardwarePropertyAllowScreenCaptureDevices equivalent
        .mScope = kCMIOObjectPropertyScopeGlobal,
        .mElement = kCMIOObjectPropertyElementMain
    };

    UInt32 allow = 1;
    OSStatus err = CMIOObjectSetPropertyData(
        kCMIOObjectSystemObject, &allowAddr, 0, NULL, sizeof(allow), &allow);
    printf("  Set 'dall' property: err=%d\n", err);

    // Also try the documented approach
    CMIOObjectPropertyAddress allowDAL = {
        .mSelector = 'dalA', // alternate
        .mScope = kCMIOObjectPropertyScopeGlobal,
        .mElement = kCMIOObjectPropertyElementMain
    };
    err = CMIOObjectSetPropertyData(
        kCMIOObjectSystemObject, &allowDAL, 0, NULL, sizeof(allow), &allow);
    printf("  Set 'dalA' property: err=%d\n", err);

    // Now re-enumerate
    testCMIOHardwareEnumeration();
}

// Test 4: Check if CMIO scans the user DAL directory via fs_usage-style monitoring
static void testDirectPluginLoading(void) {
    printf("\n=== Test 4: Direct CFPlugIn Load Test ===\n");

    NSString *pluginPath = [NSHomeDirectory() stringByAppendingPathComponent:
        @"Library/CoreMediaIO/Plug-Ins/DAL/ResearchProbeDAL.plugin"];

    BOOL exists = [[NSFileManager defaultManager] fileExistsAtPath:pluginPath];
    printf("  Plugin at: %s\n", [pluginPath UTF8String]);
    printf("  Exists: %s\n", exists ? "YES" : "NO");

    if (!exists) {
        printf("  [-] Plugin not found, skipping\n");
        return;
    }

    // Try to load it directly via CFPlugIn
    NSURL *pluginURL = [NSURL fileURLWithPath:pluginPath];
    CFPlugInRef plugin = CFPlugInCreate(kCFAllocatorDefault, (__bridge CFURLRef)pluginURL);

    if (plugin) {
        printf("  [+] CFPlugInCreate succeeded!\n");

        // Check factories
        CFArrayRef factories = CFPlugInFindFactoriesForPlugInTypeInPlugIn(
            CFUUIDCreateFromString(NULL, CFSTR("757D0974-A498-11D8-9B3C-000A95AF9C6A")),
            plugin);

        if (factories) {
            printf("  Factories: %ld\n", CFArrayGetCount(factories));
            for (CFIndex i = 0; i < CFArrayGetCount(factories); i++) {
                CFUUIDRef factoryID = (CFUUIDRef)CFArrayGetValueAtIndex(factories, i);
                CFStringRef str = CFUUIDCreateString(NULL, factoryID);
                printf("    [%ld] %s\n", i,
                       [(__bridge NSString *)str UTF8String]);
                CFRelease(str);
            }
            CFRelease(factories);
        } else {
            printf("  No factories found for CMIO plugin type\n");
        }

        // Try to instantiate
        void *instance = CFPlugInInstanceCreate(kCFAllocatorDefault,
            CFUUIDCreateFromString(NULL, CFSTR("A1B2C3D4-E5F6-7890-ABCD-EF1234567890")),
            CFUUIDCreateFromString(NULL, CFSTR("757D0974-A498-11D8-9B3C-000A95AF9C6A")));

        printf("  Instance: %p\n", instance);
        checkMarkerFile("CFPlugIn");

        CFRelease(plugin);
    } else {
        printf("  [-] CFPlugInCreate failed\n");
        // Check if code signing blocks it
        printf("\n  [*] Checking code signing...\n");
        NSTask *task = [[NSTask alloc] init];
        task.executableURL = [NSURL fileURLWithPath:@"/usr/bin/codesign"];
        task.arguments = @[@"-dvvv", pluginPath];
        NSPipe *pipe = [NSPipe pipe];
        task.standardOutput = pipe;
        task.standardError = pipe;
        @try {
            [task launch];
            [task waitUntilExit];
            NSData *data = [[pipe fileHandleForReading] readDataToEndOfFile];
            NSString *output = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
            printf("  %s\n", [output UTF8String]);
        } @catch (NSException *e) {
            printf("  codesign error: %s\n", [[e reason] UTF8String]);
        }
    }
}

// Test 5: Check loaded dylibs for CMIO DAL evidence
static void testLoadedImages(void) {
    printf("\n=== Test 5: Loaded CMIO Images ===\n");

    for (uint32_t i = 0; i < _dyld_image_count(); i++) {
        const char *name = _dyld_get_image_name(i);
        if (name && (strstr(name, "CoreMediaIO") || strstr(name, "CMIO") ||
                     strstr(name, "DAL") || strstr(name, "dal_"))) {
            printf("  %s\n", name);
        }
    }
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("DAL Plugin Load Test — Phase 22.1\n");
        printf("Plugin: ~/Library/CoreMediaIO/Plug-Ins/DAL/ResearchProbeDAL.plugin\n");
        printf("Marker: /tmp/.dal_plugin_probe_result\n\n");

        // Clear any existing marker
        remove("/tmp/.dal_plugin_probe_result");

        testAVFoundationEnumeration();
        testCMIOHardwareEnumeration();
        testCMIODALAssistants();
        testDirectPluginLoading();
        testLoadedImages();

        printf("\n=== Final Check ===\n");
        checkMarkerFile("Final");
    }
    return 0;
}
