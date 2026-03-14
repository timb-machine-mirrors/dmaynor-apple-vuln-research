/*
 * authcp_ioreg_extract.m — Extract all AuthCP data from IORegistry
 *
 * Dumps certificates, challenge/response data, IDSN, and component info
 * for all AppleAuthCPRelay instances without making any IOKit calls.
 *
 * Build: clang -o authcp_ioreg_extract authcp_ioreg_extract.m -framework IOKit -framework CoreFoundation -fobjc-arc
 */

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>

static void dump_data(NSString *label, id value) {
    if ([value isKindOfClass:[NSData class]]) {
        NSData *data = (NSData *)value;
        printf("  %s: %lu bytes\n", [label UTF8String], (unsigned long)data.length);

        const uint8_t *bytes = data.bytes;
        // Check for ASN.1 certificate
        if (data.length > 4 && bytes[0] == 0x30 && bytes[1] == 0x82) {
            uint16_t certLen = (bytes[2] << 8) | bytes[3];
            printf("    ASN.1 SEQUENCE length: %u\n", certLen);
            printf("    First 32 bytes: ");
            for (int i = 0; i < 32 && i < data.length; i++)
                printf("%02x", bytes[i]);
            printf("\n");
        } else {
            printf("    Hex: ");
            for (int i = 0; i < data.length && i < 64; i++)
                printf("%02x", bytes[i]);
            if (data.length > 64) printf("...");
            printf("\n");
        }
    } else {
        printf("  %s: %s\n", [label UTF8String], [[value description] UTF8String]);
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== AppleAuthCP IORegistry Data Extraction ===\n\n");

        CFMutableDictionaryRef match = IOServiceMatching("AppleAuthCPRelay");
        io_iterator_t iter;
        kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
        if (kr != KERN_SUCCESS) {
            printf("ERROR: no AppleAuthCPRelay found\n");
            return 1;
        }

        io_service_t service;
        int instance = 0;
        while ((service = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
            printf("--- Instance %d ---\n", instance);

            // Get all properties
            CFMutableDictionaryRef props = NULL;
            kr = IORegistryEntryCreateCFProperties(service, &props,
                kCFAllocatorDefault, 0);
            if (kr != KERN_SUCCESS || !props) {
                printf("  Cannot read properties\n");
                IOObjectRelease(service);
                instance++;
                continue;
            }

            NSDictionary *dict = (__bridge_transfer NSDictionary *)props;

            // Security-relevant properties
            NSArray *keys = @[
                @"AuthPassed", @"AuthFullPass", @"authError", @"authErrorDescription",
                @"AuthMajorVersion", @"AuthMinorVersion",
                @"DeviceID", @"DeviceVersion", @"FirmwareVersion",
                @"InternalComponent", @"isTrusted", @"isTrustedForUI",
                @"iboot-auth", @"FdrValidationStatus",
                @"flags",
                @"IDSN", @"Challenge", @"Signature",
                @"AccessoryCertificate", @"AccessoryCertificateSerialNumber"
            ];

            for (NSString *key in keys) {
                id value = dict[key];
                if (value) {
                    dump_data(key, value);
                }
            }

            // Parse certificate chain from AccessoryCertificate
            NSData *certData = dict[@"AccessoryCertificate"];
            if (certData && certData.length > 10) {
                printf("\n  === Certificate Chain Analysis ===\n");
                const uint8_t *bytes = certData.bytes;
                NSUInteger len = certData.length;
                NSUInteger offset = 0;
                int certNum = 0;

                // PKCS#7 SignedData contains certificates
                // Walk through the ASN.1 structure
                if (bytes[0] == 0x30 && bytes[1] == 0x82) {
                    // Outer SEQUENCE
                    uint16_t outerLen = (bytes[2] << 8) | bytes[3];
                    printf("  Outer container: %u bytes\n", outerLen);

                    // Try to find certificate sequences inside
                    offset = 4;
                    while (offset + 4 < len) {
                        if (bytes[offset] == 0x30 && bytes[offset+1] == 0x82) {
                            uint16_t seqLen = (bytes[offset+2] << 8) | bytes[offset+3];
                            printf("  Certificate %d at offset %lu: %u bytes\n",
                                certNum, (unsigned long)offset, seqLen);

                            // Extract issuer/subject CN
                            // Look for OID 2.5.4.3 (CN) = 55 04 03
                            for (NSUInteger i = offset; i + 10 < offset + seqLen + 4 && i < len; i++) {
                                if (bytes[i] == 0x55 && bytes[i+1] == 0x04 && bytes[i+2] == 0x03) {
                                    // Next byte is tag (0x0c=UTF8, 0x13=PrintableString)
                                    uint8_t tag = bytes[i+3];
                                    uint8_t cnLen = bytes[i+4];
                                    if ((tag == 0x0c || tag == 0x13) && cnLen < 64 && i+5+cnLen <= len) {
                                        char cn[65] = {0};
                                        memcpy(cn, &bytes[i+5], cnLen);
                                        printf("    CN: %s\n", cn);
                                    }
                                }
                            }

                            // Look for validity dates (OID for UTCTime = 0x17)
                            for (NSUInteger i = offset; i + 15 < offset + seqLen + 4 && i < len; i++) {
                                if (bytes[i] == 0x17 && bytes[i+1] == 0x0d) {
                                    char date[14] = {0};
                                    memcpy(date, &bytes[i+2], 13);
                                    printf("    Date: %s\n", date);
                                }
                            }

                            offset += seqLen + 4;
                            certNum++;
                        } else {
                            // Skip non-SEQUENCE TLVs
                            if (bytes[offset+1] == 0x82) {
                                offset += 4 + ((bytes[offset+2] << 8) | bytes[offset+3]);
                            } else if (bytes[offset+1] & 0x80) {
                                int lenBytes = bytes[offset+1] & 0x7f;
                                offset += 2 + lenBytes;
                            } else {
                                offset += 2 + bytes[offset+1];
                            }
                        }
                    }
                }
            }

            // Get parent service info
            io_name_t className;
            IOObjectGetClass(service, className);
            printf("\n  IOClass: %s\n", className);

            // Get provider class
            io_service_t parent = 0;
            if (IORegistryEntryGetParentEntry(service, kIOServicePlane, &parent) == KERN_SUCCESS) {
                IOObjectGetClass(parent, className);
                printf("  Parent: %s\n", className);
                IOObjectRelease(parent);
            }

            printf("\n");
            IOObjectRelease(service);
            instance++;
        }

        IOObjectRelease(iter);
        printf("=== Extraction Complete (%d instances) ===\n", instance);
    }
    return 0;
}
