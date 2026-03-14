// syspolicyd_probe.m — Deep XPC probe of syspolicyd via NSXPCConnection
// Authorized security research on MacBook Neo (A18 Pro)
// Phase 15.6: RE-discovered protocol methods from binary analysis
//
// syspolicyd has TWO service classes:
//   ExecManagerService — Gatekeeper execution policy
//   KextManagerService — Kernel extension policy
//
// And additional protocol methods for provenance, scanning, developer mode
//
// Usage: clang -framework Foundation -framework Security -fobjc-arc \
//        -o syspolicyd_probe syspolicyd_probe.m && ./syspolicyd_probe

#import <Foundation/Foundation.h>
#include <stdio.h>

// Declare the discovered protocols

@protocol ExecManagerProtocol
// Query methods (no-arg with reply)
- (void)getGatekeeperPolicyWithReply:(void (^)(id result, NSError *error))reply;
- (void)getFastGatekeeperOverrideModeEnabledWithReply:(void (^)(BOOL enabled, NSError *error))reply;

// Single-arg query methods
- (void)isGatekeeperPolicyAllowed:(NSNumber *)policy withReply:(void (^)(BOOL allowed, NSError *error))reply;
- (void)urlHasGatekeeperException:(NSURL *)url withReply:(void (^)(BOOL has, NSError *error))reply;

// Policy change methods (likely privileged)
- (void)allowGatekeeperPolicy:(id)policy withReply:(void (^)(BOOL success, NSError *error))reply;
- (void)setGatekeeperPolicy:(id)policy withReply:(void (^)(BOOL success, NSError *error))reply;
- (void)addExceptionForURL:(NSURL *)url withReply:(void (^)(BOOL success, NSError *error))reply;
- (void)logGatekeeperOverrideForURL:(NSURL *)url withReply:(void (^)(BOOL success, NSError *error))reply;
@end

@protocol KextManagerProtocol
// Query methods (no-arg with reply)
- (void)copyCurrentPolicyWithReply:(void (^)(id policy, NSError *error))reply;
- (void)copyKernelExtensionHistoryWithReply:(void (^)(id history, NSError *error))reply;
- (void)copyPendingApprovalsWithReply:(void (^)(id approvals, NSError *error))reply;
- (void)getApprovalRequiresAdministratorWithReply:(void (^)(BOOL required, NSError *error))reply;
- (void)getCurrentUAKLHashWithReply:(void (^)(id hash, NSError *error))reply;

// Single-arg query methods
- (void)areKernelExtensionsApproved:(NSArray *)extensions withReply:(void (^)(id result, NSError *error))reply;
- (void)canLoadKernelExtension:(id)extension withReply:(void (^)(BOOL can, NSError *error))reply;
- (void)teamIdentifierIsAllowed:(NSString *)teamID withReply:(void (^)(BOOL allowed, NSError *error))reply;
- (void)isKernelExtensionApprovedByUser:(NSString *)teamID withBundleID:(NSString *)bundleID withReply:(void (^)(BOOL approved, NSError *error))reply;
@end

@protocol PolicyProvenanceProtocol
- (void)getAllProvenanceEntriesWithReply:(void (^)(id entries, NSError *error))reply;
- (void)findProvenanceEntry:(id)entry withReply:(void (^)(id result, NSError *error))reply;
- (void)isDeveloperModeEnabledWithReply:(void (^)(BOOL enabled, NSError *error))reply;
- (void)isDeveloperToolEnvironmentWithReply:(void (^)(BOOL isDev, NSError *error))reply;
- (void)getGatekeeperInsightEnabledWithReply:(void (^)(BOOL enabled, NSError *error))reply;
- (void)copyBlockedExecutionPolicyItemsWithReply:(void (^)(id items, NSError *error))reply;
- (void)getStrictGatekeeperEnabledForDomain:(NSString *)domain withReply:(void (^)(BOOL enabled, NSError *error))reply;
- (void)getBlockedSoftwareOverride:(id)software withReply:(void (^)(id override, NSError *error))reply;
- (void)isBlockedSoftware:(id)software withReply:(void (^)(BOOL blocked, NSError *error))reply;
- (void)lookupSampling:(id)info withReply:(void (^)(id result, NSError *error))reply;
@end

static void test_nsxpc_method(NSXPCConnection *conn, NSString *label, void (^block)(void)) {
    printf("  [%s] ", [label UTF8String]);
    @try {
        block();
    } @catch (NSException *e) {
        printf("EXCEPTION: %s\n", [[e description] UTF8String]);
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== syspolicyd XPC Protocol Probe ===\n");
        printf("Phase 15.6 — PID: %d, UID: %d\n\n", getpid(), getuid());

        // Try each known service endpoint
        NSArray *endpoints = @[
            @"com.apple.security.syspolicy",
            @"com.apple.security.syspolicy.exec",
            @"com.apple.security.syspolicy.kext",
        ];

        dispatch_semaphore_t sem = dispatch_semaphore_create(0);

        for (NSString *endpoint in endpoints) {
            printf("========================================\n");
            printf("=== %s ===\n", [endpoint UTF8String]);
            printf("========================================\n\n");

            // Test 1: ExecManager protocol
            printf("--- ExecManagerProtocol ---\n");
            {
                NSXPCConnection *conn = [[NSXPCConnection alloc]
                    initWithMachServiceName:endpoint options:0];
                conn.remoteObjectInterface = [NSXPCInterface
                    interfaceWithProtocol:@protocol(ExecManagerProtocol)];

                __block BOOL invalidated = NO;
                __block BOOL interrupted = NO;
                __block NSString *errStr = nil;
                conn.invalidationHandler = ^{ invalidated = YES; dispatch_semaphore_signal(sem); };
                conn.interruptionHandler = ^{ interrupted = YES; dispatch_semaphore_signal(sem); };

                [conn resume];

                // getGatekeeperPolicyWithReply:
                printf("  [getGatekeeperPolicy] ");
                fflush(stdout);
                [[conn remoteObjectProxyWithErrorHandler:^(NSError *err) {
                    printf("ERROR: %s\n", [[err description] UTF8String]);
                    dispatch_semaphore_signal(sem);
                }] getGatekeeperPolicyWithReply:^(id result, NSError *error) {
                    if (error) {
                        printf("reply error: %s\n", [[error description] UTF8String]);
                    } else {
                        printf("SUCCESS: %s\n", [[result description] UTF8String]);
                    }
                    dispatch_semaphore_signal(sem);
                }];
                dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));

                // getFastGatekeeperOverrideModeEnabled
                printf("  [getFastGatekeeperOverrideMode] ");
                fflush(stdout);
                [[conn remoteObjectProxyWithErrorHandler:^(NSError *err) {
                    printf("ERROR: %s\n", [[err description] UTF8String]);
                    dispatch_semaphore_signal(sem);
                }] getFastGatekeeperOverrideModeEnabledWithReply:^(BOOL enabled, NSError *error) {
                    if (error) {
                        printf("reply error: %s\n", [[error description] UTF8String]);
                    } else {
                        printf("SUCCESS: enabled=%d\n", enabled);
                    }
                    dispatch_semaphore_signal(sem);
                }];
                dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));

                // isGatekeeperPolicyAllowed:
                printf("  [isGatekeeperPolicyAllowed:1] ");
                fflush(stdout);
                [[conn remoteObjectProxyWithErrorHandler:^(NSError *err) {
                    printf("ERROR: %s\n", [[err description] UTF8String]);
                    dispatch_semaphore_signal(sem);
                }] isGatekeeperPolicyAllowed:@1 withReply:^(BOOL allowed, NSError *error) {
                    if (error) {
                        printf("reply error: %s\n", [[error description] UTF8String]);
                    } else {
                        printf("SUCCESS: allowed=%d\n", allowed);
                    }
                    dispatch_semaphore_signal(sem);
                }];
                dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));

                // urlHasGatekeeperException:
                printf("  [urlHasGatekeeperException:/usr/bin/true] ");
                fflush(stdout);
                [[conn remoteObjectProxyWithErrorHandler:^(NSError *err) {
                    printf("ERROR: %s\n", [[err description] UTF8String]);
                    dispatch_semaphore_signal(sem);
                }] urlHasGatekeeperException:[NSURL fileURLWithPath:@"/usr/bin/true"] withReply:^(BOOL has, NSError *error) {
                    if (error) {
                        printf("reply error: %s\n", [[error description] UTF8String]);
                    } else {
                        printf("SUCCESS: has=%d\n", has);
                    }
                    dispatch_semaphore_signal(sem);
                }];
                dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));

                [conn invalidate];
                usleep(100000);
            }

            // Test 2: KextManager protocol
            printf("\n--- KextManagerProtocol ---\n");
            {
                NSXPCConnection *conn = [[NSXPCConnection alloc]
                    initWithMachServiceName:endpoint options:0];
                conn.remoteObjectInterface = [NSXPCInterface
                    interfaceWithProtocol:@protocol(KextManagerProtocol)];
                conn.invalidationHandler = ^{ dispatch_semaphore_signal(sem); };
                conn.interruptionHandler = ^{ dispatch_semaphore_signal(sem); };
                [conn resume];

                // copyCurrentPolicy
                printf("  [copyCurrentPolicy] ");
                fflush(stdout);
                [[conn remoteObjectProxyWithErrorHandler:^(NSError *err) {
                    printf("ERROR: %s\n", [[err description] UTF8String]);
                    dispatch_semaphore_signal(sem);
                }] copyCurrentPolicyWithReply:^(id policy, NSError *error) {
                    if (error) {
                        printf("reply error: %s\n", [[error description] UTF8String]);
                    } else {
                        printf("SUCCESS: %s\n", [[policy description] UTF8String]);
                    }
                    dispatch_semaphore_signal(sem);
                }];
                dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));

                // getApprovalRequiresAdministrator
                printf("  [getApprovalRequiresAdmin] ");
                fflush(stdout);
                [[conn remoteObjectProxyWithErrorHandler:^(NSError *err) {
                    printf("ERROR: %s\n", [[err description] UTF8String]);
                    dispatch_semaphore_signal(sem);
                }] getApprovalRequiresAdministratorWithReply:^(BOOL required, NSError *error) {
                    if (error) {
                        printf("reply error: %s\n", [[error description] UTF8String]);
                    } else {
                        printf("SUCCESS: required=%d\n", required);
                    }
                    dispatch_semaphore_signal(sem);
                }];
                dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));

                // teamIdentifierIsAllowed:
                printf("  [teamIdentifierIsAllowed:EQHXZ8M8AV] ");
                fflush(stdout);
                [[conn remoteObjectProxyWithErrorHandler:^(NSError *err) {
                    printf("ERROR: %s\n", [[err description] UTF8String]);
                    dispatch_semaphore_signal(sem);
                }] teamIdentifierIsAllowed:@"EQHXZ8M8AV" withReply:^(BOOL allowed, NSError *error) {
                    if (error) {
                        printf("reply error: %s\n", [[error description] UTF8String]);
                    } else {
                        printf("SUCCESS: allowed=%d\n", allowed);
                    }
                    dispatch_semaphore_signal(sem);
                }];
                dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));

                [conn invalidate];
                usleep(100000);
            }

            // Test 3: Policy/Provenance protocol
            printf("\n--- PolicyProvenanceProtocol ---\n");
            {
                NSXPCConnection *conn = [[NSXPCConnection alloc]
                    initWithMachServiceName:endpoint options:0];
                conn.remoteObjectInterface = [NSXPCInterface
                    interfaceWithProtocol:@protocol(PolicyProvenanceProtocol)];
                conn.invalidationHandler = ^{ dispatch_semaphore_signal(sem); };
                conn.interruptionHandler = ^{ dispatch_semaphore_signal(sem); };
                [conn resume];

                // isDeveloperModeEnabled
                printf("  [isDeveloperModeEnabled] ");
                fflush(stdout);
                [[conn remoteObjectProxyWithErrorHandler:^(NSError *err) {
                    printf("ERROR: %s\n", [[err description] UTF8String]);
                    dispatch_semaphore_signal(sem);
                }] isDeveloperModeEnabledWithReply:^(BOOL enabled, NSError *error) {
                    if (error) {
                        printf("reply error: %s\n", [[error description] UTF8String]);
                    } else {
                        printf("SUCCESS: enabled=%d\n", enabled);
                    }
                    dispatch_semaphore_signal(sem);
                }];
                dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));

                // isDeveloperToolEnvironment
                printf("  [isDeveloperToolEnvironment] ");
                fflush(stdout);
                [[conn remoteObjectProxyWithErrorHandler:^(NSError *err) {
                    printf("ERROR: %s\n", [[err description] UTF8String]);
                    dispatch_semaphore_signal(sem);
                }] isDeveloperToolEnvironmentWithReply:^(BOOL isDev, NSError *error) {
                    if (error) {
                        printf("reply error: %s\n", [[error description] UTF8String]);
                    } else {
                        printf("SUCCESS: isDev=%d\n", isDev);
                    }
                    dispatch_semaphore_signal(sem);
                }];
                dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));

                // getGatekeeperInsightEnabled
                printf("  [getGatekeeperInsightEnabled] ");
                fflush(stdout);
                [[conn remoteObjectProxyWithErrorHandler:^(NSError *err) {
                    printf("ERROR: %s\n", [[err description] UTF8String]);
                    dispatch_semaphore_signal(sem);
                }] getGatekeeperInsightEnabledWithReply:^(BOOL enabled, NSError *error) {
                    if (error) {
                        printf("reply error: %s\n", [[error description] UTF8String]);
                    } else {
                        printf("SUCCESS: enabled=%d\n", enabled);
                    }
                    dispatch_semaphore_signal(sem);
                }];
                dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));

                // copyBlockedExecutionPolicyItems
                printf("  [copyBlockedExecutionPolicyItems] ");
                fflush(stdout);
                [[conn remoteObjectProxyWithErrorHandler:^(NSError *err) {
                    printf("ERROR: %s\n", [[err description] UTF8String]);
                    dispatch_semaphore_signal(sem);
                }] copyBlockedExecutionPolicyItemsWithReply:^(id items, NSError *error) {
                    if (error) {
                        printf("reply error: %s\n", [[error description] UTF8String]);
                    } else {
                        printf("SUCCESS: %s\n", [[items description] UTF8String]);
                    }
                    dispatch_semaphore_signal(sem);
                }];
                dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));

                // getAllProvenanceEntries
                printf("  [getAllProvenanceEntries] ");
                fflush(stdout);
                [[conn remoteObjectProxyWithErrorHandler:^(NSError *err) {
                    printf("ERROR: %s\n", [[err description] UTF8String]);
                    dispatch_semaphore_signal(sem);
                }] getAllProvenanceEntriesWithReply:^(id entries, NSError *error) {
                    if (error) {
                        printf("reply error: %s\n", [[error description] UTF8String]);
                    } else {
                        printf("SUCCESS: %s\n", [[entries description] UTF8String]);
                    }
                    dispatch_semaphore_signal(sem);
                }];
                dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));

                [conn invalidate];
                usleep(100000);
            }

            printf("\n");
        }

        printf("=== syspolicyd Probe Complete ===\n");
    }
    return 0;
}
