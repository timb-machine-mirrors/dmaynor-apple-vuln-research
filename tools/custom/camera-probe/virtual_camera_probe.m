// ============================================================================
// Virtual Camera Injection Probe via CMIOExtensionProvider
// Tests whether an unprivileged process can create a virtual camera that
// appears alongside physical cameras without TCC authorization.
//
// Phase 18.3 — Virtual Camera Injection
// Target: macOS 26 Tahoe on MacBook Neo (A18 Pro)
// ============================================================================

#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>
#import <CoreMediaIO/CoreMediaIO.h>
#include <dlfcn.h>
#include <mach-o/dyld.h>

// --- Test 1: Enumerate existing cameras ---
static void enumerateExistingCameras(void) {
    printf("=== Test 1: Existing Camera Device Enumeration ===\n\n");

    // AVCaptureDevice discovery
    AVCaptureDeviceDiscoverySession *session = [AVCaptureDeviceDiscoverySession
        discoverySessionWithDeviceTypes:@[
            AVCaptureDeviceTypeBuiltInWideAngleCamera,
            AVCaptureDeviceTypeExternal
        ]
        mediaType:AVMediaTypeVideo
        position:AVCaptureDevicePositionUnspecified];

    NSArray<AVCaptureDevice *> *devices = session.devices;
    printf("  Found %lu camera device(s):\n", (unsigned long)devices.count);

    for (AVCaptureDevice *dev in devices) {
        printf("\n  Device: %s\n", [[dev localizedName] UTF8String]);
        printf("    UniqueID: %s\n", [[dev uniqueID] UTF8String]);
        printf("    ModelID: %s\n", [[dev modelID] UTF8String]);
        printf("    Manufacturer: %s\n", [[dev manufacturer] UTF8String]);
        printf("    Connected: %s\n", dev.connected ? "YES" : "NO");
        printf("    Position: %ld\n", (long)dev.position);

        // Check if virtual (not available on macOS, check via model ID)
        printf("    isExternal: %s\n",
               [dev.deviceType isEqualToString:AVCaptureDeviceTypeExternal] ? "YES" : "NO");

        // Formats
        NSArray *formats = dev.formats;
        printf("    Formats: %lu\n", (unsigned long)formats.count);
        for (int i = 0; i < MIN(3, (int)formats.count); i++) {
            AVCaptureDeviceFormat *fmt = formats[i];
            CMVideoFormatDescriptionRef desc = (CMVideoFormatDescriptionRef)fmt.formatDescription;
            CMVideoDimensions dims = CMVideoFormatDescriptionGetDimensions(desc);
            FourCharCode pixfmt = CMFormatDescriptionGetMediaSubType(desc);
            char fcc[5] = {0};
            fcc[0] = (pixfmt >> 24) & 0xFF;
            fcc[1] = (pixfmt >> 16) & 0xFF;
            fcc[2] = (pixfmt >> 8) & 0xFF;
            fcc[3] = pixfmt & 0xFF;
            printf("      [%d] %dx%d %s\n", i, dims.width, dims.height, fcc);
        }
    }

    // Also check IORegistry for camera info
    printf("\n  [*] Camera metadata from IORegistry (no TCC needed):\n");
    NSTask *task = [[NSTask alloc] init];
    task.executableURL = [NSURL fileURLWithPath:@"/usr/sbin/ioreg"];
    task.arguments = @[@"-l", @"-w", @"0", @"-r", @"-c", @"AppleH16CamIn"];
    NSPipe *pipe = [NSPipe pipe];
    task.standardOutput = pipe;
    task.standardError = [NSPipe pipe];
    @try {
        [task launch];
        [task waitUntilExit];
        NSData *data = [[pipe fileHandleForReading] readDataToEndOfFile];
        NSString *output = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];

        // Extract serial numbers and interesting properties
        for (NSString *line in [output componentsSeparatedByString:@"\n"]) {
            if ([line containsString:@"Serial"] || [line containsString:@"serial"] ||
                [line containsString:@"Model"] || [line containsString:@"model"] ||
                [line containsString:@"UniqueID"] || [line containsString:@"unique"]) {
                printf("    %s\n", [[line stringByTrimmingCharactersInSet:
                    [NSCharacterSet whitespaceCharacterSet]] UTF8String]);
            }
        }
    } @catch (NSException *e) {
        printf("    ioreg error: %s\n", [[e reason] UTF8String]);
    }
}

// --- Test 2: Check CMIOExtension framework availability ---
static void checkCMIOExtensionAvailability(void) {
    printf("=== Test 2: CMIOExtension Framework Analysis ===\n\n");

    // Check if CMIOExtension classes are available
    Class providerClass = NSClassFromString(@"CMIOExtensionProvider");
    Class deviceClass = NSClassFromString(@"CMIOExtensionDevice");
    Class streamClass = NSClassFromString(@"CMIOExtensionStream");
    Class providerPropClass = NSClassFromString(@"CMIOExtensionProviderProperties");
    Class devicePropClass = NSClassFromString(@"CMIOExtensionDeviceProperties");
    Class streamPropClass = NSClassFromString(@"CMIOExtensionStreamProperties");
    Class scheduleClass = NSClassFromString(@"CMIOExtensionScheduledOutput");
    Class clientClass = NSClassFromString(@"CMIOExtensionClient");

    printf("  CMIOExtensionProvider:          %s\n", providerClass ? "AVAILABLE" : "not found");
    printf("  CMIOExtensionDevice:            %s\n", deviceClass ? "AVAILABLE" : "not found");
    printf("  CMIOExtensionStream:            %s\n", streamClass ? "AVAILABLE" : "not found");
    printf("  CMIOExtensionProviderProperties: %s\n", providerPropClass ? "AVAILABLE" : "not found");
    printf("  CMIOExtensionDeviceProperties:  %s\n", devicePropClass ? "AVAILABLE" : "not found");
    printf("  CMIOExtensionStreamProperties:  %s\n", streamPropClass ? "AVAILABLE" : "not found");
    printf("  CMIOExtensionScheduledOutput:   %s\n", scheduleClass ? "AVAILABLE" : "not found");
    printf("  CMIOExtensionClient:            %s\n", clientClass ? "AVAILABLE" : "not found");

    // Check for CMIO plugin registration path
    printf("\n  [*] CMIO plugin paths:\n");
    NSArray *pluginPaths = @[
        @"/Library/CoreMediaIO/Plug-Ins/DAL/",
        @"/Library/CoreMediaIO/Plug-Ins/FCP-DAL/",
        [NSHomeDirectory() stringByAppendingPathComponent:@"Library/CoreMediaIO/Plug-Ins/DAL/"],
        @"/System/Library/CoreMediaIO/Plug-Ins/DAL/",
    ];

    NSFileManager *fm = [NSFileManager defaultManager];
    for (NSString *path in pluginPaths) {
        BOOL isDir = NO;
        BOOL exists = [fm fileExistsAtPath:path isDirectory:&isDir];
        BOOL writable = [fm isWritableFileAtPath:path];
        if (exists) {
            NSArray *contents = [fm contentsOfDirectoryAtPath:path error:nil];
            printf("    %-55s → %s %s [%lu plugins]\n", [path UTF8String],
                   isDir ? "DIR" : "FILE",
                   writable ? "WRITABLE" : "read-only",
                   (unsigned long)contents.count);
            for (NSString *item in contents) {
                printf("      - %s\n", [item UTF8String]);
            }
        } else {
            printf("    %-55s → NOT FOUND (writable: %s)\n", [path UTF8String],
                   [fm isWritableFileAtPath:[path stringByDeletingLastPathComponent]] ? "parent yes" : "parent no");
        }
    }

    // Check for system extensions (Camera Extension point)
    printf("\n  [*] System Extensions (Camera):\n");
    NSTask *sysextTask = [[NSTask alloc] init];
    sysextTask.executableURL = [NSURL fileURLWithPath:@"/usr/bin/systemextensionsctl"];
    sysextTask.arguments = @[@"list"];
    NSPipe *sysextPipe = [NSPipe pipe];
    sysextTask.standardOutput = sysextPipe;
    sysextTask.standardError = sysextPipe;
    @try {
        [sysextTask launch];
        [sysextTask waitUntilExit];
        NSData *data = [[sysextPipe fileHandleForReading] readDataToEndOfFile];
        NSString *output = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
        if ([output containsString:@"camera"] || [output containsString:@"Camera"] ||
            [output containsString:@"CMIO"] || [output containsString:@"cmio"]) {
            printf("    Camera extensions found:\n%s\n", [output UTF8String]);
        } else {
            printf("    No camera extensions installed\n");
            printf("    systemextensionsctl output: %s\n",
                   [output length] > 200 ?
                   [[[output substringToIndex:200] stringByAppendingString:@"..."] UTF8String] :
                   [output UTF8String]);
        }
    } @catch (NSException *e) {
        printf("    systemextensionsctl error: %s\n", [[e reason] UTF8String]);
    }
}

// --- Test 3: Try to register virtual camera via legacy CMIO DAL plugin path ---
static void testLegacyDALPluginRegistration(void) {
    printf("=== Test 3: Legacy CMIO DAL Plugin Registration ===\n\n");

    // The legacy path: ~/Library/CoreMediaIO/Plug-Ins/DAL/
    // This was the pre-SystemExtension way to create virtual cameras
    NSString *dalPath = [NSHomeDirectory() stringByAppendingPathComponent:
        @"Library/CoreMediaIO/Plug-Ins/DAL"];

    NSFileManager *fm = [NSFileManager defaultManager];

    // Try to create the directory
    NSError *err = nil;
    BOOL created = [fm createDirectoryAtPath:dalPath
                 withIntermediateDirectories:YES
                                  attributes:nil
                                       error:&err];
    printf("  DAL plugin directory: %s\n", [dalPath UTF8String]);
    printf("  Create: %s (err: %s)\n", created ? "SUCCESS" : "FAILED",
           err ? [[err localizedDescription] UTF8String] : "none");

    if (created || [fm fileExistsAtPath:dalPath]) {
        printf("  [+] DAL plugin directory is user-writable!\n");
        printf("  This path was used by OBS Virtual Camera, Snap Camera, etc.\n");
        printf("  macOS 26 may still load plugins from here at camera enumeration time.\n");
    }

    // Check if CMIO DAL plugins from this path are loaded
    printf("\n  [*] Checking loaded CMIO bundles...\n");
    // Use class-dump approach: check if any DAL classes are registered
    unsigned int classCount = 0;
    // We can check loaded images
    for (uint32_t i = 0; i < _dyld_image_count(); i++) {
        const char *imageName = _dyld_get_image_name(i);
        if (imageName && (strstr(imageName, "CoreMediaIO") || strstr(imageName, "CMIO") ||
                          strstr(imageName, "DAL"))) {
            printf("    Loaded: %s\n", imageName);
        }
    }
}

// --- Test 4: Test AVCaptureSession without TCC ---
static void testSessionWithoutTCC(void) {
    printf("=== Test 4: AVCaptureSession Behavior Without TCC ===\n\n");

    AVCaptureDeviceDiscoverySession *discovery = [AVCaptureDeviceDiscoverySession
        discoverySessionWithDeviceTypes:@[
            AVCaptureDeviceTypeBuiltInWideAngleCamera,
            AVCaptureDeviceTypeExternal
        ]
        mediaType:AVMediaTypeVideo
        position:AVCaptureDevicePositionUnspecified];

    if (discovery.devices.count == 0) {
        printf("  [-] No cameras found\n");
        return;
    }

    AVCaptureDevice *camera = discovery.devices.firstObject;
    printf("  Using: %s\n", [[camera localizedName] UTF8String]);

    // Try to create a session
    AVCaptureSession *session = [[AVCaptureSession alloc] init];

    NSError *err = nil;
    AVCaptureDeviceInput *input = [AVCaptureDeviceInput deviceInputWithDevice:camera error:&err];
    if (err) {
        printf("  Input creation: FAILED (%s)\n", [[err localizedDescription] UTF8String]);
        printf("  Error code: %ld domain: %s\n", (long)err.code, [err.domain UTF8String]);
        return;
    }

    if ([session canAddInput:input]) {
        [session addInput:input];
        printf("  Input added to session: YES\n");
    } else {
        printf("  canAddInput: NO\n");
        return;
    }

    // Start session
    [session startRunning];
    printf("  Session running: %s\n", session.isRunning ? "YES" : "NO");

    if (session.isRunning) {
        printf("  [!] Session started WITHOUT TCC prompt!\n");
        printf("  Note: Session runs but delivers 0 frames (TCC blocks data pipeline)\n");
    }

    // Brief run
    [NSThread sleepForTimeInterval:0.5];

    printf("  Session still running: %s\n", session.isRunning ? "YES" : "NO");

    [session stopRunning];
    printf("  Session stopped\n");
}

// --- Test 5: Check CMIOExtensionProvider registration requirements ---
static void testExtensionProviderRegistration(void) {
    printf("=== Test 5: CMIOExtensionProvider Registration Requirements ===\n\n");

    // CMIOExtensionProvider requires:
    // 1. A system extension (.systemextension bundle)
    // 2. com.apple.developer.system-extension.install entitlement
    // 3. Notarization
    // 4. User approval via Security & Privacy
    //
    // But the legacy DAL plugin path might still work!

    printf("  Registration methods for virtual cameras on macOS 26:\n\n");

    printf("  1. CMIOExtensionProvider (modern):\n");
    printf("     - Requires System Extension (.systemextension)\n");
    printf("     - Requires com.apple.developer.system-extension.install entitlement\n");
    printf("     - Requires notarization\n");
    printf("     - Requires user approval in System Preferences\n");
    printf("     - BLOCKED from unprivileged\n\n");

    printf("  2. Legacy CMIO DAL Plugin (deprecated):\n");
    printf("     - ~/Library/CoreMediaIO/Plug-Ins/DAL/ (user-writable)\n");
    printf("     - /Library/CoreMediaIO/Plug-Ins/DAL/ (root-only)\n");
    printf("     - May still be loaded by CMIO framework\n");
    printf("     - NO entitlement required\n");
    printf("     - NO notarization required\n");
    printf("     - Loaded at camera enumeration time\n\n");

    // Test: can we detect if the legacy path is still scanned?
    // Create a minimal marker file
    NSString *markerPath = [NSHomeDirectory() stringByAppendingPathComponent:
        @"Library/CoreMediaIO/Plug-Ins/DAL/.probe_marker"];
    NSFileManager *fm = [NSFileManager defaultManager];

    NSString *dalDir = [markerPath stringByDeletingLastPathComponent];
    [fm createDirectoryAtPath:dalDir withIntermediateDirectories:YES attributes:nil error:nil];
    [@"phase18.3-probe" writeToFile:markerPath atomically:YES encoding:NSUTF8StringEncoding error:nil];

    printf("  [*] Marker file created at: %s\n", [markerPath UTF8String]);

    // Check process open files for CMIO/DAL
    printf("\n  [*] Checking if CMIO scans DAL directories...\n");

    // Read /var/db/cmiodalassistants.plist if it exists
    NSString *assistantsPath = @"/Library/CoreMediaIO/Plug-Ins/DAL";
    if ([fm fileExistsAtPath:assistantsPath]) {
        NSArray *dals = [fm contentsOfDirectoryAtPath:assistantsPath error:nil];
        printf("  System DAL plugins: %lu\n", (unsigned long)dals.count);
        for (NSString *dal in dals) {
            printf("    - %s\n", [dal UTF8String]);
        }
    }

    // Clean up
    [fm removeItemAtPath:markerPath error:nil];
    printf("  [+] Marker cleaned up\n");

    // Check for any camera-related services
    printf("\n  [*] Camera-related Mach services:\n");
    NSTask *task = [[NSTask alloc] init];
    task.executableURL = [NSURL fileURLWithPath:@"/bin/launchctl"];
    task.arguments = @[@"list"];
    NSPipe *pipe = [NSPipe pipe];
    task.standardOutput = pipe;
    task.standardError = [NSPipe pipe];
    @try {
        [task launch];
        [task waitUntilExit];
        NSData *data = [[pipe fileHandleForReading] readDataToEndOfFile];
        NSString *output = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
        for (NSString *line in [output componentsSeparatedByString:@"\n"]) {
            if ([line containsString:@"camera"] || [line containsString:@"Camera"] ||
                [line containsString:@"CMIO"] || [line containsString:@"cmio"] ||
                [line containsString:@"capture"]) {
                printf("    %s\n", [[line stringByTrimmingCharactersInSet:
                    [NSCharacterSet whitespaceCharacterSet]] UTF8String]);
            }
        }
    } @catch (NSException *e) {
        printf("    error: %s\n", [[e reason] UTF8String]);
    }
}

static void usage(void) {
    printf("Usage: virtual_camera_probe <test>\n\n");
    printf("  cameras    — Enumerate existing camera devices\n");
    printf("  framework  — Check CMIOExtension framework availability\n");
    printf("  legacy     — Test legacy DAL plugin registration path\n");
    printf("  session    — Test AVCaptureSession without TCC\n");
    printf("  register   — Analyze registration requirements\n");
    printf("  all        — Run all tests\n");
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        if (argc < 2) { usage(); return 1; }
        NSString *cmd = [NSString stringWithUTF8String:argv[1]];

        if ([cmd isEqualToString:@"cameras"]) {
            enumerateExistingCameras();
        } else if ([cmd isEqualToString:@"framework"]) {
            checkCMIOExtensionAvailability();
        } else if ([cmd isEqualToString:@"legacy"]) {
            testLegacyDALPluginRegistration();
        } else if ([cmd isEqualToString:@"session"]) {
            testSessionWithoutTCC();
        } else if ([cmd isEqualToString:@"register"]) {
            testExtensionProviderRegistration();
        } else if ([cmd isEqualToString:@"all"]) {
            enumerateExistingCameras();
            printf("\n%s\n\n", "============================================================");
            checkCMIOExtensionAvailability();
            printf("\n%s\n\n", "============================================================");
            testLegacyDALPluginRegistration();
            printf("\n%s\n\n", "============================================================");
            testSessionWithoutTCC();
            printf("\n%s\n\n", "============================================================");
            testExtensionProviderRegistration();
        } else {
            usage();
        }
    }
    return 0;
}
