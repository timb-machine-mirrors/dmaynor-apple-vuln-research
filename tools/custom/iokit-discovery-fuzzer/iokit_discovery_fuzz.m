/*
 * iokit_discovery_fuzz.m — IOKit UserClient Discovery Fuzzer
 *
 * Iterates openable IOKit services from the vuln surface scan,
 * fuzzes selectors with random struct inputs, detects crashes/hangs.
 * Blocklist-aware. Designed for loop-iteration-sized runs (5-10 min).
 *
 * Build:
 *   clang -framework Foundation -framework IOKit -O2 -fobjc-arc \
 *         -o iokit_discovery_fuzz iokit_discovery_fuzz.m
 *
 * Usage:
 *   ./iokit_discovery_fuzz                          # fuzz all openable, 5 min
 *   ./iokit_discovery_fuzz --target AppleKeyStore   # single service
 *   ./iokit_discovery_fuzz --timeout 600            # 10 min run
 *   ./iokit_discovery_fuzz --selectors 0-20         # selector range
 *   ./iokit_discovery_fuzz --output results.json    # save results
 */

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <sys/sysctl.h>
#import <signal.h>
#import <setjmp.h>

#ifndef kIOMainPortCompat
#define kIOMainPortCompat kIOMasterPortDefault
#endif

// Blocklist — WILL kernel panic
static NSSet *blocklist(void) {
    static NSSet *bl = nil;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        bl = [NSSet setWithArray:@[
            @"AppleSunriseBluetooth", @"AppleBluetoothModule",
            @"AppleMobileFileIntegrity", @"AppleSunriseWLAN",
            @"AppleJPEGDriver",  // V-047: NULL deref kernel panic confirmed 2026-04-15
        ]];
    });
    return bl;
}

static BOOL isBlocked(NSString *name) {
    for (NSString *b in blocklist()) {
        if ([name containsString:b]) return YES;
    }
    if ([name containsString:@"AMFI"]) return YES;
    if ([name containsString:@"HCI_IPC"]) return YES;
    return NO;
}

// Random data generator
static void fillRandom(uint8_t *buf, size_t len) {
    arc4random_buf(buf, len);
}

// Interesting struct sizes to try
static const size_t kStructSizes[] = {0, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 4096};
static const int kNumStructSizes = sizeof(kStructSizes) / sizeof(kStructSizes[0]);

// Result tracking
typedef struct {
    int services_tested;
    int selectors_tested;
    int successes;
    int errors;
    int not_permitted;
    int interesting;  // unexpected return codes
} FuzzStats;

// Per-service result
@interface ServiceResult : NSObject
@property NSString *className;
@property NSMutableArray *findings;
@property int selectorsProbed;
@property int crashes;
@end

@implementation ServiceResult
- (instancetype)init {
    self = [super init];
    _findings = [NSMutableArray array];
    return self;
}
@end

static volatile sig_atomic_t timed_out = 0;

static void timeout_handler(int sig) {
    timed_out = 1;
}

static NSDictionary *fuzzService(NSString *className, int selStart, int selEnd, NSTimeInterval perServiceTimeout) {
    NSMutableDictionary *result = [NSMutableDictionary dictionary];
    result[@"class"] = className;
    NSMutableArray *findings = [NSMutableArray array];

    // Find and open the service
    io_service_t service = IOServiceGetMatchingService(
        kIOMainPortCompat,
        IOServiceMatching([className UTF8String])
    );
    if (service == IO_OBJECT_NULL) {
        result[@"status"] = @"NOT_FOUND";
        return result;
    }

    io_connect_t conn = IO_OBJECT_NULL;
    kern_return_t kr = IOServiceOpen(service, mach_task_self(), 0, &conn);
    IOObjectRelease(service);

    if (kr != KERN_SUCCESS) {
        result[@"status"] = @"OPEN_FAILED";
        result[@"error"] = [NSString stringWithFormat:@"0x%x", kr];
        return result;
    }

    result[@"status"] = @"OPENED";
    NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:perServiceTimeout];
    int probed = 0, interesting = 0;

    for (int sel = selStart; sel <= selEnd && [[NSDate date] compare:deadline] == NSOrderedAscending; sel++) {
        for (int si = 0; si < kNumStructSizes && !timed_out; si++) {
            size_t inputSize = kStructSizes[si];
            uint8_t inputBuf[4096] = {0};
            uint8_t outputBuf[4096] = {0};
            size_t outputSize = sizeof(outputBuf);

            if (inputSize > 0) {
                fillRandom(inputBuf, inputSize);
            }

            // Try struct input/output
            kr = IOConnectCallStructMethod(conn, sel,
                inputSize > 0 ? inputBuf : NULL, inputSize,
                outputBuf, &outputSize);

            probed++;

            if (kr == KERN_SUCCESS) {
                // Interesting — selector accepted input
                NSMutableDictionary *f = [NSMutableDictionary dictionary];
                f[@"type"] = @"SELECTOR_ACCEPTS";
                f[@"selector"] = @(sel);
                f[@"input_size"] = @(inputSize);
                f[@"output_size"] = @(outputSize);
                f[@"severity"] = @"INFO";

                // Check if output contains non-zero data (potential info leak)
                BOOL hasData = NO;
                for (size_t i = 0; i < outputSize && i < 64; i++) {
                    if (outputBuf[i] != 0) { hasData = YES; break; }
                }
                if (hasData && outputSize > 0) {
                    f[@"has_output_data"] = @YES;
                    // Encode first 64 bytes as hex
                    NSMutableString *hex = [NSMutableString string];
                    for (size_t i = 0; i < MIN(outputSize, 64); i++) {
                        [hex appendFormat:@"%02x", outputBuf[i]];
                    }
                    f[@"output_preview"] = hex;
                    f[@"severity"] = @"MEDIUM";
                    interesting++;
                }
                [findings addObject:f];
            } else if (kr != kIOReturnBadArgument &&
                       kr != kIOReturnNotPermitted &&
                       kr != kIOReturnNotPrivileged &&
                       kr != kIOReturnUnsupported &&
                       kr != kIOReturnExclusiveAccess &&
                       kr != kIOReturnInvalid &&
                       kr != kIOReturnError) {
                // Unexpected return code — could indicate partial processing
                NSMutableDictionary *f = [NSMutableDictionary dictionary];
                f[@"type"] = @"UNEXPECTED_RETURN";
                f[@"selector"] = @(sel);
                f[@"input_size"] = @(inputSize);
                f[@"return_code"] = [NSString stringWithFormat:@"0x%x", kr];
                f[@"severity"] = @"HIGH";
                [findings addObject:f];
                interesting++;
            }

            // Also try scalar inputs
            if (si == 0) {  // Only once per selector
                uint64_t scalarIn[4] = {0};
                uint64_t scalarOut[16] = {0};
                uint32_t scalarOutCount = 16;

                // Zero scalars
                kr = IOConnectCallScalarMethod(conn, sel, scalarIn, 0, scalarOut, &scalarOutCount);
                if (kr == KERN_SUCCESS && scalarOutCount > 0) {
                    NSMutableDictionary *f = [NSMutableDictionary dictionary];
                    f[@"type"] = @"SCALAR_ACCEPTS";
                    f[@"selector"] = @(sel);
                    f[@"scalar_out_count"] = @(scalarOutCount);
                    f[@"severity"] = @"INFO";
                    NSMutableArray *vals = [NSMutableArray array];
                    for (uint32_t i = 0; i < scalarOutCount; i++) {
                        [vals addObject:[NSString stringWithFormat:@"0x%llx", scalarOut[i]]];
                    }
                    f[@"scalar_values"] = vals;
                    [findings addObject:f];
                }

                // Random scalars
                arc4random_buf(scalarIn, sizeof(scalarIn));
                scalarOutCount = 16;
                kr = IOConnectCallScalarMethod(conn, sel, scalarIn, 4, scalarOut, &scalarOutCount);
                probed++;

                if (kr != kIOReturnBadArgument &&
                    kr != kIOReturnNotPermitted &&
                    kr != kIOReturnNotPrivileged &&
                    kr != kIOReturnUnsupported &&
                    kr != kIOReturnExclusiveAccess &&
                    kr != kIOReturnInvalid &&
                    kr != kIOReturnError &&
                    kr != KERN_SUCCESS) {
                    NSMutableDictionary *f = [NSMutableDictionary dictionary];
                    f[@"type"] = @"SCALAR_UNEXPECTED";
                    f[@"selector"] = @(sel);
                    f[@"return_code"] = [NSString stringWithFormat:@"0x%x", kr];
                    f[@"severity"] = @"HIGH";
                    [findings addObject:f];
                    interesting++;
                }
            }
        }
    }

    IOServiceClose(conn);

    result[@"selectors_probed"] = @(probed);
    result[@"interesting_findings"] = @(interesting);
    result[@"findings"] = findings;
    return result;
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        NSArray *args = [[NSProcessInfo processInfo] arguments];
        NSString *targetClass = nil;
        NSString *outputPath = nil;
        int timeout = 300;  // 5 min default
        int selStart = 0, selEnd = 20;
        float perServiceTimeout = 30.0;  // 30s per service

        for (NSUInteger i = 1; i < args.count; i++) {
            if ([args[i] isEqualToString:@"--target"] && i + 1 < args.count) {
                targetClass = args[++i];
            } else if ([args[i] isEqualToString:@"--timeout"] && i + 1 < args.count) {
                timeout = [args[++i] intValue];
            } else if ([args[i] isEqualToString:@"--selectors"] && i + 1 < args.count) {
                NSArray *parts = [args[++i] componentsSeparatedByString:@"-"];
                selStart = [parts[0] intValue];
                if (parts.count > 1) selEnd = [parts[1] intValue];
            } else if ([args[i] isEqualToString:@"--output"] && i + 1 < args.count) {
                outputPath = args[++i];
            } else if ([args[i] isEqualToString:@"--per-service"] && i + 1 < args.count) {
                perServiceTimeout = [args[++i] floatValue];
            } else if ([args[i] isEqualToString:@"--help"]) {
                fprintf(stderr, "Usage: iokit_discovery_fuzz [options]\n");
                fprintf(stderr, "  --target CLASS    Fuzz single service class\n");
                fprintf(stderr, "  --timeout SECS    Total run time (default: 300)\n");
                fprintf(stderr, "  --per-service S   Seconds per service (default: 30)\n");
                fprintf(stderr, "  --selectors N-M   Selector range (default: 0-20)\n");
                fprintf(stderr, "  --output FILE     Save JSON results\n");
                return 0;
            }
        }

        signal(SIGALRM, timeout_handler);
        alarm(timeout + 60);  // Hard timeout safety net

        fprintf(stderr, "[*] IOKit Discovery Fuzzer\n");
        fprintf(stderr, "[*] Timeout: %ds, Selectors: %d-%d, Per-service: %.0fs\n",
                timeout, selStart, selEnd, perServiceTimeout);

        NSDate *globalDeadline = [NSDate dateWithTimeIntervalSinceNow:timeout];
        NSMutableArray *results = [NSMutableArray array];
        FuzzStats stats = {0};

        if (targetClass) {
            // Single target mode
            if (isBlocked(targetClass)) {
                fprintf(stderr, "[!] BLOCKED: %s is on the blocklist\n", [targetClass UTF8String]);
                return 1;
            }
            fprintf(stderr, "[*] Fuzzing: %s\n", [targetClass UTF8String]);
            NSDictionary *r = fuzzService(targetClass, selStart, selEnd, perServiceTimeout);
            [results addObject:r];
            stats.services_tested = 1;
        } else {
            // Enumerate all openable services
            io_iterator_t iter;
            kern_return_t kr = IOServiceGetMatchingServices(
                kIOMainPortCompat,
                IOServiceMatching("IOService"),
                &iter
            );
            if (kr != KERN_SUCCESS) {
                fprintf(stderr, "[!] IOServiceGetMatchingServices failed\n");
                return 1;
            }

            NSMutableSet *seen = [NSMutableSet set];
            NSMutableArray *targets = [NSMutableArray array];
            io_service_t svc;

            while ((svc = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
                io_name_t name;
                IOObjectGetClass(svc, name);
                NSString *cls = [NSString stringWithUTF8String:name];

                if (![seen containsObject:cls] && !isBlocked(cls)) {
                    [seen addObject:cls];

                    // Test if openable
                    io_connect_t testConn = IO_OBJECT_NULL;
                    kr = IOServiceOpen(svc, mach_task_self(), 0, &testConn);
                    if (kr == KERN_SUCCESS) {
                        IOServiceClose(testConn);
                        [targets addObject:cls];
                    }
                }
                IOObjectRelease(svc);
            }
            IOObjectRelease(iter);

            fprintf(stderr, "[*] Found %lu openable services (blocklist filtered)\n",
                    (unsigned long)targets.count);

            // Shuffle for variety across runs
            for (NSUInteger i = targets.count - 1; i > 0; i--) {
                NSUInteger j = arc4random_uniform((uint32_t)(i + 1));
                [targets exchangeObjectAtIndex:i withObjectAtIndex:j];
            }

            for (NSString *cls in targets) {
                if ([[NSDate date] compare:globalDeadline] != NSOrderedAscending || timed_out) {
                    fprintf(stderr, "[*] Global timeout reached\n");
                    break;
                }

                fprintf(stderr, "[*] Fuzzing: %s (%d/%lu)\n",
                        [cls UTF8String], stats.services_tested + 1, (unsigned long)targets.count);

                NSDictionary *r = fuzzService(cls, selStart, selEnd, perServiceTimeout);
                [results addObject:r];
                stats.services_tested++;

                int interesting = [r[@"interesting_findings"] intValue];
                if (interesting > 0) {
                    fprintf(stderr, "    => %d interesting findings!\n", interesting);
                    stats.interesting += interesting;
                }
            }
        }

        // Count totals
        int totalFindings = 0;
        for (NSDictionary *r in results) {
            totalFindings += [r[@"findings"] count];
            stats.selectors_tested += [r[@"selectors_probed"] intValue];
        }

        // Summary
        fprintf(stderr, "\n=== Fuzz Summary ===\n");
        fprintf(stderr, "Services tested:     %d\n", stats.services_tested);
        fprintf(stderr, "Selectors probed:    %d\n", stats.selectors_tested);
        fprintf(stderr, "Total findings:      %d\n", totalFindings);
        fprintf(stderr, "Interesting:         %d\n", stats.interesting);

        // Build output
        NSDictionary *output = @{
            @"timestamp": [[NSDate date] description],
            @"config": @{
                @"timeout": @(timeout),
                @"sel_range": [NSString stringWithFormat:@"%d-%d", selStart, selEnd],
                @"per_service_timeout": @(perServiceTimeout)
            },
            @"stats": @{
                @"services_tested": @(stats.services_tested),
                @"selectors_probed": @(stats.selectors_tested),
                @"total_findings": @(totalFindings),
                @"interesting": @(stats.interesting)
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
            NSString *jsonStr = [[NSString alloc] initWithData:json encoding:NSUTF8StringEncoding];
            printf("%s\n", [jsonStr UTF8String]);
        }

        return stats.interesting > 0 ? 2 : 0;
    }
}
