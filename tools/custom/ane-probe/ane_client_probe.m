/*
 * ane_client_probe.m — ANE _ANEClient and _ANEVirtualClient probe
 *
 * Tests the Objective-C private API path to the ANE.
 *
 * Authorized security research tool for MacBook Neo (A18 Pro / t8140).
 */

#import <Foundation/Foundation.h>
#import <IOSurface/IOSurface.h>
#import <IOKit/IOKitLib.h>
#import <dlfcn.h>
#import <objc/runtime.h>
#import <objc/message.h>

static void dump_class_methods(Class cls, const char *label, int max) {
    if (!cls) { printf("  %s: class not found\n", label); return; }
    unsigned int count = 0;
    Method *methods = class_copyMethodList(cls, &count);
    printf("  %s: %u methods\n", label, count);
    for (unsigned int i = 0; i < count && i < (unsigned)max; i++) {
        printf("    [%2u] %s\n", i, sel_getName(method_getName(methods[i])));
    }
    if (count > (unsigned)max) printf("    ... and %u more\n", count - max);
    free(methods);
}

/* Safe BOOL getter using typed IMP */
static BOOL getBOOL(id obj, SEL sel) {
    typedef BOOL (*BoolFn)(id, SEL);
    BoolFn fn = (BoolFn)objc_msgSend;
    return fn(obj, sel);
}

/* Safe id getter */
static id getObj(id obj, SEL sel) {
    typedef id (*ObjFn)(id, SEL);
    ObjFn fn = (ObjFn)objc_msgSend;
    return fn(obj, sel);
}

/* Safe class method returning id */
static id classGetObj(Class cls, SEL sel) {
    typedef id (*ObjFn)(Class, SEL);
    ObjFn fn = (ObjFn)objc_msgSend;
    return fn(cls, sel);
}

int main(void) {
    @autoreleasepool {
        printf("ANE _ANEClient Probe — A18 Pro (t8140)\n");
        printf("=======================================\n");

        void *fw = dlopen("/System/Library/PrivateFrameworks/AppleNeuralEngine.framework/AppleNeuralEngine", RTLD_LAZY);
        if (!fw) { printf("FATAL: Cannot load framework: %s\n", dlerror()); return 1; }
        printf("✓ Loaded AppleNeuralEngine.framework\n");

        dlopen("/System/Library/PrivateFrameworks/ANEServices.framework/ANEServices", RTLD_LAZY);

        Class clientClass = objc_getClass("_ANEClient");
        Class daemonConnClass = objc_getClass("_ANEDaemonConnection");
        Class virtualClientClass = objc_getClass("_ANEVirtualClient");
        Class deviceControllerClass = objc_getClass("_ANEDeviceController");
        Class ioSurfaceObjClass = objc_getClass("_ANEIOSurfaceObject");
        Class modelClass = objc_getClass("_ANEModel");

        /* ===== 1. sharedConnection ===== */
        printf("\n=== _ANEClient sharedConnection ===\n");
        id client = classGetObj(clientClass, @selector(sharedConnection));
        printf("  sharedConnection → %p\n", client);

        if (client) {
            id conn = getObj(client, @selector(conn));
            printf("  conn → %p\n", conn);

            BOOL isVirtual = getBOOL(client, @selector(isVirtualClient));
            printf("  isVirtualClient → %s\n", isVirtual ? "YES" : "NO");

            BOOL allowRestricted = getBOOL(client, @selector(allowRestrictedAccess));
            printf("  allowRestrictedAccess → %s\n", allowRestricted ? "YES" : "NO");

            id virtualClient = getObj(client, @selector(virtualClient));
            printf("  virtualClient → %p\n", virtualClient);

            id connections = getObj(client, @selector(connections));
            printf("  connections → %p\n", connections);
            if (connections && [connections isKindOfClass:[NSDictionary class]]) {
                printf("  connections count: %lu\n", (unsigned long)[(NSDictionary *)connections count]);
                for (id key in (NSDictionary *)connections) {
                    printf("    key: %s → %p\n", [[key description] UTF8String],
                           [(NSDictionary *)connections objectForKey:key]);
                }
            }
        }

        /* ===== 2. sharedPrivateConnection ===== */
        printf("\n=== sharedPrivateConnection ===\n");
        @try {
            id privClient = classGetObj(clientClass, @selector(sharedPrivateConnection));
            printf("  sharedPrivateConnection → %p\n", privClient);
            if (privClient) {
                BOOL ra = getBOOL(privClient, @selector(allowRestrictedAccess));
                printf("  allowRestrictedAccess → %s\n", ra ? "YES" : "NO");
            }
        } @catch (NSException *e) {
            printf("  failed: %s\n", [[e reason] UTF8String]);
        }

        /* ===== 3. Echo test ===== */
        printf("\n=== Echo Test ===\n");
        if (client) {
            @try {
                typedef BOOL (*EchoFn)(id, SEL, id);
                EchoFn echoFn = (EchoFn)objc_msgSend;
                BOOL result = echoFn(client, @selector(echo:), @"probe_test");
                printf("  echo('probe_test') → %s\n", result ? "YES" : "NO");
            } @catch (NSException *e) {
                printf("  echo failed: %s — %s\n",
                       [[e name] UTF8String], [[e reason] UTF8String]);
            }
        }

        /* ===== 4. beginRealTimeTask ===== */
        printf("\n=== beginRealTimeTask ===\n");
        if (client) {
            @try {
                BOOL rt = getBOOL(client, @selector(beginRealTimeTask));
                printf("  beginRealTimeTask → %s\n", rt ? "YES" : "NO");
                if (rt) {
                    BOOL end = getBOOL(client, @selector(endRealTimeTask));
                    printf("  endRealTimeTask → %s\n", end ? "YES" : "NO");
                }
            } @catch (NSException *e) {
                printf("  realtime failed: %s\n", [[e reason] UTF8String]);
            }
        }

        /* ===== 5. _ANEDeviceController ===== */
        printf("\n=== _ANEDeviceController ===\n");
        if (deviceControllerClass) {
            dump_class_methods(deviceControllerClass, "_ANEDeviceController", 15);

            @try {
                id dc = classGetObj(deviceControllerClass, @selector(sharedPrivilegedConnection));
                printf("  sharedPrivilegedConnection → %p\n", dc);
            } @catch (NSException *e) {
                printf("  sharedPrivilegedConnection: %s\n", [[e reason] UTF8String]);
            }
        }

        /* ===== 6. _ANEVirtualClient analysis ===== */
        printf("\n=== _ANEVirtualClient ===\n");
        dump_class_methods(virtualClientClass, "_ANEVirtualClient", 40);

        /* ===== 7. _ANEIOSurfaceObject ===== */
        printf("\n=== _ANEIOSurfaceObject ===\n");
        if (ioSurfaceObjClass) {
            dump_class_methods(ioSurfaceObjClass, "_ANEIOSurfaceObject", 20);

            /* Try creating one the way ANE does */
            @try {
                /* createIOSurfaceWithWidth:pixel_size:height: is a class method
                 * with integer parameters */
                typedef id (*CreateFn)(Class, SEL, NSInteger, NSInteger, NSInteger);
                CreateFn create = (CreateFn)objc_msgSend;
                SEL createSel = sel_registerName("createIOSurfaceWithWidth:pixel_size:height:");

                if (class_getClassMethod(ioSurfaceObjClass, createSel)) {
                    id surfObj = create(ioSurfaceObjClass, createSel, 224, 2, 224);
                    printf("  create(224, 2, 224) → %p\n", surfObj);

                    if (surfObj) {
                        /* Get ioSurface property */
                        id underlying = getObj(surfObj, sel_registerName("ioSurface"));
                        printf("  ioSurface → %p\n", underlying);

                        /* Get startOffset */
                        typedef NSInteger (*IntFn)(id, SEL);
                        IntFn getInt = (IntFn)objc_msgSend;
                        NSInteger offset = getInt(surfObj, sel_registerName("startOffset"));
                        printf("  startOffset → %ld\n", (long)offset);
                    }
                } else {
                    printf("  createIOSurfaceWithWidth:pixel_size:height: not found as class method\n");
                }

                /* Also try with bytesPerElement variant */
                SEL create4Sel = sel_registerName("createIOSurfaceWithWidth:pixel_size:height:bytesPerElement:");
                if (class_getClassMethod(ioSurfaceObjClass, create4Sel)) {
                    typedef id (*Create4Fn)(Class, SEL, NSInteger, NSInteger, NSInteger, NSInteger);
                    Create4Fn create4 = (Create4Fn)objc_msgSend;
                    id surfObj = create4(ioSurfaceObjClass, create4Sel, 224, 2, 224, 2);
                    printf("  create(224, 2, 224, 2) → %p\n", surfObj);
                }
            } @catch (NSException *e) {
                printf("  IOSurface creation: %s\n", [[e reason] UTF8String]);
            }
        }

        /* ===== 8. _ANEModel ===== */
        printf("\n=== _ANEModel ===\n");
        if (modelClass) {
            dump_class_methods(modelClass, "_ANEModel", 40);

            /* Try creating a minimal model */
            @try {
                id model = [[modelClass alloc] init];
                printf("  [[_ANEModel alloc] init] → %p\n", model);
                if (model) {
                    /* Get state */
                    typedef NSInteger (*IntFn)(id, SEL);
                    IntFn getInt = (IntFn)objc_msgSend;
                    NSInteger state = getInt(model, sel_registerName("state"));
                    printf("  state → %ld\n", (long)state);

                    id key = getObj(model, sel_registerName("key"));
                    printf("  key → %p (%s)\n", key, key ? [[key description] UTF8String] : "nil");

                    id url = getObj(model, sel_registerName("url"));
                    printf("  url → %p\n", url);
                }
            } @catch (NSException *e) {
                printf("  model creation: %s\n", [[e reason] UTF8String]);
            }
        }

        /* ===== 9. _ANEDaemonConnection detailed ===== */
        printf("\n=== _ANEDaemonConnection ===\n");
        if (daemonConnClass) {
            dump_class_methods(daemonConnClass, "_ANEDaemonConnection", 25);

            /* Try creating a user daemon connection */
            @try {
                id userConn = classGetObj(daemonConnClass, @selector(userDaemonConnection));
                printf("  userDaemonConnection → %p\n", userConn);
                if (userConn) {
                    BOOL restricted = getBOOL(userConn, @selector(restricted));
                    printf("  restricted → %s\n", restricted ? "YES" : "NO");
                }
            } @catch (NSException *e) {
                printf("  userDaemonConnection: %s\n", [[e reason] UTF8String]);
            }

            @try {
                id defaultConn = classGetObj(daemonConnClass, @selector(daemonConnection));
                printf("  daemonConnection → %p\n", defaultConn);
            } @catch (NSException *e) {
                printf("  daemonConnection: %s\n", [[e reason] UTF8String]);
            }
        }

        /* ===== 10. Compile test — try to compile a minimal model ===== */
        printf("\n=== Model Compile Test ===\n");
        if (client && modelClass) {
            @try {
                id model = [[modelClass alloc] init];
                if (model) {
                    NSError *error = nil;
                    NSDictionary *opts = @{};

                    typedef BOOL (*CompileFn)(id, SEL, id, id, unsigned int, NSError **);
                    CompileFn compile = (CompileFn)objc_msgSend;
                    BOOL result = compile(client,
                        sel_registerName("compileModel:options:qos:error:"),
                        model, opts, 0, &error);

                    printf("  compileModel → %s\n", result ? "YES" : "NO");
                    if (error) {
                        printf("  error: %s\n", [[error localizedDescription] UTF8String]);
                        printf("  domain: %s code: %ld\n",
                               [[error domain] UTF8String], (long)[error code]);
                    }
                }
            } @catch (NSException *e) {
                printf("  compile test: %s — %s\n",
                       [[e name] UTF8String], [[e reason] UTF8String]);
            }
        }

        printf("\n=== _ANEClient probe complete ===\n");
    }
    return 0;
}
