// ane_xpc_client_probe.m — Probe ANE via _ANEClient (wraps XPC properly)
// Authorized security research on MacBook Neo (A18 Pro)

#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#import <IOSurface/IOSurface.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <stdio.h>
#include <sys/time.h>

static double now_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

static void dump_methods(Class cls, const char *label, int limit) {
    unsigned int count = 0;
    Method *methods = class_copyMethodList(cls, &count);
    printf("  %s: %u methods\n", label, count);
    for (unsigned int i = 0; i < count && i < (unsigned)limit; i++) {
        printf("    %s %s\n", class_isMetaClass(cls) ? "+" : "-",
               sel_getName(method_getName(methods[i])));
    }
    if (count > (unsigned)limit) printf("    ... +%u more\n", count - limit);
    free(methods);
}

static id create_model_at_url(NSURL *url, NSString *key) {
    Class modelClass = NSClassFromString(@"_ANEModel");
    if (!modelClass) return nil;

    SEL modelAtURL = NSSelectorFromString(@"modelAtURL:key:");
    if ([modelClass respondsToSelector:modelAtURL]) {
        // Use NSInvocation to avoid performSelector limitations
        NSMethodSignature *sig = [modelClass methodSignatureForSelector:modelAtURL];
        NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
        [inv setTarget:modelClass];
        [inv setSelector:modelAtURL];
        [inv setArgument:&url atIndex:2];
        [inv setArgument:&key atIndex:3];
        [inv invoke];
        id __unsafe_unretained result = nil;
        [inv getReturnValue:&result];
        return result;
    }
    return nil;
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== ANE XPC Client Probe (_ANEClient path) ===\n");
        printf("Target: MacBook Neo (A18 Pro / t8140)\n");
        printf("PID: %d, UID: %d\n\n", getpid(), getuid());

        // Load framework
        void *anefw = dlopen("/System/Library/PrivateFrameworks/AppleNeuralEngine.framework/AppleNeuralEngine", RTLD_NOW);
        if (!anefw) {
            printf("[FATAL] Cannot load AppleNeuralEngine.framework\n");
            return 1;
        }

        Class clientClass = NSClassFromString(@"_ANEClient");
        Class modelClass = NSClassFromString(@"_ANEModel");
        Class virtualClass = NSClassFromString(@"_ANEVirtualClient");

        if (!clientClass || !modelClass) {
            printf("[FATAL] Required classes not found\n");
            return 1;
        }

        // === Test 1: Get shared connections ===
        printf("=== Test 1: _ANEClient connections ===\n");
        id client = nil;
        id privClient = nil;

        @try {
            SEL shared = NSSelectorFromString(@"sharedConnection");
            SEL sharedPriv = NSSelectorFromString(@"sharedPrivateConnection");

            if ([clientClass respondsToSelector:shared]) {
                client = [clientClass performSelector:shared];
                printf("  sharedConnection: %s\n", client ? "SUCCESS" : "nil");
            }
            if ([clientClass respondsToSelector:sharedPriv]) {
                privClient = [clientClass performSelector:sharedPriv];
                printf("  sharedPrivateConnection: %s\n", privClient ? "SUCCESS" : "nil");
            }
        } @catch (NSException *e) {
            printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
        }

        if (!client) {
            printf("[FATAL] Cannot get _ANEClient.sharedConnection\n");
            return 1;
        }

        // Dump _ANEClient methods for reference
        dump_methods(clientClass, "_ANEClient instance", 50);
        dump_methods(object_getClass(clientClass), "_ANEClient class", 10);

        // === Test 2: echo ===
        printf("\n=== Test 2: echo via _ANEClient ===\n");
        @try {
            SEL echoSel = NSSelectorFromString(@"echo:");
            SEL echoReply = NSSelectorFromString(@"echo:withReply:");

            if ([client respondsToSelector:echoSel]) {
                printf("  Responds to echo: YES\n");
            }
            if ([client respondsToSelector:echoReply]) {
                printf("  Responds to echo:withReply: YES\n");
            }

            // _ANEClient likely wraps echo synchronously
            // Check for echoWithModel or similar
            SEL echoModel = NSSelectorFromString(@"echoWithModel:");
            if ([client respondsToSelector:echoModel]) {
                printf("  Responds to echoWithModel: YES\n");
            }
        } @catch (NSException *e) {
            printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
        }

        // === Test 3: beginRealTimeTask / endRealTimeTask ===
        printf("\n=== Test 3: Real-time task ===\n");
        @try {
            SEL beginRT = NSSelectorFromString(@"beginRealTimeTask");
            SEL endRT = NSSelectorFromString(@"endRealTimeTask");

            if ([client respondsToSelector:beginRT]) {
                double t0 = now_ms();
                BOOL result = ((BOOL(*)(id,SEL))objc_msgSend)(client, beginRT);
                double t1 = now_ms();
                printf("  beginRealTimeTask: %s (%.1fms)\n", result ? "YES" : "NO", t1-t0);
            }
            if ([client respondsToSelector:endRT]) {
                double t0 = now_ms();
                BOOL result = ((BOOL(*)(id,SEL))objc_msgSend)(client, endRT);
                double t1 = now_ms();
                printf("  endRealTimeTask: %s (%.1fms)\n", result ? "YES" : "NO", t1-t0);
            }
        } @catch (NSException *e) {
            printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
        }

        // === Test 4: Create _ANEModel and test compile/load ===
        printf("\n=== Test 4: _ANEModel creation ===\n");

        // Create a dummy mlmodelc directory structure
        NSString *dummyPath = @"/tmp/ane_xpc_probe_test.mlmodelc";
        [[NSFileManager defaultManager] createDirectoryAtPath:dummyPath
                                  withIntermediateDirectories:YES attributes:nil error:nil];
        // Write a minimal model.mil file
        [@"program(1.0.0) {\n  func main(x: tensor<Float16, [1,1]>) -> tensor<Float16, [1,1]> {\n    return x;\n  }\n}\n"
            writeToFile:[dummyPath stringByAppendingPathComponent:@"model.mil"]
            atomically:YES encoding:NSUTF8StringEncoding error:nil];

        NSURL *modelURL = [NSURL fileURLWithPath:dummyPath];
        id model = create_model_at_url(modelURL, @"test_probe_model");

        if (model) {
            printf("  _ANEModel created: %s\n", [[model description] UTF8String]);

            // Test compiledModelExistsFor:
            printf("\n=== Test 5: compiledModelExistsFor: ===\n");
            @try {
                SEL existsSel = NSSelectorFromString(@"compiledModelExistsFor:");
                if ([client respondsToSelector:existsSel]) {
                    BOOL exists = ((BOOL(*)(id,SEL,id))objc_msgSend)(client, existsSel, model);
                    printf("  compiledModelExistsFor: %s\n", exists ? "YES" : "NO");
                }
            } @catch (NSException *e) {
                printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
            }

            // Test compileModel:options:qos:error:
            printf("\n=== Test 6: compileModel: ===\n");
            @try {
                SEL compileSel = NSSelectorFromString(@"compileModel:options:qos:error:");
                if ([client respondsToSelector:compileSel]) {
                    printf("  Responds to compileModel:options:qos:error: YES\n");
                    NSError *error = nil;
                    double t0 = now_ms();

                    NSMethodSignature *sig = [client methodSignatureForSelector:compileSel];
                    NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
                    [inv setTarget:client];
                    [inv setSelector:compileSel];
                    [inv setArgument:&model atIndex:2];
                    NSDictionary *opts = @{};
                    [inv setArgument:&opts atIndex:3];
                    unsigned int qos = 0;
                    [inv setArgument:&qos atIndex:4];
                    [inv setArgument:&error atIndex:5];
                    [inv invoke];

                    BOOL result = NO;
                    [inv getReturnValue:&result];
                    double t1 = now_ms();

                    printf("  compileModel result: %s (%.1fms)\n", result ? "YES" : "NO", t1-t0);
                    if (error) {
                        printf("  error: %s\n", [[error description] UTF8String]);
                    }
                } else {
                    printf("  Does not respond to compileModel:options:qos:error:\n");
                }
            } @catch (NSException *e) {
                printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
            }

            // Test loadModel
            printf("\n=== Test 7: loadModel: ===\n");
            @try {
                SEL loadSel = NSSelectorFromString(@"loadModel:options:qos:error:");
                if ([client respondsToSelector:loadSel]) {
                    printf("  Responds to loadModel:options:qos:error: YES\n");
                    NSError *error = nil;

                    NSMethodSignature *sig = [client methodSignatureForSelector:loadSel];
                    NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
                    [inv setTarget:client];
                    [inv setSelector:loadSel];
                    [inv setArgument:&model atIndex:2];
                    NSDictionary *opts = @{};
                    [inv setArgument:&opts atIndex:3];
                    unsigned int qos = 0;
                    [inv setArgument:&qos atIndex:4];
                    [inv setArgument:&error atIndex:5];
                    [inv invoke];

                    BOOL result = NO;
                    [inv getReturnValue:&result];
                    printf("  loadModel result: %s\n", result ? "YES" : "NO");
                    if (error) {
                        printf("  error: %s\n", [[error description] UTF8String]);
                    }
                }
            } @catch (NSException *e) {
                printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
            }

            // Test unloadModel
            printf("\n=== Test 8: unloadModel: ===\n");
            @try {
                SEL unloadSel = NSSelectorFromString(@"unloadModel:options:qos:error:");
                if ([client respondsToSelector:unloadSel]) {
                    printf("  Responds to unloadModel:options:qos:error: YES\n");
                    NSError *error = nil;

                    NSMethodSignature *sig = [client methodSignatureForSelector:unloadSel];
                    NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
                    [inv setTarget:client];
                    [inv setSelector:unloadSel];
                    [inv setArgument:&model atIndex:2];
                    NSDictionary *opts = @{};
                    [inv setArgument:&opts atIndex:3];
                    unsigned int qos = 0;
                    [inv setArgument:&qos atIndex:4];
                    [inv setArgument:&error atIndex:5];
                    [inv invoke];

                    BOOL result = NO;
                    [inv getReturnValue:&result];
                    printf("  unloadModel result: %s\n", result ? "YES" : "NO");
                    if (error) {
                        printf("  error: %s\n", [[error description] UTF8String]);
                    }
                }
            } @catch (NSException *e) {
                printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
            }
        } else {
            printf("  _ANEModel creation FAILED (modelAtURL:key: returned nil)\n");

            // Try all factory methods
            printf("\n  Trying alternative _ANEModel factory methods:\n");
            unsigned int count = 0;
            Method *methods = class_copyMethodList(object_getClass(modelClass), &count);
            for (unsigned int i = 0; i < count; i++) {
                SEL sel = method_getName(methods[i]);
                const char *name = sel_getName(sel);
                if (strstr(name, "model") || strstr(name, "Model") ||
                    strstr(name, "init") || strstr(name, "new") ||
                    strstr(name, "create") || strstr(name, "Create")) {
                    printf("    + %s\n", name);
                }
            }
            free(methods);

            // Try modelWithCacheURLIdentifier:
            SEL cacheInit = NSSelectorFromString(@"modelWithCacheURLIdentifier:");
            if ([modelClass respondsToSelector:cacheInit]) {
                @try {
                    NSMethodSignature *sig = [modelClass methodSignatureForSelector:cacheInit];
                    NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
                    [inv setTarget:modelClass];
                    [inv setSelector:cacheInit];
                    NSString *cacheId = @"test_cache_id";
                    [inv setArgument:&cacheId atIndex:2];
                    [inv invoke];
                    id __unsafe_unretained result = nil;
                    [inv getReturnValue:&result];
                    printf("    modelWithCacheURLIdentifier: %s\n", result ? [[result description] UTF8String] : "nil");
                } @catch (NSException *e) {
                    printf("    [EXCEPTION] %s\n", [[e reason] UTF8String]);
                }
            }

            // Try modelAtURLWithSourceURL:
            SEL sourceInit = NSSelectorFromString(@"modelAtURLWithSourceURL:sourceURL:key:cacheURLIdentifier:");
            if ([modelClass respondsToSelector:sourceInit]) {
                @try {
                    NSMethodSignature *sig = [modelClass methodSignatureForSelector:sourceInit];
                    NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
                    [inv setTarget:modelClass];
                    [inv setSelector:sourceInit];
                    NSURL *url = [NSURL fileURLWithPath:dummyPath];
                    [inv setArgument:&url atIndex:2];
                    [inv setArgument:&url atIndex:3];
                    NSString *key = @"test_key";
                    [inv setArgument:&key atIndex:4];
                    NSString *cacheId = @"test_cache";
                    [inv setArgument:&cacheId atIndex:5];
                    [inv invoke];
                    id __unsafe_unretained result = nil;
                    [inv getReturnValue:&result];
                    printf("    modelAtURLWithSourceURL: %s\n", result ? [[result description] UTF8String] : "nil");
                    if (result) {
                        model = result;
                    }
                } @catch (NSException *e) {
                    printf("    [EXCEPTION] %s\n", [[e reason] UTF8String]);
                }
            }
        }

        // === Test 9: _ANEVirtualClient (direct IOKit path via XPC) ===
        printf("\n=== Test 9: _ANEVirtualClient ===\n");
        if (virtualClass) {
            @try {
                // Check if it can init without entitlements
                id vc = [[virtualClass alloc] init];
                printf("  alloc/init: %s\n", vc ? [[vc description] UTF8String] : "nil");

                if (vc) {
                    SEL hasANE = NSSelectorFromString(@"hasANE");
                    if ([vc respondsToSelector:hasANE]) {
                        BOOL has = ((BOOL(*)(id,SEL))objc_msgSend)(vc, hasANE);
                        printf("  hasANE: %s\n", has ? "YES" : "NO");
                    }
                }
            } @catch (NSException *e) {
                printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
            }
        }

        // === Test 10: Rapid connection stress test (resource exhaustion) ===
        printf("\n=== Test 10: Connection stress test (100 rapid connections) ===\n");
        @try {
            int success_count = 0;
            double t0 = now_ms();
            for (int i = 0; i < 100; i++) {
                SEL shared = NSSelectorFromString(@"sharedConnection");
                id c = [clientClass performSelector:shared];
                if (c) success_count++;
            }
            double t1 = now_ms();
            printf("  100 sharedConnection calls: %d succeeded in %.1fms (%.1fus/call)\n",
                   success_count, t1-t0, (t1-t0)*1000.0/100.0);
        } @catch (NSException *e) {
            printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
        }

        // === Test 11: Probe _ANEDeviceController ===
        printf("\n=== Test 11: _ANEDeviceController ===\n");
        Class dcClass = NSClassFromString(@"_ANEDeviceController");
        if (dcClass) {
            @try {
                SEL sharedPriv = NSSelectorFromString(@"sharedPrivilegedConnection");
                if ([dcClass respondsToSelector:sharedPriv]) {
                    id dc = [dcClass performSelector:sharedPriv];
                    printf("  sharedPrivilegedConnection: %s\n", dc ? "SUCCESS (non-nil)" : "nil");
                    if (dc) {
                        SEL isPriv = NSSelectorFromString(@"isPrivileged");
                        if ([dc respondsToSelector:isPriv]) {
                            BOOL priv = ((BOOL(*)(id,SEL))objc_msgSend)(dc, isPriv);
                            printf("  isPrivileged: %s\n", priv ? "YES" : "NO");
                        }
                    }
                }
            } @catch (NSException *e) {
                printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
            }
        }

        // Clean up
        [[NSFileManager defaultManager] removeItemAtPath:dummyPath error:nil];

        printf("\n=== Probe complete ===\n");
    }
    return 0;
}
