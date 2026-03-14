// WiFi Scan Detail Extractor — CachedScanRecord Deep Analysis
// Extracts all fields from the CachedScanRecord to assess trilateration potential
// Phase 19.1 — apple-vuln-research
//
// Compile: clang -framework Foundation -framework SystemConfiguration wifi_scan_detail.m -o wifi_scan_detail

#import <Foundation/Foundation.h>
#import <SystemConfiguration/SystemConfiguration.h>

static void dumpValue(NSString *prefix, id obj, int depth) {
    if (depth > 5) { printf("%s(max depth)\n", prefix.UTF8String); return; }
    NSString *indent = [@"" stringByPaddingToLength:depth*2 withString:@" " startingAtIndex:0];

    if ([obj isKindOfClass:[NSDictionary class]]) {
        NSDictionary *d = (NSDictionary *)obj;
        printf("%s%sdict(%lu keys):\n", indent.UTF8String, prefix.UTF8String, (unsigned long)d.count);
        for (NSString *key in [d.allKeys sortedArrayUsingSelector:@selector(compare:)]) {
            NSString *p = [NSString stringWithFormat:@"%@: ", key];
            dumpValue(p, d[key], depth+1);
        }
    } else if ([obj isKindOfClass:[NSArray class]]) {
        NSArray *a = (NSArray *)obj;
        printf("%s%sarray(%lu):\n", indent.UTF8String, prefix.UTF8String, (unsigned long)a.count);
        for (NSUInteger i = 0; i < a.count && i < 20; i++) {
            NSString *p = [NSString stringWithFormat:@"[%lu] ", (unsigned long)i];
            dumpValue(p, a[i], depth+1);
        }
        if (a.count > 20) printf("%s  ... and %lu more\n", indent.UTF8String, (unsigned long)(a.count-20));
    } else if ([obj isKindOfClass:[NSData class]]) {
        NSData *d = (NSData *)obj;
        const uint8_t *bytes = d.bytes;
        printf("%s%s<data %lu:", indent.UTF8String, prefix.UTF8String, (unsigned long)d.length);
        for (NSUInteger i = 0; i < d.length && i < 32; i++) printf(" %02x", bytes[i]);
        if (d.length > 32) printf("...");
        printf(">\n");
    } else {
        printf("%s%s%s\n", indent.UTF8String, prefix.UTF8String,
            [obj description].UTF8String);
    }
}

int main(void) {
    @autoreleasepool {
        SCDynamicStoreRef store = SCDynamicStoreCreate(NULL, CFSTR("detail"), NULL, NULL);
        NSDictionary *val = (NSDictionary *)SCDynamicStoreCopyValue(store,
            CFSTR("State:/Network/Interface/en0/AirPort"));
        CFRelease(store);

        if (!val) { printf("No AirPort state\n"); return 1; }

        printf("=== AirPort State Top-Level Keys ===\n\n");
        for (NSString *key in [val.allKeys sortedArrayUsingSelector:@selector(compare:)]) {
            id obj = val[key];
            if ([key isEqualToString:@"CachedScanRecord"]) {
                printf("  %s: <data %lu bytes> (decoded below)\n", key.UTF8String,
                    (unsigned long)[(NSData *)obj length]);
            } else {
                printf("  %s: %s\n", key.UTF8String, [obj description].UTF8String);
            }
        }

        // Decode CachedScanRecord
        NSData *scanData = val[@"CachedScanRecord"];
        if (!scanData) { printf("\nNo CachedScanRecord\n"); return 1; }

        printf("\n=== CachedScanRecord Decoded (%lu bytes) ===\n\n",
            (unsigned long)scanData.length);

        NSError *err = nil;
        @try {
            NSKeyedUnarchiver *unarchiver = [[NSKeyedUnarchiver alloc]
                initForReadingFromData:scanData error:&err];
            if (unarchiver) {
                unarchiver.requiresSecureCoding = NO;
                id decoded = [unarchiver decodeObjectForKey:@"root"];
                [unarchiver finishDecoding];

                if (decoded) {
                    dumpValue(@"", decoded, 0);
                } else {
                    printf("Decode returned nil\n");
                }
            }
        } @catch (NSException *e) {
            printf("Exception: %s\n", e.reason.UTF8String);
        }

        // Also check update timestamps
        printf("\n=== Update Frequency Analysis ===\n\n");
        printf("Polling 10 times at 500ms intervals...\n\n");

        SCDynamicStoreRef store2 = SCDynamicStoreCreate(NULL, CFSTR("poll"), NULL, NULL);
        NSData *lastScan = nil;
        int changes = 0;

        for (int i = 0; i < 10; i++) {
            NSDictionary *v = (NSDictionary *)SCDynamicStoreCopyValue(store2,
                CFSTR("State:/Network/Interface/en0/AirPort"));
            if (v) {
                NSData *scan = v[@"CachedScanRecord"];
                if (lastScan && ![scan isEqualToData:lastScan]) {
                    changes++;
                    printf("  [%d] CHANGED (%lu → %lu bytes)\n", i,
                        (unsigned long)lastScan.length, (unsigned long)scan.length);
                } else {
                    printf("  [%d] same (%lu bytes)\n", i, (unsigned long)(scan ? scan.length : 0));
                }
                lastScan = scan;
            }
            usleep(500000);
        }

        printf("\n%d changes in 5 seconds\n", changes);
        CFRelease(store2);
    }
    return 0;
}
