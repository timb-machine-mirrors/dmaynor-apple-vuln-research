/*
 * securityd_general_probe.m
 *
 * Probes the com.apple.securityd.general Mach service (NEW in macOS 26.4.1)
 * to determine:
 *   1. Whether unprivileged connections are accepted
 *   2. What protocol/interface it exposes
 *   3. What operations are accessible without entitlements
 *
 * Build: clang -framework Foundation -o securityd_general_probe securityd_general_probe.m
 * Run:   ./securityd_general_probe
 *
 * This service is hosted by /usr/libexec/secd (LaunchAgent, per-user).
 * It registers via NSXPCListener with SecuritydXPCServerListener as delegate.
 * The protocol is SecuritydXPCProtocol (configured via configureSecuritydXPCProtocol:).
 */

#import <Foundation/Foundation.h>
#include <mach/mach.h>
#include <servers/bootstrap.h>

// Forward-declare the protocol we discovered from binary analysis
// These are the SecuritydXPCServer methods found in secd
@protocol SecuritydXPCProtocol <NSObject>
@optional
- (void)SecItemAddAndNotifyOnSync:(NSDictionary *)attrs
                     syncCallback:(id)callback
                         complete:(void (^)(NSDictionary *, NSArray *, NSError *))complete;

- (void)secItemDigest:(NSString *)itemClass
          accessGroup:(NSString *)accessGroup
             complete:(void (^)(NSDictionary *, NSArray *, NSError *))complete;

- (void)secItemDeleteForAppClipApplicationIdentifier:(NSString *)appId
                                          completion:(void (^)(NSError *))completion;

- (void)secKeychainCopyDatabasePath:(void (^)(NSString *, NSError *))complete;

- (void)secKeychainForceUpgradeIfNeeded:(void (^)(NSError *))complete;

- (void)findItemPersistentRefByUUID:(NSString *)uuid
                extraLoggingString:(NSString *)extra
                           client:(id)client
                         complete:(void (^)(NSDictionary *, NSArray *, NSError *))complete;

- (void)secItemFetchCurrentItemAcrossAllDevices:(NSString *)accessGroup
                                     identifier:(NSString *)identifier
                                       viewHint:(NSString *)viewHint
                                fetchCloudValue:(BOOL)fetchCloud
                                       complete:(void (^)(NSDictionary *, NSArray *, NSError *))complete;

- (void)secLookupIndirectUnlockKey:(NSString *)key
                        completion:(void (^)(NSData *, NSError *))completion;

- (void)secAssociateIndirectUnlockKey:(NSData *)keyData
                               handle:(NSString *)handle
                           completion:(void (^)(NSError *))completion;

- (void)secItemPersistKeychainWritesAtHighPerformanceCost:(void (^)(NSError *))complete;
@end


static void probe_bootstrap_reachability(void) {
    printf("=== Phase 1: Bootstrap Reachability ===\n\n");

    const char *services[] = {
        "com.apple.securityd.general",
        "com.apple.securityd.xpc",
        "com.apple.securityd.sos",
        "com.apple.securityd.aps",
        "com.apple.securityd.ckks",
        "com.apple.SecurityServer",
        NULL
    };

    for (int i = 0; services[i]; i++) {
        mach_port_t port = MACH_PORT_NULL;
        kern_return_t kr = bootstrap_look_up(bootstrap_port, services[i], &port);
        printf("  %-42s %s (port=0x%x)\n", services[i],
               kr == KERN_SUCCESS ? "REACHABLE" : "DENIED/MISSING", port);
        if (kr == KERN_SUCCESS) mach_port_deallocate(mach_task_self(), port);
    }
    printf("\n");
}


static void probe_xpc_connection(NSString *serviceName) {
    printf("=== Phase 2: XPC Connection to %s ===\n\n", serviceName.UTF8String);

    __block BOOL connectionAccepted = NO;
    __block BOOL gotError = NO;
    __block NSString *errorMsg = nil;

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    // Create XPC connection
    NSXPCConnection *conn = [[NSXPCConnection alloc]
        initWithMachServiceName:serviceName
                        options:0];

    printf("  Connection object created: %s\n", conn ? "YES" : "NO");

    // Set up protocol interface
    // We use NSObject as a minimal protocol since we discovered SecuritydXPCProtocol
    NSXPCInterface *interface = [NSXPCInterface interfaceWithProtocol:@protocol(SecuritydXPCProtocol)];
    conn.remoteObjectInterface = interface;

    printf("  Remote interface set to SecuritydXPCProtocol\n");

    // Error handler
    conn.invalidationHandler = ^{
        printf("  [EVENT] Connection INVALIDATED\n");
        if (!connectionAccepted) {
            errorMsg = @"Connection invalidated before any response";
            gotError = YES;
        }
        dispatch_semaphore_signal(sem);
    };

    conn.interruptionHandler = ^{
        printf("  [EVENT] Connection INTERRUPTED\n");
        dispatch_semaphore_signal(sem);
    };

    // Resume (this initiates the connection)
    [conn resume];
    printf("  Connection resumed, attempting proxy call...\n\n");

    // Try to call a relatively safe method: secKeychainCopyDatabasePath
    printf("=== Phase 3: Method Probing ===\n\n");

    // Test 1: secKeychainCopyDatabasePath (read-only, should be low risk)
    printf("  [TEST 1] secKeychainCopyDatabasePath:\n");
    id proxy1 = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        printf("    ERROR: %s (code=%ld, domain=%s)\n",
               error.localizedDescription.UTF8String,
               (long)error.code,
               error.domain.UTF8String);
        gotError = YES;
        dispatch_semaphore_signal(sem);
    }];

    @try {
        [proxy1 secKeychainCopyDatabasePath:^(NSString *path, NSError *error) {
            connectionAccepted = YES;
            if (error) {
                printf("    RESPONSE (error): code=%ld %s\n",
                       (long)error.code, error.localizedDescription.UTF8String);
            } else {
                printf("    RESPONSE (success): path=%s\n",
                       path ? path.UTF8String : "(null)");
            }
            dispatch_semaphore_signal(sem);
        }];
    } @catch (NSException *e) {
        printf("    EXCEPTION: %s - %s\n", e.name.UTF8String, e.reason.UTF8String);
        dispatch_semaphore_signal(sem);
    }

    // Wait up to 5 seconds
    dispatch_time_t timeout = dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC);
    if (dispatch_semaphore_wait(sem, timeout) != 0) {
        printf("    TIMEOUT (5s) - no response received\n");
    }

    // Test 2: secItemDigest (read-only query)
    printf("\n  [TEST 2] secItemDigest:accessGroup:complete:\n");
    sem = dispatch_semaphore_create(0);

    id proxy2 = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        printf("    ERROR: %s (code=%ld)\n",
               error.localizedDescription.UTF8String, (long)error.code);
        dispatch_semaphore_signal(sem);
    }];

    @try {
        [proxy2 secItemDigest:@"genp"
                  accessGroup:@"com.apple.security.test"
                     complete:^(NSDictionary *result, NSArray *items, NSError *error) {
            connectionAccepted = YES;
            if (error) {
                printf("    RESPONSE (error): code=%ld %s\n",
                       (long)error.code, error.localizedDescription.UTF8String);
            } else {
                printf("    RESPONSE (success): result=%s\n",
                       result ? result.description.UTF8String : "(null)");
            }
            dispatch_semaphore_signal(sem);
        }];
    } @catch (NSException *e) {
        printf("    EXCEPTION: %s - %s\n", e.name.UTF8String, e.reason.UTF8String);
        dispatch_semaphore_signal(sem);
    }

    timeout = dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC);
    if (dispatch_semaphore_wait(sem, timeout) != 0) {
        printf("    TIMEOUT (5s)\n");
    }

    // Test 3: secKeychainForceUpgradeIfNeeded (potentially dangerous - observe only)
    printf("\n  [TEST 3] secKeychainForceUpgradeIfNeeded: (write operation)\n");
    sem = dispatch_semaphore_create(0);

    id proxy3 = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        printf("    ERROR: %s (code=%ld)\n",
               error.localizedDescription.UTF8String, (long)error.code);
        dispatch_semaphore_signal(sem);
    }];

    @try {
        [proxy3 secKeychainForceUpgradeIfNeeded:^(NSError *error) {
            connectionAccepted = YES;
            if (error) {
                printf("    RESPONSE (error): code=%ld %s\n",
                       (long)error.code, error.localizedDescription.UTF8String);
            } else {
                printf("    RESPONSE (success): upgrade not needed or completed\n");
            }
            dispatch_semaphore_signal(sem);
        }];
    } @catch (NSException *e) {
        printf("    EXCEPTION: %s - %s\n", e.name.UTF8String, e.reason.UTF8String);
        dispatch_semaphore_signal(sem);
    }

    timeout = dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC);
    if (dispatch_semaphore_wait(sem, timeout) != 0) {
        printf("    TIMEOUT (5s)\n");
    }

    // Test 4: secItemPersistKeychainWritesAtHighPerformanceCost (write operation)
    printf("\n  [TEST 4] secItemPersistKeychainWritesAtHighPerformanceCost:\n");
    sem = dispatch_semaphore_create(0);

    id proxy4 = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        printf("    ERROR: %s (code=%ld)\n",
               error.localizedDescription.UTF8String, (long)error.code);
        dispatch_semaphore_signal(sem);
    }];

    @try {
        [proxy4 secItemPersistKeychainWritesAtHighPerformanceCost:^(NSError *error) {
            connectionAccepted = YES;
            if (error) {
                printf("    RESPONSE (error): code=%ld %s\n",
                       (long)error.code, error.localizedDescription.UTF8String);
            } else {
                printf("    RESPONSE (success): keychain writes persisted\n");
                printf("    *** SECURITY NOTE: Write operation succeeded without entitlement!\n");
            }
            dispatch_semaphore_signal(sem);
        }];
    } @catch (NSException *e) {
        printf("    EXCEPTION: %s - %s\n", e.name.UTF8String, e.reason.UTF8String);
        dispatch_semaphore_signal(sem);
    }

    timeout = dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC);
    if (dispatch_semaphore_wait(sem, timeout) != 0) {
        printf("    TIMEOUT (5s)\n");
    }

    // Also try the "xpc" endpoint for comparison
    printf("\n=== Phase 4: Comparison with com.apple.securityd.xpc ===\n\n");

    NSXPCConnection *conn2 = [[NSXPCConnection alloc]
        initWithMachServiceName:@"com.apple.securityd.xpc"
                        options:0];
    conn2.remoteObjectInterface = interface;
    conn2.invalidationHandler = ^{
        printf("  [xpc endpoint] INVALIDATED\n");
    };
    [conn2 resume];

    sem = dispatch_semaphore_create(0);
    id proxy5 = [conn2 remoteObjectProxyWithErrorHandler:^(NSError *error) {
        printf("  [xpc endpoint] secKeychainCopyDatabasePath ERROR: %s (code=%ld)\n",
               error.localizedDescription.UTF8String, (long)error.code);
        dispatch_semaphore_signal(sem);
    }];

    @try {
        [proxy5 secKeychainCopyDatabasePath:^(NSString *path, NSError *error) {
            if (error) {
                printf("  [xpc endpoint] RESPONSE (error): code=%ld %s\n",
                       (long)error.code, error.localizedDescription.UTF8String);
            } else {
                printf("  [xpc endpoint] RESPONSE (success): path=%s\n",
                       path ? path.UTF8String : "(null)");
            }
            dispatch_semaphore_signal(sem);
        }];
    } @catch (NSException *e) {
        printf("  [xpc endpoint] EXCEPTION: %s\n", e.reason.UTF8String);
        dispatch_semaphore_signal(sem);
    }

    timeout = dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC);
    if (dispatch_semaphore_wait(sem, timeout) != 0) {
        printf("  [xpc endpoint] TIMEOUT (5s)\n");
    }

    printf("\n=== Phase 5: Summary ===\n\n");
    printf("  Connection accepted by service: %s\n", connectionAccepted ? "YES" : "NO");
    printf("  Protocol errors encountered:    %s\n", gotError ? "YES" : "NO");
    printf("  Running as UID: %d\n", getuid());
    printf("  Running as PID: %d\n", getpid());

    [conn invalidate];
    [conn2 invalidate];
}


int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("securityd.general XPC Probe\n");
        printf("===========================\n");
        printf("macOS version: ");
        fflush(stdout);
        system("sw_vers -productVersion 2>/dev/null");
        printf("Build: ");
        fflush(stdout);
        system("sw_vers -buildVersion 2>/dev/null");
        printf("Binary: /usr/libexec/secd (LaunchAgent: com.apple.secd)\n");
        printf("UID: %d  PID: %d\n\n", getuid(), getpid());

        probe_bootstrap_reachability();
        probe_xpc_connection(@"com.apple.securityd.general");
    }
    return 0;
}
