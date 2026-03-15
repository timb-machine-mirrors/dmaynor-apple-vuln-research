/*
 * writeconfig_probe.m - XPC client validation probe for writeconfig service
 *
 * Tests what happens when an unprivileged process tries to connect to
 * com.apple.systemadministration.writeconfig XPC service.
 *
 * Compile: clang -o writeconfig_probe writeconfig_probe.m \
 *          -framework Foundation -framework Security
 *
 * Usage: ./writeconfig_probe
 *
 * This tool is READ-ONLY research. It does NOT modify any system settings.
 * It only attempts to connect and call query methods.
 */

#import <Foundation/Foundation.h>
#import <Security/Security.h>

/* Forward-declare the protocols we want to test */
@protocol XPCWriteConfigProtocol <NSObject>
@optional
/* Methods with _withAuthorization: suffix - should require auth */
- (void)setTimeZone:(NSString *)tz _withAuthorization:(NSData *)auth;
- (void)wakeup_withAuthorization:(NSData *)auth;

/* Query-ish methods */
- (void)cancelAllRepeatingPowerEvents_withAuthorization:(NSData *)auth;
@end

@protocol XPCWriteConfigSync <NSObject>
@optional
/* Methods with authorization: parameter */
- (void)directorySizeAtPath:(NSString *)path
              authorization:(NSData *)auth
                     result:(void (^)(NSNumber *size, NSError *error))reply;
- (void)requestNumberOfClientsForProtocols:(NSArray *)protocols
                             authorization:(NSData *)auth
                                    result:(void (^)(NSDictionary *counts, NSError *error))reply;
- (void)setMachineString:(NSString *)value
                  forKey:(NSString *)key
                inDomain:(NSString *)domain
                 forHost:(NSString *)host
           authorization:(NSData *)auth
                  result:(void (^)(NSError *error))reply;
@end

@protocol XPCWriteConfigProtocol_VoiceOver <NSObject>
@optional
- (void)wakeup_withAuthorization:(NSData *)auth;
@end

/* Callback handler */
@interface ProbeHandler : NSObject
@end

@implementation ProbeHandler
@end

static void testProtocol(NSString *serviceName, NSString *protocolName, Protocol *proto) {
    NSLog(@"[PROBE] Testing protocol: %@ on service: %@", protocolName, serviceName);

    NSXPCConnection *conn = [[NSXPCConnection alloc]
        initWithMachServiceName:serviceName
                        options:0];

    if (!conn) {
        NSLog(@"[PROBE] Failed to create connection for %@", serviceName);
        return;
    }

    NSXPCInterface *iface = [NSXPCInterface interfaceWithProtocol:proto];
    [conn setRemoteObjectInterface:iface];

    __block BOOL connectionAccepted = NO;
    __block BOOL connectionRejected = NO;
    __block NSError *connectionError = nil;

    [conn setInterruptionHandler:^{
        NSLog(@"[PROBE] Connection interrupted for %@", protocolName);
    }];

    [conn setInvalidationHandler:^{
        NSLog(@"[PROBE] Connection invalidated for %@", protocolName);
        connectionRejected = YES;
    }];

    [conn resume];
    NSLog(@"[PROBE] Connection resumed, attempting method call...");

    /* Try calling a read-only query method */
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    id proxy = [conn remoteObjectProxyWithErrorHandler:^(NSError *error) {
        NSLog(@"[PROBE] Remote object error for %@: %@", protocolName, error);
        connectionError = error;
        connectionRejected = YES;
        dispatch_semaphore_signal(sem);
    }];

    if ([proto conformsToProtocol:@protocol(XPCWriteConfigSync)]) {
        /* Try directorySizeAtPath with nil auth - read-only query */
        @try {
            [(id<XPCWriteConfigSync>)proxy
                directorySizeAtPath:@"/tmp"
                      authorization:nil
                             result:^(NSNumber *size, NSError *error) {
                NSLog(@"[PROBE] directorySizeAtPath response - size: %@, error: %@",
                      size, error);
                connectionAccepted = YES;
                dispatch_semaphore_signal(sem);
            }];
        } @catch (NSException *e) {
            NSLog(@"[PROBE] Exception calling directorySizeAtPath: %@", e);
            dispatch_semaphore_signal(sem);
        }
    } else {
        /* For non-Sync protocols, try wakeup with nil auth */
        @try {
            [(id<XPCWriteConfigProtocol>)proxy wakeup_withAuthorization:nil];
            NSLog(@"[PROBE] wakeup_withAuthorization sent (one-way, no reply expected)");
            /* Give it a moment to see if connection is dropped */
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC),
                         dispatch_get_main_queue(), ^{
                dispatch_semaphore_signal(sem);
            });
        } @catch (NSException *e) {
            NSLog(@"[PROBE] Exception calling wakeup: %@", e);
            dispatch_semaphore_signal(sem);
        }
    }

    /* Wait up to 5 seconds */
    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));

    if (connectionAccepted) {
        NSLog(@"[RESULT] %@: CONNECTION ACCEPTED - method call succeeded!", protocolName);
    } else if (connectionRejected) {
        NSLog(@"[RESULT] %@: CONNECTION REJECTED - error: %@",
              protocolName, connectionError);
    } else {
        NSLog(@"[RESULT] %@: TIMEOUT - connection may have been silently dropped",
              protocolName);
    }

    [conn invalidate];
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        NSLog(@"=== writeconfig XPC Service Probe ===");
        NSLog(@"PID: %d", getpid());
        NSLog(@"Path: %s", argv[0]);

        /* Report our own code signing status */
        SecCodeRef selfCode = NULL;
        OSStatus status = SecCodeCopySelf(kSecCSDefaultFlags, &selfCode);
        if (status == errSecSuccess && selfCode) {
            CFURLRef path = NULL;
            SecCodeCopyPath(selfCode, kSecCSDefaultFlags, &path);
            NSLog(@"Our code path: %@", (__bridge NSURL *)path);
            if (path) CFRelease(path);

            /* Check validity */
            status = SecCodeCheckValidity(selfCode, kSecCSDefaultFlags, NULL);
            NSLog(@"Our code signing validity: %d (0 = valid)", (int)status);
            CFRelease(selfCode);
        } else {
            NSLog(@"SecCodeCopySelf failed: %d", (int)status);
        }

        /* Check if we have any writeconfig entitlements */
        SecTaskRef task = SecTaskCreateFromSelf(kCFAllocatorDefault);
        if (task) {
            CFTypeRef val = SecTaskCopyValueForEntitlement(task,
                CFSTR("com.apple.private.admin.writeconfig"), NULL);
            NSLog(@"Our writeconfig entitlement: %@",
                  val ? (__bridge id)val : @"(none)");
            if (val) CFRelease(val);
            CFRelease(task);
        }

        NSLog(@"");
        NSLog(@"=== Testing XPC Connection ===");

        /* The XPC service name */
        NSString *svcName = @"com.apple.systemadministration.writeconfig";

        /* Test 1: Basic XPCWriteConfigSync protocol */
        NSLog(@"");
        NSLog(@"--- Test 1: XPCWriteConfigSync ---");
        testProtocol(svcName, @"XPCWriteConfigSync",
                    @protocol(XPCWriteConfigSync));

        /* Test 2: XPCWriteConfigProtocol (the main one with _withAuth methods) */
        NSLog(@"");
        NSLog(@"--- Test 2: XPCWriteConfigProtocol ---");
        testProtocol(svcName, @"XPCWriteConfigProtocol",
                    @protocol(XPCWriteConfigProtocol));

        /* Test 3: XPCWriteConfigProtocol_VoiceOver */
        NSLog(@"");
        NSLog(@"--- Test 3: XPCWriteConfigProtocol_VoiceOver ---");
        testProtocol(svcName, @"XPCWriteConfigProtocol_VoiceOver",
                    @protocol(XPCWriteConfigProtocol_VoiceOver));

        /* Test 4: Try connecting with a raw XPC connection to see the
         * shouldAcceptNewConnection validation message */
        NSLog(@"");
        NSLog(@"--- Test 4: Raw NSXPCConnection test ---");
        {
            NSXPCConnection *conn = [[NSXPCConnection alloc]
                initWithMachServiceName:svcName
                                options:0];

            __block BOOL gotInvalidation = NO;
            [conn setInvalidationHandler:^{
                NSLog(@"[PROBE] Raw connection invalidated");
                gotInvalidation = YES;
            }];

            /* Set the interface to a basic NSObject protocol */
            NSXPCInterface *iface = [NSXPCInterface interfaceWithProtocol:@protocol(NSObject)];
            [conn setRemoteObjectInterface:iface];
            [conn resume];

            /* Wait briefly to see if connection is accepted or rejected */
            [[NSRunLoop currentRunLoop] runUntilDate:
                [NSDate dateWithTimeIntervalSinceNow:3.0]];

            if (gotInvalidation) {
                NSLog(@"[RESULT] Raw connection: REJECTED (invalidated)");
            } else {
                NSLog(@"[RESULT] Raw connection: Still alive after 3s");
            }

            [conn invalidate];
        }

        NSLog(@"");
        NSLog(@"=== Probe Complete ===");
    }
    return 0;
}
