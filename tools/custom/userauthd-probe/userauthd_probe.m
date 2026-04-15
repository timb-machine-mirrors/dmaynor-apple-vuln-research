// userauthd_probe.m — NSXPC protocol probe for userauthd
// Tests which XPC methods are accessible from unprivileged process
// Target: com.apple.LocalAuthentication.userauthd
//
// Usage: ./userauthd_probe [test_name]
//   no args     = run all tests
//   bootstrap   = test bootstrapSessionServiceType
//   dumpstatus  = test dumpStatusWithCompletion
//   verifysep   = test verifySEPWithReply
//   prearmbio   = test prearmTouchIdWithReply
//   bootsep     = test bootstrapSEPWithUID
//   connect     = test connectToContextWithUUID
//   notify      = test notifyEvent
//   agent       = test registerAgentProxy

#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#import <dlfcn.h>

#define SERVICE_NAME @"com.apple.LocalAuthentication.userauthd"
#define TIMEOUT 5.0

// Forward-declare protocols
@protocol LACUserAuthDaemonXPC <NSObject>
- (void)bootstrapSessionServiceType:(id)type completionHandler:(void (^)(id, NSError *))handler;
@end

@protocol LACAgentProxyRegistering <NSObject>
- (void)registerAgentProxyWithCompletionHandler:(void (^)(id, NSError *))handler;
@end

@protocol LADaemonXPC <LACAgentProxyRegistering>
- (void)notifyEvent:(long long)event options:(id)options reply:(void (^)(id, NSError *))reply;
- (void)prearmTouchIdWithReply:(void (^)(NSError *))reply;
- (void)bootstrapSEPWithUID:(unsigned int)uid reply:(void (^)(NSError *))reply;
- (void)bootstrapSessionServiceType:(id)type serviceClientID:(id)clientID completionHandler:(void (^)(id, NSError *))handler;
- (void)connectToContextWithUUID:(id)uuid callback:(id)callback clientId:(unsigned long long)clientId token:(id)token senderAuditTokenData:(id)auditData reply:(void (^)(id, NSError *))reply;
- (void)connectToExistingContext:(id)context callback:(id)callback clientId:(unsigned long long)clientId flags:(long long)flags reply:(void (^)(id, NSError *))reply;
- (void)dumpStatusWithCompletion:(void (^)(id, NSError *))completion;
- (void)verifySEPWithReply:(void (^)(id, NSError *))reply;
@end

static NSMutableArray *results;

static void logResult(const char *test, BOOL accessible, NSString *detail) {
    NSDictionary *r = @{
        @"test": [NSString stringWithUTF8String:test],
        @"accessible": @(accessible),
        @"detail": detail ?: @"(none)"
    };
    [results addObject:r];
    printf("[%s] %s: %s\n",
           accessible ? "ACCESSIBLE" : "BLOCKED",
           test,
           [detail UTF8String]);
}

static NSXPCConnection *connectToUserAuthd(void) {
    NSXPCConnection *conn = [[NSXPCConnection alloc] initWithMachServiceName:SERVICE_NAME
                                                                    options:0];
    conn.remoteObjectInterface = [NSXPCInterface interfaceWithProtocol:@protocol(LADaemonXPC)];
    conn.invalidationHandler = ^{ printf("[INFO] Connection invalidated\n"); };
    conn.interruptionHandler = ^{ printf("[INFO] Connection interrupted\n"); };
    [conn resume];
    return conn;
}

static NSXPCConnection *connectWithSimpleProtocol(void) {
    NSXPCConnection *conn = [[NSXPCConnection alloc] initWithMachServiceName:SERVICE_NAME
                                                                    options:0];
    conn.remoteObjectInterface = [NSXPCInterface interfaceWithProtocol:@protocol(LACUserAuthDaemonXPC)];
    conn.invalidationHandler = ^{ printf("[INFO] Simple connection invalidated\n"); };
    [conn resume];
    return conn;
}

static void testBootstrapSession(void) {
    printf("\n--- Test: bootstrapSessionServiceType (LACUserAuthDaemonXPC) ---\n");
    NSXPCConnection *conn = connectWithSimpleProtocol();
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    
    NSArray *serviceTypes = @[@"biometry", @"companion", @"passcode", @"password", @"", @"default"];
    
    for (NSString *stype in serviceTypes) {
        printf("  Trying serviceType: '%s'\n", [stype UTF8String]);
        __block BOOL done = NO;
        
        id<LACUserAuthDaemonXPC> proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
            logResult([[NSString stringWithFormat:@"bootstrapSession(%@)", stype] UTF8String],
                     NO, [NSString stringWithFormat:@"proxy error: %@", error]);
            done = YES;
            dispatch_semaphore_signal(sem);
        }];
        
        [proxy bootstrapSessionServiceType:stype completionHandler:^(id result, NSError *error) {
            if (error) {
                logResult([[NSString stringWithFormat:@"bootstrapSession(%@)", stype] UTF8String],
                         NO, [NSString stringWithFormat:@"error: %@ (code %ld)", error.localizedDescription, (long)error.code]);
            } else {
                logResult([[NSString stringWithFormat:@"bootstrapSession(%@)", stype] UTF8String],
                         YES, [NSString stringWithFormat:@"result class: %@, value: %@", [result class], result]);
            }
            done = YES;
            dispatch_semaphore_signal(sem);
        }];
        
        dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, (int64_t)(TIMEOUT * NSEC_PER_SEC)));
        if (!done) {
            logResult([[NSString stringWithFormat:@"bootstrapSession(%@)", stype] UTF8String], NO, @"TIMEOUT");
        }
    }
    [conn invalidate];
}

static void testDumpStatus(void) {
    printf("\n--- Test: dumpStatusWithCompletion ---\n");
    NSXPCConnection *conn = connectToUserAuthd();
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    __block BOOL done = NO;
    
    id<LADaemonXPC> proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        logResult("dumpStatus", NO, [NSString stringWithFormat:@"proxy error: %@", error]);
        done = YES;
        dispatch_semaphore_signal(sem);
    }];
    
    [proxy dumpStatusWithCompletion:^(id result, NSError *error) {
        if (error) {
            logResult("dumpStatus", NO, [NSString stringWithFormat:@"error: %@ (code %ld)", error.localizedDescription, (long)error.code]);
        } else {
            logResult("dumpStatus", YES, [NSString stringWithFormat:@"result: %@", result]);
        }
        done = YES;
        dispatch_semaphore_signal(sem);
    }];
    
    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, (int64_t)(TIMEOUT * NSEC_PER_SEC)));
    if (!done) logResult("dumpStatus", NO, @"TIMEOUT");
    [conn invalidate];
}

static void testVerifySEP(void) {
    printf("\n--- Test: verifySEPWithReply ---\n");
    NSXPCConnection *conn = connectToUserAuthd();
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    __block BOOL done = NO;
    
    id<LADaemonXPC> proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        logResult("verifySEP", NO, [NSString stringWithFormat:@"proxy error: %@", error]);
        done = YES;
        dispatch_semaphore_signal(sem);
    }];
    
    [proxy verifySEPWithReply:^(id result, NSError *error) {
        if (error) {
            logResult("verifySEP", NO, [NSString stringWithFormat:@"error: %@ (code %ld)", error.localizedDescription, (long)error.code]);
        } else {
            logResult("verifySEP", YES, [NSString stringWithFormat:@"result: %@", result]);
        }
        done = YES;
        dispatch_semaphore_signal(sem);
    }];
    
    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, (int64_t)(TIMEOUT * NSEC_PER_SEC)));
    if (!done) logResult("verifySEP", NO, @"TIMEOUT");
    [conn invalidate];
}

static void testPrearmBio(void) {
    printf("\n--- Test: prearmTouchIdWithReply ---\n");
    NSXPCConnection *conn = connectToUserAuthd();
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    __block BOOL done = NO;
    
    id<LADaemonXPC> proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        logResult("prearmTouchId", NO, [NSString stringWithFormat:@"proxy error: %@", error]);
        done = YES;
        dispatch_semaphore_signal(sem);
    }];
    
    [proxy prearmTouchIdWithReply:^(NSError *error) {
        if (error) {
            logResult("prearmTouchId", NO, [NSString stringWithFormat:@"error: %@ (code %ld)", error.localizedDescription, (long)error.code]);
        } else {
            logResult("prearmTouchId", YES, @"succeeded with no error");
        }
        done = YES;
        dispatch_semaphore_signal(sem);
    }];
    
    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, (int64_t)(TIMEOUT * NSEC_PER_SEC)));
    if (!done) logResult("prearmTouchId", NO, @"TIMEOUT");
    [conn invalidate];
}

static void testBootstrapSEP(void) {
    printf("\n--- Test: bootstrapSEPWithUID ---\n");
    NSXPCConnection *conn = connectToUserAuthd();
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    __block BOOL done = NO;
    
    id<LADaemonXPC> proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        logResult("bootstrapSEP", NO, [NSString stringWithFormat:@"proxy error: %@", error]);
        done = YES;
        dispatch_semaphore_signal(sem);
    }];
    
    unsigned int uid = getuid();
    printf("  Using UID: %u\n", uid);
    
    [proxy bootstrapSEPWithUID:uid reply:^(NSError *error) {
        if (error) {
            logResult("bootstrapSEP", NO, [NSString stringWithFormat:@"error: %@ (code %ld)", error.localizedDescription, (long)error.code]);
        } else {
            logResult("bootstrapSEP", YES, @"succeeded with no error");
        }
        done = YES;
        dispatch_semaphore_signal(sem);
    }];
    
    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, (int64_t)(TIMEOUT * NSEC_PER_SEC)));
    if (!done) logResult("bootstrapSEP", NO, @"TIMEOUT");
    [conn invalidate];
}

static void testConnectContext(void) {
    printf("\n--- Test: connectToContextWithUUID ---\n");
    NSXPCConnection *conn = connectToUserAuthd();
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    __block BOOL done = NO;
    
    id<LADaemonXPC> proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        logResult("connectContext", NO, [NSString stringWithFormat:@"proxy error: %@", error]);
        done = YES;
        dispatch_semaphore_signal(sem);
    }];
    
    NSUUID *uuid = [NSUUID UUID];
    printf("  Using UUID: %s\n", [[uuid UUIDString] UTF8String]);
    
    [proxy connectToContextWithUUID:uuid callback:nil clientId:1 token:nil senderAuditTokenData:nil reply:^(id result, NSError *error) {
        if (error) {
            logResult("connectContext", NO, [NSString stringWithFormat:@"error: %@ (code %ld)", error.localizedDescription, (long)error.code]);
        } else {
            logResult("connectContext", YES, [NSString stringWithFormat:@"result: %@", result]);
        }
        done = YES;
        dispatch_semaphore_signal(sem);
    }];
    
    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, (int64_t)(TIMEOUT * NSEC_PER_SEC)));
    if (!done) logResult("connectContext", NO, @"TIMEOUT");
    [conn invalidate];
}

static void testNotifyEvent(void) {
    printf("\n--- Test: notifyEvent ---\n");
    NSXPCConnection *conn = connectToUserAuthd();
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    __block BOOL done = NO;
    
    id<LADaemonXPC> proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        logResult("notifyEvent", NO, [NSString stringWithFormat:@"proxy error: %@", error]);
        done = YES;
        dispatch_semaphore_signal(sem);
    }];
    
    [proxy notifyEvent:0 options:@{} reply:^(id result, NSError *error) {
        if (error) {
            logResult("notifyEvent(0)", NO, [NSString stringWithFormat:@"error: %@ (code %ld)", error.localizedDescription, (long)error.code]);
        } else {
            logResult("notifyEvent(0)", YES, [NSString stringWithFormat:@"result: %@", result]);
        }
        done = YES;
        dispatch_semaphore_signal(sem);
    }];
    
    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, (int64_t)(TIMEOUT * NSEC_PER_SEC)));
    if (!done) logResult("notifyEvent(0)", NO, @"TIMEOUT");
    [conn invalidate];
}

static void testRegisterAgent(void) {
    printf("\n--- Test: registerAgentProxy ---\n");
    NSXPCConnection *conn = connectToUserAuthd();
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    __block BOOL done = NO;
    
    id<LADaemonXPC> proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        logResult("registerAgent", NO, [NSString stringWithFormat:@"proxy error: %@", error]);
        done = YES;
        dispatch_semaphore_signal(sem);
    }];
    
    [proxy registerAgentProxyWithCompletionHandler:^(id result, NSError *error) {
        if (error) {
            logResult("registerAgent", NO, [NSString stringWithFormat:@"error: %@ (code %ld)", error.localizedDescription, (long)error.code]);
        } else {
            logResult("registerAgent", YES, [NSString stringWithFormat:@"result: %@", result]);
        }
        done = YES;
        dispatch_semaphore_signal(sem);
    }];
    
    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, (int64_t)(TIMEOUT * NSEC_PER_SEC)));
    if (!done) logResult("registerAgent", NO, @"TIMEOUT");
    [conn invalidate];
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        results = [NSMutableArray new];
        
        printf("=== userauthd NSXPC Protocol Probe ===\n");
        printf("Service: %s\n", [SERVICE_NAME UTF8String]);
        printf("PID: %d, UID: %d, EUID: %d\n", getpid(), getuid(), geteuid());
        printf("Date: %s\n", [[[NSDate date] description] UTF8String]);
        
        NSString *test = nil;
        if (argc > 1) {
            test = [NSString stringWithUTF8String:argv[1]];
        }
        
        if (!test || [test isEqualToString:@"bootstrap"])  testBootstrapSession();
        if (!test || [test isEqualToString:@"dumpstatus"]) testDumpStatus();
        if (!test || [test isEqualToString:@"verifysep"])  testVerifySEP();
        if (!test || [test isEqualToString:@"prearmbio"])  testPrearmBio();
        if (!test || [test isEqualToString:@"bootsep"])    testBootstrapSEP();
        if (!test || [test isEqualToString:@"connect"])    testConnectContext();
        if (!test || [test isEqualToString:@"notify"])     testNotifyEvent();
        if (!test || [test isEqualToString:@"agent"])      testRegisterAgent();
        
        // Summary
        printf("\n\n=== SUMMARY ===\n");
        int accessible = 0, blocked = 0, timeout = 0;
        for (NSDictionary *r in results) {
            if ([r[@"accessible"] boolValue]) accessible++;
            else if ([r[@"detail"] containsString:@"TIMEOUT"]) timeout++;
            else blocked++;
        }
        printf("Accessible: %d, Blocked: %d, Timeout: %d, Total: %lu\n",
               accessible, blocked, timeout, (unsigned long)results.count);
        
        // JSON output
        printf("\n=== JSON ===\n");
        NSError *jsonErr = nil;
        NSData *json = [NSJSONSerialization dataWithJSONObject:results options:NSJSONWritingPrettyPrinted error:&jsonErr];
        if (json) {
            printf("%s\n", [[NSString alloc] initWithData:json encoding:NSUTF8StringEncoding].UTF8String);
        }
    }
    return 0;
}
