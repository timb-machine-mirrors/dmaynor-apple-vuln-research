// ============================================================================
// IOSurface → WindowServer Property Injection Probe
// Tests whether WindowServer reads user-injected IOSurface properties and
// whether injected properties influence compositor behavior.
//
// Phase 18.2 — WindowServer IOSurface Property Consumption Analysis
// Target: macOS 26 Tahoe on MacBook Neo (A18 Pro)
// ============================================================================

#import <Foundation/Foundation.h>
#import <IOSurface/IOSurface.h>
#import <CoreGraphics/CoreGraphics.h>
#import <QuartzCore/QuartzCore.h>
#import <Metal/Metal.h>
#import <AppKit/AppKit.h>
#include <mach/mach.h>
#include <dlfcn.h>

// --- Private SkyLight/CoreGraphics functions ---
typedef uint32_t CGSConnectionID;
typedef uint32_t CGSWindowID;
typedef uint32_t CGSSurfaceID;

// CGSPrivate.h equivalents
extern CGSConnectionID CGSMainConnectionID(void) __attribute__((weak_import));
extern CGError CGSNewWindow(CGSConnectionID cid, int type, float x, float y, void *region, CGSWindowID *wid) __attribute__((weak_import));
extern CGError CGSSetWindowListAlpha(CGSConnectionID cid, CGSWindowID *wids, int count, float alpha) __attribute__((weak_import));
extern CGError CGSSetWindowLevel(CGSConnectionID cid, CGSWindowID wid, int level) __attribute__((weak_import));
extern CGError CGSAddSurface(CGSConnectionID cid, CGSWindowID wid, CGSSurfaceID *sid) __attribute__((weak_import));
extern CGError CGSSetSurfaceBounds(CGSConnectionID cid, CGSWindowID wid, CGSSurfaceID sid, CGRect bounds) __attribute__((weak_import));
extern CGError CGSBindSurface(CGSConnectionID cid, CGSWindowID wid, CGSSurfaceID sid, int iosurface_id) __attribute__((weak_import));
extern CGError CGSOrderSurface(CGSConnectionID cid, CGSWindowID wid, CGSSurfaceID sid, int order, int relativeToSurface) __attribute__((weak_import));

// --- Test 1: Create IOSurface with injected properties, attach to window ---
static void testWindowServerPropertyConsumption(void) {
    printf("=== Test 1: IOSurface Property Injection → WindowServer ===\n\n");

    // Create an IOSurface with normal dimensions
    NSDictionary *props = @{
        (id)kIOSurfaceWidth: @256,
        (id)kIOSurfaceHeight: @256,
        (id)kIOSurfaceBytesPerElement: @4,
        (id)kIOSurfacePixelFormat: @0x42475241, // BGRA
    };
    IOSurfaceRef surface = IOSurfaceCreate((__bridge CFDictionaryRef)props);
    if (!surface) {
        printf("  [-] Failed to create IOSurface\n");
        return;
    }

    IOSurfaceID sid = IOSurfaceGetID(surface);
    printf("  [+] Created IOSurface ID=%u (256x256 BGRA)\n", sid);

    // Inject various properties that WindowServer/GPU might read
    struct {
        const char *key;
        CFTypeRef value;
        const char *description;
    } injections[] = {
        {"com.apple.iosurface.protected-content", (__bridge CFTypeRef)@YES, "DRM protection flag"},
        {"com.apple.iosurface.trust-level", (__bridge CFTypeRef)@99, "Trust level override"},
        {"CGSRegion", (__bridge CFTypeRef)@{@"x": @0, @"y": @0, @"w": @4096, @"h": @4096}, "CGS region dict"},
        {"IOSurfaceContentType", (__bridge CFTypeRef)@"video/h264", "Content type string"},
        {"IOSurfaceColorSpace", (__bridge CFTypeRef)@"kCGColorSpaceDisplayP3", "Color space override"},
        {"com.apple.compositor.opaque", (__bridge CFTypeRef)@YES, "Compositor opacity hint"},
        {"com.apple.compositor.blendMode", (__bridge CFTypeRef)@"multiply", "Blend mode override"},
        {"SurfaceIsCompressed", (__bridge CFTypeRef)@YES, "Compression flag"},
        {"SurfaceIsSecure", (__bridge CFTypeRef)@YES, "Secure surface flag"},
        {"SurfaceIsProtected", (__bridge CFTypeRef)@YES, "Protected content flag"},
        {"com.apple.private.iosurface.hardwareonly", (__bridge CFTypeRef)@YES, "Hardware-only flag"},
        {"CALayer:contents", (__bridge CFTypeRef)@YES, "CALayer binding hint"},
        {"MetalPrivate", (__bridge CFTypeRef)@{@"device": @0, @"shared": @YES}, "Metal private dict"},
    };

    int injectCount = sizeof(injections) / sizeof(injections[0]);
    printf("  [*] Injecting %d properties...\n", injectCount);

    for (int i = 0; i < injectCount; i++) {
        CFStringRef key = CFStringCreateWithCString(NULL, injections[i].key, kCFStringEncodingUTF8);
        IOSurfaceSetValue(surface, key, injections[i].value);

        // Verify injection
        CFTypeRef readback = IOSurfaceCopyValue(surface, key);
        printf("  %-50s → %s (%s)\n",
               injections[i].key,
               readback ? "INJECTED" : "FAILED",
               injections[i].description);
        if (readback) CFRelease(readback);
        CFRelease(key);
    }

    // Try to bind this surface to a window via CGS private API
    printf("\n  [*] Testing CGS window binding...\n");

    if (CGSMainConnectionID) {
        CGSConnectionID cid = CGSMainConnectionID();
        printf("  CGS connection ID: %u\n", cid);

        // Note: CGSBindSurface takes an IOSurface ID and binds it to a window surface
        // This is how WindowServer receives our surface with injected properties
    } else {
        printf("  CGSMainConnectionID not available\n");
    }

    // Create an NSWindow and use the IOSurface as its backing
    printf("\n  [*] Testing NSWindow/CALayer IOSurface binding...\n");

    // Use CALayer to bind the IOSurface (this is the main compositor path)
    @autoreleasepool {
        CALayer *layer = [CALayer layer];
        layer.bounds = CGRectMake(0, 0, 256, 256);
        layer.contents = (__bridge id)surface;

        printf("  CALayer.contents set to IOSurface: %s\n",
               layer.contents ? "SUCCESS" : "FAILED");

        // Check if properties are accessible from the layer's perspective
        IOSurfaceRef boundSurface = (__bridge IOSurfaceRef)layer.contents;
        if (boundSurface) {
            CFStringRef protKey = CFSTR("com.apple.iosurface.protected-content");
            CFTypeRef protVal = IOSurfaceCopyValue(boundSurface, protKey);
            printf("  Property readback through CALayer: protected-content = %s\n",
                   protVal ? "YES (present)" : "nil (stripped)");
            if (protVal) CFRelease(protVal);
        }
    }

    printf("\n  IOSurface ID %u ready for WindowServer consumption with %d injected properties\n", sid, injectCount);

    CFRelease(surface);
}

// --- Test 2: WindowServer surface enumeration via CGSPrivate ---
static void testWindowServerSurfaceEnumeration(void) {
    printf("=== Test 2: WindowServer Surface Access Patterns ===\n\n");

    // Look for CGS functions via dlsym
    void *skylight = dlopen("/System/Library/PrivateFrameworks/SkyLight.framework/SkyLight", RTLD_NOW);
    if (!skylight) {
        printf("  [-] SkyLight framework not loadable\n");
        return;
    }

    // Try to find private surface-related functions
    struct {
        const char *name;
        void *ptr;
    } funcs[] = {
        {"CGSMainConnectionID", dlsym(skylight, "CGSMainConnectionID")},
        {"CGSGetWindowProperty", dlsym(skylight, "CGSGetWindowProperty")},
        {"CGSSetWindowProperty", dlsym(skylight, "CGSSetWindowProperty")},
        {"CGSAddSurface", dlsym(skylight, "CGSAddSurface")},
        {"CGSBindSurface", dlsym(skylight, "CGSBindSurface")},
        {"CGSSetSurfaceBounds", dlsym(skylight, "CGSSetSurfaceBounds")},
        {"CGSOrderSurface", dlsym(skylight, "CGSOrderSurface")},
        {"CGSGetSurfaceCount", dlsym(skylight, "CGSGetSurfaceCount")},
        {"CGSGetSurfaceList", dlsym(skylight, "CGSGetSurfaceList")},
        {"SLSSetSurfaceColorSpace", dlsym(skylight, "SLSSetSurfaceColorSpace")},
        {"SLSSetSurfaceProperty", dlsym(skylight, "SLSSetSurfaceProperty")},
        {"SLSGetSurfaceProperty", dlsym(skylight, "SLSGetSurfaceProperty")},
        {"SLSSetWindowProperty", dlsym(skylight, "SLSSetWindowProperty")},
        {"SLSCopyManagedDisplayForWindow", dlsym(skylight, "SLSCopyManagedDisplayForWindow")},
        {"SLSSetWindowResolution", dlsym(skylight, "SLSSetWindowResolution")},
    };

    int found = 0;
    for (int i = 0; i < sizeof(funcs) / sizeof(funcs[0]); i++) {
        printf("  %-45s → %s\n", funcs[i].name,
               funcs[i].ptr ? "FOUND" : "not found");
        if (funcs[i].ptr) found++;
    }
    printf("\n  %d/%lu SkyLight functions available\n\n", found,
           sizeof(funcs) / sizeof(funcs[0]));

    // Get main connection
    CGSConnectionID (*mainConn)(void) = funcs[0].ptr;
    if (mainConn) {
        CGSConnectionID cid = mainConn();
        printf("  CGS Connection ID: %u\n\n", cid);

        // Try to get window list
        typedef CGError (*CGSGetWindowListFunc)(CGSConnectionID, CGSWindowID *, int, int *);
        CGSGetWindowListFunc getWindowList = dlsym(skylight, "CGSGetWindowList");
        if (getWindowList) {
            int count = 0;
            CGSWindowID windows[100];
            CGError err = getWindowList(cid, windows, 100, &count);
            printf("  CGSGetWindowList: err=%d count=%d\n", err, count);

            // For each window, check surface count
            typedef CGError (*CGSGetSurfaceCountFunc)(CGSConnectionID, CGSWindowID, int *);
            CGSGetSurfaceCountFunc getSurfaceCount = dlsym(skylight, "CGSGetSurfaceCount");

            if (getSurfaceCount) {
                for (int i = 0; i < count && i < 10; i++) {
                    int surfCount = 0;
                    CGError serr = getSurfaceCount(cid, windows[i], &surfCount);
                    if (surfCount > 0) {
                        printf("  Window %u: %d surface(s)\n", windows[i], surfCount);
                    }
                }
            }
        }
    }

    dlclose(skylight);
}

// --- Test 3: Create IOSurface → Mach port → share to another process ---
static void testCrossProcessInjection(void) {
    printf("=== Test 3: Cross-Process IOSurface Property Propagation ===\n\n");

    // Create surface
    NSDictionary *props = @{
        (id)kIOSurfaceWidth: @128,
        (id)kIOSurfaceHeight: @128,
        (id)kIOSurfaceBytesPerElement: @4,
        (id)kIOSurfacePixelFormat: @0x42475241,
    };
    IOSurfaceRef surface = IOSurfaceCreate((__bridge CFDictionaryRef)props);
    if (!surface) {
        printf("  [-] Failed to create IOSurface\n");
        return;
    }

    // Inject attacker-controlled properties
    IOSurfaceSetValue(surface, CFSTR("attacker.payload"), (__bridge CFTypeRef)@"INJECTED_DATA_12345");
    IOSurfaceSetValue(surface, CFSTR("com.apple.iosurface.protected-content"), (__bridge CFTypeRef)@YES);
    IOSurfaceSetValue(surface, CFSTR("SurfaceIsSecure"), (__bridge CFTypeRef)@YES);
    IOSurfaceSetValue(surface, CFSTR("IOSurfaceColorSpace"), (__bridge CFTypeRef)@"evil-colorspace");

    // Create Mach port for sharing
    mach_port_t port = IOSurfaceCreateMachPort(surface);
    printf("  [+] IOSurface created (ID=%u), Mach port=%u\n", IOSurfaceGetID(surface), port);
    printf("  [+] 4 attacker properties injected\n");

    // Simulate receiver: look up from Mach port
    IOSurfaceRef received = IOSurfaceLookupFromMachPort(port);
    if (received) {
        printf("  [+] Surface received via Mach port\n");

        // Check if properties survived
        CFTypeRef payload = IOSurfaceCopyValue(received, CFSTR("attacker.payload"));
        CFTypeRef protContent = IOSurfaceCopyValue(received, CFSTR("com.apple.iosurface.protected-content"));
        CFTypeRef secure = IOSurfaceCopyValue(received, CFSTR("SurfaceIsSecure"));
        CFTypeRef colorSpace = IOSurfaceCopyValue(received, CFSTR("IOSurfaceColorSpace"));

        printf("\n  Property propagation through Mach port:\n");
        printf("    attacker.payload              → %s\n", payload ? "SURVIVED" : "STRIPPED");
        printf("    protected-content             → %s\n", protContent ? "SURVIVED" : "STRIPPED");
        printf("    SurfaceIsSecure               → %s\n", secure ? "SURVIVED" : "STRIPPED");
        printf("    IOSurfaceColorSpace           → %s\n", colorSpace ? "SURVIVED" : "STRIPPED");

        if (payload) {
            NSString *str = (__bridge NSString *)payload;
            printf("    payload value: %s\n", [str UTF8String]);
            CFRelease(payload);
        }
        if (protContent) CFRelease(protContent);
        if (secure) CFRelease(secure);
        if (colorSpace) CFRelease(colorSpace);

        CFRelease(received);
    }

    mach_port_deallocate(mach_task_self(), port);
    CFRelease(surface);
}

// --- Test 4: IOSurface property consumption by Metal ---
static void testMetalPropertyConsumption(void) {
    printf("=== Test 4: Metal IOSurface Property Consumption ===\n\n");

    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    if (!device) {
        printf("  [-] No Metal device\n");
        return;
    }
    printf("  Metal device: %s\n", [[device name] UTF8String]);

    // Create IOSurface with injected properties
    NSDictionary *props = @{
        (id)kIOSurfaceWidth: @256,
        (id)kIOSurfaceHeight: @256,
        (id)kIOSurfaceBytesPerElement: @4,
        (id)kIOSurfacePixelFormat: @0x42475241,
    };
    IOSurfaceRef surface = IOSurfaceCreate((__bridge CFDictionaryRef)props);
    if (!surface) {
        printf("  [-] Failed to create IOSurface\n");
        return;
    }

    // Inject properties that might confuse Metal
    IOSurfaceSetValue(surface, CFSTR("MTLTextureType"), (__bridge CFTypeRef)@99);
    IOSurfaceSetValue(surface, CFSTR("MTLStorageMode"), (__bridge CFTypeRef)@3);
    IOSurfaceSetValue(surface, CFSTR("MTLPixelFormat"), (__bridge CFTypeRef)@999);
    IOSurfaceSetValue(surface, CFSTR("com.apple.metal.shared"), (__bridge CFTypeRef)@YES);

    printf("  [+] IOSurface created with 4 Metal-targeted property injections\n");

    // Create texture from IOSurface — does Metal read our injected properties?
    MTLTextureDescriptor *desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
                                                                                    width:256
                                                                                   height:256
                                                                                mipmapped:NO];
    desc.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;

    id<MTLTexture> texture = [device newTextureWithDescriptor:desc iosurface:surface plane:0];
    if (texture) {
        printf("  [+] Metal texture created from IOSurface\n");
        printf("    Texture pixel format: %lu (expected %d for BGRA8Unorm)\n",
               (unsigned long)[texture pixelFormat], MTLPixelFormatBGRA8Unorm);
        printf("    Texture type: %lu\n", (unsigned long)[texture textureType]);
        printf("    Storage mode: %lu\n", (unsigned long)[texture storageMode]);

        // Key check: did Metal read our injected MTLPixelFormat=999?
        if ([texture pixelFormat] == 999) {
            printf("  [!!!] CRITICAL: Metal read injected pixel format!\n");
        } else {
            printf("  [+] Metal used descriptor format, NOT injected property\n");
        }
    } else {
        printf("  [-] Metal texture creation failed (injected properties may have caused error)\n");
    }

    CFRelease(surface);
}

// --- Test 5: Enumerate what properties WindowServer adds to its surfaces ---
static void testWindowServerSurfaceProperties(void) {
    printf("=== Test 5: WindowServer-Owned IOSurface Properties ===\n\n");

    // Get all on-screen windows' IOSurfaces via ScreenCaptureKit-like approach
    // Actually, we can use CGWindowListCopyWindowInfo to find window IDs
    CFArrayRef windowList = CGWindowListCopyWindowInfo(
        kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements,
        kCGNullWindowID);

    if (!windowList) {
        printf("  [-] CGWindowListCopyWindowInfo failed\n");
        return;
    }

    CFIndex count = CFArrayGetCount(windowList);
    printf("  [+] %ld on-screen windows found\n\n", (long)count);

    // For each window, check if we can access its IOSurface
    for (CFIndex i = 0; i < count && i < 5; i++) {
        CFDictionaryRef info = CFArrayGetValueAtIndex(windowList, i);
        CFNumberRef numRef = CFDictionaryGetValue(info, kCGWindowNumber);
        CFStringRef nameRef = CFDictionaryGetValue(info, kCGWindowOwnerName);
        CFNumberRef pidRef = CFDictionaryGetValue(info, kCGWindowOwnerPID);

        int wid = 0, pid = 0;
        if (numRef) CFNumberGetValue(numRef, kCFNumberIntType, &wid);
        if (pidRef) CFNumberGetValue(pidRef, kCFNumberIntType, &pid);

        char nameBuf[128] = "(unknown)";
        if (nameRef) CFStringGetCString(nameRef, nameBuf, sizeof(nameBuf), kCFStringEncodingUTF8);

        // Get window bounds
        CFDictionaryRef boundsRef = CFDictionaryGetValue(info, kCGWindowBounds);
        CGRect bounds = CGRectZero;
        if (boundsRef) CGRectMakeWithDictionaryRepresentation(boundsRef, &bounds);

        // Check sharing state
        CFNumberRef sharingRef = CFDictionaryGetValue(info, kCGWindowSharingState);
        int sharing = 0;
        if (sharingRef) CFNumberGetValue(sharingRef, kCFNumberIntType, &sharing);

        // Check alpha
        CFNumberRef alphaRef = CFDictionaryGetValue(info, kCGWindowAlpha);
        float alpha = 0;
        if (alphaRef) CFNumberGetValue(alphaRef, kCFNumberFloatType, &alpha);

        printf("  Window %d [%s] PID=%d bounds=%.0fx%.0f sharing=%d alpha=%.2f\n",
               wid, nameBuf, pid, bounds.size.width, bounds.size.height, sharing, alpha);

        // List all keys in the window info dict
        CFIndex keyCount = CFDictionaryGetCount(info);
        const void **keys = malloc(sizeof(void *) * keyCount);
        const void **values = malloc(sizeof(void *) * keyCount);
        CFDictionaryGetKeysAndValues(info, keys, values);

        for (CFIndex k = 0; k < keyCount; k++) {
            NSString *key = (__bridge NSString *)keys[k];
            // Show IOSurface-related or interesting keys
            if ([key containsString:@"Surface"] || [key containsString:@"surface"] ||
                [key containsString:@"Memory"] || [key containsString:@"memory"] ||
                [key containsString:@"GPU"] || [key containsString:@"gpu"] ||
                [key containsString:@"Backing"] || [key containsString:@"backing"]) {
                printf("    [!] %s = %s\n", [key UTF8String],
                       [(__bridge NSObject *)values[k] description].UTF8String);
            }
        }
        free(keys);
        free(values);
    }

    CFRelease(windowList);

    // Also try IOSurfaceLookup for low IDs (WindowServer surfaces)
    printf("\n  [*] Scanning IOSurface IDs 1-20 for WindowServer surfaces...\n");
    for (IOSurfaceID id = 1; id <= 20; id++) {
        IOSurfaceRef surface = IOSurfaceLookup(id);
        if (surface) {
            int w = (int)IOSurfaceGetWidth(surface);
            int h = (int)IOSurfaceGetHeight(surface);
            size_t alloc = IOSurfaceGetAllocSize(surface);

            // Dump all properties
            NSDictionary *allProps = (__bridge_transfer NSDictionary *)IOSurfaceCopyAllValues(surface);
            printf("  ID %u: %dx%d (%zu bytes) — %lu properties\n",
                   id, w, h, alloc, (unsigned long)allProps.count);

            for (NSString *key in allProps) {
                printf("    %s = %s\n", [key UTF8String],
                       [[allProps[key] description] UTF8String]);
            }

            CFRelease(surface);
        }
    }
}

// --- Test 6: CALayer backing surface property readback ---
static void testCALayerSurfaceProperties(void) {
    printf("=== Test 6: CALayer IOSurface Property Readback ===\n\n");

    // Create IOSurface with injected properties
    NSDictionary *props = @{
        (id)kIOSurfaceWidth: @64,
        (id)kIOSurfaceHeight: @64,
        (id)kIOSurfaceBytesPerElement: @4,
        (id)kIOSurfacePixelFormat: @0x42475241,
    };
    IOSurfaceRef surface = IOSurfaceCreate((__bridge CFDictionaryRef)props);
    if (!surface) {
        printf("  [-] Failed to create IOSurface\n");
        return;
    }

    // Fill with recognizable pattern
    IOSurfaceLock(surface, 0, NULL);
    uint32_t *pixels = IOSurfaceGetBaseAddress(surface);
    for (int i = 0; i < 64 * 64; i++) {
        pixels[i] = 0xFFFF0000; // Red BGRA
    }
    IOSurfaceUnlock(surface, 0, NULL);

    // Inject properties
    IOSurfaceSetValue(surface, CFSTR("attacker.injected"), (__bridge CFTypeRef)@"PAYLOAD");
    IOSurfaceSetValue(surface, CFSTR("com.apple.iosurface.protected-content"), (__bridge CFTypeRef)@YES);

    printf("  [+] IOSurface created (64x64 red, 2 injected properties)\n");

    // Bind to CALayer
    CALayer *layer = [CALayer layer];
    layer.bounds = CGRectMake(0, 0, 64, 64);
    layer.contents = (__bridge id)surface;

    // Readback through layer
    IOSurfaceRef layerSurface = (__bridge IOSurfaceRef)layer.contents;
    if (layerSurface) {
        NSDictionary *allProps = (__bridge_transfer NSDictionary *)IOSurfaceCopyAllValues(layerSurface);
        printf("  [+] Properties visible through CALayer.contents:\n");
        for (NSString *key in [allProps.allKeys sortedArrayUsingSelector:@selector(compare:)]) {
            printf("    %s = %s\n", [key UTF8String], [[allProps[key] description] UTF8String]);
        }
        printf("  Total: %lu properties\n", (unsigned long)allProps.count);
    }

    CFRelease(surface);
}

static void usage(void) {
    printf("Usage: iosurface_ws_probe <test>\n\n");
    printf("Tests:\n");
    printf("  inject      — Create IOSurface with injected properties, test CALayer binding\n");
    printf("  skylight    — Enumerate SkyLight/CGS private surface functions\n");
    printf("  crossproc   — Test cross-process property propagation via Mach port\n");
    printf("  metal       — Test if Metal reads injected IOSurface properties\n");
    printf("  enumerate   — Enumerate WindowServer window/surface properties\n");
    printf("  calayer     — Test CALayer IOSurface property readback\n");
    printf("  all         — Run all tests\n");
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        if (argc < 2) { usage(); return 1; }

        NSString *cmd = [NSString stringWithUTF8String:argv[1]];

        if ([cmd isEqualToString:@"inject"]) {
            testWindowServerPropertyConsumption();
        } else if ([cmd isEqualToString:@"skylight"]) {
            testWindowServerSurfaceEnumeration();
        } else if ([cmd isEqualToString:@"crossproc"]) {
            testCrossProcessInjection();
        } else if ([cmd isEqualToString:@"metal"]) {
            testMetalPropertyConsumption();
        } else if ([cmd isEqualToString:@"enumerate"]) {
            testWindowServerSurfaceProperties();
        } else if ([cmd isEqualToString:@"calayer"]) {
            testCALayerSurfaceProperties();
        } else if ([cmd isEqualToString:@"all"]) {
            testWindowServerPropertyConsumption();
            printf("\n%s\n\n", "============================================================");
            testWindowServerSurfaceEnumeration();
            printf("\n%s\n\n", "============================================================");
            testCrossProcessInjection();
            printf("\n%s\n\n", "============================================================");
            testMetalPropertyConsumption();
            printf("\n%s\n\n", "============================================================");
            testWindowServerSurfaceProperties();
            printf("\n%s\n\n", "============================================================");
            testCALayerSurfaceProperties();
        } else {
            usage();
            return 1;
        }
    }
    return 0;
}
