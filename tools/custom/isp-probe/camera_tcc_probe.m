// camera_tcc_probe.m — Test camera access without TCC authorization
// Build: clang -framework Foundation -framework AVFoundation -framework CoreMediaIO -fobjc-arc -o camera_tcc_probe camera_tcc_probe.m

#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>
#import <objc/runtime.h>
#import <objc/message.h>

#pragma mark - TCC Camera Status

static void check_tcc_status(void) {
    printf("=== TCC Camera Authorization Status ===\n");

    AVAuthorizationStatus status = [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeVideo];
    const char *statusNames[] = {"NotDetermined", "Restricted", "Denied", "Authorized"};
    printf("  Camera TCC status: %d (%s)\n", (int)status, statusNames[(int)status]);

    AVAuthorizationStatus audioStatus = [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio];
    printf("  Audio TCC status: %d (%s)\n", (int)audioStatus, statusNames[(int)audioStatus]);

    printf("\n");
}

#pragma mark - Device Discovery without TCC

static void probe_device_discovery(void) {
    printf("=== AVCaptureDeviceDiscoverySession (No TCC) ===\n");

    // Try to discover devices without TCC authorization
    AVCaptureDeviceDiscoverySession *session = [AVCaptureDeviceDiscoverySession
        discoverySessionWithDeviceTypes:@[
            AVCaptureDeviceTypeBuiltInWideAngleCamera,
            AVCaptureDeviceTypeExternalUnknown
        ]
        mediaType:AVMediaTypeVideo
        position:AVCaptureDevicePositionUnspecified];

    NSArray *devices = session.devices;
    printf("  Discovered devices: %lu\n", (unsigned long)[devices count]);

    for (AVCaptureDevice *dev in devices) {
        printf("  Device: %s\n", [[dev localizedName] UTF8String]);
        printf("    uniqueID: %s\n", [[dev uniqueID] UTF8String]);
        printf("    modelID: %s\n", [[dev modelID] UTF8String]);
        printf("    manufacturer: %s\n", [[dev manufacturer] UTF8String]);
        printf("    connected: %s\n", [dev isConnected] ? "YES" : "NO");
        printf("    suspended: %s\n", [dev isSuspended] ? "YES" : "NO");
        printf("    inUseByAnotherApplication: %s\n",
               [dev isInUseByAnotherApplication] ? "YES" : "NO");

        // Formats available without TCC?
        NSArray *formats = [dev formats];
        printf("    formats: %lu\n", (unsigned long)[formats count]);
        for (AVCaptureDeviceFormat *fmt in formats) {
            CMFormatDescriptionRef desc = [fmt formatDescription];
            CMVideoDimensions dims = CMVideoFormatDescriptionGetDimensions(desc);
            FourCharCode mediaSubType = CMFormatDescriptionGetMediaSubType(desc);
            char subTypeStr[5] = {0};
            subTypeStr[0] = (mediaSubType >> 24) & 0xFF;
            subTypeStr[1] = (mediaSubType >> 16) & 0xFF;
            subTypeStr[2] = (mediaSubType >> 8) & 0xFF;
            subTypeStr[3] = mediaSubType & 0xFF;
            printf("      %dx%d '%s'\n", dims.width, dims.height, subTypeStr);
        }

        // Check for private properties
        SEL transportTypeSel = NSSelectorFromString(@"transportType");
        if ([dev respondsToSelector:transportTypeSel]) {
            int32_t tt = ((int32_t(*)(id, SEL))objc_msgSend)(dev, transportTypeSel);
            printf("    transportType: 0x%x\n", tt);
        }
    }

    printf("\n");
}

#pragma mark - Capture Session Test (Without TCC)

static void test_capture_without_tcc(void) {
    printf("=== Capture Session Test (Without TCC) ===\n");

    AVCaptureDevice *device = [AVCaptureDevice defaultDeviceWithMediaType:AVMediaTypeVideo];
    if (!device) {
        printf("  No default video device (TCC blocked?)\n\n");
        return;
    }

    printf("  Default device: %s\n", [[device localizedName] UTF8String]);

    // Try to create input
    NSError *error = nil;
    AVCaptureDeviceInput *input = [AVCaptureDeviceInput deviceInputWithDevice:device error:&error];
    if (!input) {
        printf("  Input creation FAILED: %s\n", [[error localizedDescription] UTF8String]);
        printf("  Error code: %ld, domain: %s\n",
               (long)error.code, [[error domain] UTF8String]);
        printf("\n");
        return;
    }

    printf("  Input created successfully\n");

    // Try to create session
    AVCaptureSession *session = [[AVCaptureSession alloc] init];
    if ([session canAddInput:input]) {
        printf("  Can add input: YES\n");
        [session addInput:input];

        // Try starting
        @try {
            [session startRunning];
            printf("  Session started: %s\n", [session isRunning] ? "YES" : "NO");
            if ([session isRunning]) {
                printf("  *** CAMERA CAPTURE WITHOUT TCC! ***\n");
                [session stopRunning];
            }
        } @catch (NSException *e) {
            printf("  Start EXCEPTION: %s\n", [[e reason] UTF8String]);
        }
    } else {
        printf("  Can add input: NO\n");
    }

    printf("\n");
}

#pragma mark - Private Camera Properties

static void probe_private_camera_props(void) {
    printf("=== Private Camera Properties ===\n");

    AVCaptureDevice *device = [AVCaptureDevice defaultDeviceWithMediaType:AVMediaTypeVideo];
    if (!device) {
        printf("  No device\n\n");
        return;
    }

    // Check all properties
    unsigned int propCount = 0;
    objc_property_t *props = class_copyPropertyList([AVCaptureDevice class], &propCount);
    printf("  Total AVCaptureDevice properties: %u\n", propCount);

    int infoLeaks = 0;
    for (unsigned int i = 0; i < propCount; i++) {
        const char *name = property_getName(props[i]);
        // Look for interesting properties
        if (strstr(name, "serial") || strstr(name, "Serial") ||
            strstr(name, "firmware") || strstr(name, "Firmware") ||
            strstr(name, "model") || strstr(name, "Model") ||
            strstr(name, "version") || strstr(name, "Version") ||
            strstr(name, "vendor") || strstr(name, "Vendor") ||
            strstr(name, "hardware") || strstr(name, "Hardware") ||
            strstr(name, "calibration") || strstr(name, "Calibration") ||
            strstr(name, "sensor") || strstr(name, "Sensor") ||
            strstr(name, "lens") || strstr(name, "Lens") ||
            strstr(name, "aperture") || strstr(name, "Aperture")) {
            @try {
                id value = [device valueForKey:[NSString stringWithUTF8String:name]];
                if (value) {
                    NSString *desc = [value description];
                    if ([desc length] > 100) desc = [desc substringToIndex:100];
                    printf("  [LEAK] %s = %s\n", name, [desc UTF8String]);
                    infoLeaks++;
                }
            } @catch (NSException *e) {
                // skip
            }
        }
    }
    free(props);
    printf("  Info leak properties found: %d\n\n", infoLeaks);
}

#pragma mark - Camera Extension Discovery

static void probe_camera_extensions(void) {
    printf("=== Camera Extension Discovery ===\n");

    // Check for CMIOExtensionDeviceSource
    Class devSourceCls = NSClassFromString(@"CMIOExtensionDeviceSource");
    printf("  CMIOExtensionDeviceSource: %s\n", devSourceCls ? "available" : "NOT available");

    // Check CMIOExtension-related notification names
    // CMIOExtensionPropertyDeviceModel, etc.
    NSArray *notifNames = @[
        @"CMIOExtensionProviderDidAddDevice",
        @"CMIOExtensionProviderDidRemoveDevice",
        @"CMIOExtensionStreamDidOutputSampleBuffer",
    ];

    for (NSString *name in notifNames) {
        printf("  Notification: %s\n", [name UTF8String]);
    }

    // Try to register as a camera extension observer
    // This could allow intercepting camera frames
    SEL observeSel = NSSelectorFromString(@"addObserver:forKeyPath:options:context:");
    printf("  KVO observation: available on CMIOExtensionProvider\n");

    printf("\n");
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("Camera TCC & ISP Probe\n");
        printf("======================\n");
        printf("PID: %d, UID: %d, EUID: %d\n\n", getpid(), getuid(), geteuid());

        check_tcc_status();
        probe_device_discovery();
        probe_private_camera_props();
        test_capture_without_tcc();
        probe_camera_extensions();

        printf("=== Done ===\n");
    }
    return 0;
}
