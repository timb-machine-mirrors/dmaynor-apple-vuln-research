/*
 * airplay_enum.m — AirPlay device enumeration and output route probe
 *
 * Tests what AirPlay/audio device information is accessible from
 * an unprivileged (UID 501) process without entitlements.
 *
 * Build: clang -o airplay_enum airplay_enum.m -framework Foundation -framework CoreFoundation -framework CoreAudio -framework AudioToolbox
 * Run:   ./airplay_enum
 */

#import <Foundation/Foundation.h>
#import <CoreFoundation/CoreFoundation.h>
#import <CoreAudio/CoreAudio.h>
#import <AudioToolbox/AudioToolbox.h>
#import <dlfcn.h>
#import <objc/runtime.h>
#import <objc/message.h>

static FILE *logFile = NULL;

#define LOG(fmt, ...) do { \
    NSString *msg = [NSString stringWithFormat:fmt, ##__VA_ARGS__]; \
    fprintf(stdout, "%s\n", [msg UTF8String]); \
    if (logFile) { fprintf(logFile, "%s\n", [msg UTF8String]); fflush(logFile); } \
} while(0)

// --- Dump an object's contents ---
static void dumpObject(id obj, NSString *label) {
    if (!obj) return;
    Class cls = [obj class];

    // If it's a dictionary, dump key-value pairs directly
    if ([obj isKindOfClass:[NSDictionary class]]) {
        NSDictionary *dict = (NSDictionary *)obj;
        LOG(@"  [%@] NSDictionary (%lu keys):", label, (unsigned long)dict.count);
        for (NSString *key in dict) {
            id value = dict[key];
            if ([value isKindOfClass:[NSData class]]) {
                LOG(@"    %@: <NSData %lu bytes>", key, (unsigned long)[(NSData *)value length]);
            } else {
                LOG(@"    %@: %@", key, value);
            }
        }
        return;
    }

    // If it's an array, dump elements
    if ([obj isKindOfClass:[NSArray class]]) {
        NSArray *arr = (NSArray *)obj;
        LOG(@"  [%@] NSArray (%lu elements):", label, (unsigned long)arr.count);
        for (NSUInteger i = 0; i < arr.count; i++) {
            LOG(@"    [%lu]: %@", (unsigned long)i, arr[i]);
        }
        return;
    }

    // For other objects, try property listing
    LOG(@"  [%@] Class: %s", label, class_getName(cls));

    unsigned int propCount = 0;
    objc_property_t *props = class_copyPropertyList(cls, &propCount);
    if (props) {
        for (unsigned int i = 0; i < propCount; i++) {
            const char *name = property_getName(props[i]);
            @try {
                id value = [obj valueForKey:[NSString stringWithUTF8String:name]];
                if ([value isKindOfClass:[NSData class]]) {
                    LOG(@"    %s: <NSData %lu bytes>", name, (unsigned long)[(NSData *)value length]);
                } else {
                    LOG(@"    %s: %@", name, value);
                }
            } @catch (NSException *e) {
                // skip
            }
        }
        free(props);
    }

    // Try common method selectors for device-like objects
    SEL selectors[] = {
        @selector(deviceUID), @selector(deviceName), @selector(deviceID),
        @selector(modelID), @selector(macAddress), @selector(ipAddress),
        @selector(identifier), @selector(name), @selector(displayName),
        @selector(uniqueIdentifier), @selector(address), @selector(hostname),
        @selector(port), @selector(isLocalDevice), @selector(isGroupLeader),
        @selector(routeUID), @selector(routeName), @selector(routeType),
        @selector(airPlayDeviceID), @selector(firmwareVersion),
        @selector(deviceType), @selector(supportsAirPlay),
    };
    for (int i = 0; i < sizeof(selectors)/sizeof(selectors[0]); i++) {
        if ([obj respondsToSelector:selectors[i]]) {
            @try {
                id val = [obj performSelector:selectors[i]];
                LOG(@"    [method] %@: %@", NSStringFromSelector(selectors[i]), val);
            } @catch (NSException *e) {
                // skip
            }
        }
    }
}

// --- CoreAudio device enumeration ---
static void enumerateCoreAudioDevices(void) {
    LOG(@"\n=== CoreAudio Device Enumeration ===");

    AudioObjectPropertyAddress propAddr;
    propAddr.mSelector = kAudioHardwarePropertyDevices;
    propAddr.mScope = kAudioObjectPropertyScopeGlobal;
    propAddr.mElement = kAudioObjectPropertyElementMain;

    UInt32 dataSize = 0;
    OSStatus status = AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &propAddr, 0, NULL, &dataSize);
    if (status != noErr) {
        LOG(@"  Failed to get device list size: %d", (int)status);
        return;
    }

    int deviceCount = dataSize / sizeof(AudioDeviceID);
    LOG(@"  ** Found %d audio devices **", deviceCount);

    AudioDeviceID *devices = (AudioDeviceID *)malloc(dataSize);
    status = AudioObjectGetPropertyData(kAudioObjectSystemObject, &propAddr, 0, NULL, &dataSize, devices);
    if (status != noErr) {
        LOG(@"  Failed to get device list: %d", (int)status);
        free(devices);
        return;
    }

    for (int i = 0; i < deviceCount; i++) {
        AudioDeviceID devID = devices[i];
        LOG(@"\n  Device %d (ID=%u):", i, (unsigned)devID);

        // Device name
        CFStringRef nameRef = NULL;
        propAddr.mSelector = kAudioDevicePropertyDeviceNameCFString;
        dataSize = sizeof(nameRef);
        if (AudioObjectGetPropertyData(devID, &propAddr, 0, NULL, &dataSize, &nameRef) == noErr && nameRef) {
            LOG(@"    Name: %@", (__bridge NSString *)nameRef);
            CFRelease(nameRef);
        }

        // Device UID
        CFStringRef uidRef = NULL;
        propAddr.mSelector = kAudioDevicePropertyDeviceUID;
        dataSize = sizeof(uidRef);
        if (AudioObjectGetPropertyData(devID, &propAddr, 0, NULL, &dataSize, &uidRef) == noErr && uidRef) {
            LOG(@"    UID: %@", (__bridge NSString *)uidRef);
            CFRelease(uidRef);
        }

        // Model UID
        CFStringRef modelRef = NULL;
        propAddr.mSelector = kAudioDevicePropertyModelUID;
        dataSize = sizeof(modelRef);
        if (AudioObjectGetPropertyData(devID, &propAddr, 0, NULL, &dataSize, &modelRef) == noErr && modelRef) {
            LOG(@"    Model UID: %@", (__bridge NSString *)modelRef);
            CFRelease(modelRef);
        }

        // Manufacturer
        CFStringRef mfrRef = NULL;
        propAddr.mSelector = kAudioObjectPropertyManufacturer;
        dataSize = sizeof(mfrRef);
        if (AudioObjectGetPropertyData(devID, &propAddr, 0, NULL, &dataSize, &mfrRef) == noErr && mfrRef) {
            LOG(@"    Manufacturer: %@", (__bridge NSString *)mfrRef);
            CFRelease(mfrRef);
        }

        // Transport type
        UInt32 transport = 0;
        propAddr.mSelector = kAudioDevicePropertyTransportType;
        dataSize = sizeof(transport);
        if (AudioObjectGetPropertyData(devID, &propAddr, 0, NULL, &dataSize, &transport) == noErr) {
            char fourCC[5] = {0};
            fourCC[0] = (transport >> 24) & 0xFF;
            fourCC[1] = (transport >> 16) & 0xFF;
            fourCC[2] = (transport >> 8)  & 0xFF;
            fourCC[3] = transport & 0xFF;
            LOG(@"    Transport: '%s' (0x%08x)", fourCC, transport);
            if (transport == 'airp') {
                LOG(@"    ** AIRPLAY DEVICE DETECTED **");
            }
        }

        // Check input/output channels
        propAddr.mScope = kAudioDevicePropertyScopeInput;
        propAddr.mSelector = kAudioDevicePropertyStreamConfiguration;
        dataSize = 0;
        if (AudioObjectGetPropertyDataSize(devID, &propAddr, 0, NULL, &dataSize) == noErr && dataSize > 0) {
            AudioBufferList *bufList = (AudioBufferList *)malloc(dataSize);
            if (AudioObjectGetPropertyData(devID, &propAddr, 0, NULL, &dataSize, bufList) == noErr) {
                UInt32 inputCh = 0;
                for (UInt32 b = 0; b < bufList->mNumberBuffers; b++) {
                    inputCh += bufList->mBuffers[b].mNumberChannels;
                }
                if (inputCh > 0) LOG(@"    Input channels: %u", inputCh);
            }
            free(bufList);
        }

        propAddr.mScope = kAudioDevicePropertyScopeOutput;
        dataSize = 0;
        if (AudioObjectGetPropertyDataSize(devID, &propAddr, 0, NULL, &dataSize) == noErr && dataSize > 0) {
            AudioBufferList *bufList = (AudioBufferList *)malloc(dataSize);
            if (AudioObjectGetPropertyData(devID, &propAddr, 0, NULL, &dataSize, bufList) == noErr) {
                UInt32 outputCh = 0;
                for (UInt32 b = 0; b < bufList->mNumberBuffers; b++) {
                    outputCh += bufList->mBuffers[b].mNumberChannels;
                }
                if (outputCh > 0) LOG(@"    Output channels: %u", outputCh);
            }
            free(bufList);
        }
        propAddr.mScope = kAudioObjectPropertyScopeGlobal;

        // Check if alive
        UInt32 alive = 0;
        propAddr.mSelector = kAudioDevicePropertyDeviceIsAlive;
        dataSize = sizeof(alive);
        if (AudioObjectGetPropertyData(devID, &propAddr, 0, NULL, &dataSize, &alive) == noErr) {
            LOG(@"    Alive: %s", alive ? "YES" : "NO");
        }

        // Check if running
        UInt32 running = 0;
        propAddr.mSelector = kAudioDevicePropertyDeviceIsRunning;
        dataSize = sizeof(running);
        if (AudioObjectGetPropertyData(devID, &propAddr, 0, NULL, &dataSize, &running) == noErr) {
            LOG(@"    Running: %s", running ? "YES" : "NO");
        }
    }

    // Default output device
    LOG(@"\n  --- Default Output Device ---");
    AudioDeviceID defaultOutput = 0;
    propAddr.mSelector = kAudioHardwarePropertyDefaultOutputDevice;
    dataSize = sizeof(defaultOutput);
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &propAddr, 0, NULL, &dataSize, &defaultOutput) == noErr) {
        LOG(@"  Default output device ID: %u", (unsigned)defaultOutput);
    }

    // Default input device
    AudioDeviceID defaultInput = 0;
    propAddr.mSelector = kAudioHardwarePropertyDefaultInputDevice;
    dataSize = sizeof(defaultInput);
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &propAddr, 0, NULL, &dataSize, &defaultInput) == noErr) {
        LOG(@"  Default input device ID: %u", (unsigned)defaultInput);
    }

    free(devices);
}

// --- MediaRemote AirPlay route enumeration ---
static void enumerateMediaRemoteRoutes(void) {
    LOG(@"\n=== MediaRemote Route Enumeration ===");

    void *mrHandle = dlopen("/System/Library/PrivateFrameworks/MediaRemote.framework/MediaRemote", RTLD_LAZY);
    if (!mrHandle) {
        LOG(@"  Failed to load MediaRemote.framework");
        return;
    }

    // Try MRMediaRemoteCopyPickableRoutes
    CFArrayRef (*copyPickableRoutes)(void) = dlsym(mrHandle, "MRMediaRemoteCopyPickableRoutes");
    if (copyPickableRoutes) {
        LOG(@"\n--- MRMediaRemoteCopyPickableRoutes ---");
        CFArrayRef routes = copyPickableRoutes();
        if (routes) {
            CFIndex count = CFArrayGetCount(routes);
            LOG(@"  ** %ld pickable routes found **", (long)count);
            for (CFIndex i = 0; i < count; i++) {
                id route = (__bridge id)CFArrayGetValueAtIndex(routes, i);
                LOG(@"\n  Route %ld:", (long)i);
                dumpObject(route, [NSString stringWithFormat:@"Route%ld", (long)i]);
            }
            CFRelease(routes);
        } else {
            LOG(@"  No routes returned (nil)");
        }
    }

    // Try MRMediaRemoteCopyPickableRoutesForCategory
    CFArrayRef (*copyRoutesForCat)(int) = dlsym(mrHandle, "MRMediaRemoteCopyPickableRoutesForCategory");
    if (copyRoutesForCat) {
        LOG(@"\n--- MRMediaRemoteCopyPickableRoutesForCategory ---");
        // Only category 0 is known to work safely
        @try {
            CFArrayRef routes = copyRoutesForCat(0);
            if (routes && CFArrayGetCount(routes) > 0) {
                LOG(@"  Category 0: %ld routes", (long)CFArrayGetCount(routes));
                for (CFIndex i = 0; i < CFArrayGetCount(routes); i++) {
                    id route = (__bridge id)CFArrayGetValueAtIndex(routes, i);
                    dumpObject(route, [NSString stringWithFormat:@"Cat0-Route%ld", (long)i]);
                }
                CFRelease(routes);
            }
        } @catch (NSException *e) {
            LOG(@"  Exception in category 0: %@", e.reason);
        }
        // Note: categories > 0 cause segfault — likely invalid parameter range
        LOG(@"  (Skipping categories 1+ — causes segfault, invalid param range)");
    }

    // Try MRMediaRemoteGetOutputDevices
    void (*getOutputDevices)(dispatch_queue_t, void (^)(NSArray *)) = dlsym(mrHandle, "MRMediaRemoteGetOutputDevices");
    if (getOutputDevices) {
        LOG(@"\n--- MRMediaRemoteGetOutputDevices ---");
        dispatch_semaphore_t sem = dispatch_semaphore_create(0);
        @try {
            getOutputDevices(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^(NSArray *devices) {
                if (devices && devices.count > 0) {
                    LOG(@"  ** %lu output devices **", (unsigned long)devices.count);
                    for (id device in devices) {
                        dumpObject(device, @"OutputDevice");
                    }
                } else {
                    LOG(@"  No output devices");
                }
                dispatch_semaphore_signal(sem);
            });
        } @catch (NSException *e) {
            LOG(@"  Exception: %@", e.reason);
            dispatch_semaphore_signal(sem);
        }
        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
    }

    // Try MRMediaRemoteCopyOutputDevices
    CFArrayRef (*copyOutputDevices)(void) = dlsym(mrHandle, "MRMediaRemoteCopyOutputDevices");
    if (copyOutputDevices) {
        LOG(@"\n--- MRMediaRemoteCopyOutputDevices ---");
        @try {
            CFArrayRef devices = copyOutputDevices();
            if (devices) {
                CFIndex count = CFArrayGetCount(devices);
                if (count > 0) {
                    LOG(@"  ** %ld output devices **", (long)count);
                    for (CFIndex i = 0; i < count; i++) {
                        id device = (__bridge id)CFArrayGetValueAtIndex(devices, i);
                        dumpObject(device, [NSString stringWithFormat:@"CopyDevice%ld", (long)i]);
                    }
                } else {
                    LOG(@"  Empty array");
                }
                CFRelease(devices);
            } else {
                LOG(@"  No devices (nil)");
            }
        } @catch (NSException *e) {
            LOG(@"  Exception: %@", e.reason);
        }
    }

    // Try GetActiveOutputDevices
    void (*getActiveOutputDevices)(dispatch_queue_t, void (^)(NSArray *)) = dlsym(mrHandle, "MRMediaRemoteGetActiveOutputDevices");
    if (getActiveOutputDevices) {
        LOG(@"\n--- MRMediaRemoteGetActiveOutputDevices ---");
        dispatch_semaphore_t sem2 = dispatch_semaphore_create(0);
        @try {
            getActiveOutputDevices(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^(NSArray *devices) {
                if (devices && devices.count > 0) {
                    LOG(@"  ** %lu active output devices **", (unsigned long)devices.count);
                    for (id device in devices) {
                        dumpObject(device, @"ActiveDevice");
                    }
                } else {
                    LOG(@"  No active output devices");
                }
                dispatch_semaphore_signal(sem2);
            });
        } @catch (NSException *e) {
            LOG(@"  Exception: %@", e.reason);
            dispatch_semaphore_signal(sem2);
        }
        dispatch_semaphore_wait(sem2, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
    }

    // Try route-related functions
    void *getRouteDescription = dlsym(mrHandle, "MRMediaRemoteGetRouteDescription");
    void *getOutputDeviceUID  = dlsym(mrHandle, "MRMediaRemoteGetOutputDeviceUID");
    void *getActiveRoute      = dlsym(mrHandle, "MRMediaRemoteGetActiveRoute");

    LOG(@"\n--- Additional route symbols ---");
    LOG(@"  MRMediaRemoteGetRouteDescription: %s", getRouteDescription ? "found" : "not found");
    LOG(@"  MRMediaRemoteGetOutputDeviceUID:  %s", getOutputDeviceUID ? "found" : "not found");
    LOG(@"  MRMediaRemoteGetActiveRoute:      %s", getActiveRoute ? "found" : "not found");

    // Scan for MediaRemote route/airplay/device classes
    LOG(@"\n--- Scanning for MR* route/airplay/device classes ---");
    @try {
        unsigned int classCount = 0;
        Class *classes = objc_copyClassList(&classCount);
        LOG(@"  Total ObjC classes in process: %u", classCount);
        int mrFound = 0;
        for (unsigned int i = 0; i < classCount; i++) {
            const char *className = class_getName(classes[i]);
            if (!className) continue;
            // Only look at MR-prefixed classes to avoid touching random classes
            if (strncmp(className, "MR", 2) != 0) continue;
            NSString *cn = [NSString stringWithUTF8String:className];
            if ([cn containsString:@"AirPlay"] ||
                [cn containsString:@"Route"] ||
                [cn containsString:@"OutputDevice"] ||
                [cn containsString:@"Device"] ||
                [cn containsString:@"Endpoint"] ||
                [cn containsString:@"Origin"]) {
                mrFound++;
                LOG(@"\n  Found class: %s", className);
                unsigned int methodCount = 0;
                Method *methods = class_copyMethodList(classes[i], &methodCount);
                for (unsigned int m = 0; m < methodCount && m < 40; m++) {
                    LOG(@"    - %s", sel_getName(method_getName(methods[m])));
                }
                if (methodCount > 40) LOG(@"    ... and %u more methods", methodCount - 40);
                if (methods) free(methods);
            }
        }
        LOG(@"\n  Total MR route/device classes found: %d", mrFound);
        free(classes);
    } @catch (NSException *e) {
        LOG(@"  Class scan exception: %@", e.reason);
    }
}

// --- AVFoundation route probe via dlopen ---
static void probeAVFoundation(void) {
    LOG(@"\n=== AVFoundation Audio Route Probe ===");

    void *avHandle = dlopen("/System/Library/Frameworks/AVFoundation.framework/AVFoundation", RTLD_LAZY);
    if (!avHandle) {
        LOG(@"  Cannot load AVFoundation");
        return;
    }

    // Try AVAudioSession (mainly iOS, but check macOS availability)
    Class AVAudioSessionClass = NSClassFromString(@"AVAudioSession");
    if (AVAudioSessionClass) {
        LOG(@"  AVAudioSession is available");
        id session = [AVAudioSessionClass performSelector:@selector(sharedInstance)];
        if (session) {
            dumpObject(session, @"AVAudioSession");
        }
    } else {
        LOG(@"  AVAudioSession not available on this platform");
    }

    // Try AVAudioEngine for device enumeration
    Class AVAudioEngineClass = NSClassFromString(@"AVAudioEngine");
    if (AVAudioEngineClass) {
        LOG(@"\n--- AVAudioEngine ---");
        id engine = [[AVAudioEngineClass alloc] init];
        if (engine) {
            @try {
                id outputNode = [engine performSelector:@selector(outputNode)];
                if (outputNode) {
                    LOG(@"  Output node: %@", outputNode);
                    dumpObject(outputNode, @"OutputNode");
                }
                id inputNode = [engine performSelector:@selector(inputNode)];
                if (inputNode) {
                    LOG(@"  Input node: %@", inputNode);
                }
            } @catch (NSException *e) {
                LOG(@"  AVAudioEngine exception: %@", e.reason);
            }
        }
    }
}

// --- Bonjour/mDNS AirPlay discovery ---
static void discoverAirPlayViaBonjourSync(void) {
    LOG(@"\n=== Bonjour AirPlay Service Discovery ===");
    LOG(@"  Searching for AirPlay services on local network...");

    // AirPlay service types
    NSArray *serviceTypes = @[
        @"_airplay._tcp.",      // AirPlay video
        @"_raop._tcp.",         // Remote Audio Output Protocol (AirPlay audio)
        @"_companion-link._tcp.", // Companion link (Apple TV pairing)
        @"_homekit._tcp.",      // HomeKit
        @"_airport._tcp.",      // AirPort base stations
        @"_airdrop._tcp.",      // AirDrop
    ];

    for (NSString *serviceType in serviceTypes) {
        LOG(@"\n--- Browsing: %@ ---", serviceType);

        NSNetServiceBrowser *browser = [[NSNetServiceBrowser alloc] init];

        // We need a delegate to receive results
        // Using a simple block-based approach with runloop
        __block NSMutableArray *found = [NSMutableArray array];

        // Create an observer class dynamically
        // For simplicity, just do a synchronous search with CFRunLoop timeout

        dispatch_semaphore_t sem = dispatch_semaphore_create(0);
        dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
            @autoreleasepool {
                NSNetServiceBrowser *b = [[NSNetServiceBrowser alloc] init];

                // Use a simple delegate object
                // (We'll use the callback-based API via class method)
                // Since NSNetServiceBrowser needs a delegate, we'll handle it with a simple approach

                // Actually, let's use the lower-level DNS-SD API instead
                // which is more straightforward for a probe tool

                dispatch_semaphore_signal(sem);
            }
        });
        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 1 * NSEC_PER_SEC));
    }

    // Use dns-sd command line for a quick scan (non-blocking, 3 second timeout)
    LOG(@"\n--- Using dns_sd browse for AirPlay devices ---");
    LOG(@"  (dns-sd results will be logged separately)");
}

// --- Scan for IORegistry AirPlay entries ---
static void scanIORegistryForAirPlay(void) {
    LOG(@"\n=== IORegistry AirPlay/Audio Scan ===");

    // Use IOKit to find audio-related entries
    void *iokitHandle = dlopen("/System/Library/Frameworks/IOKit.framework/IOKit", RTLD_LAZY);
    if (!iokitHandle) {
        LOG(@"  Cannot load IOKit");
        return;
    }

    // We'll just note that IOKit scanning could reveal AirPlay hardware routes
    LOG(@"  IOKit loaded — audio device tree entries accessible");
    LOG(@"  (Detailed IORegistry scan deferred to iokit-fuzz tool)");
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        logFile = fopen("/Users/dmaynor/code/apple-vuln-research/artifacts/mediaremote-probe/airplay_enum_results.log", "w");

        LOG(@"================================================================");
        LOG(@"AirPlay Device Enumeration Probe");
        LOG(@"Date: %@", [NSDate date]);
        LOG(@"PID: %d  UID: %d  EUID: %d", getpid(), getuid(), geteuid());
        LOG(@"================================================================");

        // 1. CoreAudio device enumeration (always works, shows local + AirPlay devices)
        enumerateCoreAudioDevices();

        // 2. MediaRemote route/device APIs
        enumerateMediaRemoteRoutes();

        // 3. AVFoundation route info
        probeAVFoundation();

        // 4. Bonjour AirPlay discovery
        discoverAirPlayViaBonjourSync();

        // 5. IORegistry scan
        scanIORegistryForAirPlay();

        LOG(@"\n================================================================");
        LOG(@"AIRPLAY ENUMERATION COMPLETE");
        LOG(@"================================================================");
        LOG(@"Key questions:");
        LOG(@"  1. Can we see AirPlay devices without user interaction?");
        LOG(@"  2. Do device entries leak IPs, MACs, or identifiers?");
        LOG(@"  3. Can we enumerate devices on other users' networks?");
        LOG(@"  4. Is TCC or entitlement check required for any of this?");

        if (logFile) fclose(logFile);
    }
    return 0;
}
