// ane_xpc_model_probe.m — Test ANE model compilation/loading via XPC
// Authorized security research on MacBook Neo (A18 Pro)
// Tests if unprivileged process can compile and load models to ANE hardware

#import <Foundation/Foundation.h>
#import <CoreML/CoreML.h>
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

// Create a minimal CoreML model programmatically
static NSURL *create_minimal_coreml_model(void) {
    if (@available(macOS 15.0, *)) {
        // Try to create a simple identity model via MLModel API
        // CoreML models need to be in .mlmodelc format (compiled)
    }

    // Use coremltools-style: create a minimal mlmodel spec
    // Actually, let's find if there are any existing .mlmodelc on the system
    return nil;
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== ANE XPC Model Probe ===\n");
        printf("PID: %d, UID: %d\n\n", getpid(), getuid());

        // Load framework
        void *anefw = dlopen("/System/Library/PrivateFrameworks/AppleNeuralEngine.framework/AppleNeuralEngine", RTLD_NOW);
        if (!anefw) { printf("[FATAL] Cannot load framework\n"); return 1; }

        Class clientClass = NSClassFromString(@"_ANEClient");
        Class modelClass = NSClassFromString(@"_ANEModel");

        id client = [clientClass performSelector:NSSelectorFromString(@"sharedConnection")];
        if (!client) { printf("[FATAL] No client\n"); return 1; }

        // === Test 1: Echo with various data types ===
        printf("=== Test 1: Echo method ===\n");
        @try {
            SEL echoSel = NSSelectorFromString(@"echo:");
            if ([client respondsToSelector:echoSel]) {
                // echo: takes id and returns id (synchronous wrapper)
                NSMethodSignature *sig = [client methodSignatureForSelector:echoSel];
                printf("  echo: signature: ret=%s, args=%lu\n",
                       [sig methodReturnType], (unsigned long)[sig numberOfArguments]);

                // Test with string
                NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
                [inv setTarget:client];
                [inv setSelector:echoSel];
                NSString *testStr = @"PROBE_TEST";
                [inv setArgument:&testStr atIndex:2];
                [inv invoke];
                id __unsafe_unretained result = nil;
                [inv getReturnValue:&result];
                printf("  echo(@\"PROBE_TEST\"): %s\n",
                       result ? [[result description] UTF8String] : "nil/void");

                // Test with large data
                NSMutableData *bigData = [NSMutableData dataWithLength:1024*1024];
                arc4random_buf([bigData mutableBytes], [bigData length]);
                [inv setArgument:&bigData atIndex:2];
                double t0 = now_ms();
                [inv invoke];
                [inv getReturnValue:&result];
                double t1 = now_ms();
                printf("  echo(1MB random): %s (%.1fms)\n",
                       result ? [NSString stringWithFormat:@"%lu bytes", (unsigned long)[(NSData*)result length]].UTF8String : "nil",
                       t1-t0);

                // Test with 10MB
                NSMutableData *hugeData = [NSMutableData dataWithLength:10*1024*1024];
                [inv setArgument:&hugeData atIndex:2];
                t0 = now_ms();
                [inv invoke];
                [inv getReturnValue:&result];
                t1 = now_ms();
                printf("  echo(10MB): %s (%.1fms)\n",
                       result ? [NSString stringWithFormat:@"%lu bytes", (unsigned long)[(NSData*)result length]].UTF8String : "nil",
                       t1-t0);
            }
        } @catch (NSException *e) {
            printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
        }

        // === Test 2: Find existing compiled models on the system ===
        printf("\n=== Test 2: Search for existing .mlmodelc ===\n");
        NSArray *searchPaths = @[
            @"/System/Library/",
            @"/Library/Caches/com.apple.aned/",
            @"/private/var/containers/",
        ];
        NSFileManager *fm = [NSFileManager defaultManager];
        NSMutableArray *foundModels = [NSMutableArray array];

        // Quick search in ANE cache
        NSString *aneCachePath = @"/Library/Caches/com.apple.aned";
        if ([fm fileExistsAtPath:aneCachePath]) {
            printf("  ANE cache exists at %s\n", [aneCachePath UTF8String]);
            NSError *err = nil;
            NSArray *contents = [fm contentsOfDirectoryAtPath:aneCachePath error:&err];
            if (contents) {
                printf("  Cache contents (%lu items):\n", (unsigned long)[contents count]);
                for (NSString *item in contents) {
                    printf("    %s\n", [item UTF8String]);
                    if ([item hasSuffix:@".mlmodelc"]) {
                        [foundModels addObject:[aneCachePath stringByAppendingPathComponent:item]];
                    }
                }
            } else {
                printf("  Cannot read cache: %s\n", [[err description] UTF8String]);
            }
        } else {
            printf("  ANE cache not found at %s\n", [aneCachePath UTF8String]);
        }

        // Check user-level cache
        NSString *userCache = [NSString stringWithFormat:@"%@/Library/Caches/com.apple.aned",
                              NSHomeDirectory()];
        if ([fm fileExistsAtPath:userCache]) {
            printf("  User ANE cache: %s\n", [userCache UTF8String]);
            NSArray *contents = [fm contentsOfDirectoryAtPath:userCache error:nil];
            printf("  Contents: %lu items\n", (unsigned long)[contents count]);
        }

        // === Test 3: Create model via CoreML and try ANE compilation ===
        printf("\n=== Test 3: CoreML model → ANE compilation ===\n");
        @try {
            // Create minimal model spec programmatically
            // Use MLModelDescription if available
            Class specClass = NSClassFromString(@"MLModelDescription");
            if (specClass) {
                printf("  MLModelDescription available\n");
            }

            // Alternative: use _ANEModel with a crafted path that has specific structure
            // The model needs espresso net + shape info
            // Let's try compiling with an _ANEModel pointing to a crafted directory

            NSString *craftedPath = @"/tmp/ane_crafted_model.mlmodelc";
            [fm createDirectoryAtPath:craftedPath withIntermediateDirectories:YES attributes:nil error:nil];

            // Create minimal espresso model structure
            // model.espresso.net (plist), model.espresso.shape (plist), model.espresso.weights
            NSDictionary *netDict = @{
                @"format_version": @1,
                @"properties": @{},
                @"layers": @[
                    @{
                        @"name": @"input",
                        @"type": @"copy",
                        @"bottom": @"data",
                        @"top": @"output",
                    }
                ],
                @"storage_order": @0,
            };
            [netDict writeToFile:[craftedPath stringByAppendingPathComponent:@"model.espresso.net"]
                      atomically:YES];

            NSDictionary *shapeDict = @{
                @"layer_shapes": @{
                    @"data": @{@"k": @1, @"w": @1, @"h": @1, @"n": @1},
                    @"output": @{@"k": @1, @"w": @1, @"h": @1, @"n": @1},
                },
            };
            [shapeDict writeToFile:[craftedPath stringByAppendingPathComponent:@"model.espresso.shape"]
                        atomically:YES];

            // Empty weights
            [[NSData data] writeToFile:[craftedPath stringByAppendingPathComponent:@"model.espresso.weights"]
                            atomically:YES];

            printf("  Created crafted model at %s\n", [craftedPath UTF8String]);

            // Create _ANEModel from crafted path
            NSURL *modelURL = [NSURL fileURLWithPath:craftedPath];
            SEL modelAtURL = NSSelectorFromString(@"modelAtURL:key:");
            NSMethodSignature *sig = [modelClass methodSignatureForSelector:modelAtURL];
            NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
            [inv setTarget:modelClass];
            [inv setSelector:modelAtURL];
            [inv setArgument:&modelURL atIndex:2];
            NSString *key = @"crafted_probe_model";
            [inv setArgument:&key atIndex:3];
            [inv invoke];
            id __unsafe_unretained model = nil;
            [inv getReturnValue:&model];

            if (model) {
                printf("  _ANEModel created: %s\n", [[model description] UTF8String]);

                // Try compile
                SEL compileSel = NSSelectorFromString(@"compileModel:options:qos:error:");
                NSMethodSignature *csig = [client methodSignatureForSelector:compileSel];
                NSInvocation *cinv = [NSInvocation invocationWithMethodSignature:csig];
                [cinv setTarget:client];
                [cinv setSelector:compileSel];
                [cinv setArgument:&model atIndex:2];
                NSDictionary *opts = @{};
                [cinv setArgument:&opts atIndex:3];
                unsigned int qos = 0;
                [cinv setArgument:&qos atIndex:4];
                __autoreleasing NSError *error = nil;
                [cinv setArgument:&error atIndex:5];

                double t0 = now_ms();
                [cinv invoke];
                double t1 = now_ms();

                BOOL result = NO;
                [cinv getReturnValue:&result];
                printf("  compileModel: %s (%.1fms)\n", result ? "YES" : "NO", t1-t0);
                if (error) {
                    printf("  error: domain=%s code=%ld desc=%s\n",
                           [[error domain] UTF8String], (long)[error code],
                           [[error localizedDescription] UTF8String]);
                }

                // Check model state after compile attempt
                SEL stateSel = NSSelectorFromString(@"state");
                if ([model respondsToSelector:stateSel]) {
                    NSInteger state = ((NSInteger(*)(id,SEL))objc_msgSend)(model, stateSel);
                    printf("  model state after compile: %ld\n", (long)state);
                }
            }

            // Clean up
            [fm removeItemAtPath:craftedPath error:nil];
        } @catch (NSException *e) {
            printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
        }

        // === Test 4: _ANEDeviceController deeper probe ===
        printf("\n=== Test 4: _ANEDeviceController deep probe ===\n");
        Class dcClass = NSClassFromString(@"_ANEDeviceController");
        if (dcClass) {
            @try {
                id dc = [dcClass performSelector:NSSelectorFromString(@"sharedPrivilegedConnection")];
                if (dc) {
                    printf("  Got privileged controller\n");

                    // Try start/stop
                    SEL startSel = NSSelectorFromString(@"start");
                    SEL stopSel = NSSelectorFromString(@"stop");

                    if ([dc respondsToSelector:startSel]) {
                        printf("  Calling start...\n");
                        double t0 = now_ms();
                        ((void(*)(id,SEL))objc_msgSend)(dc, startSel);
                        double t1 = now_ms();
                        printf("  start returned (%.1fms)\n", t1-t0);
                    }

                    // Check programHandle
                    SEL phSel = NSSelectorFromString(@"programHandle");
                    if ([dc respondsToSelector:phSel]) {
                        unsigned long long ph = ((unsigned long long(*)(id,SEL))objc_msgSend)(dc, phSel);
                        printf("  programHandle: 0x%llx\n", ph);
                    }

                    // Check device
                    SEL devSel = NSSelectorFromString(@"device");
                    if ([dc respondsToSelector:devSel]) {
                        id dev = ((id(*)(id,SEL))objc_msgSend)(dc, devSel);
                        printf("  device: %s\n", dev ? [[dev description] UTF8String] : "nil");
                    }

                    if ([dc respondsToSelector:stopSel]) {
                        ((void(*)(id,SEL))objc_msgSend)(dc, stopSel);
                        printf("  stop returned\n");
                    }
                }
            } @catch (NSException *e) {
                printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
            }
        }

        // === Test 5: Resource exhaustion — rapid compile requests ===
        printf("\n=== Test 5: Rapid compile requests (resource exhaustion test) ===\n");
        @try {
            NSString *tmpPath = @"/tmp/ane_stress_model.mlmodelc";
            [fm createDirectoryAtPath:tmpPath withIntermediateDirectories:YES attributes:nil error:nil];
            [@"{}" writeToFile:[tmpPath stringByAppendingPathComponent:@"model.espresso.net"]
                    atomically:YES encoding:NSUTF8StringEncoding error:nil];

            NSURL *url = [NSURL fileURLWithPath:tmpPath];
            SEL modelAtURL = NSSelectorFromString(@"modelAtURL:key:");

            int success = 0, fail = 0;
            double t0 = now_ms();
            for (int i = 0; i < 100; i++) {
                NSString *key = [NSString stringWithFormat:@"stress_%d", i];
                NSMethodSignature *sig = [modelClass methodSignatureForSelector:modelAtURL];
                NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
                [inv setTarget:modelClass];
                [inv setSelector:modelAtURL];
                [inv setArgument:&url atIndex:2];
                [inv setArgument:&key atIndex:3];
                [inv invoke];
                id __unsafe_unretained m = nil;
                [inv getReturnValue:&m];

                if (m) {
                    SEL compileSel = NSSelectorFromString(@"compileModel:options:qos:error:");
                    NSMethodSignature *csig = [client methodSignatureForSelector:compileSel];
                    NSInvocation *cinv = [NSInvocation invocationWithMethodSignature:csig];
                    [cinv setTarget:client];
                    [cinv setSelector:compileSel];
                    [cinv setArgument:&m atIndex:2];
                    NSDictionary *opts = @{};
                    [cinv setArgument:&opts atIndex:3];
                    unsigned int qos = 0;
                    [cinv setArgument:&qos atIndex:4];
                    __autoreleasing NSError *err = nil;
                    [cinv setArgument:&err atIndex:5];
                    [cinv invoke];
                    BOOL r = NO;
                    [cinv getReturnValue:&r];
                    if (r) success++; else fail++;
                }
            }
            double t1 = now_ms();
            printf("  100 compile requests: %d success, %d fail in %.1fms (%.1fms/req)\n",
                   success, fail, t1-t0, (t1-t0)/100.0);

            [fm removeItemAtPath:tmpPath error:nil];
        } @catch (NSException *e) {
            printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
        }

        // === Test 6: Purge operations ===
        printf("\n=== Test 6: Purge operations ===\n");
        @try {
            SEL purgeSel = NSSelectorFromString(@"purgeCompiledModel:");
            SEL purgeHashSel = NSSelectorFromString(@"purgeCompiledModelMatchingHash:");

            if ([client respondsToSelector:purgeHashSel]) {
                // Try purging with various hash values
                NSString *hashes[] = {
                    @"0000000000000000",
                    @"AAAAAAAAAAAAAAAA",
                    @"../../../../etc/passwd",
                    @"../../../Library/Caches/com.apple.aned",
                };
                for (int i = 0; i < 4; i++) {
                    NSMethodSignature *sig = [client methodSignatureForSelector:purgeHashSel];
                    NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
                    [inv setTarget:client];
                    [inv setSelector:purgeHashSel];
                    [inv setArgument:&hashes[i] atIndex:2];
                    [inv invoke];
                    BOOL result = NO;
                    [inv getReturnValue:&result];
                    printf("  purgeHash(%s): %s\n", [hashes[i] UTF8String], result ? "YES" : "NO");
                }
            }
        } @catch (NSException *e) {
            printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
        }

        // === Test 7: sessionHint (undocumented method) ===
        printf("\n=== Test 7: sessionHint ===\n");
        @try {
            SEL hintSel = NSSelectorFromString(@"sessionHintWithModel:hint:options:report:error:");
            if ([client respondsToSelector:hintSel]) {
                printf("  Responds to sessionHintWithModel: YES\n");
                // Would need valid model to test
            }
        } @catch (NSException *e) {
            printf("  [EXCEPTION] %s\n", [[e reason] UTF8String]);
        }

        // === Test 8: Check for path traversal in model URL ===
        printf("\n=== Test 8: Path traversal in model URL ===\n");
        @try {
            NSString *traversalPaths[] = {
                @"/etc/passwd",
                @"/System/Library/Kernels/",
                @"/private/var/db/",
            };
            for (int i = 0; i < 3; i++) {
                NSURL *url = [NSURL fileURLWithPath:traversalPaths[i]];
                NSMethodSignature *sig = [modelClass methodSignatureForSelector:NSSelectorFromString(@"modelAtURL:key:")];
                NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
                [inv setTarget:modelClass];
                [inv setSelector:NSSelectorFromString(@"modelAtURL:key:")];
                [inv setArgument:&url atIndex:2];
                NSString *key = @"traversal_test";
                [inv setArgument:&key atIndex:3];
                [inv invoke];
                id __unsafe_unretained m = nil;
                [inv getReturnValue:&m];
                printf("  modelAtURL(%s): %s\n", [traversalPaths[i] UTF8String],
                       m ? "CREATED" : "nil");

                if (m) {
                    // Try to compile it (aned will try to read from this path)
                    SEL compileSel = NSSelectorFromString(@"compileModel:options:qos:error:");
                    NSMethodSignature *csig = [client methodSignatureForSelector:compileSel];
                    NSInvocation *cinv = [NSInvocation invocationWithMethodSignature:csig];
                    [cinv setTarget:client];
                    [cinv setSelector:compileSel];
                    [cinv setArgument:&m atIndex:2];
                    NSDictionary *opts = @{};
                    [cinv setArgument:&opts atIndex:3];
                    unsigned int qos = 0;
                    [cinv setArgument:&qos atIndex:4];
                    __autoreleasing NSError *err = nil;
                    [cinv setArgument:&err atIndex:5];
                    [cinv invoke];
                    BOOL r = NO;
                    [cinv getReturnValue:&r];
                    printf("    compile: %s error: %s\n", r ? "YES" : "NO",
                           err ? [[err localizedDescription] UTF8String] : "none");
                }
            }
        } @catch (NSException *e) {
            printf("  [EXCEPTION] %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
        }

        printf("\n=== Probe complete ===\n");
    }
    return 0;
}
