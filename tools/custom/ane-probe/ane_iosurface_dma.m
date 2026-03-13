/*
 * ane_iosurface_dma.m — ANE IOSurface DMA and VirtualClient probe
 *
 * Tests:
 * 1. _ANEIOSurfaceObject creation with various dimensions
 * 2. _ANEVirtualClient connect and hasANE
 * 3. IOSurface as struct input to DirectPathClient selectors
 * 4. _ANEDeviceController direct access
 * 5. Race condition setup (create/destroy in tight loop)
 *
 * Authorized security research tool for MacBook Neo (A18 Pro / t8140).
 */

#import <Foundation/Foundation.h>
#import <IOSurface/IOSurface.h>
#import <IOKit/IOKitLib.h>
#import <dlfcn.h>
#import <objc/runtime.h>
#import <objc/message.h>

/* Typed ObjC message senders */
static BOOL sendBOOL(id obj, SEL sel) {
    return ((BOOL (*)(id, SEL))objc_msgSend)(obj, sel);
}
static id sendObj(id obj, SEL sel) {
    return ((id (*)(id, SEL))objc_msgSend)(obj, sel);
}
static id sendClass(Class cls, SEL sel) {
    return ((id (*)(Class, SEL))objc_msgSend)(cls, sel);
}
static NSInteger sendInt(id obj, SEL sel) {
    return ((NSInteger (*)(id, SEL))objc_msgSend)(obj, sel);
}

static const char *err_name(kern_return_t kr) {
    switch (kr) {
        case kIOReturnSuccess: return "SUCCESS";
        case kIOReturnBadArgument: return "BadArg";
        case kIOReturnNotPermitted: return "NotPermitted";
        case kIOReturnNotPrivileged: return "NotPrivileged";
        case kIOReturnError: return "Error";
        default: { static char b[16]; snprintf(b, 16, "0x%x", kr); return b; }
    }
}

static io_connect_t open_ane_direct(void) {
    CFMutableDictionaryRef match = IOServiceMatching("H11ANEIn");
    if (!match) return IO_OBJECT_NULL;
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
    if (!svc) return IO_OBJECT_NULL;
    io_connect_t conn = IO_OBJECT_NULL;
    IOServiceOpen(svc, mach_task_self(), 1, &conn);
    IOObjectRelease(svc);
    return conn;
}

int main(void) {
    @autoreleasepool {
        printf("ANE IOSurface DMA Probe — A18 Pro (t8140)\n");
        printf("==========================================\n");

        void *fw = dlopen("/System/Library/PrivateFrameworks/AppleNeuralEngine.framework/AppleNeuralEngine", RTLD_LAZY);
        if (!fw) { printf("FATAL: %s\n", dlerror()); return 1; }
        dlopen("/System/Library/PrivateFrameworks/ANEServices.framework/ANEServices", RTLD_LAZY);

        Class virtualClientClass = objc_getClass("_ANEVirtualClient");
        Class ioSurfaceObjClass = objc_getClass("_ANEIOSurfaceObject");
        Class deviceControllerClass = objc_getClass("_ANEDeviceController");

        /* ===== 1. Open DirectPath ===== */
        io_connect_t dp_conn = open_ane_direct();
        printf("DirectPathClient: %s (0x%x)\n", dp_conn ? "OPEN" : "FAILED", dp_conn);

        /* ===== 2. _ANEVirtualClient ===== */
        printf("\n=== _ANEVirtualClient ===\n");
        if (virtualClientClass) {
            @try {
                id vc = [[virtualClientClass alloc] init];
                printf("  alloc/init → %p\n", vc);

                if (vc) {
                    /* Try connect */
                    @try {
                        BOOL connected = sendBOOL(vc, @selector(connect));
                        printf("  connect → %s\n", connected ? "YES" : "NO");
                    } @catch (NSException *e) {
                        printf("  connect: %s\n", [[e reason] UTF8String]);
                    }

                    @try {
                        BOOL hasANE = sendBOOL(vc, @selector(hasANE));
                        printf("  hasANE → %s\n", hasANE ? "YES" : "NO");
                    } @catch (NSException *e) {
                        printf("  hasANE: %s\n", [[e reason] UTF8String]);
                    }

                    @try {
                        NSInteger numANEs = sendInt(vc, @selector(numANEs));
                        printf("  numANEs → %ld\n", (long)numANEs);
                    } @catch (NSException *e) {
                        printf("  numANEs: %s\n", [[e reason] UTF8String]);
                    }

                    @try {
                        NSInteger ver = sendInt(vc, @selector(negotiatedDataInterfaceVersion));
                        printf("  negotiatedDataInterfaceVersion → %ld\n", (long)ver);
                    } @catch (NSException *e) {
                        printf("  version: %s\n", [[e reason] UTF8String]);
                    }

                    /* Try echo */
                    @try {
                        typedef BOOL (*EchoFn)(id, SEL, id);
                        BOOL echo = ((EchoFn)objc_msgSend)(vc, @selector(echo:), @"test");
                        printf("  echo('test') → %s\n", echo ? "YES" : "NO");
                    } @catch (NSException *e) {
                        printf("  echo: %s\n", [[e reason] UTF8String]);
                    }

                    /* Try beginRealTimeTask */
                    @try {
                        BOOL rt = sendBOOL(vc, @selector(beginRealTimeTask));
                        printf("  beginRealTimeTask → %s\n", rt ? "YES" : "NO");
                    } @catch (NSException *e) {
                        printf("  realtime: %s\n", [[e reason] UTF8String]);
                    }

                    /* Try hostBuildVersionStr */
                    @try {
                        id ver = sendObj(vc, @selector(hostBuildVersionStr));
                        printf("  hostBuildVersionStr → %s\n", ver ? [[ver description] UTF8String] : "nil");
                    } @catch (NSException *e) {
                        printf("  build version: %s\n", [[e reason] UTF8String]);
                    }

                    /* exchangeBuildVersionInfo — exchanges version with kernel driver */
                    @try {
                        BOOL ex = sendBOOL(vc, @selector(exchangeBuildVersionInfo));
                        printf("  exchangeBuildVersionInfo → %s\n", ex ? "YES" : "NO");
                    } @catch (NSException *e) {
                        printf("  exchangeBuildVersionInfo: %s\n", [[e reason] UTF8String]);
                    }

                    /* getValidateNetworkVersion */
                    @try {
                        NSInteger vnv = sendInt(vc, @selector(getValidateNetworkVersion));
                        printf("  getValidateNetworkVersion → %ld\n", (long)vnv);
                    } @catch (NSException *e) {
                        printf("  validateNetworkVersion: %s\n", [[e reason] UTF8String]);
                    }

                    /* outputDictIOSurfaceSize */
                    @try {
                        NSInteger sz = sendInt(vc, @selector(outputDictIOSurfaceSize));
                        printf("  outputDictIOSurfaceSize → %ld\n", (long)sz);
                    } @catch (NSException *e) {
                        printf("  outputDictIOSurfaceSize: %s\n", [[e reason] UTF8String]);
                    }
                }
            } @catch (NSException *e) {
                printf("  VirtualClient init failed: %s\n", [[e reason] UTF8String]);
            }
        }

        /* ===== 3. _ANEIOSurfaceObject edge cases ===== */
        printf("\n=== _ANEIOSurfaceObject Edge Cases ===\n");
        if (ioSurfaceObjClass) {
            typedef id (*Create3Fn)(Class, SEL, NSInteger, NSInteger, NSInteger);
            Create3Fn create3 = (Create3Fn)objc_msgSend;
            SEL sel3 = sel_registerName("createIOSurfaceWithWidth:pixel_size:height:");

            struct { const char *name; NSInteger w, ps, h; } tests[] = {
                {"normal",        224,  2,   224},
                {"tiny",          1,    1,   1},
                {"large",         4096, 4,   4096},
                {"huge",          16384,4,   16384},
                {"zero_width",    0,    2,   224},
                {"zero_height",   224,  2,   0},
                {"zero_pixel",    224,  0,   224},
                {"neg_width",     -1,   2,   224},
                {"neg_height",    224,  2,   -1},
                {"neg_pixel",     224,  -1,  224},
                {"big_pixel",     224,  256, 224},
                {"max_int",       0x7FFFFFFF, 1, 1},
            };
            int n = sizeof(tests) / sizeof(tests[0]);

            for (int i = 0; i < n; i++) {
                @try {
                    id surf = create3(ioSurfaceObjClass, sel3, tests[i].w, tests[i].ps, tests[i].h);
                    if (surf) {
                        /* It's an IOSurface, get its properties */
                        IOSurfaceRef ref = (__bridge IOSurfaceRef)surf;
                        printf("  %-15s (%ld,%ld,%ld) → %p alloc=%zu w=%zu h=%zu\n",
                               tests[i].name, (long)tests[i].w, (long)tests[i].ps, (long)tests[i].h,
                               surf, IOSurfaceGetAllocSize(ref),
                               IOSurfaceGetWidth(ref), IOSurfaceGetHeight(ref));
                    } else {
                        printf("  %-15s (%ld,%ld,%ld) → nil\n",
                               tests[i].name, (long)tests[i].w, (long)tests[i].ps, (long)tests[i].h);
                    }
                } @catch (NSException *e) {
                    printf("  %-15s EXCEPTION: %s\n", tests[i].name, [[e reason] UTF8String]);
                }
            }
        }

        /* ===== 4. IOSurface struct to DirectPath ===== */
        printf("\n=== IOSurface IDs via struct to DirectPath ===\n");
        if (dp_conn) {
            /* Create a few IOSurfaces and try passing their IDs/ports */
            IOSurfaceRef surfaces[4];
            uint32_t ids[4];

            for (int i = 0; i < 4; i++) {
                CFMutableDictionaryRef props = CFDictionaryCreateMutable(
                    kCFAllocatorDefault, 0,
                    &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
                int w = 64 * (i+1), h = 64, bpe = 4, bpr = w * 4;
                CFNumberRef wn = CFNumberCreate(NULL, kCFNumberIntType, &w);
                CFNumberRef hn = CFNumberCreate(NULL, kCFNumberIntType, &h);
                CFNumberRef bn = CFNumberCreate(NULL, kCFNumberIntType, &bpe);
                CFNumberRef rn = CFNumberCreate(NULL, kCFNumberIntType, &bpr);
                CFDictionarySetValue(props, kIOSurfaceWidth, wn);
                CFDictionarySetValue(props, kIOSurfaceHeight, hn);
                CFDictionarySetValue(props, kIOSurfaceBytesPerElement, bn);
                CFDictionarySetValue(props, kIOSurfaceBytesPerRow, rn);
                surfaces[i] = IOSurfaceCreate(props);
                ids[i] = surfaces[i] ? IOSurfaceGetID(surfaces[i]) : 0;
                CFRelease(wn); CFRelease(hn); CFRelease(bn); CFRelease(rn); CFRelease(props);
                printf("  Surface %d: %dx%d id=%u\n", i, w, h, ids[i]);
            }

            /* Build a struct with surface IDs at expected VirtANEModel offsets */
            /* Guess: 32 input IDs, 32 output IDs, programHandle, etc. */
            uint8_t ane_struct[512];
            memset(ane_struct, 0, sizeof(ane_struct));

            /* Place surface IDs in first 4 input slots */
            for (int i = 0; i < 4; i++) {
                *(uint32_t *)(ane_struct + i * 4) = ids[i];
            }
            /* Also place as output */
            for (int i = 0; i < 4; i++) {
                *(uint32_t *)(ane_struct + 128 + i * 4) = ids[i];
            }

            /* Try various selectors with this struct */
            size_t test_sizes[] = {256, 288, 320, 384, 512};
            for (int si = 0; si < 5; si++) {
                printf("\n  struct size=%zu:\n", test_sizes[si]);
                for (uint32_t sel = 0; sel < 16; sel++) {
                    uint8_t out[4096] = {0};
                    size_t out_size = sizeof(out);
                    kern_return_t kr = IOConnectCallStructMethod(dp_conn, sel,
                        ane_struct, test_sizes[si], out, &out_size);

                    if (kr != kIOReturnBadArgument) {
                        printf("    sel %2u → %s", sel, err_name(kr));
                        if (kr == kIOReturnSuccess && out_size > 0) {
                            printf(" out=%zu:", out_size);
                            for (size_t j = 0; j < (out_size > 16 ? 16 : out_size); j++)
                                printf(" %02x", out[j]);
                        }
                        printf("\n");
                    }
                }
            }

            /* Try passing IOSurface mach port via scalar + surface ID struct */
            printf("\n  Mach port + struct:\n");
            mach_port_t port = IOSurfaceCreateMachPort(surfaces[0]);
            uint64_t scalar = port;
            for (uint32_t sel = 0; sel < 16; sel++) {
                kern_return_t kr = IOConnectCallMethod(dp_conn, sel,
                    &scalar, 1, ane_struct, 256,
                    NULL, NULL, NULL, NULL);
                if (kr != kIOReturnBadArgument) {
                    printf("    sel %2u (port+struct256) → %s\n", sel, err_name(kr));
                }
            }
            mach_port_deallocate(mach_task_self(), port);

            for (int i = 0; i < 4; i++) if (surfaces[i]) CFRelease(surfaces[i]);
        }

        /* ===== 5. Create/destroy stress test ===== */
        printf("\n=== IOSurface Create/Destroy Stress (100 iterations) ===\n");
        if (dp_conn) {
            int crash_count = 0;
            for (int i = 0; i < 100; i++) {
                /* Create surface */
                CFMutableDictionaryRef props = CFDictionaryCreateMutable(
                    kCFAllocatorDefault, 0,
                    &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
                int w = 64, h = 64, bpe = 4, bpr = 256;
                CFNumberRef wn = CFNumberCreate(NULL, kCFNumberIntType, &w);
                CFNumberRef hn = CFNumberCreate(NULL, kCFNumberIntType, &h);
                CFNumberRef bn = CFNumberCreate(NULL, kCFNumberIntType, &bpe);
                CFNumberRef rn = CFNumberCreate(NULL, kCFNumberIntType, &bpr);
                CFDictionarySetValue(props, kIOSurfaceWidth, wn);
                CFDictionarySetValue(props, kIOSurfaceHeight, hn);
                CFDictionarySetValue(props, kIOSurfaceBytesPerElement, bn);
                CFDictionarySetValue(props, kIOSurfaceBytesPerRow, rn);

                IOSurfaceRef surface = IOSurfaceCreate(props);
                CFRelease(wn); CFRelease(hn); CFRelease(bn); CFRelease(rn); CFRelease(props);

                if (surface) {
                    uint32_t sid = IOSurfaceGetID(surface);

                    /* Quick call with surface ID */
                    uint8_t buf[8];
                    *(uint32_t *)buf = sid;
                    IOConnectCallStructMethod(dp_conn, 0, buf, 8, NULL, NULL);

                    /* Immediately destroy */
                    CFRelease(surface);

                    /* Call again with stale ID */
                    kern_return_t kr = IOConnectCallStructMethod(dp_conn, 0, buf, 8, NULL, NULL);
                    if (kr != kIOReturnBadArgument) {
                        printf("  iter %d: stale ID %u → %s\n", i, sid, err_name(kr));
                        crash_count++;
                    }
                }
            }
            printf("  100 iterations: %d non-BadArg results\n", crash_count);
        }

        if (dp_conn) IOServiceClose(dp_conn);

        printf("\n=== IOSurface DMA probe complete ===\n");
    }
    return 0;
}
