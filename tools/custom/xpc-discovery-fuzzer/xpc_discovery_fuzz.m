/*
 * xpc_discovery_fuzz.m — XPC Service Discovery Fuzzer
 *
 * Connects to reachable Mach services and sends malformed XPC messages
 * to discover crashes, type confusion, and deserialization bugs.
 * Designed for loop-iteration-sized runs.
 *
 * Build:
 *   clang -framework Foundation -O2 -fobjc-arc \
 *         -o xpc_discovery_fuzz xpc_discovery_fuzz.m
 *
 * Usage:
 *   ./xpc_discovery_fuzz                              # fuzz all reachable
 *   ./xpc_discovery_fuzz --target com.apple.trustd    # single service
 *   ./xpc_discovery_fuzz --timeout 300                # 5 min run
 *   ./xpc_discovery_fuzz --output results.json
 */

#import <Foundation/Foundation.h>
#import <xpc/xpc.h>

// Services known reachable from unprivileged (from vuln surface scan)
static NSArray *defaultTargets(void) {
    return @[
        @"com.apple.SecurityServer",
        @"com.apple.securityd.general",
        @"com.apple.trustd",
        @"com.apple.analyticsd",
        @"com.apple.remoted",
        @"com.apple.CoreAuthentication.daemon",
        @"com.apple.LocalAuthentication.userauthd",
        @"com.apple.toolkitd.xpc",
        @"com.apple.icloudwebd",
        @"com.apple.siriinferenced",
        @"com.apple.mediaremoted.xpc",
        @"com.apple.ScreenTimeAgent",
        @"com.apple.storagede.helper",
    ];
}

// Mutation strategies for XPC messages
typedef enum {
    MUT_EMPTY,           // Empty dictionary
    MUT_WRONG_TYPE,      // Expected string, send int
    MUT_OVERSIZED,       // Very large string value
    MUT_NESTED,          // Deeply nested dictionaries
    MUT_NULL_VALUES,     // NULL/nil in value positions
    MUT_NEGATIVE_INT,    // Large negative numbers
    MUT_HUGE_ARRAY,      // Array with many elements
    MUT_BINARY_DATA,     // Random binary data as value
    MUT_FORMAT_STRING,   // %s%s%s%n format strings
    MUT_COMMON_KEYS,     // Common XPC operation keys
    MUT_COUNT
} MutationType;

static xpc_object_t createMutatedMessage(MutationType type) {
    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);

    switch (type) {
        case MUT_EMPTY:
            // Already empty
            break;

        case MUT_WRONG_TYPE:
            xpc_dictionary_set_int64(msg, "operation", -1);
            xpc_dictionary_set_int64(msg, "request", 0xDEADBEEF);
            xpc_dictionary_set_bool(msg, "query", true);
            break;

        case MUT_OVERSIZED: {
            char *big = calloc(1, 65536);
            memset(big, 'A', 65535);
            xpc_dictionary_set_string(msg, "path", big);
            xpc_dictionary_set_string(msg, "query", big);
            xpc_dictionary_set_string(msg, "label", big);
            free(big);
            break;
        }

        case MUT_NESTED: {
            xpc_object_t inner = xpc_dictionary_create(NULL, NULL, 0);
            xpc_object_t current = inner;
            for (int i = 0; i < 100; i++) {
                xpc_object_t next = xpc_dictionary_create(NULL, NULL, 0);
                xpc_dictionary_set_value(current, "nested", next);
                current = next;
            }
            xpc_dictionary_set_value(msg, "data", inner);
            break;
        }

        case MUT_NULL_VALUES:
            xpc_dictionary_set_data(msg, "data", NULL, 0);
            xpc_dictionary_set_string(msg, "operation", "");
            xpc_dictionary_set_int64(msg, "length", 0);
            break;

        case MUT_NEGATIVE_INT:
            xpc_dictionary_set_int64(msg, "operation", INT64_MIN);
            xpc_dictionary_set_int64(msg, "index", -1);
            xpc_dictionary_set_int64(msg, "count", -99999);
            xpc_dictionary_set_uint64(msg, "size", UINT64_MAX);
            break;

        case MUT_HUGE_ARRAY: {
            xpc_object_t arr = xpc_array_create(NULL, 0);
            for (int i = 0; i < 10000; i++) {
                xpc_array_set_int64(arr, XPC_ARRAY_APPEND, i);
            }
            xpc_dictionary_set_value(msg, "items", arr);
            break;
        }

        case MUT_BINARY_DATA: {
            uint8_t random[4096];
            arc4random_buf(random, sizeof(random));
            xpc_dictionary_set_data(msg, "data", random, sizeof(random));
            xpc_dictionary_set_data(msg, "payload", random, 256);
            break;
        }

        case MUT_FORMAT_STRING:
            xpc_dictionary_set_string(msg, "query", "%s%s%s%s%s%s%s%s%n%n%n");
            xpc_dictionary_set_string(msg, "operation", "%x.%x.%x.%x");
            xpc_dictionary_set_string(msg, "path", "../../../../etc/passwd");
            break;

        case MUT_COMMON_KEYS:
            // Common XPC operation patterns
            xpc_dictionary_set_string(msg, "operation", "query");
            xpc_dictionary_set_string(msg, "domain", "com.apple.test");
            xpc_dictionary_set_string(msg, "key", "testkey");
            xpc_dictionary_set_bool(msg, "force", true);
            xpc_dictionary_set_int64(msg, "type", 1);
            xpc_dictionary_set_string(msg, "bundle-id", "com.apple.test");
            xpc_dictionary_set_int64(msg, "pid", getpid());
            xpc_dictionary_set_int64(msg, "uid", getuid());
            break;

        default:
            break;
    }

    return msg;
}

static const char *mutationName(MutationType type) {
    switch (type) {
        case MUT_EMPTY: return "empty";
        case MUT_WRONG_TYPE: return "wrong_type";
        case MUT_OVERSIZED: return "oversized";
        case MUT_NESTED: return "nested";
        case MUT_NULL_VALUES: return "null_values";
        case MUT_NEGATIVE_INT: return "negative_int";
        case MUT_HUGE_ARRAY: return "huge_array";
        case MUT_BINARY_DATA: return "binary_data";
        case MUT_FORMAT_STRING: return "format_string";
        case MUT_COMMON_KEYS: return "common_keys";
        default: return "unknown";
    }
}

static NSDictionary *fuzzXPCService(NSString *serviceName, NSTimeInterval serviceTimeout) {
    NSMutableDictionary *result = [NSMutableDictionary dictionary];
    result[@"service"] = serviceName;
    NSMutableArray *findings = [NSMutableArray array];

    xpc_connection_t conn = xpc_connection_create_mach_service(
        [serviceName UTF8String], NULL, 0);

    if (!conn) {
        result[@"status"] = @"CONNECTION_FAILED";
        return result;
    }

    __block BOOL gotError = NO;
    __block NSString *errorType = nil;

    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {
        if (event == XPC_ERROR_CONNECTION_INTERRUPTED) {
            errorType = @"INTERRUPTED";
            gotError = YES;
        } else if (event == XPC_ERROR_CONNECTION_INVALID) {
            errorType = @"INVALID";
            gotError = YES;
        }
    });

    xpc_connection_resume(conn);
    result[@"status"] = @"CONNECTED";

    int mutations_sent = 0;
    int replies_received = 0;
    int errors_received = 0;
    int interesting = 0;

    for (MutationType mut = 0; mut < MUT_COUNT; mut++) {
        if (gotError && [errorType isEqualToString:@"INVALID"]) break;

        xpc_object_t msg = createMutatedMessage(mut);
        mutations_sent++;

        // Send with reply (synchronous, with timeout)
        dispatch_semaphore_t sem = dispatch_semaphore_create(0);
        __block xpc_object_t reply = NULL;
        __block BOOL replyReceived = NO;

        xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
            ^(xpc_object_t r) {
                reply = r;
                replyReceived = YES;
                dispatch_semaphore_signal(sem);
            });

        // Wait up to 5 seconds for reply
        long waited = dispatch_semaphore_wait(sem,
            dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));

        if (waited != 0) {
            // Timeout — service didn't reply (could be processing or hung)
            NSMutableDictionary *f = [NSMutableDictionary dictionary];
            f[@"type"] = @"REPLY_TIMEOUT";
            f[@"mutation"] = [NSString stringWithUTF8String:mutationName(mut)];
            f[@"severity"] = @"MEDIUM";
            [findings addObject:f];
            interesting++;
        } else if (replyReceived && reply) {
            replies_received++;

            if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
                errors_received++;
                if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                    // Service crashed!
                    NSMutableDictionary *f = [NSMutableDictionary dictionary];
                    f[@"type"] = @"SERVICE_CRASH";
                    f[@"mutation"] = [NSString stringWithUTF8String:mutationName(mut)];
                    f[@"severity"] = @"CRITICAL";
                    [findings addObject:f];
                    interesting++;
                    fprintf(stderr, "    !!! SERVICE CRASH on mutation: %s\n", mutationName(mut));
                    break;  // Don't hammer a crashed service
                }
            } else if (xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
                // Got a real reply — interesting, record it
                const char *desc = xpc_copy_description(reply);
                NSString *replyDesc = desc ? [NSString stringWithUTF8String:desc] : @"(null)";
                free((void *)desc);

                // Truncate long replies
                if (replyDesc.length > 500) {
                    replyDesc = [[replyDesc substringToIndex:500] stringByAppendingString:@"..."];
                }

                NSMutableDictionary *f = [NSMutableDictionary dictionary];
                f[@"type"] = @"DICT_REPLY";
                f[@"mutation"] = [NSString stringWithUTF8String:mutationName(mut)];
                f[@"reply_preview"] = replyDesc;
                f[@"severity"] = @"INFO";
                [findings addObject:f];
            }
        }

        // Brief pause to not overwhelm
        usleep(10000);  // 10ms
    }

    xpc_connection_cancel(conn);

    result[@"mutations_sent"] = @(mutations_sent);
    result[@"replies_received"] = @(replies_received);
    result[@"errors_received"] = @(errors_received);
    result[@"interesting"] = @(interesting);
    result[@"findings"] = findings;
    return result;
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        NSArray *args = [[NSProcessInfo processInfo] arguments];
        NSString *targetService = nil;
        NSString *outputPath = nil;
        int timeout = 300;

        for (NSUInteger i = 1; i < args.count; i++) {
            if ([args[i] isEqualToString:@"--target"] && i + 1 < args.count) {
                targetService = args[++i];
            } else if ([args[i] isEqualToString:@"--timeout"] && i + 1 < args.count) {
                timeout = [args[++i] intValue];
            } else if ([args[i] isEqualToString:@"--output"] && i + 1 < args.count) {
                outputPath = args[++i];
            } else if ([args[i] isEqualToString:@"--help"]) {
                fprintf(stderr, "Usage: xpc_discovery_fuzz [options]\n");
                fprintf(stderr, "  --target SERVICE  Fuzz single service\n");
                fprintf(stderr, "  --timeout SECS    Total run time (default: 300)\n");
                fprintf(stderr, "  --output FILE     Save JSON results\n");
                return 0;
            }
        }

        fprintf(stderr, "[*] XPC Discovery Fuzzer\n");
        fprintf(stderr, "[*] Timeout: %ds\n", timeout);

        NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:timeout];
        NSMutableArray *results = [NSMutableArray array];
        int totalInteresting = 0;

        NSArray *targets = targetService ? @[targetService] : defaultTargets();
        float perService = (float)timeout / targets.count;

        for (NSString *svc in targets) {
            if ([[NSDate date] compare:deadline] != NSOrderedAscending) break;

            fprintf(stderr, "[*] Fuzzing: %s\n", [svc UTF8String]);
            NSDictionary *r = fuzzXPCService(svc, perService);
            [results addObject:r];

            int interesting = [r[@"interesting"] intValue];
            if (interesting > 0) {
                fprintf(stderr, "    => %d interesting findings\n", interesting);
                totalInteresting += interesting;
            }
        }

        fprintf(stderr, "\n=== XPC Fuzz Summary ===\n");
        fprintf(stderr, "Services tested:  %lu\n", (unsigned long)results.count);
        fprintf(stderr, "Interesting:      %d\n", totalInteresting);

        NSDictionary *output = @{
            @"timestamp": [[NSDate date] description],
            @"stats": @{
                @"services_tested": @(results.count),
                @"interesting": @(totalInteresting)
            },
            @"results": results
        };

        NSData *json = [NSJSONSerialization dataWithJSONObject:output
                                                       options:NSJSONWritingPrettyPrinted | NSJSONWritingSortedKeys
                                                         error:nil];
        if (outputPath) {
            [json writeToFile:outputPath atomically:YES];
            fprintf(stderr, "[+] Results saved to %s\n", [outputPath UTF8String]);
        } else {
            printf("%s\n", [[[NSString alloc] initWithData:json encoding:NSUTF8StringEncoding] UTF8String]);
        }

        return totalInteresting > 0 ? 2 : 0;
    }
}
