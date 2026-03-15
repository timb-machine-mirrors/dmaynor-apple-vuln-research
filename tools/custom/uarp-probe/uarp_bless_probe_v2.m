/*
 * uarp_bless_probe_v2.m - Non-blocking probe of UARP XPC endpoints
 *
 * Tests connectivity to accessoryupdater and related XPC endpoints.
 * Uses async XPC with timeouts to avoid hangs.
 *
 * Build: clang -framework Foundation -o uarp_bless_probe_v2 uarp_bless_probe_v2.m
 * Usage: ./uarp_bless_probe_v2
 */

#import <Foundation/Foundation.h>
#include <xpc/xpc.h>

static NSMutableArray *g_results = nil;

static void logResult(NSString *endpoint, NSString *test, NSString *result, NSString *detail) {
    NSString *line = [NSString stringWithFormat:@"[%@] %@: %@ -- %@", endpoint, test, result, detail];
    fprintf(stdout, "%s\n", [line UTF8String]);
    fflush(stdout);
    [g_results addObject:@{
        @"endpoint": endpoint ?: @"",
        @"test": test ?: @"",
        @"result": result ?: @"",
        @"detail": detail ?: @""
    }];
}

// Test XPC endpoint with async message + timeout
static void testEndpointAsync(NSString *serviceName, dispatch_group_t group) {
    const char *name = [serviceName UTF8String];

    dispatch_group_enter(group);

    xpc_connection_t conn = xpc_connection_create_mach_service(name, NULL, 0);
    if (!conn) {
        logResult(serviceName, @"connect", @"FAILED", @"NULL connection");
        dispatch_group_leave(group);
        return;
    }

    __block BOOL gotEvent = NO;

    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {
        if (gotEvent) return;
        gotEvent = YES;

        if (event == XPC_ERROR_CONNECTION_INVALID) {
            logResult(serviceName, @"event", @"CONNECTION_INVALID",
                      @"Service rejected connection (entitlement/sandbox)");
        } else if (event == XPC_ERROR_CONNECTION_INTERRUPTED) {
            logResult(serviceName, @"event", @"CONNECTION_INTERRUPTED",
                      @"Service crashed or reset connection");
        } else {
            char *desc = xpc_copy_description(event);
            logResult(serviceName, @"event", @"RECEIVED",
                      [NSString stringWithFormat:@"%s", desc]);
            free(desc);
        }
    });

    xpc_connection_resume(conn);
    logResult(serviceName, @"connect", @"OK", @"Connection created");

    // Send empty dict with async reply
    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
        ^(xpc_object_t reply) {
            xpc_type_t type = xpc_get_type(reply);
            if (type == XPC_TYPE_ERROR) {
                if (reply == XPC_ERROR_CONNECTION_INVALID) {
                    logResult(serviceName, @"empty_dict", @"CONNECTION_INVALID",
                              @"Rejected");
                } else if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                    logResult(serviceName, @"empty_dict", @"INTERRUPTED",
                              @"Interrupted");
                } else {
                    logResult(serviceName, @"empty_dict", @"ERROR",
                              @"Unknown XPC error");
                }
            } else {
                char *desc = xpc_copy_description(reply);
                logResult(serviceName, @"empty_dict_reply", @"REPLY",
                          [NSString stringWithFormat:@"%.500s", desc]);
                free(desc);
            }
            dispatch_group_leave(group);
        });
}

// Test NSXPC endpoint (higher-level)
static void testNSXPCEndpoint(NSString *serviceName, dispatch_group_t group) {
    dispatch_group_enter(group);

    NSXPCConnection *conn = [[NSXPCConnection alloc]
        initWithMachServiceName:serviceName options:0];

    if (!conn) {
        logResult(serviceName, @"nsxpc", @"FAILED", @"Could not create NSXPCConnection");
        dispatch_group_leave(group);
        return;
    }

    __block BOOL done = NO;

    conn.invalidationHandler = ^{
        if (!done) {
            done = YES;
            logResult(serviceName, @"nsxpc", @"INVALIDATED",
                      @"Connection rejected/invalidated");
            dispatch_group_leave(group);
        }
    };
    conn.interruptionHandler = ^{
        if (!done) {
            done = YES;
            logResult(serviceName, @"nsxpc", @"INTERRUPTED",
                      @"Connection interrupted");
            dispatch_group_leave(group);
        }
    };

    [conn resume];

    // Timeout after 2 seconds
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC),
                   dispatch_get_global_queue(0, 0), ^{
        if (!done) {
            done = YES;
            logResult(serviceName, @"nsxpc", @"ALIVE",
                      @"Connection survived 2s - endpoint accessible");
            [conn invalidate];
            dispatch_group_leave(group);
        }
    });
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        g_results = [NSMutableArray new];
        dispatch_group_t group = dispatch_group_create();

        fprintf(stdout, "=== UARP Bless/XPC Probe v2 ===\n");
        fprintf(stdout, "WARNING: Research only. Does NOT invoke bless, mount, or write NVRAM.\n\n");

        // All endpoints to test
        NSArray *endpoints = @[
            // Primary 4 from Phase 28.3
            @"com.apple.accessoryupdater.observer",
            @"com.apple.accessories.hid",
            @"com.apple.TrustedAccessory.XPC",
            @"com.apple.uarppersonalization.btleserver",
            // Additional accessoryupdaterd services
            @"com.apple.accessoryupdater.uarp",
            @"com.apple.MobileAccessoryUpdater",
            @"com.apple.MobileAccessoryUpdater.defaultClient",
            @"com.apple.uarppersonalization",
            @"com.apple.accessoryupdater.uarp.standaloneCommandListener",
            @"com.apple.accessoryupdater.launchauhelper",
            @"com.apple.accessoryupdater.launchauhelper.entitled",
        ];

        fprintf(stdout, "--- Testing %lu endpoints (raw XPC + NSXPC) ---\n\n",
                (unsigned long)endpoints.count);

        // Test all endpoints
        for (NSString *ep in endpoints) {
            testEndpointAsync(ep, group);
            testNSXPCEndpoint(ep, group);
        }

        // Wait for all with timeout
        dispatch_time_t timeout = dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC);
        long result = dispatch_group_wait(group, timeout);

        if (result != 0) {
            fprintf(stdout, "\n[TIMEOUT] Some endpoints did not respond within 10s\n");
        }

        // Summary
        fprintf(stdout, "\n--- Summary ---\n");
        NSUInteger alive = 0, rejected = 0, errors = 0;
        for (NSDictionary *r in g_results) {
            NSString *res = r[@"result"];
            if ([res isEqualToString:@"ALIVE"] || [res isEqualToString:@"OK"] ||
                [res isEqualToString:@"REPLY"] || [res isEqualToString:@"RECEIVED"]) {
                alive++;
            } else if ([res isEqualToString:@"INVALIDATED"] || [res isEqualToString:@"CONNECTION_INVALID"]) {
                rejected++;
            } else {
                errors++;
            }
        }
        fprintf(stdout, "Accessible: %lu | Rejected: %lu | Other: %lu\n",
                (unsigned long)alive, (unsigned long)rejected, (unsigned long)errors);

        // Write JSON
        NSError *err = nil;
        NSData *jsonData = [NSJSONSerialization dataWithJSONObject:g_results
                                                           options:NSJSONWritingPrettyPrinted
                                                             error:&err];
        if (jsonData) {
            NSString *jsonStr = [[NSString alloc] initWithData:jsonData encoding:NSUTF8StringEncoding];
            NSString *outPath = @"/Users/dmaynor/code/apple-vuln-research/artifacts/uarp-probe/xpc-probe-results.json";
            [jsonStr writeToFile:outPath atomically:YES encoding:NSUTF8StringEncoding error:&err];
            if (!err) {
                fprintf(stdout, "Results written to %s\n", [outPath UTF8String]);
            }
        }
    }
    return 0;
}
