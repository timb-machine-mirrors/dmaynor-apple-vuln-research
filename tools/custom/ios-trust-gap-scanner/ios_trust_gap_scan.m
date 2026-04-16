/*
 * ios_trust_gap_scan.m — iOS→macOS Trust Model Gap Scanner
 *
 * Tests ALL openable IOKit services for ungated selectors that iOS-origin
 * drivers expose only due to iOS platform restrictions (sandbox/entitlements)
 * being absent on macOS.
 *
 * Methodology:
 *   1. Enumerate ALL IOKit services via IOServiceGetMatchingServices("IOService")
 *   2. For each unique class, try IOServiceOpen with types 0-4
 *   3. For each successful connection, probe selectors 0-63:
 *      - IOConnectCallScalarMethod(sel, NULL, 0, ...)
 *      - IOConnectCallScalarMethod(sel, zeroInput, 1, ...)
 *      - IOConnectCallScalarMethod(sel, zeroInput, 3, ...)
 *   4. For drivers with many successful selectors, try IOConnectMapMemory64 types 0-15
 *   5. Classify: "ungated" / "partially gated" / "gated"
 *
 * Build:
 *   clang -framework Foundation -framework IOKit -O2 -fobjc-arc \
 *         -o ios_trust_gap_scan ios_trust_gap_scan.m
 *
 * Blocklist (will kernel panic): AppleSunriseBluetooth, AppleBluetoothModule,
 *   AppleMobileFileIntegrity, AppleSunriseWLAN, AppleJPEGDriver, AMFI, HCI_IPC
 */

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <mach/mach.h>
#import <sys/sysctl.h>
#import <signal.h>
#import <time.h>

// ─── Compatibility ────────────────────────────────────────────────────────────
// Use kIOMainPort (macOS 12+) if available, otherwise fall back
#ifdef kIOMainPort
#define kIOMainPortCompat kIOMainPort
#else
#define kIOMainPortCompat kIOMasterPortDefault
#endif

// ─── Configuration ────────────────────────────────────────────────────────────
#define MAX_SELECTORS        64
#define MAX_CONN_TYPES       5
#define MAX_MAP_TYPES        16
#define PER_SERVICE_TIMEOUT  8    // seconds per service
#define GLOBAL_TIMEOUT       600  // 10 min total

// ─── Return code classification ───────────────────────────────────────────────
typedef enum {
    RC_SUCCESS      = 0,
    RC_GATED        = 1,   // NotPermitted, NotPrivileged, ExclusiveAccess
    RC_UNEXPECTED   = 2,   // anything else — may indicate partial processing
    RC_TIMEOUT      = 3,
} ReturnClass;

static ReturnClass classifyRC(kern_return_t kr) {
    if (kr == KERN_SUCCESS)             return RC_SUCCESS;
    if (kr == kIOReturnNotPermitted)    return RC_GATED;
    if (kr == kIOReturnNotPrivileged)   return RC_GATED;
    if (kr == kIOReturnExclusiveAccess) return RC_GATED;
    if (kr == kIOReturnUnsupported)     return RC_GATED;
    if (kr == kIOReturnBadArgument)     return RC_GATED;   // tried but wrong args
    if (kr == kIOReturnInvalid)         return RC_GATED;
    if (kr == kIOReturnError)           return RC_GATED;
    if (kr == kIOReturnNoDevice)        return RC_GATED;
    if (kr == kIOReturnNotFound)        return RC_GATED;
    return RC_UNEXPECTED;
}

// ─── Blocklist ────────────────────────────────────────────────────────────────
// These are known to kernel panic on probe — skip unconditionally
static const char *BLOCKLIST[] = {
    "AppleSunriseBluetooth",
    "AppleBluetoothModule",
    "AppleMobileFileIntegrity",
    "AppleSunriseWLAN",
    "AppleJPEGDriver",   // V-047: NULL deref kernel panic confirmed
    "AMFI",
    "HCI_IPC",
    NULL
};

static BOOL isBlocked(const char *name) {
    for (int i = 0; BLOCKLIST[i] != NULL; i++) {
        if (strstr(name, BLOCKLIST[i]) != NULL) return YES;
    }
    return NO;
}

// ─── Timing helpers ───────────────────────────────────────────────────────────
static volatile int g_timed_out = 0;

static void alarm_handler(int sig) {
    g_timed_out = 1;
}

static double now_seconds(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

// ─── Data types ───────────────────────────────────────────────────────────────

@interface SelectorResult : NSObject
@property int selector;
@property int connType;
@property int inputCount;       // 0, 1, or 3
@property kern_return_t kr;
@property uint32_t outCount;
@property NSArray<NSNumber*> *outValues;
@property NSString *classification;  // SUCCESS, UNEXPECTED, GATED
@end

@implementation SelectorResult
@end

@interface MapResult : NSObject
@property int mapType;
@property int connType;
@property kern_return_t kr;
@property mach_vm_address_t addr;
@property mach_vm_size_t size;
@end

@implementation MapResult
@end

@interface ServiceResult : NSObject
@property NSString *serviceName;         // IORegistry entry name
@property NSString *className;           // IOObject class name
@property NSMutableArray<NSNumber*> *openedTypes;      // connection types that opened
@property NSMutableArray<SelectorResult*> *selectorResults;
@property NSMutableArray<MapResult*> *mapResults;
@property NSMutableArray<NSNumber*> *successSelectors;
@property NSMutableArray<NSNumber*> *unexpectedSelectors;
@property NSString *assessment;          // ungated / partially gated / gated
@property NSString *notes;
@end

@implementation ServiceResult
- (instancetype)init {
    self = [super init];
    _openedTypes       = [NSMutableArray array];
    _selectorResults   = [NSMutableArray array];
    _mapResults        = [NSMutableArray array];
    _successSelectors  = [NSMutableArray array];
    _unexpectedSelectors = [NSMutableArray array];
    return self;
}
@end

// ─── Probe a single connection ────────────────────────────────────────────────
static void probeConnection(io_connect_t conn, int connType,
                            ServiceResult *result,
                            double deadline)
{
    // Zero input arrays for scalar probing
    uint64_t zeroIn[8]  = {0};
    uint64_t outVals[16] = {0};

    for (int sel = 0; sel < MAX_SELECTORS; sel++) {
        if (now_seconds() > deadline || g_timed_out) break;

        // Three probe variants: 0 inputs, 1 input, 3 inputs
        int inputCounts[] = {0, 1, 3};
        for (int vi = 0; vi < 3; vi++) {
            if (now_seconds() > deadline || g_timed_out) break;

            int inCount = inputCounts[vi];
            uint32_t outCount = 16;
            memset(outVals, 0, sizeof(outVals));

            kern_return_t kr = IOConnectCallScalarMethod(
                conn, sel,
                (inCount > 0) ? zeroIn : NULL,
                inCount,
                outVals, &outCount
            );

            SelectorResult *sr = [[SelectorResult alloc] init];
            sr.selector    = sel;
            sr.connType    = connType;
            sr.inputCount  = inCount;
            sr.kr          = kr;
            sr.outCount    = outCount;

            ReturnClass rc = classifyRC(kr);
            if (rc == RC_SUCCESS) {
                sr.classification = @"SUCCESS";
                NSMutableArray *vals = [NSMutableArray array];
                for (uint32_t i = 0; i < outCount && i < 16; i++) {
                    [vals addObject:@(outVals[i])];
                }
                sr.outValues = vals;
                // Only record unique selectors in the success list
                if (![result.successSelectors containsObject:@(sel)]) {
                    [result.successSelectors addObject:@(sel)];
                }
            } else if (rc == RC_UNEXPECTED) {
                sr.classification = @"UNEXPECTED";
                if (![result.unexpectedSelectors containsObject:@(sel)]) {
                    [result.unexpectedSelectors addObject:@(sel)];
                }
            } else {
                sr.classification = @"GATED";
            }

            [result.selectorResults addObject:sr];
        }
    }
}

// ─── Probe memory mappings ────────────────────────────────────────────────────
static void probeMemoryMappings(io_connect_t conn, int connType,
                                ServiceResult *result,
                                double deadline)
{
    for (int mapType = 0; mapType < MAX_MAP_TYPES; mapType++) {
        if (now_seconds() > deadline || g_timed_out) break;

        mach_vm_address_t addr = 0;
        mach_vm_size_t    size = 0;

        kern_return_t kr = IOConnectMapMemory64(
            conn, mapType,
            mach_task_self(),
            &addr, &size,
            kIOMapAnywhere
        );

        if (kr == KERN_SUCCESS && addr != 0 && size > 0) {
            MapResult *mr = [[MapResult alloc] init];
            mr.mapType  = mapType;
            mr.connType = connType;
            mr.kr       = kr;
            mr.addr     = addr;
            mr.size     = size;
            [result.mapResults addObject:mr];

            fprintf(stderr, "      [MAP] connType=%d mapType=%d addr=0x%llx size=0x%llx\n",
                    connType, mapType, (unsigned long long)addr, (unsigned long long)size);

            // Unmap to avoid leaks
            IOConnectUnmapMemory64(conn, mapType, mach_task_self(), addr);
        }
    }
}

// ─── Assess a service ────────────────────────────────────────────────────────
static void assessResult(ServiceResult *result) {
    int successCount    = (int)result.successSelectors.count;
    int unexpectedCount = (int)result.unexpectedSelectors.count;
    int mapCount        = (int)result.mapResults.count;

    if (successCount >= 5 || (successCount >= 2 && mapCount > 0)) {
        result.assessment = @"ungated";
    } else if (successCount > 0 || unexpectedCount > 2 || mapCount > 0) {
        result.assessment = @"partially gated";
    } else if (result.openedTypes.count > 0) {
        result.assessment = @"gated";
    } else {
        result.assessment = @"no connection";
    }

    NSMutableArray *notes = [NSMutableArray array];
    if (successCount > 0)
        [notes addObject:[NSString stringWithFormat:@"%d selectors succeed", successCount]];
    if (unexpectedCount > 0)
        [notes addObject:[NSString stringWithFormat:@"%d unexpected return codes", unexpectedCount]];
    if (mapCount > 0)
        [notes addObject:[NSString stringWithFormat:@"%d memory mappings found", mapCount]];
    if (result.openedTypes.count > 0)
        [notes addObject:[NSString stringWithFormat:@"opened on conn types: %@", result.openedTypes]];

    result.notes = [notes componentsJoinedByString:@"; "];
}

// ─── Scan a single class ──────────────────────────────────────────────────────
static ServiceResult *scanClass(NSString *className, NSString *serviceName) {
    ServiceResult *result = [[ServiceResult alloc] init];
    result.className   = className;
    result.serviceName = serviceName;

    double deadline = now_seconds() + PER_SERVICE_TIMEOUT;

    // Try connection types 0-4
    for (int connType = 0; connType < MAX_CONN_TYPES; connType++) {
        if (now_seconds() > deadline || g_timed_out) break;

        io_service_t svc = IOServiceGetMatchingService(
            kIOMainPortCompat,
            IOServiceMatching([className UTF8String])
        );
        if (svc == IO_OBJECT_NULL) break;  // Service disappeared

        io_connect_t conn = IO_OBJECT_NULL;
        kern_return_t kr = IOServiceOpen(svc, mach_task_self(), connType, &conn);
        IOObjectRelease(svc);

        if (kr != KERN_SUCCESS) continue;

        fprintf(stderr, "    [connType=%d] OPENED\n", connType);
        [result.openedTypes addObject:@(connType)];

        // Probe selectors
        probeConnection(conn, connType, result, deadline);

        // Probe memory mappings if many selectors succeed
        if (result.successSelectors.count >= 2 || connType == 0) {
            probeMemoryMappings(conn, connType, result, deadline);
        }

        IOServiceClose(conn);

        // Only probe first successful connection type for most drivers
        // to avoid duplicating findings (connection types are usually the same UC)
        if (result.openedTypes.count >= 1 && result.successSelectors.count == 0 && connType >= 1) {
            continue;  // Keep trying — maybe another type has different behavior
        }
    }

    assessResult(result);
    return result;
}

// ─── JSON serialization helpers ───────────────────────────────────────────────
static NSDictionary *selectorResultToDict(SelectorResult *sr) {
    NSMutableDictionary *d = [NSMutableDictionary dictionary];
    d[@"selector"]        = @(sr.selector);
    d[@"conn_type"]       = @(sr.connType);
    d[@"input_count"]     = @(sr.inputCount);
    d[@"kr"]              = [NSString stringWithFormat:@"0x%x", (unsigned)sr.kr];
    d[@"classification"]  = sr.classification;
    if (sr.outValues.count > 0) {
        NSMutableArray *hexVals = [NSMutableArray array];
        for (NSNumber *v in sr.outValues) {
            [hexVals addObject:[NSString stringWithFormat:@"0x%llx", v.unsignedLongLongValue]];
        }
        d[@"out_values"] = hexVals;
        d[@"out_count"]  = @(sr.outCount);
    }
    return d;
}

static NSDictionary *mapResultToDict(MapResult *mr) {
    return @{
        @"map_type":  @(mr.mapType),
        @"conn_type": @(mr.connType),
        @"kr":        [NSString stringWithFormat:@"0x%x", (unsigned)mr.kr],
        @"addr":      [NSString stringWithFormat:@"0x%llx", (unsigned long long)mr.addr],
        @"size":      [NSString stringWithFormat:@"0x%llx", (unsigned long long)mr.size],
    };
}

static NSDictionary *serviceResultToDict(ServiceResult *sr) {
    NSMutableArray *selectorDicts = [NSMutableArray array];
    // Only serialize non-GATED results to keep JSON manageable
    for (SelectorResult *s in sr.selectorResults) {
        if (![s.classification isEqualToString:@"GATED"]) {
            [selectorDicts addObject:selectorResultToDict(s)];
        }
    }

    NSMutableArray *mapDicts = [NSMutableArray array];
    for (MapResult *m in sr.mapResults) {
        [mapDicts addObject:mapResultToDict(m)];
    }

    return @{
        @"service_name":         sr.serviceName ?: @"",
        @"class_name":           sr.className ?: @"",
        @"opened_conn_types":    sr.openedTypes,
        @"success_selectors":    sr.successSelectors,
        @"unexpected_selectors": sr.unexpectedSelectors,
        @"memory_mappings":      mapDicts,
        @"interesting_selector_details": selectorDicts,
        @"assessment":           sr.assessment ?: @"unknown",
        @"notes":                sr.notes ?: @"",
    };
}

// ─── Generate Markdown summary ────────────────────────────────────────────────
static void writeSummary(NSArray<ServiceResult*> *results,
                         NSDictionary *stats,
                         NSString *path)
{
    NSMutableString *md = [NSMutableString string];

    [md appendString:@"# iOS→macOS Trust Model Gap Scan\n\n"];
    [md appendString:@"**Theory:** iPhone-origin IOKit drivers shipped on macOS rely on iOS platform\n"];
    [md appendString:@"restrictions (sandbox, entitlements) rather than driver-level access checks.\n"];
    [md appendString:@"On macOS these restrictions are absent, exposing internal APIs.\n\n"];

    // System info
    [md appendFormat:@"**Date:** %@\n", [NSDate date]];
    [md appendFormat:@"**Kernel:** %@\n", stats[@"kernel"]];
    [md appendFormat:@"**Platform:** A18 Pro (t8140) / macOS 26\n\n"];

    // Stats
    [md appendString:@"## Summary Statistics\n\n"];
    [md appendFormat:@"| Metric | Count |\n|--------|-------|\n"];
    [md appendFormat:@"| Total unique classes enumerated | %@ |\n", stats[@"total_classes"]];
    [md appendFormat:@"| Blocked (safety) | %@ |\n", stats[@"blocked"]];
    [md appendFormat:@"| Could not open | %@ |\n", stats[@"no_open"]];
    [md appendFormat:@"| Opened (any conn type) | %@ |\n", stats[@"opened"]];
    [md appendFormat:@"| **Ungated** (many selectors work) | %@ |\n", stats[@"ungated"]];
    [md appendFormat:@"| **Partially gated** | %@ |\n", stats[@"partially_gated"]];
    [md appendFormat:@"| Gated (all reject) | %@ |\n", stats[@"fully_gated"]];
    [md appendFormat:@"| Memory mappings found | %@ |\n\n", stats[@"maps_found"]];

    // Ungated drivers — highest priority
    NSArray *ungated = [results filteredArrayUsingPredicate:
        [NSPredicate predicateWithBlock:^BOOL(ServiceResult *r, NSDictionary *b) {
            return [r.assessment isEqualToString:@"ungated"];
        }]];

    if (ungated.count > 0) {
        [md appendString:@"## UNGATED Drivers (High Priority)\n\n"];
        [md appendString:@"These drivers have many selectors that succeed without any entitlement gate.\n"];
        [md appendString:@"iOS-origin drivers in this category are prime trust-gap candidates.\n\n"];

        for (ServiceResult *r in ungated) {
            [md appendFormat:@"### %@\n\n", r.className];
            [md appendFormat:@"- **Service name:** %@\n", r.serviceName];
            [md appendFormat:@"- **Open conn types:** %@\n", r.openedTypes];
            [md appendFormat:@"- **Success selectors:** %@\n", r.successSelectors];
            if (r.unexpectedSelectors.count > 0)
                [md appendFormat:@"- **Unexpected codes:** %@\n", r.unexpectedSelectors];
            if (r.mapResults.count > 0)
                [md appendFormat:@"- **Memory mappings:** %lu found\n", (unsigned long)r.mapResults.count];

            // Show output values for successful selectors
            NSArray *successes = [r.selectorResults filteredArrayUsingPredicate:
                [NSPredicate predicateWithBlock:^BOOL(SelectorResult *s, NSDictionary *b) {
                    return [s.classification isEqualToString:@"SUCCESS"];
                }]];
            if (successes.count > 0) {
                [md appendString:@"- **Successful selector details:**\n"];
                for (SelectorResult *s in successes) {
                    [md appendFormat:@"  - sel %d (in=%d): kr=0x%x", s.selector, s.inputCount, (unsigned)s.kr];
                    if (s.outValues.count > 0) {
                        [md appendFormat:@", out=%@", s.outValues];
                    }
                    [md appendString:@"\n"];
                }
            }
            [md appendString:@"\n"];
        }
    }

    // Partially gated
    NSArray *partial = [results filteredArrayUsingPredicate:
        [NSPredicate predicateWithBlock:^BOOL(ServiceResult *r, NSDictionary *b) {
            return [r.assessment isEqualToString:@"partially gated"];
        }]];

    if (partial.count > 0) {
        [md appendString:@"## Partially Gated Drivers\n\n"];
        [md appendString:@"Some selectors work. May indicate incomplete porting of iOS access controls.\n\n"];
        [md appendString:@"| Class | Success Sels | Unexpected | Maps | Notes |\n"];
        [md appendString:@"|-------|-------------|------------|------|-------|\n"];
        for (ServiceResult *r in partial) {
            [md appendFormat:@"| %@ | %@ | %@ | %lu | %@ |\n",
                r.className,
                r.successSelectors.count > 0 ? [r.successSelectors description] : @"-",
                r.unexpectedSelectors.count > 0 ? [r.unexpectedSelectors description] : @"-",
                (unsigned long)r.mapResults.count,
                r.notes ?: @""
            ];
        }
        [md appendString:@"\n"];
    }

    // Fully gated (brief)
    NSArray *gated = [results filteredArrayUsingPredicate:
        [NSPredicate predicateWithBlock:^BOOL(ServiceResult *r, NSDictionary *b) {
            return [r.assessment isEqualToString:@"gated"];
        }]];
    if (gated.count > 0) {
        [md appendString:@"## Gated Drivers (all selectors rejected)\n\n"];
        NSMutableArray *names = [NSMutableArray array];
        for (ServiceResult *r in gated) [names addObject:r.className];
        [md appendFormat:@"%@\n\n", [names componentsJoinedByString:@", "]];
    }

    // Trust gap analysis
    [md appendString:@"## Trust Gap Assessment\n\n"];
    [md appendString:@"Drivers are considered trust-gap candidates if:\n"];
    [md appendString:@"1. The driver class name matches known iOS kexts (shared with iPhone 16 Pro)\n"];
    [md appendString:@"2. Selectors succeed without any entitlement requirement\n"];
    [md appendString:@"3. The successful operations have meaningful side effects (not just queries)\n\n"];

    if (ungated.count > 0) {
        [md appendString:@"### High-Confidence Trust Gap Candidates\n\n"];
        for (ServiceResult *r in ungated) {
            if (r.successSelectors.count >= 3) {
                [md appendFormat:@"- **%@**: %lu ungated selectors — investigate for iPhone applicability\n",
                    r.className, (unsigned long)r.successSelectors.count];
            }
        }
    }

    [md appendString:@"\n---\n"];
    [md appendString:@"*Generated by ios_trust_gap_scan — apple-vuln-research*\n"];

    NSError *err = nil;
    [md writeToFile:path atomically:YES encoding:NSUTF8StringEncoding error:&err];
    if (err) {
        fprintf(stderr, "[!] Failed to write summary: %s\n", [[err description] UTF8String]);
    } else {
        fprintf(stderr, "[+] Summary written to %s\n", [path UTF8String]);
    }
}

// ─── Main ─────────────────────────────────────────────────────────────────────
int main(int argc, const char *argv[]) {
    @autoreleasepool {
        NSString *jsonOut = @"/Users/dmaynor/code/apple-vuln-research/artifacts/ios-kext-trust-gap-scan.json";
        NSString *mdOut   = @"/Users/dmaynor/code/apple-vuln-research/artifacts/ios-kext-trust-gap-scan.md";

        // Parse args
        for (int i = 1; i < argc; i++) {
            if (strcmp(argv[i], "--json") == 0 && i+1 < argc)  jsonOut = @(argv[++i]);
            if (strcmp(argv[i], "--md")   == 0 && i+1 < argc)  mdOut   = @(argv[++i]);
        }

        // Install safety alarm
        signal(SIGALRM, alarm_handler);
        alarm(GLOBAL_TIMEOUT + 30);

        fprintf(stderr, "=== iOS→macOS Trust Model Gap Scanner ===\n");
        fprintf(stderr, "JSON: %s\nMD:   %s\n", [jsonOut UTF8String], [mdOut UTF8String]);
        fprintf(stderr, "Selector range: 0-%d | Conn types: 0-%d | Timeout: %ds\n\n",
                MAX_SELECTORS-1, MAX_CONN_TYPES-1, GLOBAL_TIMEOUT);

        // Get kernel version for metadata
        char kernelVers[256] = "unknown";
        size_t klen = sizeof(kernelVers);
        sysctlbyname("kern.version", kernelVers, &klen, NULL, 0);

        double globalDeadline = now_seconds() + GLOBAL_TIMEOUT;

        // ── Step 1: Enumerate all IOKit services ──────────────────────────────
        io_iterator_t iter;
        kern_return_t kr = IOServiceGetMatchingServices(
            kIOMainPortCompat,
            IOServiceMatching("IOService"),
            &iter
        );
        if (kr != KERN_SUCCESS) {
            fprintf(stderr, "[!] IOServiceGetMatchingServices failed: 0x%x\n", kr);
            return 1;
        }

        // Collect unique class names (map class→first service name seen)
        NSMutableDictionary<NSString*, NSString*> *classToService = [NSMutableDictionary dictionary];
        NSMutableSet *blocked = [NSMutableSet set];
        io_service_t svc;

        while ((svc = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
            io_name_t className;
            io_name_t entryName;
            IOObjectGetClass(svc, className);
            IORegistryEntryGetName(svc, entryName);
            IOObjectRelease(svc);

            NSString *cls  = @(className);
            NSString *name = @(entryName);

            if (isBlocked(className)) {
                [blocked addObject:cls];
                continue;
            }
            if (classToService[cls] == nil) {
                classToService[cls] = name;
            }
        }
        IOObjectRelease(iter);

        NSArray<NSString*> *allClasses = [classToService.allKeys
            sortedArrayUsingSelector:@selector(compare:)];

        fprintf(stderr, "[*] Unique classes: %lu (blocked: %lu)\n",
                (unsigned long)allClasses.count,
                (unsigned long)blocked.count);

        // ── Step 2: Test each class ────────────────────────────────────────────
        NSMutableArray<ServiceResult*> *results   = [NSMutableArray array];
        NSMutableArray<ServiceResult*> *interesting = [NSMutableArray array];

        __block int totalOpened   = 0;
        __block int totalUngated  = 0;
        __block int totalPartial  = 0;
        __block int totalGated    = 0;
        __block int totalNoOpen   = 0;
        __block int totalMaps     = 0;

        [allClasses enumerateObjectsUsingBlock:^(NSString *cls, NSUInteger idx, BOOL *stop) {
            if (now_seconds() > globalDeadline || g_timed_out) {
                *stop = YES;
                return;
            }

            NSString *svcName = classToService[cls];
            fprintf(stderr, "[%3lu/%3lu] %s (%s) ...\n",
                    (unsigned long)(idx+1),
                    (unsigned long)allClasses.count,
                    [cls UTF8String],
                    [svcName UTF8String]);

            ServiceResult *r = scanClass(cls, svcName);
            [results addObject:r];

            if (r.openedTypes.count > 0)  totalOpened++;
            totalMaps += (int)r.mapResults.count;

            if ([r.assessment isEqualToString:@"ungated"]) {
                totalUngated++;
                [interesting addObject:r];
                fprintf(stderr, "    => UNGATED: %lu success selectors, %lu maps\n",
                        (unsigned long)r.successSelectors.count,
                        (unsigned long)r.mapResults.count);
            } else if ([r.assessment isEqualToString:@"partially gated"]) {
                totalPartial++;
                [interesting addObject:r];
                fprintf(stderr, "    => PARTIAL: %s success, %lu unexpected\n",
                        [[r.successSelectors description] UTF8String],
                        (unsigned long)r.unexpectedSelectors.count);
            } else if ([r.assessment isEqualToString:@"gated"]) {
                totalGated++;
            } else {
                totalNoOpen++;
            }
        }];

        // ── Step 3: Build JSON output ──────────────────────────────────────────
        NSMutableArray *allDicts = [NSMutableArray array];
        for (ServiceResult *r in results) {
            [allDicts addObject:serviceResultToDict(r)];
        }

        NSDictionary *statsDict = @{
            @"total_classes":   @(allClasses.count),
            @"blocked":         @(blocked.count),
            @"opened":          @(totalOpened),
            @"no_open":         @(totalNoOpen),
            @"ungated":         @(totalUngated),
            @"partially_gated": @(totalPartial),
            @"fully_gated":     @(totalGated),
            @"maps_found":      @(totalMaps),
            @"kernel":          @(kernelVers),
        };

        NSDictionary *output = @{
            @"scan_metadata": @{
                @"timestamp":     [[NSDate date] description],
                @"kernel":        @(kernelVers),
                @"tool":          @"ios_trust_gap_scan",
                @"selector_range":@"0-63",
                @"conn_types":    @"0-4",
                @"map_types":     @"0-15",
                @"per_service_timeout": @(PER_SERVICE_TIMEOUT),
                @"blocklist":     @[@"AppleSunriseBluetooth",@"AppleBluetoothModule",
                                    @"AppleMobileFileIntegrity",@"AppleSunriseWLAN",
                                    @"AppleJPEGDriver",@"AMFI",@"HCI_IPC"],
            },
            @"statistics":    statsDict,
            @"results":       allDicts,
        };

        NSError *jsonErr = nil;
        NSData *jsonData = [NSJSONSerialization dataWithJSONObject:output
                                                           options:NSJSONWritingPrettyPrinted | NSJSONWritingSortedKeys
                                                             error:&jsonErr];
        if (jsonErr) {
            fprintf(stderr, "[!] JSON serialization error: %s\n", [[jsonErr description] UTF8String]);
        } else {
            [jsonData writeToFile:jsonOut atomically:YES];
            fprintf(stderr, "[+] JSON written to %s\n", [jsonOut UTF8String]);
        }

        // ── Step 4: Write Markdown summary ────────────────────────────────────
        writeSummary(interesting, statsDict, mdOut);

        // ── Final summary ──────────────────────────────────────────────────────
        fprintf(stderr, "\n=== Trust Gap Scan Complete ===\n");
        fprintf(stderr, "Classes scanned:    %lu\n", (unsigned long)allClasses.count);
        fprintf(stderr, "Blocked (safety):   %lu\n", (unsigned long)blocked.count);
        fprintf(stderr, "Opened:             %d\n",  totalOpened);
        fprintf(stderr, "UNGATED:            %d  <-- trust gap candidates\n", totalUngated);
        fprintf(stderr, "Partially gated:    %d\n",  totalPartial);
        fprintf(stderr, "Fully gated:        %d\n",  totalGated);
        fprintf(stderr, "Memory maps found:  %d\n",  totalMaps);

        return (totalUngated + totalPartial > 0) ? 2 : 0;
    }
}
