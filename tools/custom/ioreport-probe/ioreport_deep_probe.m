/*
 * ioreport_deep_probe.m — IOReportHub Info Disclosure Deep Dive
 *
 * IOReport is Apple's kernel-level performance counters/telemetry framework.
 * Tests what data is accessible from unprivileged:
 * - Thermal data (CPU/GPU temperatures)
 * - Power data (per-component power draw)
 * - Frequency data (CPU/GPU clock speeds)
 * - Memory controller stats
 * - Interrupt statistics
 * - Potential kernel address leaks in metadata
 *
 * Build: clang -o ioreport_deep_probe ioreport_deep_probe.m -framework IOKit -framework CoreFoundation -framework Foundation -fobjc-arc -framework IOReport
 */

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <sys/sysctl.h>

/* IOReport C API declarations (from IOReportHub private framework) */
typedef struct __IOReportSubscription *IOReportSubscriptionRef;

extern CFDictionaryRef IOReportCopyAllChannels(uint64_t type_id, uint64_t channel_id) __attribute__((weak_import));
extern CFDictionaryRef IOReportCopyChannelsForDrivers(CFArrayRef drivers) __attribute__((weak_import));
extern IOReportSubscriptionRef IOReportCreateSubscription(
    void *allocator, CFMutableDictionaryRef channels,
    CFMutableDictionaryRef *sample, uint64_t channel_id,
    void *callback) __attribute__((weak_import));
extern CFDictionaryRef IOReportCreateSamples(
    IOReportSubscriptionRef sub, CFMutableDictionaryRef channels, void *unused)
    __attribute__((weak_import));
extern CFDictionaryRef IOReportCreateSamplesDelta(
    CFDictionaryRef prev, CFDictionaryRef curr, void *unused) __attribute__((weak_import));
extern int IOReportIterate(CFDictionaryRef samples,
    int (^callback)(CFDictionaryRef ch)) __attribute__((weak_import));
extern CFStringRef IOReportChannelGetChannelName(CFDictionaryRef ch) __attribute__((weak_import));
extern CFStringRef IOReportChannelGetGroup(CFDictionaryRef ch) __attribute__((weak_import));
extern CFStringRef IOReportChannelGetSubGroup(CFDictionaryRef ch) __attribute__((weak_import));
extern CFStringRef IOReportChannelGetDriverName(CFDictionaryRef ch) __attribute__((weak_import));
extern int64_t IOReportSimpleGetIntegerValue(CFDictionaryRef ch, int idx) __attribute__((weak_import));
extern uint64_t IOReportChannelGetChannelID(CFDictionaryRef ch) __attribute__((weak_import));

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== IOReportHub Info Disclosure Deep Dive ===\n\n");

        /* Phase 1: Get all available channels */
        printf("--- Phase 1: Channel Enumeration ---\n");

        CFDictionaryRef allChannels = NULL;
        if (IOReportCopyAllChannels) {
            allChannels = IOReportCopyAllChannels(0, 0);
        }

        if (!allChannels) {
            printf("  IOReportCopyAllChannels returned NULL — trying driver-based approach\n");

            /* Try specific drivers */
            NSArray *drivers = @[
                @"AppleARMIODevice",
                @"AppleS8000AESAccelerator",
                @"AppleT8140PMGR",
                @"AppleT8140SOCTuner",
                @"AGXAcceleratorG17P",
                @"AppleH16CamIn",
                @"IONVMeController",
                @"AppleSMC"
            ];

            allChannels = IOReportCopyChannelsForDrivers((__bridge CFArrayRef)drivers);
        }

        if (!allChannels) {
            printf("  ERROR: Cannot get IOReport channels\n");

            /* Fallback: use IORegistry IOReportLegend */
            printf("\n--- Fallback: IOReportLegend from IORegistry ---\n");

            io_iterator_t iter;
            kern_return_t kr = IOServiceGetMatchingServices(kIOMainPortDefault,
                IOServiceMatching("IOService"), &iter);
            if (kr == KERN_SUCCESS) {
                io_service_t svc;
                int reportCount = 0;
                NSMutableDictionary *groups = [NSMutableDictionary dictionary];

                while ((svc = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
                    CFTypeRef legend = IORegistryEntryCreateCFProperty(svc,
                        CFSTR("IOReportLegend"), kCFAllocatorDefault, 0);
                    if (legend) {
                        io_name_t name;
                        IORegistryEntryGetName(svc, name);

                        NSArray *legendArr = (__bridge_transfer NSArray *)legend;
                        for (NSDictionary *entry in legendArr) {
                            NSString *group = entry[@"IOReportGroupName"];
                            NSString *subGroup = entry[@"IOReportSubGroupName"];
                            NSArray *channels = entry[@"IOReportChannels"];

                            NSString *key = [NSString stringWithFormat:@"%@ / %@",
                                group ?: @"(none)", subGroup ?: @"(none)"];

                            if (!groups[key]) {
                                groups[key] = @{
                                    @"driver": [NSString stringWithUTF8String:name],
                                    @"channels": @(channels ? channels.count : 0),
                                    @"group": group ?: @"(none)",
                                    @"subGroup": subGroup ?: @"(none)"
                                };
                            }
                            reportCount += channels ? (int)channels.count : 0;
                        }
                    }
                    IOObjectRelease(svc);
                }
                IOObjectRelease(iter);

                printf("  Total channels with IOReportLegend: %d\n", reportCount);
                printf("  Unique groups: %lu\n\n", (unsigned long)groups.count);

                /* Print grouped by category */
                NSMutableDictionary *byCategory = [NSMutableDictionary dictionary];
                for (NSString *key in groups) {
                    NSDictionary *info = groups[key];
                    NSString *group = info[@"group"];
                    if (!byCategory[group]) byCategory[group] = [NSMutableArray array];
                    [byCategory[group] addObject:@{
                        @"subGroup": info[@"subGroup"],
                        @"driver": info[@"driver"],
                        @"channels": info[@"channels"]
                    }];
                }

                for (NSString *category in [[byCategory allKeys] sortedArrayUsingSelector:@selector(compare:)]) {
                    NSArray *entries = byCategory[category];
                    int totalCh = 0;
                    for (NSDictionary *e in entries)
                        totalCh += [e[@"channels"] intValue];
                    printf("  [%s] (%d channels)\n", [category UTF8String], totalCh);
                    for (NSDictionary *e in entries) {
                        printf("    %s — %s (%d ch)\n",
                            [e[@"subGroup"] UTF8String],
                            [e[@"driver"] UTF8String],
                            [e[@"channels"] intValue]);
                    }
                }

                /* Phase 2: Check for address leaks in channel metadata */
                printf("\n--- Phase 2: Address Leak Check ---\n");
                int addrLeaks = 0;

                kr = IOServiceGetMatchingServices(kIOMainPortDefault,
                    IOServiceMatching("IOService"), &iter);
                if (kr == KERN_SUCCESS) {
                    while ((svc = IOIteratorNext(iter)) != IO_OBJECT_NULL) {
                        CFTypeRef legend = IORegistryEntryCreateCFProperty(svc,
                            CFSTR("IOReportLegend"), kCFAllocatorDefault, 0);
                        if (legend) {
                            NSArray *arr = (__bridge_transfer NSArray *)legend;
                            for (NSDictionary *entry in arr) {
                                NSArray *channels = entry[@"IOReportChannels"];
                                for (NSArray *ch in channels) {
                                    if (ch.count >= 1) {
                                        uint64_t channelID = [ch[0] unsignedLongLongValue];
                                        /* Check for kernel addresses (0xffffe...) */
                                        if ((channelID >> 48) == 0xffff ||
                                            (channelID >> 48) == 0xfffe) {
                                            io_name_t name;
                                            IORegistryEntryGetName(svc, name);
                                            printf("  *** POTENTIAL ADDR LEAK: channel 0x%llx in %s ***\n",
                                                channelID, name);
                                            addrLeaks++;
                                        }
                                    }
                                }
                            }
                        }
                        IOObjectRelease(svc);
                    }
                    IOObjectRelease(iter);
                }
                printf("  Address leak check: %d suspicious channel IDs\n", addrLeaks);
            }

            /* Phase 3: Try IOReportHub UserClient directly */
            printf("\n--- Phase 3: IOReportHub UserClient ---\n");
            io_service_t reportHub = IOServiceGetMatchingService(kIOMainPortDefault,
                IOServiceMatching("IOReportHub"));
            if (reportHub) {
                printf("  IOReportHub service found\n");
                io_connect_t conn;
                for (uint32_t type = 0; type < 4; type++) {
                    kr = IOServiceOpen(reportHub, mach_task_self(), type, &conn);
                    if (kr == KERN_SUCCESS) {
                        printf("  Opened type %u (conn=0x%x)\n", type, conn);

                        /* Probe selectors */
                        for (int sel = 0; sel < 16; sel++) {
                            uint64_t s_out[8] = {0};
                            uint32_t cnt = 8;
                            uint8_t buf[4096] = {0};
                            size_t buf_sz = sizeof(buf);

                            kern_return_t kr2 = IOConnectCallMethod(conn, sel,
                                NULL, 0, NULL, 0,
                                s_out, &cnt, buf, &buf_sz);

                            if (kr2 == 0) {
                                printf("  sel %d → SUCCESS s_out=%u struct_out=%zu\n",
                                    sel, cnt, buf_sz);
                                if (cnt > 0) {
                                    printf("    scalars:");
                                    for (uint32_t i = 0; i < cnt; i++)
                                        printf(" 0x%llx", s_out[i]);
                                    printf("\n");
                                }
                            } else if (kr2 != 0xe00002c2 && kr2 != 0xe0000001) {
                                printf("  sel %d → 0x%08x\n", sel, kr2);
                            }
                        }

                        IOServiceClose(conn);
                    }
                }
                IOObjectRelease(reportHub);
            } else {
                printf("  IOReportHub service NOT found in IORegistry\n");
            }

            /* Phase 4: Try powermetrics-style access */
            printf("\n--- Phase 4: Power/Thermal Data via Sysctl ---\n");

            /* machdep.cpu.thermal_sensor */
            size_t len;
            int val;

            len = sizeof(val);
            if (sysctlbyname("machdep.cpu.thermal.TDIE", &val, &len, NULL, 0) == 0) {
                printf("  CPU thermal: %d\n", val);
            }

            /* hw.cpufrequency */
            uint64_t freq;
            len = sizeof(freq);
            if (sysctlbyname("hw.cpufrequency", &freq, &len, NULL, 0) == 0) {
                printf("  CPU frequency: %llu Hz\n", freq);
            }

            len = sizeof(freq);
            if (sysctlbyname("hw.cpufrequency_max", &freq, &len, NULL, 0) == 0) {
                printf("  CPU max freq: %llu Hz\n", freq);
            }

            len = sizeof(freq);
            if (sysctlbyname("hw.tbfrequency", &freq, &len, NULL, 0) == 0) {
                printf("  Timebase freq: %llu Hz\n", freq);
            }

            /* Check if IOReport private symbols are available */
            printf("\n--- Phase 5: IOReport API Availability ---\n");
            printf("  IOReportCopyAllChannels: %s\n",
                IOReportCopyAllChannels ? "available" : "NOT available");
            printf("  IOReportCopyChannelsForDrivers: %s\n",
                IOReportCopyChannelsForDrivers ? "available" : "NOT available");
            printf("  IOReportCreateSubscription: %s\n",
                IOReportCreateSubscription ? "available" : "NOT available");
            printf("  IOReportCreateSamples: %s\n",
                IOReportCreateSamples ? "available" : "NOT available");
            printf("  IOReportIterate: %s\n",
                IOReportIterate ? "available" : "NOT available");

            /* Try using available APIs */
            if (IOReportCopyAllChannels) {
                printf("\n  Trying IOReportCopyAllChannels(0,0)...\n");
                CFDictionaryRef ch = IOReportCopyAllChannels(0, 0);
                if (ch) {
                    printf("  Got channels dict with %ld keys\n", CFDictionaryGetCount(ch));
                    CFRelease(ch);
                } else {
                    printf("  Returned NULL\n");
                }
            }

            return 0;
        }

        /* If we got channels, iterate them */
        printf("  Got channels, enumerating...\n");
        if (IOReportIterate) {
            __block int count = 0;
            __block NSMutableDictionary *groupCounts = [NSMutableDictionary dictionary];

            IOReportIterate(allChannels, ^int(CFDictionaryRef ch) {
                NSString *group = (__bridge NSString *)IOReportChannelGetGroup(ch);
                NSString *name = (__bridge NSString *)IOReportChannelGetChannelName(ch);
                uint64_t chId = IOReportChannelGetChannelID(ch);

                if (group) {
                    NSNumber *cur = groupCounts[group] ?: @0;
                    groupCounts[group] = @(cur.intValue + 1);
                }

                if (count < 20) {
                    printf("  [%d] group=%s name=%s id=0x%llx\n", count,
                        [group UTF8String], [name UTF8String], chId);
                }
                count++;
                return 0;
            });

            printf("  Total channels: %d\n", count);
            for (NSString *g in [[groupCounts allKeys] sortedArrayUsingSelector:@selector(compare:)]) {
                printf("    %s: %d\n", [g UTF8String], [groupCounts[g] intValue]);
            }
        }

        if (allChannels) CFRelease(allChannels);
        printf("\n=== Probe Complete ===\n");
    }
    return 0;
}
