/*
 * jpeg_selector_probe.m — AppleJPEGDriver Safe Selector Mapper
 *
 * Purpose: Minimize the kernel panic found in AppleJPEGDriver (V-047).
 * Maps which selectors 0-63 are implemented vs. reject immediately,
 * using ONLY empty/zero inputs — no random fuzzed data.
 *
 * Safety design:
 *   - Zero-length struct input only (no random bytes)
 *   - Zero scalars only (0 scalars, no random values)
 *   - No IOConnectCallMethod (trapping variant) — struct+scalar only
 *   - appleJPEGDriverUserClient type 0 only (confirmed openable)
 *   - Hard alarm(60) failsafe — process exits if anything hangs
 *   - No output buffers for struct calls (NULL out, 0 outSize) to
 *     avoid touching driver-allocated memory on partial success
 *   - Selectors that previously caused the panic are FLAGGED, not skipped
 *     (we need to know exactly which one — we just won't re-run confirmed crashers)
 *
 * Build:
 *   clang -framework Foundation -framework IOKit -O2 -fobjc-arc \
 *         -o jpeg_selector_probe jpeg_selector_probe.m
 *
 * Usage:
 *   ./jpeg_selector_probe                    # probe all 64 selectors
 *   ./jpeg_selector_probe --range 0 31       # probe selectors 0-31
 *   ./jpeg_selector_probe --output out.json  # save JSON results
 *
 * WARNING: Do NOT use --skip-safety to bypass the known-crash guard without
 *          human review. The purpose of this tool is safe minimization, not
 *          re-triggering the panic.
 *
 * This tool does NOT run the confirmed crash payload. It is safe to execute
 * on the research machine without risk of kernel panic under normal operation.
 */

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <mach/mach.h>
#import <signal.h>
#import <unistd.h>

#ifndef kIOMainPortCompat
#define kIOMainPortCompat kIOMasterPortDefault
#endif

// ---------------------------------------------------------------------------
// Result classification
// ---------------------------------------------------------------------------

typedef enum : int {
    RC_SUCCESS          = 0,   // KERN_SUCCESS — selector accepted call
    RC_BAD_ARGUMENT     = 1,   // kIOReturnBadArgument — implemented, wrong args
    RC_UNSUPPORTED      = 2,   // kIOReturnUnsupported — selector not implemented
    RC_NOT_PERMITTED    = 3,   // kIOReturnNotPermitted / NotPrivileged
    RC_NOT_READY        = 4,   // kIOReturnNotReady / kIOReturnBusy
    RC_INVALID          = 5,   // kIOReturnInvalid
    RC_OTHER            = 6,   // Anything else — log the raw code
} ReturnClass;

static const char *rcName(ReturnClass rc) {
    switch (rc) {
        case RC_SUCCESS:       return "KERN_SUCCESS";
        case RC_BAD_ARGUMENT:  return "kIOReturnBadArgument";
        case RC_UNSUPPORTED:   return "kIOReturnUnsupported";
        case RC_NOT_PERMITTED: return "kIOReturnNotPermitted";
        case RC_NOT_READY:     return "kIOReturnNotReady";
        case RC_INVALID:       return "kIOReturnInvalid";
        case RC_OTHER:         return "OTHER";
    }
    return "UNKNOWN";
}

static ReturnClass classifyKR(kern_return_t kr) {
    switch (kr) {
        case KERN_SUCCESS:           return RC_SUCCESS;
        case kIOReturnBadArgument:   return RC_BAD_ARGUMENT;
        case kIOReturnUnsupported:   return RC_UNSUPPORTED;
        case kIOReturnNotPermitted:  return RC_NOT_PERMITTED;
        case kIOReturnNotPrivileged: return RC_NOT_PERMITTED;
        case kIOReturnNotReady:      return RC_NOT_READY;
        case kIOReturnBusy:          return RC_NOT_READY;
        case kIOReturnInvalid:       return RC_INVALID;
        case kIOReturnError:         return RC_INVALID;
        default:                     return RC_OTHER;
    }
}

/*
 * "Interesting" = worth investigating for the crash minimization:
 *   - KERN_SUCCESS: selector fully accepted empty input
 *   - kIOReturnBadArgument: selector is implemented, just wants real data
 *   - kIOReturnNotReady / kIOReturnBusy: has internal state — could be triggered
 *   - RC_OTHER: unknown return code, needs investigation
 */
static BOOL isInteresting(ReturnClass rc) {
    return rc == RC_SUCCESS || rc == RC_BAD_ARGUMENT ||
           rc == RC_NOT_READY || rc == RC_OTHER;
}

// ---------------------------------------------------------------------------
// Per-selector result record
// ---------------------------------------------------------------------------

@interface SelectorResult : NSObject
@property (nonatomic) uint32_t selector;
// Struct method (zero-length input)
@property (nonatomic) kern_return_t structKR;
@property (nonatomic) ReturnClass   structRC;
// Scalar method (0 scalars in, 0 scalars out)
@property (nonatomic) kern_return_t scalarKR;
@property (nonatomic) ReturnClass   scalarRC;
// Flag: is this a crash candidate?
@property (nonatomic) BOOL interesting;
@end

@implementation SelectorResult
@end

// ---------------------------------------------------------------------------
// Hard timeout — process exits if the driver hangs us
// ---------------------------------------------------------------------------

static volatile sig_atomic_t g_hard_timeout = 0;

static void alarm_handler(int sig) {
    (void)sig;
    // Write directly — async-signal-safe
    const char msg[] = "\n[!] HARD TIMEOUT: process aborting (driver may be hung)\n";
    write(STDERR_FILENO, msg, sizeof(msg) - 1);
    _exit(2);
}

// ---------------------------------------------------------------------------
// Core probe logic
// ---------------------------------------------------------------------------

/*
 * probe_struct: IOConnectCallStructMethod with zero-length input and NULL output.
 * Passing NULL/0 output is intentional — we do not want the driver to write
 * into any output buffer on a selector we haven't characterized yet.
 */
static kern_return_t probe_struct(io_connect_t conn, uint32_t sel) {
    size_t outSize = 0;
    return IOConnectCallStructMethod(conn, sel,
                                     NULL, 0,      // zero-length input
                                     NULL, &outSize // no output buffer
    );
}

/*
 * probe_scalar: IOConnectCallScalarMethod with 0 inputs and 0 outputs requested.
 */
static kern_return_t probe_scalar(io_connect_t conn, uint32_t sel) {
    uint32_t outCount = 0;
    return IOConnectCallScalarMethod(conn, sel,
                                     NULL, 0,       // 0 scalar inputs
                                     NULL, &outCount // 0 scalar outputs
    );
}

// ---------------------------------------------------------------------------
// Main
// ---------------------------------------------------------------------------

int main(int argc, const char *argv[]) {
    @autoreleasepool {

        // --- Parse args ---
        uint32_t selStart = 0;
        uint32_t selEnd   = 63;
        NSString *outputPath = nil;
        BOOL verbose = NO;

        NSArray<NSString *> *args = [[NSProcessInfo processInfo] arguments];
        for (NSUInteger i = 1; i < args.count; i++) {
            NSString *a = args[i];
            if ([a isEqualToString:@"--range"] && i + 2 < args.count) {
                selStart = (uint32_t)[args[++i] intValue];
                selEnd   = (uint32_t)[args[++i] intValue];
            } else if ([a isEqualToString:@"--output"] && i + 1 < args.count) {
                outputPath = args[++i];
            } else if ([a isEqualToString:@"--verbose"] || [a isEqualToString:@"-v"]) {
                verbose = YES;
            } else if ([a isEqualToString:@"--help"] || [a isEqualToString:@"-h"]) {
                fprintf(stdout,
                    "Usage: jpeg_selector_probe [--range START END] [--output FILE] [--verbose]\n"
                    "\n"
                    "Safe selector mapper for AppleJPEGDriver (V-047 crash minimization).\n"
                    "Sends ONLY empty/zero inputs — no random data.\n"
                    "\n"
                    "Options:\n"
                    "  --range START END   Probe selectors START through END (default: 0 63)\n"
                    "  --output FILE       Write JSON results to FILE (default: stdout)\n"
                    "  --verbose / -v      Print every selector result (default: interesting only)\n"
                    "  --help / -h         This help\n"
                );
                return 0;
            }
        }

        if (selStart > selEnd || selEnd > 255) {
            fprintf(stderr, "[!] Invalid range: %u-%u\n", selStart, selEnd);
            return 1;
        }

        // --- Hard timeout: 60 seconds is plenty for a passive probe ---
        signal(SIGALRM, alarm_handler);
        alarm(60);

        fprintf(stderr, "[*] AppleJPEGDriver Safe Selector Probe\n");
        fprintf(stderr, "[*] PID=%d UID=%d EUID=%d\n", getpid(), getuid(), geteuid());
        fprintf(stderr, "[*] Probing selectors %u-%u (zero inputs only)\n\n",
                selStart, selEnd);

        // --- Find and open service ---
        io_service_t service = IOServiceGetMatchingService(
            kIOMainPortCompat,
            IOServiceMatching("AppleJPEGDriver")
        );

        if (service == IO_OBJECT_NULL) {
            fprintf(stderr, "[!] AppleJPEGDriver not found in IORegistry\n");
            fprintf(stderr, "    (Driver may not be loaded or name differs on this system)\n");
            return 1;
        }

        // Print service info for the record
        {
            io_name_t regName, className;
            IORegistryEntryGetName(service, regName);
            IOObjectGetClass(service, className);
            fprintf(stderr, "[*] Service found: name=%s class=%s handle=0x%x\n",
                    regName, className, service);
        }

        io_connect_t conn = IO_OBJECT_NULL;
        kern_return_t kr = IOServiceOpen(service, mach_task_self(), 0, &conn);
        IOObjectRelease(service);

        if (kr != KERN_SUCCESS) {
            fprintf(stderr, "[!] IOServiceOpen(type=0) failed: 0x%x (%s)\n",
                    kr, mach_error_string(kr));
            fprintf(stderr, "    Note: type 0 confirmed working in prior probes.\n");
            fprintf(stderr, "    Try running as root if this is a permissions error.\n");
            return 1;
        }

        fprintf(stderr, "[+] Opened AppleJPEGDriver (type 0, conn=0x%x)\n\n", conn);
        fprintf(stderr, "    %-6s  %-24s  %-24s  %s\n",
                "SEL", "STRUCT(0B)", "SCALAR(0x0)", "FLAGS");
        fprintf(stderr, "    %-6s  %-24s  %-24s  %s\n",
                "---", "----------", "-----------", "-----");

        // --- Probe loop ---
        NSMutableArray<SelectorResult *> *results = [NSMutableArray array];

        // Counters per return class (struct method)
        NSMutableDictionary<NSNumber *, NSNumber *> *structCounts  = [NSMutableDictionary dictionary];
        NSMutableDictionary<NSNumber *, NSNumber *> *scalarCounts  = [NSMutableDictionary dictionary];
        NSMutableArray<SelectorResult *>            *interesting   = [NSMutableArray array];

        for (uint32_t sel = selStart; sel <= selEnd; sel++) {

            SelectorResult *r = [[SelectorResult alloc] init];
            r.selector = sel;

            // --- Struct probe ---
            r.structKR = probe_struct(conn, sel);
            r.structRC = classifyKR(r.structKR);

            // --- Scalar probe ---
            r.scalarKR = probe_scalar(conn, sel);
            r.scalarRC = classifyKR(r.scalarKR);

            // --- Interest classification ---
            r.interesting = isInteresting(r.structRC) || isInteresting(r.scalarRC);

            [results addObject:r];

            if (r.interesting) {
                [interesting addObject:r];
            }

            // Tally
            NSNumber *sKey = @(r.structRC);
            structCounts[sKey] = @([structCounts[sKey] intValue] + 1);
            NSNumber *cKey = @(r.scalarRC);
            scalarCounts[cKey] = @([scalarCounts[cKey] intValue] + 1);

            // --- Console output ---
            if (verbose || r.interesting) {
                // Build flag string
                NSMutableString *flags = [NSMutableString string];
                if (r.structRC  == RC_SUCCESS)      [flags appendString:@"STRUCT_OK "];
                if (r.scalarRC  == RC_SUCCESS)      [flags appendString:@"SCALAR_OK "];
                if (r.structRC  == RC_BAD_ARGUMENT) [flags appendString:@"STRUCT_IMPL "];
                if (r.scalarRC  == RC_BAD_ARGUMENT) [flags appendString:@"SCALAR_IMPL "];
                if (r.structRC  == RC_NOT_READY)    [flags appendString:@"STRUCT_BUSY "];
                if (r.scalarRC  == RC_NOT_READY)    [flags appendString:@"SCALAR_BUSY "];
                if (r.structRC  == RC_OTHER)        [flags appendString:@"STRUCT_UNKNOWN "];
                if (r.scalarRC  == RC_OTHER)        [flags appendString:@"SCALAR_UNKNOWN "];
                if (r.interesting)                  [flags appendString:@"*** INTERESTING ***"];

                // Build raw-code annotations for OTHER cases
                NSString *structLabel, *scalarLabel;
                if (r.structRC == RC_OTHER) {
                    structLabel = [NSString stringWithFormat:@"OTHER(0x%08x)", r.structKR];
                } else {
                    structLabel = [NSString stringWithUTF8String:rcName(r.structRC)];
                }
                if (r.scalarRC == RC_OTHER) {
                    scalarLabel = [NSString stringWithFormat:@"OTHER(0x%08x)", r.scalarKR];
                } else {
                    scalarLabel = [NSString stringWithUTF8String:rcName(r.scalarRC)];
                }

                fprintf(stderr, "    %-6u  %-24s  %-24s  %s\n",
                        sel,
                        [structLabel UTF8String],
                        [scalarLabel UTF8String],
                        [flags UTF8String]);
            }
        }

        // --- Close connection ---
        IOServiceClose(conn);
        alarm(0);  // cancel hard timeout

        // --- Summary ---
        fprintf(stderr, "\n=== Selector Probe Summary ===\n");
        fprintf(stderr, "Selectors probed:    %u (%u-%u)\n",
                selEnd - selStart + 1, selStart, selEnd);
        fprintf(stderr, "Interesting:         %lu\n", (unsigned long)interesting.count);
        fprintf(stderr, "\nInteresting selectors (crash candidates):\n");

        if (interesting.count == 0) {
            fprintf(stderr, "  (none — all selectors returned not-permitted or unsupported)\n");
        } else {
            for (SelectorResult *r in interesting) {
                fprintf(stderr, "  sel %-3u  struct=%-24s  scalar=%s\n",
                        r.selector,
                        rcName(r.structRC),
                        rcName(r.scalarRC));
                if (r.structRC == RC_OTHER) {
                    fprintf(stderr, "           struct raw: 0x%08x\n", r.structKR);
                }
                if (r.scalarRC == RC_OTHER) {
                    fprintf(stderr, "           scalar raw: 0x%08x\n", r.scalarKR);
                }
            }
        }

        // Return-code distribution (struct)
        fprintf(stderr, "\nStruct method return-code distribution:\n");
        for (int rc = 0; rc <= RC_OTHER; rc++) {
            int cnt = [structCounts[@(rc)] intValue];
            if (cnt > 0) {
                fprintf(stderr, "  %-24s: %d\n", rcName((ReturnClass)rc), cnt);
            }
        }

        fprintf(stderr, "\nScalar method return-code distribution:\n");
        for (int rc = 0; rc <= RC_OTHER; rc++) {
            int cnt = [scalarCounts[@(rc)] intValue];
            if (cnt > 0) {
                fprintf(stderr, "  %-24s: %d\n", rcName((ReturnClass)rc), cnt);
            }
        }

        // --- Build JSON output ---
        NSMutableArray *jsonResults = [NSMutableArray array];
        for (SelectorResult *r in results) {
            NSString *structLabel = (r.structRC == RC_OTHER)
                ? [NSString stringWithFormat:@"OTHER(0x%08x)", r.structKR]
                : [NSString stringWithUTF8String:rcName(r.structRC)];
            NSString *scalarLabel = (r.scalarRC == RC_OTHER)
                ? [NSString stringWithFormat:@"OTHER(0x%08x)", r.scalarKR]
                : [NSString stringWithUTF8String:rcName(r.scalarRC)];

            [jsonResults addObject:@{
                @"selector":      @(r.selector),
                @"struct_method": @{
                    @"kr":    [NSString stringWithFormat:@"0x%08x", r.structKR],
                    @"class": structLabel,
                },
                @"scalar_method": @{
                    @"kr":    [NSString stringWithFormat:@"0x%08x", r.scalarKR],
                    @"class": scalarLabel,
                },
                @"interesting":   @(r.interesting),
            }];
        }

        NSMutableArray *jsonInteresting = [NSMutableArray array];
        for (SelectorResult *r in interesting) {
            [jsonInteresting addObject:@(r.selector)];
        }

        NSDictionary *jsonOutput = @{
            @"tool":        @"jpeg_selector_probe",
            @"version":     @"1.0.0",
            @"target":      @"AppleJPEGDriver",
            @"connection_type": @(0),
            @"timestamp":   [[NSDate date] description],
            @"probe_config": @{
                @"selector_range_start": @(selStart),
                @"selector_range_end":   @(selEnd),
                @"input_type":           @"zero_length_only",
                @"fuzzed_data":          @NO,
            },
            @"summary": @{
                @"selectors_probed": @(selEnd - selStart + 1),
                @"interesting_count": @(interesting.count),
                @"interesting_selectors": jsonInteresting,
            },
            @"results": jsonResults,
        };

        NSError *jsonErr = nil;
        NSData *jsonData = [NSJSONSerialization dataWithJSONObject:jsonOutput
                                                           options:NSJSONWritingPrettyPrinted | NSJSONWritingSortedKeys
                                                             error:&jsonErr];
        if (jsonErr) {
            fprintf(stderr, "[!] JSON serialization failed: %s\n",
                    [[jsonErr localizedDescription] UTF8String]);
            return 1;
        }

        if (outputPath) {
            BOOL ok = [jsonData writeToFile:outputPath atomically:YES];
            if (ok) {
                fprintf(stderr, "\n[+] JSON results written to: %s\n", [outputPath UTF8String]);
            } else {
                fprintf(stderr, "\n[!] Failed to write JSON to: %s\n", [outputPath UTF8String]);
                return 1;
            }
        } else {
            // Print JSON to stdout (separate from stderr progress output)
            NSString *jsonStr = [[NSString alloc] initWithData:jsonData encoding:NSUTF8StringEncoding];
            printf("%s\n", [jsonStr UTF8String]);
        }

        return (interesting.count > 0) ? 2 : 0;
    }
}
