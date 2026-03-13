// ane_compiler_crash.m — ANECompilerService crash analysis
// Authorized security research on MacBook Neo (A18 Pro)
// Phase 12.3: Reproduce and analyze ANECompilerService crashes
// Tests: rapid requests, large models, concurrent compilation, error accumulation

#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#import <objc/message.h>
#include <dlfcn.h>
#include <stdio.h>
#include <sys/time.h>
#include <signal.h>

static double now_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

static id g_modelClass = nil;
static id g_client = nil;

static id make_model(NSString *path, NSString *key) {
    NSURL *url = [NSURL fileURLWithPath:path];
    SEL sel = NSSelectorFromString(@"modelAtURL:key:");
    NSMethodSignature *sig = [g_modelClass methodSignatureForSelector:sel];
    NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
    [inv setTarget:g_modelClass];
    [inv setSelector:sel];
    [inv setArgument:&url atIndex:2];
    [inv setArgument:&key atIndex:3];
    [inv invoke];
    id __unsafe_unretained result = nil;
    [inv getReturnValue:&result];
    return result;
}

static BOOL do_compile(id model) {
    SEL sel = NSSelectorFromString(@"compileModel:options:qos:error:");
    NSMethodSignature *sig = [g_client methodSignatureForSelector:sel];
    NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
    [inv setTarget:g_client];
    [inv setSelector:sel];
    [inv setArgument:&model atIndex:2];
    NSDictionary *opts = @{};
    [inv setArgument:&opts atIndex:3];
    unsigned int qos = 0;
    [inv setArgument:&qos atIndex:4];
    __autoreleasing NSError *err = nil;
    [inv setArgument:&err atIndex:5];

    @try {
        [inv invoke];
    } @catch (NSException *e) {
        return NO;
    }

    BOOL result = NO;
    [inv getReturnValue:&result];
    return result;
}

static NSString *create_model_dir(NSString *name) {
    NSString *path = [NSString stringWithFormat:@"/tmp/ane_crash_%@", name];
    NSFileManager *fm = [NSFileManager defaultManager];
    [fm removeItemAtPath:path error:nil];
    [fm createDirectoryAtPath:path withIntermediateDirectories:YES attributes:nil error:nil];

    NSDictionary *net = @{
        @"format_version": @7, @"properties": @{},
        @"layers": @[@{@"name": @"input", @"type": @"general_buffer",
                      @"bottom": @"", @"top": @"input",
                      @"properties": @{@"n_outputs": @1}},
                    @{@"name": @"out", @"type": @"copy",
                      @"bottom": @"input", @"top": @"output"}]
    };
    NSData *jsonData = [NSJSONSerialization dataWithJSONObject:net options:0 error:nil];
    [jsonData writeToFile:[path stringByAppendingPathComponent:@"model.espresso.net"] atomically:YES];

    NSDictionary *shapes = @{@"layer_shapes": @{@"input": @{@"k":@1,@"w":@1,@"h":@1,@"n":@1}}};
    [[NSJSONSerialization dataWithJSONObject:shapes options:0 error:nil]
        writeToFile:[path stringByAppendingPathComponent:@"model.espresso.shape"] atomically:YES];
    [[NSData data] writeToFile:[path stringByAppendingPathComponent:@"model.espresso.weights"] atomically:YES];

    return path;
}

static void check_compiler_service_pid(const char *label) {
    // Check if ANECompilerService is still running
    FILE *f = popen("pgrep -x ANECompilerService 2>/dev/null", "r");
    if (f) {
        char buf[64];
        if (fgets(buf, sizeof(buf), f)) {
            buf[strcspn(buf, "\n")] = 0;
            printf("  [%s] ANECompilerService PID: %s\n", label, buf);
        } else {
            printf("  [%s] ANECompilerService: NOT RUNNING\n", label);
        }
        pclose(f);
    }
}

static void check_crash_reports(const char *label) {
    // Check for new ANECompilerService crash reports
    FILE *f = popen("ls -lt /Library/Logs/DiagnosticReports/ 2>/dev/null | grep -i ANECompiler | head -3", "r");
    if (f) {
        char buf[256];
        BOOL found = NO;
        while (fgets(buf, sizeof(buf), f)) {
            buf[strcspn(buf, "\n")] = 0;
            printf("  [%s] Crash report: %s\n", label, buf);
            found = YES;
        }
        if (!found) {
            printf("  [%s] No ANECompilerService crash reports\n", label);
        }
        pclose(f);
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== ANECompilerService Crash Analysis ===\n");
        printf("Phase 12.3 — PID: %d, UID: %d\n\n", getpid(), getuid());

        void *fw = dlopen("/System/Library/PrivateFrameworks/AppleNeuralEngine.framework/AppleNeuralEngine", RTLD_NOW);
        if (!fw) { printf("[FATAL] Cannot load framework\n"); return 1; }
        g_modelClass = NSClassFromString(@"_ANEModel");
        g_client = [NSClassFromString(@"_ANEClient") performSelector:NSSelectorFromString(@"sharedConnection")];
        if (!g_client) { printf("[FATAL] No client\n"); return 1; }

        // Baseline
        check_compiler_service_pid("baseline");
        check_crash_reports("baseline");

        // ============================================================
        // TEST 1: Rapid sequential compile requests
        // ============================================================
        printf("\n=== TEST 1: Rapid Sequential Compiles (200 requests) ===\n");
        {
            NSString *modelPath = create_model_dir(@"rapid");

            int success = 0, fail = 0, exc = 0;
            double t0 = now_ms();

            for (int i = 0; i < 200; i++) {
                NSString *key = [NSString stringWithFormat:@"rapid_%d", i];
                id model = make_model(modelPath, key);
                @try {
                    BOOL r = do_compile(model);
                    if (r) success++; else fail++;
                } @catch (NSException *e) {
                    exc++;
                    if (exc == 1 || exc % 10 == 0) {
                        printf("  Exception #%d at request %d: %s\n",
                               exc, i, [[e name] UTF8String]);
                    }
                }
            }

            double elapsed = now_ms() - t0;
            printf("  200 requests: %d success, %d fail, %d exceptions in %.0fms (%.1f req/s)\n",
                   success, fail, exc, elapsed, 200.0 / (elapsed/1000.0));

            check_compiler_service_pid("after 200");
            check_crash_reports("after 200");

            [[NSFileManager defaultManager] removeItemAtPath:modelPath error:nil];
        }

        // ============================================================
        // TEST 2: Concurrent compiles (10 threads)
        // ============================================================
        printf("\n=== TEST 2: Concurrent Compiles (10 threads × 50 requests) ===\n");
        {
            __block int total_success = 0, total_fail = 0, total_exc = 0;
            dispatch_group_t group = dispatch_group_create();
            double t0 = now_ms();

            for (int t = 0; t < 10; t++) {
                dispatch_group_enter(group);
                dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
                    NSString *modelPath = create_model_dir([NSString stringWithFormat:@"conc_%d", t]);
                    for (int i = 0; i < 50; i++) {
                        NSString *key = [NSString stringWithFormat:@"conc_%d_%d", t, i];
                        id model = make_model(modelPath, key);
                        @try {
                            BOOL r = do_compile(model);
                            if (r) __sync_fetch_and_add(&total_success, 1);
                            else __sync_fetch_and_add(&total_fail, 1);
                        } @catch (NSException *e) {
                            __sync_fetch_and_add(&total_exc, 1);
                        }
                    }
                    [[NSFileManager defaultManager] removeItemAtPath:modelPath error:nil];
                    dispatch_group_leave(group);
                });
            }

            dispatch_group_wait(group, dispatch_time(DISPATCH_TIME_NOW, 60 * NSEC_PER_SEC));
            double elapsed = now_ms() - t0;

            printf("  500 concurrent: %d success, %d fail, %d exceptions in %.0fms (%.1f req/s)\n",
                   total_success, total_fail, total_exc, elapsed, 500.0 / (elapsed/1000.0));

            check_compiler_service_pid("after concurrent");
            check_crash_reports("after concurrent");
        }

        // ============================================================
        // TEST 3: Large model amplification (CPU exhaustion)
        // ============================================================
        printf("\n=== TEST 3: Large Model CPU Amplification ===\n");
        {
            // Create model with 50MB weights file
            NSString *modelPath = create_model_dir(@"large");
            NSString *weightsPath = [modelPath stringByAppendingPathComponent:@"model.espresso.weights"];
            NSMutableData *bigWeights = [NSMutableData dataWithLength:50*1024*1024];
            arc4random_buf([bigWeights mutableBytes], [bigWeights length]);
            [bigWeights writeToFile:weightsPath atomically:YES];

            printf("  Sending 50MB model for compilation...\n");
            id model = make_model(modelPath, @"large_50mb");

            double t0 = now_ms();
            @try {
                BOOL r = do_compile(model);
                double elapsed = now_ms() - t0;
                printf("  Result: %s in %.0fms\n", r ? "SUCCESS" : "FAIL", elapsed);
            } @catch (NSException *e) {
                double elapsed = now_ms() - t0;
                printf("  Exception after %.0fms: %s\n", elapsed, [[e name] UTF8String]);
            }

            check_compiler_service_pid("after large");
            [[NSFileManager defaultManager] removeItemAtPath:modelPath error:nil];
        }

        // ============================================================
        // TEST 4: Model with deeply nested JSON (parser stress)
        // ============================================================
        printf("\n=== TEST 4: Deeply Nested JSON Model ===\n");
        {
            NSString *modelPath = @"/tmp/ane_crash_nested";
            NSFileManager *fm = [NSFileManager defaultManager];
            [fm removeItemAtPath:modelPath error:nil];
            [fm createDirectoryAtPath:modelPath withIntermediateDirectories:YES attributes:nil error:nil];

            // Build deeply nested JSON manually
            NSMutableString *json = [NSMutableString string];
            [json appendString:@"{\"format_version\":7,\"properties\":{"];
            for (int i = 0; i < 1000; i++) {
                [json appendFormat:@"\"key_%d\":{", i];
            }
            [json appendString:@"\"leaf\":true"];
            for (int i = 0; i < 1000; i++) {
                [json appendString:@"}"];
            }
            [json appendString:@"},\"layers\":[{\"name\":\"in\",\"type\":\"general_buffer\",\"bottom\":\"\",\"top\":\"in\",\"properties\":{\"n_outputs\":1}},{\"name\":\"out\",\"type\":\"copy\",\"bottom\":\"in\",\"top\":\"out\"}]}"];

            [json writeToFile:[modelPath stringByAppendingPathComponent:@"model.espresso.net"]
                   atomically:YES encoding:NSUTF8StringEncoding error:nil];

            NSDictionary *shapes = @{@"layer_shapes": @{@"input": @{@"k":@1,@"w":@1,@"h":@1,@"n":@1}}};
            [[NSJSONSerialization dataWithJSONObject:shapes options:0 error:nil]
                writeToFile:[modelPath stringByAppendingPathComponent:@"model.espresso.shape"] atomically:YES];
            [[NSData data] writeToFile:[modelPath stringByAppendingPathComponent:@"model.espresso.weights"] atomically:YES];

            id model = make_model(modelPath, @"nested");
            double t0 = now_ms();
            @try {
                BOOL r = do_compile(model);
                double elapsed = now_ms() - t0;
                printf("  Nested JSON (1000 depth): %s in %.0fms\n", r ? "SUCCESS" : "FAIL", elapsed);
            } @catch (NSException *e) {
                printf("  Exception: %s\n", [[e name] UTF8String]);
            }

            check_compiler_service_pid("after nested");
            [fm removeItemAtPath:modelPath error:nil];
        }

        // ============================================================
        // TEST 5: Rapid reconnection after potential crash
        // ============================================================
        printf("\n=== TEST 5: Connection Resilience After Stress ===\n");
        {
            // Create a fresh client connection
            id newClient = [NSClassFromString(@"_ANEClient") performSelector:NSSelectorFromString(@"sharedConnection")];
            if (newClient) {
                printf("  Fresh client created: %s\n", [[newClient description] UTF8String]);

                NSString *modelPath = create_model_dir(@"resilience");
                id model = make_model(modelPath, @"resilience_test");
                @try {
                    BOOL r = do_compile(model);
                    printf("  Post-stress compile: %s\n", r ? "SUCCESS" : "FAIL");
                } @catch (NSException *e) {
                    printf("  Post-stress exception: %s — %s\n",
                           [[e name] UTF8String], [[e reason] UTF8String]);
                }
                [[NSFileManager defaultManager] removeItemAtPath:modelPath error:nil];
            } else {
                printf("  Cannot create fresh client — aned may be down\n");
            }
        }

        // Final status check
        printf("\n=== Final Status ===\n");
        check_compiler_service_pid("final");
        check_crash_reports("final");

        // Check aned PID too
        {
            FILE *f = popen("pgrep -x aned 2>/dev/null", "r");
            if (f) {
                char buf[64];
                if (fgets(buf, sizeof(buf), f)) {
                    buf[strcspn(buf, "\n")] = 0;
                    printf("  aned PID: %s\n", buf);
                } else {
                    printf("  aned: NOT RUNNING\n");
                }
                pclose(f);
            }
        }

        printf("\n=== Crash analysis complete ===\n");
    }
    return 0;
}
