// isp_probe.m — ISP & Camera UserClient unprivileged access probe
// Tests which ISP/camera IOKit services are accessible without entitlements
// Build: clang -framework Foundation -framework IOKit -framework CoreMediaIO -framework AVFoundation -fobjc-arc -o isp_probe isp_probe.m

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <AVFoundation/AVFoundation.h>
#import <objc/runtime.h>
#import <mach/mach.h>
#import <dlfcn.h>

#pragma mark - IOKit ISP UserClient Probing

static void probe_isp_iokit(void) {
    printf("=== ISP IOKit Service Probing ===\n");

    // Services to probe
    const char *services[] = {
        "AppleH16CamIn",
        "AppleH13CamIn",
        "AppleH16CamInUserClient",
        "AppleH13CamInUserClient",
        "AppleISPDevice",
        "AppleT8110DART",
        "IODARTClient",
        "IODARTMapperClient",
    };

    for (int i = 0; i < 8; i++) {
        CFMutableDictionaryRef match = IOServiceMatching(services[i]);
        if (!match) {
            printf("  %s: no matching dict\n", services[i]);
            continue;
        }

        io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
        if (!svc) {
            printf("  %s: no matching service found\n", services[i]);
            continue;
        }

        printf("  %s: service FOUND (handle=%u)\n", services[i], svc);

        // Try opening UserClient with different types
        for (uint32_t type = 0; type < 8; type++) {
            io_connect_t conn = 0;
            kern_return_t kr = IOServiceOpen(svc, mach_task_self(), type, &conn);
            if (kr == KERN_SUCCESS) {
                printf("    type %u: OPEN SUCCESS (conn=%u)\n", type, conn);

                // Probe selectors 0-15
                for (uint32_t sel = 0; sel < 16; sel++) {
                    uint64_t output[4] = {0};
                    uint32_t outputCnt = 4;
                    kr = IOConnectCallScalarMethod(conn, sel, NULL, 0, output, &outputCnt);
                    const char *errName = "?";
                    if (kr == 0) errName = "SUCCESS";
                    else if (kr == 0xe00002bc) errName = "BadArg";
                    else if (kr == 0xe00002c1) errName = "NotPriv";
                    else if (kr == 0xe00002c7) errName = "ExclAccess";
                    else if (kr == 0xe00002be) errName = "Unsupported";
                    else if (kr == 0xe00002cd) errName = "NotReady";

                    if (kr == KERN_SUCCESS || (kr != 0xe00002be && kr != 0xe00002c1 && kr != 0xe00002cd)) {
                        printf("      sel %u: 0x%x (%s)", sel, kr, errName);
                        if (kr == KERN_SUCCESS && outputCnt > 0) {
                            printf(" out=[");
                            for (uint32_t j = 0; j < outputCnt; j++) {
                                printf("%llu%s", output[j], j < outputCnt-1 ? "," : "");
                            }
                            printf("]");
                        }
                        printf("\n");
                    }
                }
                IOServiceClose(conn);
            } else {
                const char *errName = "unknown";
                if (kr == 0xe00002c1) errName = "NotPrivileged";
                else if (kr == 0xe00002c7) errName = "ExclusiveAccess";
                else if (kr == 0xe00002be) errName = "Unsupported";
                else if (kr == 0xe00002c2) errName = "Error";
                if (type == 0) {
                    printf("    type %u: 0x%x (%s)\n", type, kr, errName);
                }
            }
        }
        IOObjectRelease(svc);
    }
    printf("\n");
}

#pragma mark - DART ISP Probing

static void probe_dart_isp(void) {
    printf("=== DART-ISP Probing ===\n");

    // Find all DART services
    CFMutableDictionaryRef match = IOServiceMatching("AppleT8110DART");
    io_iterator_t iter;
    kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);

    if (kr != KERN_SUCCESS) {
        printf("  No DART services found\n\n");
        return;
    }

    io_service_t svc;
    int count = 0;
    while ((svc = IOIteratorNext(iter))) {
        io_name_t name;
        IORegistryEntryGetName(svc, name);

        // Check if ISP-related
        CFTypeRef dartId = IORegistryEntryCreateCFProperty(svc, CFSTR("DART-ID"), kCFAllocatorDefault, 0);
        if (dartId) {
            int32_t id = 0;
            CFNumberGetValue(dartId, kCFNumberSInt32Type, &id);
            // DART ID 0x13 = ISP
            if (id == 0x13 || id == 19) {
                printf("  DART-ISP found: %s (DART-ID=%d)\n", name, id);

                // Try opening UserClient
                io_connect_t conn = 0;
                kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
                printf("    IOServiceOpen(type=0): 0x%x (%s)\n", kr,
                       kr == 0 ? "SUCCESS" : kr == 0xe00002c1 ? "NotPriv" : "error");
                if (kr == KERN_SUCCESS) IOServiceClose(conn);
            }
            CFRelease(dartId);
        }

        count++;
        IOObjectRelease(svc);
    }
    IOObjectRelease(iter);
    printf("  Total DARTs found: %d\n\n", count);
}

#pragma mark - Camera Framework Probing

static void probe_camera_framework(void) {
    printf("=== AVFoundation Camera Probing ===\n");

    // Enumerate camera devices via AVFoundation
    NSArray *devices = [AVCaptureDevice devicesWithMediaType:AVMediaTypeVideo];
    printf("  Video capture devices: %lu\n", (unsigned long)[devices count]);

    for (AVCaptureDevice *device in devices) {
        printf("    Device: %s\n", [[device localizedName] UTF8String]);
        printf("    uniqueID: %s\n", [[device uniqueID] UTF8String]);
        printf("    modelID: %s\n", [[device modelID] UTF8String]);
        printf("    manufacturer: %s\n", [[device manufacturer] UTF8String]);
        printf("    position: %ld\n", (long)[device position]);
        printf("    connected: %s\n", [device isConnected] ? "YES" : "NO");

        // Check formats
        NSArray *formats = [device formats];
        printf("    formats: %lu\n", (unsigned long)[formats count]);

        // Check if we can capture without TCC
        printf("    suspended: %s\n", [device isSuspended] ? "YES" : "NO");
    }

    // Also check default device
    AVCaptureDevice *defaultDev = [AVCaptureDevice defaultDeviceWithMediaType:AVMediaTypeVideo];
    if (defaultDev) {
        printf("  Default video device: %s (%s)\n",
               [[defaultDev localizedName] UTF8String],
               [[defaultDev uniqueID] UTF8String]);
    } else {
        printf("  Default video device: nil (no TCC or no camera)\n");
    }

    // Audio devices for comparison
    NSArray *audioDevices = [AVCaptureDevice devicesWithMediaType:AVMediaTypeAudio];
    printf("  Audio capture devices: %lu\n", (unsigned long)[audioDevices count]);

    printf("\n");
}

#pragma mark - CMIOExtension Probing

static void probe_cmio(void) {
    printf("=== CoreMediaIO (CMIO) Extension Probing ===\n");

    // Try to discover CMIO extensions
    void *handle = dlopen("/System/Library/Frameworks/CoreMediaIO.framework/CoreMediaIO", RTLD_NOW);
    if (!handle) {
        printf("  CoreMediaIO framework: NOT loaded\n\n");
        return;
    }
    printf("  CoreMediaIO framework: loaded\n");

    // Check CMIOExtension classes
    Class extProviderCls = NSClassFromString(@"CMIOExtensionProvider");
    if (extProviderCls) {
        printf("  CMIOExtensionProvider: available\n");
        unsigned int methodCount = 0;
        Method *methods = class_copyMethodList(extProviderCls, &methodCount);
        printf("    methods: %u\n", methodCount);
        // List interesting methods
        for (unsigned int i = 0; i < methodCount; i++) {
            const char *name = sel_getName(method_getName(methods[i]));
            if (strstr(name, "device") || strstr(name, "stream") ||
                strstr(name, "client") || strstr(name, "connect")) {
                printf("    %s\n", name);
            }
        }
        free(methods);
    }

    Class extDeviceCls = NSClassFromString(@"CMIOExtensionDevice");
    if (extDeviceCls) {
        printf("  CMIOExtensionDevice: available\n");
    }

    Class extStreamCls = NSClassFromString(@"CMIOExtensionStream");
    if (extStreamCls) {
        printf("  CMIOExtensionStream: available\n");
    }

    printf("\n");
}

#pragma mark - Camera Property Enumeration

static void probe_camera_properties(void) {
    printf("=== Camera Property Enumeration via IORegistry ===\n");

    // Read ISP properties from IORegistry
    CFMutableDictionaryRef match = IOServiceMatching("AppleH16CamIn");
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);

    if (!svc) {
        printf("  AppleH16CamIn: NOT found\n\n");
        return;
    }

    printf("  AppleH16CamIn: FOUND\n");

    // Read interesting properties
    const char *propNames[] = {
        "FrontCameraModuleSerialNumString",
        "FrontCameraExpected",
        "FrontCameraActive",
        "FrontCameraStreaming",
        "ISPFirmwareVersion",
        "FrontIRStructuredLightProjectorSerialNumString",
        "FCClValidationStatus",
        "CmPMValidationStatus",
        "IOExclaveProxy",
    };

    for (int i = 0; i < 9; i++) {
        CFTypeRef val = IORegistryEntryCreateCFProperty(svc,
            CFStringCreateWithCString(NULL, propNames[i], kCFStringEncodingUTF8),
            kCFAllocatorDefault, 0);
        if (val) {
            if (CFGetTypeID(val) == CFStringGetTypeID()) {
                char buf[256];
                CFStringGetCString(val, buf, sizeof(buf), kCFStringEncodingUTF8);
                printf("  %s = %s\n", propNames[i], buf);
            } else if (CFGetTypeID(val) == CFBooleanGetTypeID()) {
                printf("  %s = %s\n", propNames[i],
                       CFBooleanGetValue(val) ? "true" : "false");
            } else if (CFGetTypeID(val) == CFNumberGetTypeID()) {
                int64_t num;
                CFNumberGetValue(val, kCFNumberSInt64Type, &num);
                printf("  %s = %lld\n", propNames[i], num);
            } else {
                CFStringRef desc = CFCopyDescription(val);
                char buf[512];
                CFStringGetCString(desc, buf, sizeof(buf), kCFStringEncodingUTF8);
                printf("  %s = %s\n", propNames[i], buf);
                CFRelease(desc);
            }
            CFRelease(val);
        } else {
            printf("  %s = NOT present\n", propNames[i]);
        }
    }

    // Get full property dictionary
    CFMutableDictionaryRef props = NULL;
    kern_return_t kr = IORegistryEntryCreateCFProperties(svc, &props, kCFAllocatorDefault, 0);
    if (kr == KERN_SUCCESS && props) {
        CFIndex count = CFDictionaryGetCount(props);
        printf("  Total properties: %ld\n", (long)count);

        // List all keys
        const void **keys = malloc(count * sizeof(void *));
        CFDictionaryGetKeysAndValues(props, keys, NULL);
        for (CFIndex j = 0; j < count; j++) {
            char keyBuf[256];
            CFStringGetCString(keys[j], keyBuf, sizeof(keyBuf), kCFStringEncodingUTF8);
            // Only print if it looks like an info disclosure
            if (strstr(keyBuf, "Serial") || strstr(keyBuf, "Version") ||
                strstr(keyBuf, "Firmware") || strstr(keyBuf, "Model") ||
                strstr(keyBuf, "Status") || strstr(keyBuf, "Active") ||
                strstr(keyBuf, "Validation") || strstr(keyBuf, "Debug") ||
                strstr(keyBuf, "Error") || strstr(keyBuf, "Count")) {
                printf("    [INFO] %s\n", keyBuf);
            }
        }
        free(keys);
        CFRelease(props);
    }

    IOObjectRelease(svc);
    printf("\n");
}

#pragma mark - ISP IOReport Channels

static void probe_isp_ioreport(void) {
    printf("=== ISP IOReport Channels ===\n");

    // Find IOReport channels on ISP
    CFMutableDictionaryRef match = IOServiceMatching("AppleH16CamIn");
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
    if (!svc) {
        printf("  AppleH16CamIn not found\n\n");
        return;
    }

    CFTypeRef channels = IORegistryEntryCreateCFProperty(svc, CFSTR("IOReportLegendPublic"), kCFAllocatorDefault, 0);
    if (channels && CFGetTypeID(channels) == CFArrayGetTypeID()) {
        CFIndex count = CFArrayGetCount(channels);
        printf("  IOReport public channels: %ld\n", (long)count);
        for (CFIndex i = 0; i < MIN(count, 15); i++) {
            CFDictionaryRef ch = CFArrayGetValueAtIndex(channels, i);
            if (ch && CFGetTypeID(ch) == CFDictionaryGetTypeID()) {
                CFStringRef groupName = CFDictionaryGetValue(ch, CFSTR("IOReportGroupName"));
                if (groupName) {
                    char buf[128];
                    CFStringGetCString(groupName, buf, sizeof(buf), kCFStringEncodingUTF8);
                    printf("    [%ld] group: %s\n", (long)i, buf);
                }
            }
        }
        if (count > 15) printf("    ... and %ld more\n", (long)(count - 15));
        CFRelease(channels);
    } else {
        printf("  No IOReport channels found\n");
    }

    IOObjectRelease(svc);
    printf("\n");
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("ISP & Camera Attack Surface Probe\n");
        printf("===================================\n");
        printf("PID: %d, UID: %d, EUID: %d\n\n", getpid(), getuid(), geteuid());

        probe_isp_iokit();
        probe_dart_isp();
        probe_camera_properties();
        probe_isp_ioreport();
        probe_camera_framework();
        probe_cmio();

        printf("=== Done ===\n");
    }
    return 0;
}
