// ane_xpc_safe_probe.m — Safe ANE XPC probe with correct method signatures
// Authorized security research on MacBook Neo (A18 Pro)

#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#import <objc/message.h>
#include <dlfcn.h>
#include <stdio.h>
#include <sys/time.h>

static double now_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

static void dump_method_signature(id obj, SEL sel, const char *label) {
    if (![obj respondsToSelector:sel]) {
        printf("  %s: does not respond\n", label);
        return;
    }
    NSMethodSignature *sig = [obj methodSignatureForSelector:sel];
    printf("  %s: ret=%s nargs=%lu", label, [sig methodReturnType], (unsigned long)[sig numberOfArguments]);
    for (NSUInteger i = 0; i < [sig numberOfArguments]; i++) {
        printf(" arg%lu=%s", (unsigned long)i, [sig getArgumentTypeAtIndex:i]);
    }
    printf("\n");
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== ANE XPC Safe Probe ===\n");
        printf("PID: %d, UID: %d\n\n", getpid(), getuid());

        void *anefw = dlopen("/System/Library/PrivateFrameworks/AppleNeuralEngine.framework/AppleNeuralEngine", RTLD_NOW);
        if (!anefw) { printf("[FATAL] Cannot load framework\n"); return 1; }

        Class clientClass = NSClassFromString(@"_ANEClient");
        Class modelClass = NSClassFromString(@"_ANEModel");

        id client = [clientClass performSelector:NSSelectorFromString(@"sharedConnection")];
        if (!client) { printf("[FATAL] No client\n"); return 1; }

        // === Step 1: Dump all method signatures ===
        printf("=== Method Signatures ===\n");
        const char *methods[] = {
            "echo:",
            "beginRealTimeTask",
            "endRealTimeTask",
            "compiledModelExistsFor:",
            "compiledModelExistsMatchingHash:",
            "purgeCompiledModel:",
            "purgeCompiledModelMatchingHash:",
            "compileModel:options:qos:error:",
            "loadModel:options:qos:error:",
            "unloadModel:options:qos:error:",
            "loadModelNewInstance:options:modelInstParams:qos:error:",
            "prepareChainingWithModel:options:chainingReq:qos:error:",
            "evaluateWithModel:options:request:qos:error:",
            "mapIOSurfacesWithModel:request:cacheInference:error:",
            "sessionHintWithModel:hint:options:report:error:",
            "isVirtualClient",
            "allowRestrictedAccess",
            "isRootDaemon",
            "isAnetoolRootDaemonConnection",
            "buffersReadyWithModel:inputBuffers:options:qos:error:",
            "enqueueSetsWithModel:outputSet:options:qos:error:",
            "doEvaluateDirectWithModel:options:request:qos:error:",
            NULL
        };

        for (int i = 0; methods[i]; i++) {
            dump_method_signature(client, NSSelectorFromString([NSString stringWithUTF8String:methods[i]]), methods[i]);
        }

        // === Step 2: Test safe methods ===
        printf("\n=== Test: isVirtualClient ===\n");
        SEL ivSel = NSSelectorFromString(@"isVirtualClient");
        if ([client respondsToSelector:ivSel]) {
            BOOL val = ((BOOL(*)(id,SEL))objc_msgSend)(client, ivSel);
            printf("  isVirtualClient: %s\n", val ? "YES" : "NO");
        }

        printf("\n=== Test: allowRestrictedAccess ===\n");
        SEL arSel = NSSelectorFromString(@"allowRestrictedAccess");
        if ([client respondsToSelector:arSel]) {
            BOOL val = ((BOOL(*)(id,SEL))objc_msgSend)(client, arSel);
            printf("  allowRestrictedAccess: %s\n", val ? "YES" : "NO");
        }

        printf("\n=== Test: isRootDaemon ===\n");
        SEL rdSel = NSSelectorFromString(@"isRootDaemon");
        if ([client respondsToSelector:rdSel]) {
            BOOL val = ((BOOL(*)(id,SEL))objc_msgSend)(client, rdSel);
            printf("  isRootDaemon: %s\n", val ? "YES" : "NO");
        }

        printf("\n=== Test: isAnetoolRootDaemonConnection ===\n");
        SEL ardc = NSSelectorFromString(@"isAnetoolRootDaemonConnection");
        if ([client respondsToSelector:ardc]) {
            BOOL val = ((BOOL(*)(id,SEL))objc_msgSend)(client, ardc);
            printf("  isAnetoolRootDaemonConnection: %s\n", val ? "YES" : "NO");
        }

        // === Step 3: Test echo with correct signature ===
        printf("\n=== Test: echo: ===\n");
        SEL echoSel = NSSelectorFromString(@"echo:");
        if ([client respondsToSelector:echoSel]) {
            NSMethodSignature *sig = [client methodSignatureForSelector:echoSel];
            const char *retType = [sig methodReturnType];
            printf("  echo: return type = '%s' (%s)\n", retType,
                   retType[0] == 'v' ? "void" :
                   retType[0] == '@' ? "object" :
                   retType[0] == 'B' ? "BOOL" : "other");

            if (retType[0] == 'v') {
                // void return — fire and forget
                printf("  echo: is void — calling with string...\n");
                ((void(*)(id,SEL,id))objc_msgSend)(client, echoSel, @"PROBE_TEST");
                printf("  echo: returned (no crash)\n");
            } else if (retType[0] == '@') {
                // object return
                id result = ((id(*)(id,SEL,id))objc_msgSend)(client, echoSel, @"PROBE_TEST");
                printf("  echo result: %s\n", result ? [[result description] UTF8String] : "nil");
            } else if (retType[0] == 'B') {
                BOOL result = ((BOOL(*)(id,SEL,id))objc_msgSend)(client, echoSel, @"PROBE_TEST");
                printf("  echo result: %s\n", result ? "YES" : "NO");
            }
        }

        // === Step 4: Test beginRealTimeTask / endRealTimeTask ===
        printf("\n=== Test: beginRealTimeTask / endRealTimeTask ===\n");
        SEL beginRT = NSSelectorFromString(@"beginRealTimeTask");
        SEL endRT = NSSelectorFromString(@"endRealTimeTask");

        if ([client respondsToSelector:beginRT]) {
            NSMethodSignature *sig = [client methodSignatureForSelector:beginRT];
            const char *retType = [sig methodReturnType];
            printf("  beginRealTimeTask return type: '%s'\n", retType);

            if (retType[0] == 'B') {
                double t0 = now_ms();
                BOOL r = ((BOOL(*)(id,SEL))objc_msgSend)(client, beginRT);
                double t1 = now_ms();
                printf("  beginRealTimeTask: %s (%.1fms)\n", r ? "YES" : "NO", t1-t0);
            } else if (retType[0] == 'v') {
                double t0 = now_ms();
                ((void(*)(id,SEL))objc_msgSend)(client, beginRT);
                double t1 = now_ms();
                printf("  beginRealTimeTask: void (%.1fms)\n", t1-t0);
            }
        }

        if ([client respondsToSelector:endRT]) {
            NSMethodSignature *sig = [client methodSignatureForSelector:endRT];
            const char *retType = [sig methodReturnType];
            if (retType[0] == 'B') {
                BOOL r = ((BOOL(*)(id,SEL))objc_msgSend)(client, endRT);
                printf("  endRealTimeTask: %s\n", r ? "YES" : "NO");
            }
        }

        // === Step 5: Create _ANEModel and test operations ===
        printf("\n=== Test: _ANEModel operations ===\n");
        NSString *dummyPath = @"/tmp/ane_safe_probe_model.mlmodelc";
        [[NSFileManager defaultManager] createDirectoryAtPath:dummyPath
                                  withIntermediateDirectories:YES attributes:nil error:nil];

        // Create minimal espresso model
        NSDictionary *netDict = @{
            @"format_version": @1,
            @"properties": @{},
            @"layers": @[@{@"name": @"input", @"type": @"copy", @"bottom": @"data", @"top": @"output"}],
            @"storage_order": @0,
        };
        [netDict writeToFile:[dummyPath stringByAppendingPathComponent:@"model.espresso.net"] atomically:YES];
        NSDictionary *shapeDict = @{
            @"layer_shapes": @{
                @"data": @{@"k": @1, @"w": @1, @"h": @1, @"n": @1},
                @"output": @{@"k": @1, @"w": @1, @"h": @1, @"n": @1},
            },
        };
        [shapeDict writeToFile:[dummyPath stringByAppendingPathComponent:@"model.espresso.shape"] atomically:YES];
        [[NSData data] writeToFile:[dummyPath stringByAppendingPathComponent:@"model.espresso.weights"] atomically:YES];

        NSURL *modelURL = [NSURL fileURLWithPath:dummyPath];
        SEL modelAtURL = NSSelectorFromString(@"modelAtURL:key:");
        NSMethodSignature *msig = [modelClass methodSignatureForSelector:modelAtURL];
        NSInvocation *minv = [NSInvocation invocationWithMethodSignature:msig];
        [minv setTarget:modelClass];
        [minv setSelector:modelAtURL];
        [minv setArgument:&modelURL atIndex:2];
        NSString *key = @"safe_probe_model";
        [minv setArgument:&key atIndex:3];
        [minv invoke];
        id __unsafe_unretained model = nil;
        [minv getReturnValue:&model];

        if (model) {
            printf("  Model: %s\n", [[model description] UTF8String]);

            // compiledModelExistsFor:
            SEL existsSel = NSSelectorFromString(@"compiledModelExistsFor:");
            if ([client respondsToSelector:existsSel]) {
                NSMethodSignature *sig = [client methodSignatureForSelector:existsSel];
                printf("  compiledModelExistsFor: ret=%s\n", [sig methodReturnType]);
                BOOL exists = ((BOOL(*)(id,SEL,id))objc_msgSend)(client, existsSel, model);
                printf("  compiledModelExistsFor: %s\n", exists ? "YES" : "NO");
            }

            // compileModel:options:qos:error:
            printf("\n  --- compileModel ---\n");
            SEL compileSel = NSSelectorFromString(@"compileModel:options:qos:error:");
            if ([client respondsToSelector:compileSel]) {
                NSMethodSignature *sig = [client methodSignatureForSelector:compileSel];
                printf("  compileModel sig: ret=%s nargs=%lu\n", [sig methodReturnType], (unsigned long)[sig numberOfArguments]);
                for (NSUInteger i = 0; i < [sig numberOfArguments]; i++) {
                    printf("    arg%lu: %s\n", (unsigned long)i, [sig getArgumentTypeAtIndex:i]);
                }

                // Call it properly based on signature
                NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
                [inv setTarget:client];
                [inv setSelector:compileSel];
                [inv setArgument:&model atIndex:2];
                NSDictionary *opts = @{};
                [inv setArgument:&opts atIndex:3];
                unsigned int qos = 0;
                [inv setArgument:&qos atIndex:4];
                // arg5 is NSError** — set to NULL pointer address
                __autoreleasing NSError *error = nil;
                NSError * __autoreleasing *errorPtr = &error;
                [inv setArgument:&errorPtr atIndex:5];

                double t0 = now_ms();
                @try {
                    [inv invoke];
                    double t1 = now_ms();

                    const char *retType = [sig methodReturnType];
                    if (retType[0] == 'B') {
                        BOOL result = NO;
                        [inv getReturnValue:&result];
                        printf("  compileModel: %s (%.1fms)\n", result ? "YES" : "NO", t1-t0);
                    } else if (retType[0] == 'c') {
                        char result = 0;
                        [inv getReturnValue:&result];
                        printf("  compileModel: %d (%.1fms)\n", (int)result, t1-t0);
                    }
                    if (error) {
                        printf("  error: domain=%s code=%ld\n  desc=%s\n",
                               [[error domain] UTF8String], (long)[error code],
                               [[error localizedDescription] UTF8String]);
                        // Check userInfo for details
                        NSDictionary *info = [error userInfo];
                        if (info) {
                            for (NSString *k in info) {
                                printf("  userInfo[%s] = %s\n", [k UTF8String],
                                       [[info[k] description] UTF8String]);
                            }
                        }
                    }
                } @catch (NSException *e) {
                    printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
                }
            }

            // loadModel:options:qos:error:
            printf("\n  --- loadModel ---\n");
            SEL loadSel = NSSelectorFromString(@"loadModel:options:qos:error:");
            if ([client respondsToSelector:loadSel]) {
                NSMethodSignature *sig = [client methodSignatureForSelector:loadSel];
                printf("  loadModel sig: ret=%s nargs=%lu\n", [sig methodReturnType], (unsigned long)[sig numberOfArguments]);

                NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
                [inv setTarget:client];
                [inv setSelector:loadSel];
                [inv setArgument:&model atIndex:2];
                NSDictionary *opts = @{};
                [inv setArgument:&opts atIndex:3];
                unsigned int qos = 0;
                [inv setArgument:&qos atIndex:4];
                __autoreleasing NSError *error = nil;
                NSError * __autoreleasing *errorPtr = &error;
                [inv setArgument:&errorPtr atIndex:5];

                @try {
                    double t0 = now_ms();
                    [inv invoke];
                    double t1 = now_ms();

                    BOOL result = NO;
                    [inv getReturnValue:&result];
                    printf("  loadModel: %s (%.1fms)\n", result ? "YES" : "NO", t1-t0);
                    if (error) {
                        printf("  error: %s (code %ld)\n",
                               [[error localizedDescription] UTF8String], (long)[error code]);
                    }
                } @catch (NSException *e) {
                    printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
                }
            }

            // unloadModel:options:qos:error:
            printf("\n  --- unloadModel ---\n");
            SEL unloadSel = NSSelectorFromString(@"unloadModel:options:qos:error:");
            if ([client respondsToSelector:unloadSel]) {
                NSMethodSignature *sig = [client methodSignatureForSelector:unloadSel];
                NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
                [inv setTarget:client];
                [inv setSelector:unloadSel];
                [inv setArgument:&model atIndex:2];
                NSDictionary *opts = @{};
                [inv setArgument:&opts atIndex:3];
                unsigned int qos = 0;
                [inv setArgument:&qos atIndex:4];
                __autoreleasing NSError *error = nil;
                NSError * __autoreleasing *errorPtr = &error;
                [inv setArgument:&errorPtr atIndex:5];

                @try {
                    BOOL result = NO;
                    [inv invoke];
                    [inv getReturnValue:&result];
                    printf("  unloadModel: %s\n", result ? "YES" : "NO");
                    if (error) printf("  error: %s\n", [[error localizedDescription] UTF8String]);
                } @catch (NSException *e) {
                    printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
                }
            }

            // purgeCompiledModel:
            printf("\n  --- purge operations ---\n");
            SEL purgeSel = NSSelectorFromString(@"purgeCompiledModel:");
            if ([client respondsToSelector:purgeSel]) {
                NSMethodSignature *sig = [client methodSignatureForSelector:purgeSel];
                printf("  purgeCompiledModel: ret=%s\n", [sig methodReturnType]);
                BOOL r = ((BOOL(*)(id,SEL,id))objc_msgSend)(client, purgeSel, model);
                printf("  purgeCompiledModel: %s\n", r ? "YES" : "NO");
            }

            SEL purgeHashSel = NSSelectorFromString(@"purgeCompiledModelMatchingHash:");
            if ([client respondsToSelector:purgeHashSel]) {
                // Test path traversal in hash
                NSString *traversalHash = @"../../../../etc/passwd";
                BOOL r = ((BOOL(*)(id,SEL,id))objc_msgSend)(client, purgeHashSel, traversalHash);
                printf("  purgeHash(traversal): %s\n", r ? "YES" : "NO");

                // Very long hash
                NSMutableString *longHash = [NSMutableString string];
                for (int i = 0; i < 10000; i++) [longHash appendString:@"A"];
                r = ((BOOL(*)(id,SEL,id))objc_msgSend)(client, purgeHashSel, longHash);
                printf("  purgeHash(10K chars): %s\n", r ? "YES" : "NO");
            }
        } else {
            printf("  Model creation failed\n");
        }

        // === Step 6: _ANEDeviceController ===
        printf("\n=== _ANEDeviceController deep probe ===\n");
        Class dcClass = NSClassFromString(@"_ANEDeviceController");
        if (dcClass) {
            @try {
                id dc = [dcClass performSelector:NSSelectorFromString(@"sharedPrivilegedConnection")];
                if (dc) {
                    printf("  sharedPrivilegedConnection: %s\n", [[dc description] UTF8String]);

                    SEL phSel = NSSelectorFromString(@"programHandle");
                    if ([dc respondsToSelector:phSel]) {
                        NSMethodSignature *sig = [dc methodSignatureForSelector:phSel];
                        printf("  programHandle ret type: %s\n", [sig methodReturnType]);
                        // If unsigned long long or similar
                        if ([sig methodReturnType][0] == 'Q') {
                            unsigned long long ph = ((unsigned long long(*)(id,SEL))objc_msgSend)(dc, phSel);
                            printf("  programHandle: 0x%llx\n", ph);
                        } else if ([sig methodReturnType][0] == '@') {
                            id ph = ((id(*)(id,SEL))objc_msgSend)(dc, phSel);
                            printf("  programHandle: %s\n", ph ? [[ph description] UTF8String] : "nil");
                        }
                    }

                    SEL devSel = NSSelectorFromString(@"device");
                    if ([dc respondsToSelector:devSel]) {
                        id dev = ((id(*)(id,SEL))objc_msgSend)(dc, devSel);
                        printf("  device: %s\n", dev ? [[dev description] UTF8String] : "nil");
                    }

                    // Check if we can start the controller
                    SEL startSel = NSSelectorFromString(@"start");
                    if ([dc respondsToSelector:startSel]) {
                        NSMethodSignature *sig = [dc methodSignatureForSelector:startSel];
                        printf("  start ret type: %s\n", [sig methodReturnType]);
                    }
                }
            } @catch (NSException *e) {
                printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
            }
        }

        // === Step 7: sharedPrivateConnection methods ===
        printf("\n=== sharedPrivateConnection (restricted) ===\n");
        @try {
            id privClient = [clientClass performSelector:NSSelectorFromString(@"sharedPrivateConnection")];
            if (privClient) {
                printf("  sharedPrivateConnection obtained\n");
                printf("  allowRestrictedAccess: %s\n",
                       ((BOOL(*)(id,SEL))objc_msgSend)(privClient, NSSelectorFromString(@"allowRestrictedAccess")) ? "YES" : "NO");

                // Can we echo through private connection?
                SEL echoSel2 = NSSelectorFromString(@"echo:");
                if ([privClient respondsToSelector:echoSel2]) {
                    NSMethodSignature *sig = [privClient methodSignatureForSelector:echoSel2];
                    const char *retType = [sig methodReturnType];
                    printf("  private echo: ret=%s\n", retType);
                    if (retType[0] == 'v') {
                        ((void(*)(id,SEL,id))objc_msgSend)(privClient, echoSel2, @"PRIV_TEST");
                        printf("  private echo: void returned\n");
                    }
                }
            }
        } @catch (NSException *e) {
            printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
        }

        // === Step 8: Rapid model operations (DoS test) ===
        printf("\n=== Rapid model operations ===\n");
        @try {
            SEL compileSel = NSSelectorFromString(@"compileModel:options:qos:error:");
            if ([client respondsToSelector:compileSel] && model) {
                int count = 50;
                double t0 = now_ms();
                for (int i = 0; i < count; i++) {
                    NSMethodSignature *sig = [client methodSignatureForSelector:compileSel];
                    NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
                    [inv setTarget:client];
                    [inv setSelector:compileSel];
                    [inv setArgument:&model atIndex:2];
                    NSDictionary *opts = @{};
                    [inv setArgument:&opts atIndex:3];
                    unsigned int qos = 0;
                    [inv setArgument:&qos atIndex:4];
                    __autoreleasing NSError *err = nil;
                    NSError * __autoreleasing *errPtr = &err;
                    [inv setArgument:&errPtr atIndex:5];
                    [inv invoke];
                }
                double t1 = now_ms();
                printf("  50 compile requests: %.1fms (%.1fms/req)\n", t1-t0, (t1-t0)/count);
            }
        } @catch (NSException *e) {
            printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
        }

        // Cleanup
        [[NSFileManager defaultManager] removeItemAtPath:dummyPath error:nil];

        printf("\n=== Probe complete ===\n");
    }
    return 0;
}
