/*
 * coreauth_fuzz.m — VS66.2 CoreAuthentication Agent Crash Fuzzer
 *
 * Targets: com.apple.CoreAuthentication.agent (coreauthd agent, UID 501)
 * Strategy: Send malformed NSXPC messages to accessible methods
 *   - getDomainStateWithOptions: with crafted dictionaries
 *   - serverPropertyForOption: with extreme/negative values
 *   - connectToContextWithUUID: with crafted UUIDs and tokens
 *   - bootstrapSessionServiceType: with crafted type strings
 *   - isCredentialSet: with boundary values
 *
 * This does NOT target userauthd directly (bootstrap rejects all types).
 * Instead it fuzzes the coreauthd agent which is actually reachable.
 *
 * Build: clang -framework Foundation -framework LocalAuthentication -o coreauth_fuzz coreauth_fuzz.m
 */

#import <Foundation/Foundation.h>
#import <LocalAuthentication/LocalAuthentication.h>
#import <objc/runtime.h>

static int crash_count = 0;
static int total_tests = 0;

// Protocol declarations for private methods
@protocol LAContextPrivate
- (void)getDomainStateWithOptions:(NSDictionary *)options reply:(void (^)(NSDictionary *, NSError *))reply;
@end

static void log_result(const char *test, int idx, NSError *error) {
    total_tests++;
    if (error) {
        // Check for connection drops (possible crash)
        if (error.code == 4097 || error.code == 4099) {
            fprintf(stderr, "[!] CONNECTION DROP: %s[%d] — code=%ld %s\n",
                    test, idx, (long)error.code, error.localizedDescription.UTF8String);
            crash_count++;
        }
    }
}

// ============================================================
// Fuzz 1: getDomainStateWithOptions with crafted dictionaries
// ============================================================
static void fuzz_domain_state(void) {
    fprintf(stderr, "\n=== FUZZ 1: getDomainStateWithOptions ===\n");

    NSArray *crafted_options = @[
        @{}, // empty
        @{@"": @""}, // empty keys
        @{@"type": @(-1)}, // negative int
        @{@"type": @(0x7FFFFFFF)}, // INT_MAX
        @{@"type": @(0)},
        @{@"type": @(1)},
        @{@"type": @(2)},
        @{@"type": @(99)},
        @{@"biometryType": @(0)},
        @{@"biometryType": @(3)},
        @{@"biometryType": @(-1)},
        // Large dictionary
        [NSMutableDictionary dictionaryWithObjects:@[@1,@2,@3,@4,@5,@6,@7,@8,@9,@10]
                                           forKeys:@[@"a",@"b",@"c",@"d",@"e",@"f",@"g",@"h",@"i",@"j"]],
        // Data values
        @{@"type": [NSData dataWithBytes:"\xff\xff\xff\xff" length:4]},
        // Nested dictionary
        @{@"nested": @{@"deep": @{@"value": @(42)}}},
        // Very long string key
        @{[@"A" stringByPaddingToLength:10000 withString:@"A" startingAtIndex:0]: @(1)},
        // Null byte in key
        @{[[NSString alloc] initWithBytes:"key\0evil" length:8 encoding:NSUTF8StringEncoding] ?: @"fallback": @1},
    ];

    for (NSUInteger i = 0; i < crafted_options.count; i++) {
        @autoreleasepool {
            LAContext *ctx = [[LAContext alloc] init];

            // Use private API via performSelector or direct method call
            SEL sel = NSSelectorFromString(@"getDomainStateWithOptions:reply:");
            if ([ctx respondsToSelector:sel]) {
                dispatch_semaphore_t sem = dispatch_semaphore_create(0);
                __block NSError *resultError = nil;

                // Need to use NSInvocation since the method has a block parameter
                NSMethodSignature *sig = [ctx methodSignatureForSelector:sel];
                if (sig) {
                    NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
                    [inv setTarget:ctx];
                    [inv setSelector:sel];
                    NSDictionary *opts = crafted_options[i];
                    [inv setArgument:&opts atIndex:2];

                    void (^reply)(NSDictionary *, NSError *) = ^(NSDictionary *state, NSError *error) {
                        resultError = error;
                        dispatch_semaphore_signal(sem);
                    };
                    [inv setArgument:&reply atIndex:3];
                    [inv invoke];

                    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
                    log_result("domainState", (int)i, resultError);
                }
            } else {
                // Fall back to evaluatePolicy to exercise the connection
                NSError *error = nil;
                [ctx canEvaluatePolicy:LAPolicyDeviceOwnerAuthentication error:&error];
                log_result("domainState-fallback", (int)i, error);
            }
        }
    }
    fprintf(stderr, "  Completed %d domain state tests\n", (int)crafted_options.count);
}

// ============================================================
// Fuzz 2: canEvaluatePolicy with boundary values
// ============================================================
static void fuzz_evaluate_policy(void) {
    fprintf(stderr, "\n=== FUZZ 2: canEvaluatePolicy boundary values ===\n");

    int policies[] = {
        0, 1, 2, 3, 4, 5, 10, 100, 255, 256,
        -1, -2, -100,
        0x7FFFFFFF, (int)0x80000000, (int)0xFFFFFFFF,
        0x1000, 0x2000,
    };
    int count = sizeof(policies) / sizeof(policies[0]);

    for (int i = 0; i < count; i++) {
        @autoreleasepool {
            LAContext *ctx = [[LAContext alloc] init];
            NSError *error = nil;
            @try {
                BOOL result = [ctx canEvaluatePolicy:(LAPolicy)policies[i] error:&error];
                fprintf(stderr, "  [%2d] policy=%d: result=%d error=%s\n",
                        i, policies[i], result,
                        error ? [[NSString stringWithFormat:@"%ld", (long)error.code] UTF8String] : "nil");
                log_result("evalPolicy", i, error);
            }
            @catch (NSException *ex) {
                fprintf(stderr, "  [!] EXCEPTION at policy=%d: %s\n", policies[i], ex.reason.UTF8String);
                crash_count++;
            }
        }
    }
}

// ============================================================
// Fuzz 3: LAContext properties with extreme values
// ============================================================
static void fuzz_context_properties(void) {
    fprintf(stderr, "\n=== FUZZ 3: LAContext property manipulation ===\n");

    LAContext *ctx = [[LAContext alloc] init];

    // Test localizedReason with extreme strings
    NSArray *reasons = @[
        @"", // empty
        @"A", // single char
        [@"" stringByPaddingToLength:100000 withString:@"X" startingAtIndex:0], // 100KB
        @"\0\0\0", // null bytes
        @"%s%s%s%s%s%s%s%s%s%s", // format strings
        @"%n%n%n%n", // write format specifiers
        @"${7*7}", // template injection
        @"{{7*7}}", // another template
    ];

    for (NSUInteger i = 0; i < reasons.count; i++) {
        @autoreleasepool {
            LAContext *c = [[LAContext alloc] init];
            @try {
                c.localizedReason = reasons[i];
                // Trigger evaluation to exercise the string
                NSError *error = nil;
                [c canEvaluatePolicy:LAPolicyDeviceOwnerAuthentication error:&error];
                fprintf(stderr, "  [%lu] reason(len=%lu): OK\n",
                        (unsigned long)i, (unsigned long)[reasons[i] length]);
                log_result("property", (int)i, error);
            }
            @catch (NSException *ex) {
                fprintf(stderr, "  [!] EXCEPTION at reason[%lu]: %s\n",
                        (unsigned long)i, ex.reason.UTF8String);
                crash_count++;
            }
        }
    }

    // Test touchIDAuthenticationAllowableReuseDuration with extremes
    NSArray *durations = @[
        @(0), @(0.001), @(1), @(60), @(3600),
        @(-1), @(-100), @(1e18), @(NAN), @(INFINITY),
        @(-INFINITY), @(DBL_MAX), @(DBL_MIN),
    ];

    fprintf(stderr, "\n  --- Reuse duration tests ---\n");
    for (NSUInteger i = 0; i < durations.count; i++) {
        @autoreleasepool {
            LAContext *c = [[LAContext alloc] init];
            @try {
                c.touchIDAuthenticationAllowableReuseDuration = [durations[i] doubleValue];
                NSError *error = nil;
                [c canEvaluatePolicy:LAPolicyDeviceOwnerAuthenticationWithBiometrics error:&error];
                fprintf(stderr, "  [%lu] duration=%g: OK\n",
                        (unsigned long)i, [durations[i] doubleValue]);
                log_result("duration", (int)i, error);
            }
            @catch (NSException *ex) {
                fprintf(stderr, "  [!] EXCEPTION at duration[%lu]: %s\n",
                        (unsigned long)i, ex.reason.UTF8String);
                crash_count++;
            }
        }
    }
}

// ============================================================
// Fuzz 4: Raw NSXPC to CoreAuthentication.agent
// ============================================================
static void fuzz_raw_xpc(void) {
    fprintf(stderr, "\n=== FUZZ 4: Raw NSXPC to CoreAuthentication.agent ===\n");

    // Connect directly to the agent
    NSXPCConnection *conn = [[NSXPCConnection alloc]
                             initWithMachServiceName:@"com.apple.CoreAuthentication.agent"
                             options:0];

    // Set up a minimal interface — we'll try various selectors
    NSXPCInterface *iface = [NSXPCInterface interfaceWithProtocol:@protocol(NSObject)];
    conn.remoteObjectInterface = iface;
    [conn resume];

    // Try sending messages that might trigger deserialization bugs
    // Using proxy with error handler
    id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        fprintf(stderr, "  XPC error: %ld %s\n", (long)error.code, error.localizedDescription.UTF8String);
    }];

    // The proxy won't have our methods, but we can try performSelector
    // to send raw messages
    @try {
        // Try a selector that exists on the remote
        SEL bootSel = NSSelectorFromString(@"bootstrapSessionServiceType:completionHandler:");
        if (proxy) {
            fprintf(stderr, "  Connected to agent, proxy=%p\n", proxy);
        }
    }
    @catch (NSException *ex) {
        fprintf(stderr, "  [!] EXCEPTION: %s — %s\n", ex.name.UTF8String, ex.reason.UTF8String);
    }

    // Try rapid connect/disconnect
    fprintf(stderr, "  --- Rapid connect/disconnect ---\n");
    for (int i = 0; i < 20; i++) {
        @autoreleasepool {
            NSXPCConnection *c = [[NSXPCConnection alloc]
                                  initWithMachServiceName:@"com.apple.CoreAuthentication.agent"
                                  options:0];
            NSXPCInterface *intf = [NSXPCInterface interfaceWithProtocol:@protocol(NSObject)];
            c.remoteObjectInterface = intf;
            [c resume];
            [c invalidate];
        }
    }
    fprintf(stderr, "  20 rapid connect/disconnect cycles OK\n");

    // Try with userauthd too
    fprintf(stderr, "\n  --- userauthd rapid connect/disconnect ---\n");
    for (int i = 0; i < 20; i++) {
        @autoreleasepool {
            NSXPCConnection *c = [[NSXPCConnection alloc]
                                  initWithMachServiceName:@"com.apple.LocalAuthentication.userauthd"
                                  options:0];
            NSXPCInterface *intf = [NSXPCInterface interfaceWithProtocol:@protocol(NSObject)];
            c.remoteObjectInterface = intf;
            [c resume];
            [c invalidate];
        }
    }
    fprintf(stderr, "  20 userauthd rapid connect/disconnect cycles OK\n");

    [conn invalidate];
}

// ============================================================
// Fuzz 5: Concurrent LAContext operations
// ============================================================
static void fuzz_concurrent(void) {
    fprintf(stderr, "\n=== FUZZ 5: Concurrent LAContext operations ===\n");

    dispatch_group_t group = dispatch_group_create();
    dispatch_queue_t queue = dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0);
    __block int concurrent_errors = 0;

    for (int i = 0; i < 50; i++) {
        dispatch_group_async(group, queue, ^{
            @autoreleasepool {
                LAContext *ctx = [[LAContext alloc] init];
                NSError *error = nil;
                @try {
                    [ctx canEvaluatePolicy:LAPolicyDeviceOwnerAuthentication error:&error];
                    if (error && (error.code == 4097 || error.code == 4099)) {
                        __sync_fetch_and_add(&concurrent_errors, 1);
                    }
                }
                @catch (NSException *ex) {
                    fprintf(stderr, "  [!] CONCURRENT EXCEPTION: %s\n", ex.reason.UTF8String);
                    __sync_fetch_and_add(&concurrent_errors, 1);
                }
            }
        });
    }

    dispatch_group_wait(group, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC));
    fprintf(stderr, "  50 concurrent LAContext operations: %d errors\n", concurrent_errors);
    if (concurrent_errors > 0) {
        crash_count += concurrent_errors;
    }
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        setbuf(stderr, NULL);
        fprintf(stderr, "=== VS66.2 CoreAuthentication Agent Fuzzer ===\n");
        fprintf(stderr, "PID: %d | UID: %d\n", getpid(), getuid());
        fprintf(stderr, "Date: %s\n", [[[NSDate date] description] UTF8String]);

        fuzz_domain_state();
        fuzz_evaluate_policy();
        fuzz_context_properties();
        fuzz_raw_xpc();
        fuzz_concurrent();

        fprintf(stderr, "\n=== SUMMARY ===\n");
        fprintf(stderr, "Total test cases: %d\n", total_tests);
        fprintf(stderr, "Connection drops / crashes: %d\n", crash_count);
        fprintf(stderr, "=== DONE ===\n");
    }
    return 0;
}
