// ane_xpc_probe.m — Probe aned XPC service (com.apple.appleneuralengine)
// Authorized security research on MacBook Neo (A18 Pro)
// Tests unrestricted XPC methods from unprivileged process

#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>

// Forward declarations for private classes
@class _ANEModel, _ANEClient, _ANEChainingRequest, _ANEModelInstanceParameters;

// Protocol matching _ANEDaemonProtocol methods
@protocol ANEDaemonProtocol <NSObject>
@optional
- (void)compileModel:(id)model sandboxExtension:(NSString *)ext options:(NSDictionary *)opts qos:(unsigned int)qos withReply:(void(^)(BOOL, NSError *))reply;
- (void)loadModel:(id)model sandboxExtension:(NSString *)ext options:(NSDictionary *)opts qos:(unsigned int)qos withReply:(void(^)(BOOL, NSDictionary *, NSString *, NSError *))reply;
- (void)loadModelNewInstance:(id)model options:(NSDictionary *)opts modelInstParams:(id)params qos:(unsigned int)qos withReply:(void(^)(BOOL, NSDictionary *, unsigned long long, unsigned long long, char, NSString *, NSError *))reply;
- (void)unloadModel:(id)model options:(NSDictionary *)opts qos:(unsigned int)qos withReply:(void(^)(BOOL, NSError *))reply;
- (void)compiledModelExistsFor:(id)model withReply:(void(^)(BOOL))reply;
- (void)compiledModelExistsMatchingHash:(id)hash withReply:(void(^)(BOOL))reply;
- (void)purgeCompiledModel:(id)model withReply:(void(^)(BOOL))reply;
- (void)purgeCompiledModelMatchingHash:(id)hash withReply:(void(^)(BOOL))reply;
- (void)echo:(id)data withReply:(void(^)(id))reply;
- (void)beginRealTimeTaskWithReply:(void(^)(BOOL))reply;
- (void)endRealTimeTaskWithReply:(void(^)(BOOL))reply;
- (void)prepareChainingWithModel:(id)model options:(NSDictionary *)opts chainingReq:(id)req qos:(unsigned int)qos withReply:(void(^)(BOOL, NSError *))reply;
- (void)cacheURLIdentifierForModel:(id)model useSourceURL:(BOOL)use withReply:(void(^)(NSString *))reply;
@end

static void test_echo(NSXPCConnection *conn) {
    printf("\n=== Test 1: echo: ===\n");

    id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        printf("  [ERROR] XPC error: %s\n", [[error description] UTF8String]);
    }];

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    // Test with string
    @try {
        [proxy echo:@"PROBE_TEST_STRING" withReply:^(id result) {
            printf("  [SUCCESS] echo replied: %s (class: %s)\n",
                   [[result description] UTF8String],
                   [NSStringFromClass([result class]) UTF8String]);
            dispatch_semaphore_signal(sem);
        }];
        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
    } @catch (NSException *e) {
        printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
    }

    // Test with dictionary
    @try {
        NSDictionary *testDict = @{@"key": @"value", @"number": @42, @"nested": @{@"a": @1}};
        [proxy echo:testDict withReply:^(id result) {
            printf("  [SUCCESS] echo dict replied: %s\n", [[result description] UTF8String]);
            dispatch_semaphore_signal(sem);
        }];
        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
    } @catch (NSException *e) {
        printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
    }

    // Test with large data
    @try {
        NSMutableData *bigData = [NSMutableData dataWithLength:1024*1024]; // 1MB
        [proxy echo:bigData withReply:^(id result) {
            printf("  [SUCCESS] echo 1MB data replied: %lu bytes\n", (unsigned long)[result length]);
            dispatch_semaphore_signal(sem);
        }];
        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
    } @catch (NSException *e) {
        printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
    }
}

static void test_realtime(NSXPCConnection *conn) {
    printf("\n=== Test 2: beginRealTimeTask / endRealTimeTask ===\n");

    id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        printf("  [ERROR] XPC error: %s\n", [[error description] UTF8String]);
    }];

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    @try {
        [proxy beginRealTimeTaskWithReply:^(BOOL success) {
            printf("  [RESULT] beginRealTimeTask: %s\n", success ? "YES" : "NO");
            dispatch_semaphore_signal(sem);
        }];
        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
    } @catch (NSException *e) {
        printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
    }

    @try {
        [proxy endRealTimeTaskWithReply:^(BOOL success) {
            printf("  [RESULT] endRealTimeTask: %s\n", success ? "YES" : "NO");
            dispatch_semaphore_signal(sem);
        }];
        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
    } @catch (NSException *e) {
        printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
    }
}

static void test_compiled_model_exists(NSXPCConnection *conn) {
    printf("\n=== Test 3: compiledModelExistsFor: ===\n");

    id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        printf("  [ERROR] XPC error: %s\n", [[error description] UTF8String]);
    }];

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    // Try with nil model
    @try {
        [proxy compiledModelExistsFor:[NSNull null] withReply:^(BOOL exists) {
            printf("  [RESULT] compiledModelExistsFor(null): %s\n", exists ? "YES" : "NO");
            dispatch_semaphore_signal(sem);
        }];
        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
    } @catch (NSException *e) {
        printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
    }

    // Try with crafted model object (if _ANEModel can be instantiated)
    void *anefw = dlopen("/System/Library/PrivateFrameworks/AppleNeuralEngine.framework/AppleNeuralEngine", RTLD_NOW);
    if (anefw) {
        Class modelClass = NSClassFromString(@"_ANEModel");
        if (modelClass) {
            printf("  [INFO] _ANEModel class found, attempting alloc/init\n");
            @try {
                id model = [[modelClass alloc] init];
                if (model) {
                    printf("  [INFO] _ANEModel instance created: %s\n", [[model description] UTF8String]);
                    [proxy compiledModelExistsFor:model withReply:^(BOOL exists) {
                        printf("  [RESULT] compiledModelExistsFor(empty model): %s\n", exists ? "YES" : "NO");
                        dispatch_semaphore_signal(sem);
                    }];
                    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
                } else {
                    printf("  [INFO] _ANEModel alloc/init returned nil\n");
                }
            } @catch (NSException *e) {
                printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
            }
        }
    }

    // Try with hash
    @try {
        [proxy compiledModelExistsMatchingHash:@"0000000000000000" withReply:^(BOOL exists) {
            printf("  [RESULT] compiledModelExistsMatchingHash(zeros): %s\n", exists ? "YES" : "NO");
            dispatch_semaphore_signal(sem);
        }];
        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
    } @catch (NSException *e) {
        printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
    }
}

static void test_purge(NSXPCConnection *conn) {
    printf("\n=== Test 4: purgeCompiledModel: ===\n");

    id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        printf("  [ERROR] XPC error: %s\n", [[error description] UTF8String]);
    }];

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    @try {
        [proxy purgeCompiledModelMatchingHash:@"AAAAAAAAAAAAAAAA" withReply:^(BOOL success) {
            printf("  [RESULT] purgeCompiledModelMatchingHash: %s\n", success ? "YES" : "NO");
            dispatch_semaphore_signal(sem);
        }];
        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
    } @catch (NSException *e) {
        printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
    }
}

static void test_compile_model(NSXPCConnection *conn) {
    printf("\n=== Test 5: compileModel: (with crafted _ANEModel) ===\n");

    void *anefw = dlopen("/System/Library/PrivateFrameworks/AppleNeuralEngine.framework/AppleNeuralEngine", RTLD_NOW);
    if (!anefw) {
        printf("  [ERROR] Cannot load AppleNeuralEngine.framework\n");
        return;
    }

    Class modelClass = NSClassFromString(@"_ANEModel");
    if (!modelClass) {
        printf("  [ERROR] _ANEModel class not found\n");
        return;
    }

    // Enumerate _ANEModel methods
    printf("  [INFO] _ANEModel methods:\n");
    unsigned int methodCount = 0;
    Method *methods = class_copyMethodList(modelClass, &methodCount);
    for (unsigned int i = 0; i < methodCount && i < 30; i++) {
        SEL sel = method_getName(methods[i]);
        printf("    - %s\n", sel_getName(sel));
    }
    if (methodCount > 30) printf("    ... and %u more\n", methodCount - 30);
    free(methods);

    // Try to create model pointing to a dummy file
    @try {
        id model = [[modelClass alloc] init];
        if (!model) {
            printf("  [INFO] _ANEModel alloc/init returned nil\n");

            // Try initWithPath: or similar
            SEL initWithURL = NSSelectorFromString(@"initWithURL:");
            if ([modelClass instancesRespondToSelector:initWithURL]) {
                NSURL *dummyURL = [NSURL fileURLWithPath:@"/tmp/ane_probe_test.mlmodelc"];
                // Create dummy directory
                [[NSFileManager defaultManager] createDirectoryAtPath:@"/tmp/ane_probe_test.mlmodelc"
                                         withIntermediateDirectories:YES attributes:nil error:nil];
                model = [[modelClass alloc] performSelector:initWithURL withObject:dummyURL];
                printf("  [INFO] initWithURL: result: %s\n", model ? [[model description] UTF8String] : "nil");
            }
        }

        if (model) {
            id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
                printf("  [ERROR] XPC error: %s\n", [[error description] UTF8String]);
            }];

            dispatch_semaphore_t sem = dispatch_semaphore_create(0);

            [proxy compileModel:model sandboxExtension:nil options:@{} qos:0 withReply:^(BOOL success, NSError *error) {
                printf("  [RESULT] compileModel: success=%s error=%s\n",
                       success ? "YES" : "NO",
                       error ? [[error description] UTF8String] : "none");
                dispatch_semaphore_signal(sem);
            }];
            dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC));
        }
    } @catch (NSException *e) {
        printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
    }
}

static void test_load_model(NSXPCConnection *conn) {
    printf("\n=== Test 6: loadModel: ===\n");

    void *anefw = dlopen("/System/Library/PrivateFrameworks/AppleNeuralEngine.framework/AppleNeuralEngine", RTLD_NOW);
    if (!anefw) return;

    Class modelClass = NSClassFromString(@"_ANEModel");
    if (!modelClass) return;

    @try {
        id model = [[modelClass alloc] init];
        if (!model) {
            printf("  [INFO] Cannot create _ANEModel, trying alternative init\n");
            return;
        }

        id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
            printf("  [ERROR] XPC error: %s\n", [[error description] UTF8String]);
        }];

        dispatch_semaphore_t sem = dispatch_semaphore_create(0);

        [proxy loadModel:model sandboxExtension:nil options:@{} qos:0
            withReply:^(BOOL success, NSDictionary *info, NSString *str, NSError *error) {
                printf("  [RESULT] loadModel: success=%s info=%s str=%s error=%s\n",
                       success ? "YES" : "NO",
                       info ? [[info description] UTF8String] : "nil",
                       str ? [str UTF8String] : "nil",
                       error ? [[error description] UTF8String] : "none");
                dispatch_semaphore_signal(sem);
            }];
        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC));
    } @catch (NSException *e) {
        printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
    }
}

static void test_cache_url(NSXPCConnection *conn) {
    printf("\n=== Test 7: cacheURLIdentifierForModel: ===\n");

    void *anefw = dlopen("/System/Library/PrivateFrameworks/AppleNeuralEngine.framework/AppleNeuralEngine", RTLD_NOW);
    if (!anefw) return;

    Class modelClass = NSClassFromString(@"_ANEModel");
    if (!modelClass) return;

    @try {
        id model = [[modelClass alloc] init];
        if (!model) return;

        id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
            printf("  [ERROR] XPC error: %s\n", [[error description] UTF8String]);
        }];

        dispatch_semaphore_t sem = dispatch_semaphore_create(0);

        [proxy cacheURLIdentifierForModel:model useSourceURL:YES withReply:^(NSString *url) {
            printf("  [RESULT] cacheURLIdentifier: %s\n", url ? [url UTF8String] : "nil");
            dispatch_semaphore_signal(sem);
        }];
        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
    } @catch (NSException *e) {
        printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
    }
}

static void enumerate_ane_classes(void) {
    printf("\n=== Enumerating ANE Private Classes ===\n");

    void *anefw = dlopen("/System/Library/PrivateFrameworks/AppleNeuralEngine.framework/AppleNeuralEngine", RTLD_NOW);
    if (!anefw) {
        printf("  [ERROR] Cannot load AppleNeuralEngine.framework\n");
        return;
    }

    // Key classes to check
    const char *classNames[] = {
        "_ANEModel", "_ANEClient", "_ANEServer", "_ANEDaemonInterface",
        "_ANEDaemonInterfacePrivate", "_ANEVirtualClient", "_ANEDeviceController",
        "_ANEIOSurfaceObject", "_ANEChainingRequest", "_ANEModelInstanceParameters",
        "_ANECompilerOptions", "_ANERequest", "_ANEModelProvider",
        NULL
    };

    for (int i = 0; classNames[i]; i++) {
        Class cls = NSClassFromString([NSString stringWithUTF8String:classNames[i]]);
        if (cls) {
            unsigned int count = 0;
            Method *methods = class_copyMethodList(cls, &count);
            printf("  %s: %u instance methods\n", classNames[i], count);
            for (unsigned int j = 0; j < count && j < 10; j++) {
                printf("    - %s\n", sel_getName(method_getName(methods[j])));
            }
            if (count > 10) printf("    ... and %u more\n", count - 10);
            free(methods);

            // Class methods
            unsigned int ccount = 0;
            Method *cmethods = class_copyMethodList(object_getClass(cls), &ccount);
            if (ccount > 0) {
                printf("    + %u class methods\n", ccount);
                for (unsigned int j = 0; j < ccount && j < 5; j++) {
                    printf("    + %s\n", sel_getName(method_getName(cmethods[j])));
                }
                if (ccount > 5) printf("    ... and %u more\n", ccount - 5);
            }
            free(cmethods);
        } else {
            printf("  %s: NOT FOUND\n", classNames[i]);
        }
    }
}

static NSXPCInterface *build_daemon_interface(void) {
    // Try to use _ANEDaemonInterface to build the proper NSXPCInterface
    void *anefw = dlopen("/System/Library/PrivateFrameworks/AppleNeuralEngine.framework/AppleNeuralEngine", RTLD_NOW);
    if (!anefw) return nil;

    // Try calling _ANEDaemonInterface class methods
    Class ifaceClass = NSClassFromString(@"_ANEDaemonInterface");
    if (ifaceClass) {
        printf("  [INFO] Found _ANEDaemonInterface, checking for interface builder methods\n");

        SEL unrestricted = NSSelectorFromString(@"unrestricted");
        SEL unrestrictedInterface = NSSelectorFromString(@"unrestrictedInterface");
        SEL daemonInterface = NSSelectorFromString(@"daemonInterface");

        NSXPCInterface *iface = nil;

        if ([ifaceClass respondsToSelector:unrestricted]) {
            printf("  [INFO] Calling +[_ANEDaemonInterface unrestricted]\n");
            iface = [ifaceClass performSelector:unrestricted];
        } else if ([ifaceClass respondsToSelector:unrestrictedInterface]) {
            printf("  [INFO] Calling +[_ANEDaemonInterface unrestrictedInterface]\n");
            iface = [ifaceClass performSelector:unrestrictedInterface];
        } else if ([ifaceClass respondsToSelector:daemonInterface]) {
            printf("  [INFO] Calling +[_ANEDaemonInterface daemonInterface]\n");
            iface = [ifaceClass performSelector:daemonInterface];
        }

        if (iface) {
            printf("  [SUCCESS] Got NSXPCInterface: %s\n", [[iface description] UTF8String]);
            return iface;
        }

        // List all class methods
        unsigned int count = 0;
        Method *methods = class_copyMethodList(object_getClass(ifaceClass), &count);
        printf("  [INFO] _ANEDaemonInterface class methods (%u):\n", count);
        for (unsigned int i = 0; i < count; i++) {
            printf("    + %s\n", sel_getName(method_getName(methods[i])));
        }
        free(methods);
    }

    return nil;
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== ANE XPC Probe (com.apple.appleneuralengine) ===\n");
        printf("Target: MacBook Neo (A18 Pro / t8140)\n");
        printf("PID: %d, UID: %d\n\n", getpid(), getuid());

        // Step 1: Enumerate classes
        enumerate_ane_classes();

        // Step 2: Build XPC interface
        printf("\n=== Building XPC Interface ===\n");
        NSXPCInterface *iface = build_daemon_interface();

        if (!iface) {
            printf("  [FALLBACK] Building interface from protocol manually\n");
            iface = [NSXPCInterface interfaceWithProtocol:@protocol(ANEDaemonProtocol)];
        }

        // Step 3: Connect to aned
        printf("\n=== Connecting to com.apple.appleneuralengine ===\n");
        NSXPCConnection *conn = [[NSXPCConnection alloc]
            initWithMachServiceName:@"com.apple.appleneuralengine"
            options:0];

        conn.remoteObjectInterface = iface;
        conn.interruptionHandler = ^{
            printf("  [WARN] XPC connection interrupted\n");
        };
        conn.invalidationHandler = ^{
            printf("  [WARN] XPC connection invalidated\n");
        };

        [conn resume];
        printf("  [INFO] Connection resumed\n");

        // Step 4: Run tests
        test_echo(conn);
        test_realtime(conn);
        test_compiled_model_exists(conn);
        test_purge(conn);
        test_cache_url(conn);
        test_compile_model(conn);
        test_load_model(conn);

        // Step 5: Try using _ANEClient directly (higher-level API)
        printf("\n=== Test 8: _ANEClient XPC path ===\n");
        Class clientClass = NSClassFromString(@"_ANEClient");
        if (clientClass) {
            @try {
                // sharedConnection uses XPC internally
                SEL shared = NSSelectorFromString(@"sharedConnection");
                if ([clientClass respondsToSelector:shared]) {
                    id client = [clientClass performSelector:shared];
                    printf("  [INFO] _ANEClient.sharedConnection: %s\n",
                           client ? [[client description] UTF8String] : "nil");

                    // Try echo through _ANEClient
                    SEL echoSel = NSSelectorFromString(@"echo:withReply:");
                    if ([client respondsToSelector:echoSel]) {
                        printf("  [INFO] _ANEClient responds to echo:withReply:\n");
                    }
                }
            } @catch (NSException *e) {
                printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
            }
        }

        // Give time for async replies
        [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:3.0]];

        [conn invalidate];
        printf("\n=== Probe complete ===\n");
    }
    return 0;
}
