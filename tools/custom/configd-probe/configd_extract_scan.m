// Extract CachedScanRecord and decode via NSKeyedUnarchiver
#import <Foundation/Foundation.h>
#import <SystemConfiguration/SystemConfiguration.h>

int main(void) {
    @autoreleasepool {
        SCDynamicStoreRef store = SCDynamicStoreCreate(NULL, CFSTR("scan"), NULL, NULL);
        NSDictionary *val = (__bridge_transfer NSDictionary *)SCDynamicStoreCopyValue(store, 
            CFSTR("State:/Network/Interface/en0/AirPort"));
        CFRelease(store);
        
        if (!val) { printf("No AirPort state\n"); return 1; }
        
        NSData *scanData = val[@"CachedScanRecord"];
        if (!scanData) { printf("No CachedScanRecord\n"); return 1; }
        
        printf("CachedScanRecord: %lu bytes\n\n", (unsigned long)scanData.length);
        
        // Decode the NSKeyedArchiver data
        NSError *err = nil;
        // Allow all classes
        NSSet *classes = [NSSet setWithArray:@[
            [NSDictionary class], [NSArray class], [NSString class],
            [NSNumber class], [NSData class], [NSDate class],
            [NSSet class], [NSMutableDictionary class], [NSMutableArray class]
        ]];
        
        id decoded = [NSKeyedUnarchiver unarchivedObjectOfClasses:classes 
                                                         fromData:scanData error:&err];
        
        if (!decoded) {
            printf("Decode failed: %s\n", err.localizedDescription.UTF8String);
            
            // Try with broader class allowance
            // Fall back to raw plist inspection
            printf("\nFalling back to raw object inspection...\n");
            
            // Use the legacy unarchiver
            @try {
                NSKeyedUnarchiver *unarchiver = [[NSKeyedUnarchiver alloc] initForReadingFromData:scanData error:&err];
                if (unarchiver) {
                    unarchiver.requiresSecureCoding = NO;
                    decoded = [unarchiver decodeObjectForKey:@"root"];
                    [unarchiver finishDecoding];
                }
            } @catch (NSException *e) {
                printf("Exception: %s\n", e.reason.UTF8String);
            }
        }
        
        if (decoded) {
            if ([decoded isKindOfClass:[NSDictionary class]]) {
                NSDictionary *dict = (NSDictionary *)decoded;
                printf("Decoded dictionary with %lu keys\n\n", (unsigned long)dict.count);
                
                for (NSString *key in dict) {
                    id obj = dict[key];
                    printf("%s: ", key.UTF8String);
                    
                    if ([obj isKindOfClass:[NSArray class]]) {
                        NSArray *arr = (NSArray *)obj;
                        printf("array(%lu)\n", (unsigned long)arr.count);
                        for (NSUInteger i = 0; i < arr.count && i < 30; i++) {
                            id item = arr[i];
                            if ([item isKindOfClass:[NSDictionary class]]) {
                                NSDictionary *d = (NSDictionary *)item;
                                // Print BSSID, SSID, RSSI, CHANNEL
                                printf("  [%lu] ", (unsigned long)i);
                                if (d[@"BSSID"]) printf("BSSID=%s ", [d[@"BSSID"] description].UTF8String);
                                if (d[@"SSID_STR"]) printf("SSID=\"%s\" ", [d[@"SSID_STR"] description].UTF8String);
                                if (d[@"RSSI"]) printf("RSSI=%s ", [d[@"RSSI"] description].UTF8String);
                                if (d[@"CHANNEL"]) printf("CH=%s ", [d[@"CHANNEL"] description].UTF8String);
                                if (d[@"NOISE"]) printf("NOISE=%s ", [d[@"NOISE"] description].UTF8String);
                                printf("(keys: ");
                                for (NSString *k in d) printf("%s,", k.UTF8String);
                                printf(")\n");
                            } else {
                                printf("  [%lu] %s\n", (unsigned long)i, [item description].UTF8String);
                            }
                        }
                    } else if ([obj isKindOfClass:[NSData class]]) {
                        NSData *d = (NSData *)obj;
                        const uint8_t *bytes = d.bytes;
                        printf("<data %lu: ", (unsigned long)d.length);
                        for (NSUInteger i = 0; i < d.length && i < 16; i++) printf("%02x", bytes[i]);
                        printf(">\n");
                    } else {
                        printf("%s\n", [obj description].UTF8String);
                    }
                }
            } else {
                printf("Decoded: %s\n", [decoded description].UTF8String);
            }
        }
    }
    return 0;
}
