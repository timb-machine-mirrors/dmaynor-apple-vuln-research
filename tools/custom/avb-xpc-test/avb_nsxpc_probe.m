/*
 * avb_nsxpc_probe.m — Test avbdeviced via NSXPCConnection
 *
 * avbdeviced uses NSXPCListener, so we need NSXPCConnection.
 * This tries to connect and call basic methods.
 *
 * Build: clang -framework Foundation -o avb_nsxpc_probe avb_nsxpc_probe.m
 * Run:   ./avb_nsxpc_probe
 */

#import <Foundation/Foundation.h>

// Forward-declare the protocol methods we found in strings
@protocol AVBDaemonConfig <NSObject>
@optional
- (void)getConfigurationWithReply:(void (^)(NSDictionary *))reply;
- (void)getEntitiesWithReply:(void (^)(NSArray *))reply;
- (void)getConnectionsWithReply:(void (^)(NSArray *))reply;
@end

@protocol AVBAudioConfiguration <NSObject>
@optional
- (void)getDevicesWithReply:(void (^)(NSArray *))reply;
- (void)getStreamsWithReply:(void (^)(NSArray *))reply;
@end

@protocol AVBAcquireMode <NSObject>
@optional
- (void)getEntitiesWithReply:(void (^)(NSArray *))reply;
@end

static void testNSXPC(NSString *serviceName, Protocol *protocol, NSString *label) {
    printf("\n[*] === %s (%s) ===\n", [serviceName UTF8String], [label UTF8String]);

    NSXPCConnection *conn = [[NSXPCConnection alloc]
        initWithMachServiceName:serviceName options:0];

    if (!conn) {
        printf("[-] Failed to create NSXPCConnection\n");
        return;
    }

    conn.remoteObjectInterface = [NSXPCInterface interfaceWithProtocol:protocol];

    conn.interruptionHandler = ^{
        printf("[!] %s: INTERRUPTED\n", [serviceName UTF8String]);
    };

    conn.invalidationHandler = ^{
        printf("[-] %s: INVALIDATED\n", [serviceName UTF8String]);
    };

    [conn resume];

    // Try calling a method via proxy
    id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        printf("[!] %s proxy error: %s\n",
            [serviceName UTF8String], [[error description] UTF8String]);
    }];

    if (!proxy) {
        printf("[-] No proxy\n");
        return;
    }

    printf("[+] %s: Got proxy object\n", [serviceName UTF8String]);

    // Try to invoke based on which protocol
    @try {
        if ([label isEqualToString:@"daemonconfig"]) {
            [(id<AVBDaemonConfig>)proxy getConfigurationWithReply:^(NSDictionary *config) {
                printf("[!!!] %s: GOT CONFIG: %s\n",
                    [serviceName UTF8String], [[config description] UTF8String]);
            }];
            [(id<AVBDaemonConfig>)proxy getEntitiesWithReply:^(NSArray *entities) {
                printf("[!!!] %s: GOT ENTITIES: %s\n",
                    [serviceName UTF8String], [[entities description] UTF8String]);
            }];
        } else if ([label isEqualToString:@"configuration"]) {
            [(id<AVBAudioConfiguration>)proxy getDevicesWithReply:^(NSArray *devices) {
                printf("[!!!] %s: GOT DEVICES: %s\n",
                    [serviceName UTF8String], [[devices description] UTF8String]);
            }];
        } else if ([label isEqualToString:@"acquiremode"]) {
            [(id<AVBAcquireMode>)proxy getEntitiesWithReply:^(NSArray *entities) {
                printf("[!!!] %s: GOT ENTITIES: %s\n",
                    [serviceName UTF8String], [[entities description] UTF8String]);
            }];
        }
    } @catch (NSException *e) {
        printf("[!] %s: Exception: %s\n",
            [serviceName UTF8String], [[e reason] UTF8String]);
    }
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("=== avbdeviced NSXPC Probe ===\n");
        printf("UID: %d  PID: %d\n", getuid(), getpid());

        testNSXPC(@"com.apple.avb.daemonconfig",
                  @protocol(AVBDaemonConfig), @"daemonconfig");
        testNSXPC(@"com.apple.avb.audio.configuration",
                  @protocol(AVBAudioConfiguration), @"configuration");
        testNSXPC(@"com.apple.avb.acquiremode",
                  @protocol(AVBAcquireMode), @"acquiremode");

        // Wait for async replies
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 8 * NSEC_PER_SEC),
            dispatch_get_main_queue(), ^{
                printf("\n[*] Done\n");
                exit(0);
            });

        dispatch_main();
    }
    return 0;
}
