/*
 * ioreport_activity_monitor.m — Continuous activity monitor via IOReport
 *
 * Takes differential IOReport samples across all groups at 200ms intervals,
 * printing any non-zero deltas. This reveals ALL kernel activity observable
 * from unprivileged.
 *
 * Build: clang -o ioreport_activity_monitor ioreport_activity_monitor.m -framework IOKit -framework CoreFoundation -framework Foundation -fobjc-arc -lIOReport
 */

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>

extern CFDictionaryRef IOReportCopyAllChannels(uint64_t, uint64_t);
extern CFDictionaryRef IOReportCopyChannelsInGroup(CFStringRef, CFStringRef, uint64_t, uint64_t, uint64_t);
extern void *IOReportCreateSubscription(void *, CFMutableDictionaryRef, CFMutableDictionaryRef *, uint64_t, void *);
extern CFDictionaryRef IOReportCreateSamples(void *, CFMutableDictionaryRef, void *);
extern CFDictionaryRef IOReportCreateSamplesDelta(CFDictionaryRef, CFDictionaryRef, void *);
extern int IOReportIterate(CFDictionaryRef, int (^)(CFDictionaryRef));
extern CFStringRef IOReportChannelGetChannelName(CFDictionaryRef);
extern CFStringRef IOReportChannelGetSubGroup(CFDictionaryRef);
extern CFStringRef IOReportChannelGetGroup(CFDictionaryRef);
extern int64_t IOReportSimpleGetIntegerValue(CFDictionaryRef, int);

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== IOReport Activity Monitor (Differential) ===\n");
        printf("Showing ALL non-zero deltas across security-relevant groups.\n");
        printf("Press Ctrl-C to stop.\n\n");

        /* Subscribe to key groups */
        const char *groups[] = {
            "Mesa", "ISP", "Interrupt Statistics (by index)",
            "GPU Stats", "WLAN Power", "CPU Stats",
            NULL
        };

        /* Merge all channels */
        CFMutableDictionaryRef allCh = NULL;

        for (int i = 0; groups[i]; i++) {
            CFStringRef g = CFStringCreateWithCString(NULL, groups[i], kCFStringEncodingUTF8);
            CFDictionaryRef ch = IOReportCopyChannelsInGroup(g, NULL, 0, 0, 0);
            CFRelease(g);
            if (!ch) continue;

            if (!allCh) {
                allCh = CFDictionaryCreateMutableCopy(NULL, 0, ch);
            } else {
                /* Merge channels — for simplicity, use last group only if merge fails */
                CFDictionaryRef merged = (CFDictionaryRef)CFDictionaryCreateMutableCopy(NULL, 0, ch);
                if (merged) {
                    /* IOReport channels from different groups need separate subs */
                    CFRelease(merged);
                }
            }
            CFRelease(ch);
        }

        /* Create per-group subscriptions and monitor */
        typedef struct {
            void *sub;
            CFMutableDictionaryRef channels;
            const char *name;
        } GroupSub;

        GroupSub subs[10];
        int nSubs = 0;

        for (int i = 0; groups[i] && nSubs < 10; i++) {
            CFStringRef g = CFStringCreateWithCString(NULL, groups[i], kCFStringEncodingUTF8);
            CFDictionaryRef ch = IOReportCopyChannelsInGroup(g, NULL, 0, 0, 0);
            CFRelease(g);
            if (!ch) continue;

            subs[nSubs].channels = CFDictionaryCreateMutableCopy(NULL, 0, ch);
            CFMutableDictionaryRef sample = NULL;
            subs[nSubs].sub = IOReportCreateSubscription(NULL, subs[nSubs].channels, &sample, 0, NULL);
            subs[nSubs].name = groups[i];
            CFRelease(ch);

            if (subs[nSubs].sub) nSubs++;
        }

        printf("Subscribed to %d groups. Monitoring...\n\n", nSubs);

        /* Take initial samples */
        CFDictionaryRef prevSamples[10] = {0};
        for (int i = 0; i < nSubs; i++) {
            prevSamples[i] = IOReportCreateSamples(subs[i].sub, subs[i].channels, NULL);
        }

        int duration = 15; /* seconds */
        if (argc > 1) duration = atoi(argv[1]);
        int iterations = duration * 5; /* 200ms */

        for (int iter = 0; iter < iterations; iter++) {
            usleep(200000);

            BOOL anyActivity = NO;

            for (int g = 0; g < nSubs; g++) {
                CFDictionaryRef curr = IOReportCreateSamples(subs[g].sub, subs[g].channels, NULL);
                if (!curr || !prevSamples[g]) continue;

                CFDictionaryRef delta = IOReportCreateSamplesDelta(prevSamples[g], curr, NULL);
                if (!delta) { CFRelease(curr); continue; }

                /* Check for non-zero deltas */
                __block NSMutableArray *events = [NSMutableArray array];
                IOReportIterate(delta, ^int(CFDictionaryRef ch) {
                    int64_t val = IOReportSimpleGetIntegerValue(ch, 0);
                    /* Skip zero and sentinel values */
                    if (val <= 0 || val == -9223372036854775808LL) return 0;

                    NSString *name = (__bridge NSString *)IOReportChannelGetChannelName(ch);
                    NSString *subGroup = (__bridge NSString *)IOReportChannelGetSubGroup(ch);

                    /* Filter to only interesting channels */
                    if ([name containsString:@"First Level Interrupt Handler Count"] ||
                        [name containsString:@"Total Interrupts"] ||
                        [name containsString:@"Captured Images"] ||
                        [name containsString:@"Number Power Ups"] ||
                        [name containsString:@"Number Power Downs"] ||
                        [name containsString:@"Total Resets"] ||
                        [name containsString:@"Radio Tx"] ||
                        [name containsString:@"Radio Rx"] ||
                        [name containsString:@"CtxSwitch"]) {

                        [events addObject:[NSString stringWithFormat:@"    [%@] %@ +%lld",
                            subGroup ?: @"", name, val]];
                    }
                    return 0;
                });

                if (events.count > 0) {
                    if (!anyActivity) {
                        printf("[%4.1fs] Activity detected:\n", iter * 0.2);
                        anyActivity = YES;
                    }
                    printf("  %s:\n", subs[g].name);
                    for (NSString *e in events) {
                        printf("%s\n", [e UTF8String]);
                    }
                }

                CFRelease(delta);
                CFRelease(prevSamples[g]);
                prevSamples[g] = curr;
            }
        }

        /* Cleanup */
        for (int i = 0; i < nSubs; i++) {
            if (prevSamples[i]) CFRelease(prevSamples[i]);
            if (subs[i].channels) CFRelease(subs[i].channels);
        }

        printf("\n=== Monitoring Complete ===\n");
    }
    return 0;
}
