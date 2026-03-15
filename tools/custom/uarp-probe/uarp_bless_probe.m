/*
 * uarp_bless_probe.m - Probe accessoryupdaterd and related XPC endpoints
 *
 * Tests the 4 accessible XPC endpoints found in Phase 28.3:
 *   1. com.apple.accessoryupdater.observer (accessoryupdaterd)
 *   2. com.apple.accessories.hid (accessoryd)
 *   3. com.apple.uarppersonalization.btleserver (BTServer.le)
 *   4. com.apple.TrustedAccessory.XPC (tracd)
 *
 * Also probes accessoryupdaterd's additional mach services:
 *   - com.apple.accessoryupdater.uarp
 *   - com.apple.MobileAccessoryUpdater
 *   - com.apple.MobileAccessoryUpdater.defaultClient
 *   - com.apple.uarppersonalization
 *   - com.apple.accessoryupdater.uarp.standaloneCommandListener
 *
 * RESEARCH ONLY - does NOT invoke bless, mount, or write NVRAM.
 *
 * Build: clang -framework Foundation -framework Security -o uarp_bless_probe uarp_bless_probe.m
 * Usage: ./uarp_bless_probe [--json]
 */

#import <Foundation/Foundation.h>
#include <xpc/xpc.h>

// ---------- Logging ----------
static BOOL g_json = NO;
static NSMutableArray *g_results = nil;

static void logResult(NSString *endpoint, NSString *test, NSString *result, NSString *detail) {
    NSString *line = [NSString stringWithFormat:@"[%@] %@: %@ -- %@", endpoint, test, result, detail];
    NSLog(@"%@", line);
    if (g_json) {
        [g_results addObject:@{
            @"endpoint": endpoint ?: @"",
            @"test": test ?: @"",
            @"result": result ?: @"",
            @"detail": detail ?: @""
        }];
    }
}

// ---------- XPC Connection Test (raw xpc_connection) ----------
static void testXPCEndpointRaw(NSString *serviceName) {
    @autoreleasepool {
        const char *name = [serviceName UTF8String];

        // Try as Mach service
        xpc_connection_t conn = xpc_connection_create_mach_service(
            name, NULL, 0);

        if (!conn) {
            logResult(serviceName, @"raw_connect", @"FAILED", @"xpc_connection_create_mach_service returned NULL");
            return;
        }

        __block BOOL gotError = NO;
        __block NSString *errorDetail = nil;

        xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {
            if (event == XPC_ERROR_CONNECTION_INVALID) {
                gotError = YES;
                errorDetail = @"CONNECTION_INVALID";
            } else if (event == XPC_ERROR_CONNECTION_INTERRUPTED) {
                gotError = YES;
                errorDetail = @"CONNECTION_INTERRUPTED";
            } else if (event == XPC_ERROR_TERMINATION_IMMINENT) {
                gotError = YES;
                errorDetail = @"TERMINATION_IMMINENT";
            }
        });

        xpc_connection_resume(conn);
        logResult(serviceName, @"raw_connect", @"OK", @"Connection created and resumed");

        // Test 1: Empty dictionary message
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
            if (reply) {
                xpc_type_t type = xpc_get_type(reply);
                if (type == XPC_TYPE_DICTIONARY) {
                    char *desc = xpc_copy_description(reply);
                    logResult(serviceName, @"empty_dict", @"REPLY",
                              [NSString stringWithFormat:@"%s", desc]);
                    free(desc);
                } else if (type == XPC_TYPE_ERROR) {
                    if (reply == XPC_ERROR_CONNECTION_INVALID) {
                        logResult(serviceName, @"empty_dict", @"ERROR", @"CONNECTION_INVALID");
                    } else if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                        logResult(serviceName, @"empty_dict", @"ERROR", @"CONNECTION_INTERRUPTED");
                    } else {
                        logResult(serviceName, @"empty_dict", @"ERROR", @"Unknown error");
                    }
                } else {
                    char *desc = xpc_copy_description(reply);
                    logResult(serviceName, @"empty_dict", @"OTHER_TYPE",
                              [NSString stringWithFormat:@"%s", desc]);
                    free(desc);
                }
            } else {
                logResult(serviceName, @"empty_dict", @"NULL_REPLY", @"No reply received");
            }
        }

        // Test 2: Message with "command" key
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_int64(msg, "command", 0);
            xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
            if (reply) {
                xpc_type_t type = xpc_get_type(reply);
                if (type == XPC_TYPE_ERROR) {
                    if (reply == XPC_ERROR_CONNECTION_INVALID)
                        logResult(serviceName, @"command_0", @"ERROR", @"CONNECTION_INVALID");
                    else
                        logResult(serviceName, @"command_0", @"ERROR", @"Connection error");
                } else {
                    char *desc = xpc_copy_description(reply);
                    logResult(serviceName, @"command_0", @"REPLY",
                              [NSString stringWithFormat:@"%s", desc]);
                    free(desc);
                }
            } else {
                logResult(serviceName, @"command_0", @"NULL_REPLY", @"No reply");
            }
        }

        // Test 3: Message with "request" key
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "request", "status");
            xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
            if (reply) {
                xpc_type_t type = xpc_get_type(reply);
                if (type == XPC_TYPE_ERROR) {
                    logResult(serviceName, @"request_status", @"ERROR", @"Connection error");
                } else {
                    char *desc = xpc_copy_description(reply);
                    logResult(serviceName, @"request_status", @"REPLY",
                              [NSString stringWithFormat:@"%s", desc]);
                    free(desc);
                }
            } else {
                logResult(serviceName, @"request_status", @"NULL_REPLY", @"No reply");
            }
        }

        xpc_connection_cancel(conn);
    }
}

// ---------- NSXPC Connection Test ----------
static void testNSXPCEndpoint(NSString *serviceName, NSArray<NSString *> *protocolMethods) {
    @autoreleasepool {
        NSXPCConnection *conn = [[NSXPCConnection alloc]
            initWithMachServiceName:serviceName
            options:0];

        if (!conn) {
            logResult(serviceName, @"nsxpc_connect", @"FAILED", @"Could not create NSXPCConnection");
            return;
        }

        // Set a generic remote object interface - we'll test without protocol first
        __block BOOL connected = NO;
        __block NSString *invalidReason = nil;
        __block NSString *interruptReason = nil;

        conn.invalidationHandler = ^{
            invalidReason = @"Connection invalidated";
        };
        conn.interruptionHandler = ^{
            interruptReason = @"Connection interrupted";
        };

        [conn resume];
        logResult(serviceName, @"nsxpc_connect", @"OK", @"NSXPCConnection created and resumed");

        // Small delay to allow connection setup
        [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.5]];

        if (invalidReason) {
            logResult(serviceName, @"nsxpc_status", @"INVALIDATED", invalidReason);
        } else if (interruptReason) {
            logResult(serviceName, @"nsxpc_status", @"INTERRUPTED", interruptReason);
        } else {
            logResult(serviceName, @"nsxpc_status", @"CONNECTED", @"Connection still alive after 0.5s");
        }

        [conn invalidate];
    }
}

// ---------- Observer Endpoint Specific Tests ----------
static void testObserverEndpoint(void) {
    NSString *svc = @"com.apple.accessoryupdater.observer";

    @autoreleasepool {
        // The observer endpoint is used by UARPObserverListener
        // It receives: addAccessoryID:assetID:, removeAccessoryID:,
        //              firmwareUpdateProgressForAccessoryID:assetID:bytesSent:bytesTotal:,
        //              stagingCompleteForAccessoryID:assetID:status:
        // Try connecting and see if we can register as an observer

        NSXPCConnection *conn = [[NSXPCConnection alloc]
            initWithMachServiceName:svc options:0];

        __block BOOL invalidated = NO;

        conn.invalidationHandler = ^{
            invalidated = YES;
        };

        [conn resume];
        [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.5]];

        if (invalidated) {
            logResult(svc, @"observer_register", @"REJECTED",
                      @"Connection invalidated - likely requires entitlement");
        } else {
            logResult(svc, @"observer_register", @"ALIVE",
                      @"Connection not rejected - may accept observer registrations");
        }

        [conn invalidate];
    }
}

// ---------- HID Endpoint Specific Tests ----------
static void testHIDEndpoint(void) {
    NSString *svc = @"com.apple.accessories.hid";

    @autoreleasepool {
        // This is served by accessoryd, not accessoryupdaterd
        // It handles HID accessory communication

        NSXPCConnection *conn = [[NSXPCConnection alloc]
            initWithMachServiceName:svc options:0];

        __block BOOL invalidated = NO;
        __block BOOL interrupted = NO;

        conn.invalidationHandler = ^{
            invalidated = YES;
        };
        conn.interruptionHandler = ^{
            interrupted = YES;
        };

        [conn resume];
        [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.5]];

        if (invalidated) {
            logResult(svc, @"hid_connect", @"REJECTED",
                      @"Connection invalidated");
        } else if (interrupted) {
            logResult(svc, @"hid_connect", @"INTERRUPTED",
                      @"Connection interrupted");
        } else {
            logResult(svc, @"hid_connect", @"ALIVE",
                      @"Connection accepted by accessoryd");
        }

        [conn invalidate];
    }

    // Also try raw XPC
    testXPCEndpointRaw(svc);
}

// ---------- TrustedAccessory Specific Tests ----------
static void testTrustedAccessoryEndpoint(void) {
    NSString *svc = @"com.apple.TrustedAccessory.XPC";

    @autoreleasepool {
        // Served by tracd - Trusted Accessory daemon
        // Handles trust relationships with accessories

        NSXPCConnection *conn = [[NSXPCConnection alloc]
            initWithMachServiceName:svc options:0];

        __block BOOL invalidated = NO;

        conn.invalidationHandler = ^{
            invalidated = YES;
        };

        [conn resume];
        [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.5]];

        if (invalidated) {
            logResult(svc, @"trust_connect", @"REJECTED",
                      @"Connection invalidated - trust operations protected");
        } else {
            logResult(svc, @"trust_connect", @"ALIVE",
                      @"Connection accepted - can query trust state");
        }

        [conn invalidate];
    }

    testXPCEndpointRaw(svc);
}

// ---------- BTLE Server Specific Tests ----------
static void testBTLEServerEndpoint(void) {
    NSString *svc = @"com.apple.uarppersonalization.btleserver";

    @autoreleasepool {
        // Served by BTServer.le
        // Handles UARP personalization over Bluetooth LE

        NSXPCConnection *conn = [[NSXPCConnection alloc]
            initWithMachServiceName:svc options:0];

        __block BOOL invalidated = NO;

        conn.invalidationHandler = ^{
            invalidated = YES;
        };

        [conn resume];
        [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.5]];

        if (invalidated) {
            logResult(svc, @"btle_connect", @"REJECTED",
                      @"Connection invalidated");
        } else {
            logResult(svc, @"btle_connect", @"ALIVE",
                      @"Connection accepted by BTServer.le");
        }

        [conn invalidate];
    }

    testXPCEndpointRaw(svc);
}

// ---------- Additional accessoryupdaterd Services ----------
static void testAccessoryUpdaterServices(void) {
    NSArray *services = @[
        @"com.apple.accessoryupdater.uarp",
        @"com.apple.MobileAccessoryUpdater",
        @"com.apple.MobileAccessoryUpdater.defaultClient",
        @"com.apple.uarppersonalization",
        @"com.apple.accessoryupdater.uarp.standaloneCommandListener",
        @"com.apple.accessoryupdater.launchauhelper",
        @"com.apple.accessoryupdater.launchauhelper.entitled"
    ];

    for (NSString *svc in services) {
        testXPCEndpointRaw(svc);

        @autoreleasepool {
            NSXPCConnection *conn = [[NSXPCConnection alloc]
                initWithMachServiceName:svc options:0];

            __block BOOL invalidated = NO;

            conn.invalidationHandler = ^{
                invalidated = YES;
            };

            [conn resume];
            [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];

            if (invalidated) {
                logResult(svc, @"nsxpc_status", @"INVALIDATED",
                          @"Connection rejected");
            } else {
                logResult(svc, @"nsxpc_status", @"ALIVE",
                          @"Connection accepted");
            }

            [conn invalidate];
        }
    }
}

// ---------- Main ----------
int main(int argc, const char *argv[]) {
    @autoreleasepool {
        for (int i = 1; i < argc; i++) {
            if (strcmp(argv[i], "--json") == 0) {
                g_json = YES;
            }
        }

        g_results = [NSMutableArray new];

        NSLog(@"=== UARP Bless/XPC Probe - Research Tool ===");
        NSLog(@"WARNING: Research only. Does NOT invoke bless, mount, or write NVRAM.");
        NSLog(@"");

        // Phase 1: Test the 4 primary endpoints from Phase 28.3
        NSLog(@"--- Phase 1: Primary Endpoints ---");

        NSLog(@"\n[1/4] Testing com.apple.accessoryupdater.observer...");
        testObserverEndpoint();
        testXPCEndpointRaw(@"com.apple.accessoryupdater.observer");

        NSLog(@"\n[2/4] Testing com.apple.accessories.hid...");
        testHIDEndpoint();

        NSLog(@"\n[3/4] Testing com.apple.TrustedAccessory.XPC...");
        testTrustedAccessoryEndpoint();

        NSLog(@"\n[4/4] Testing com.apple.uarppersonalization.btleserver...");
        testBTLEServerEndpoint();

        // Phase 2: Test additional accessoryupdaterd services
        NSLog(@"\n--- Phase 2: Additional accessoryupdaterd Services ---");
        testAccessoryUpdaterServices();

        // Phase 3: Summary
        NSLog(@"\n--- Phase 3: Summary ---");
        NSLog(@"Total tests: %lu", (unsigned long)g_results.count);

        NSUInteger alive = 0, rejected = 0, errors = 0;
        for (NSDictionary *r in g_results) {
            NSString *result = r[@"result"];
            if ([result isEqualToString:@"ALIVE"] || [result isEqualToString:@"CONNECTED"] || [result isEqualToString:@"OK"]) {
                alive++;
            } else if ([result isEqualToString:@"REJECTED"] || [result isEqualToString:@"INVALIDATED"]) {
                rejected++;
            } else {
                errors++;
            }
        }
        NSLog(@"Alive/OK: %lu | Rejected: %lu | Errors: %lu", alive, rejected, errors);

        if (g_json) {
            NSError *err = nil;
            NSData *jsonData = [NSJSONSerialization dataWithJSONObject:g_results
                                                               options:NSJSONWritingPrettyPrinted
                                                                 error:&err];
            if (jsonData) {
                NSString *jsonStr = [[NSString alloc] initWithData:jsonData encoding:NSUTF8StringEncoding];
                // Write to file
                NSString *outPath = @"/Users/dmaynor/code/apple-vuln-research/artifacts/uarp-probe/xpc-probe-results.json";
                [jsonStr writeToFile:outPath atomically:YES encoding:NSUTF8StringEncoding error:&err];
                if (err) {
                    NSLog(@"Failed to write JSON: %@", err);
                } else {
                    NSLog(@"JSON results written to %@", outPath);
                }
            }
        }
    }
    return 0;
}
