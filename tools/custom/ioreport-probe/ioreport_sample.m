/*
 * ioreport_sample.m — IOReport Live Data Sampling
 *
 * Samples IOReport channels to extract actual values for security-relevant data:
 * CPU frequencies, temperatures, power draw, network stats, interrupt counts.
 *
 * Build: clang -o ioreport_sample ioreport_sample.m -framework IOKit -framework CoreFoundation -framework Foundation -fobjc-arc -lIOReport
 */

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <dlfcn.h>

/* IOReport C API */
extern CFDictionaryRef IOReportCopyAllChannels(uint64_t, uint64_t);
extern CFDictionaryRef IOReportCopyChannelsInGroup(CFStringRef group,
    CFStringRef subGroup, uint64_t type_id, uint64_t channel_id, uint64_t flags);
extern void *IOReportCreateSubscription(void *allocator,
    CFMutableDictionaryRef channels, CFMutableDictionaryRef *sample,
    uint64_t channel_id, void *callback);
extern CFDictionaryRef IOReportCreateSamples(void *sub,
    CFMutableDictionaryRef channels, void *unused);
extern int IOReportIterate(CFDictionaryRef samples,
    int (^callback)(CFDictionaryRef ch));
extern CFStringRef IOReportChannelGetChannelName(CFDictionaryRef ch);
extern CFStringRef IOReportChannelGetGroup(CFDictionaryRef ch);
extern CFStringRef IOReportChannelGetSubGroup(CFDictionaryRef ch);
extern CFStringRef IOReportChannelGetDriverName(CFDictionaryRef ch);
extern int64_t IOReportSimpleGetIntegerValue(CFDictionaryRef ch, int idx);
extern uint64_t IOReportChannelGetChannelID(CFDictionaryRef ch);
extern CFStringRef IOReportChannelGetUnitLabel(CFDictionaryRef ch);

static void sample_group(const char *group_name) {
    printf("\n=== Sampling: %s ===\n", group_name);

    CFStringRef group = CFStringCreateWithCString(NULL, group_name, kCFStringEncodingUTF8);
    CFDictionaryRef channels = IOReportCopyChannelsInGroup(group, NULL, 0, 0, 0);
    CFRelease(group);

    if (!channels) {
        printf("  No channels found\n");
        return;
    }

    CFMutableDictionaryRef sub_channels = CFDictionaryCreateMutableCopy(NULL, 0, channels);
    CFMutableDictionaryRef sample = NULL;

    void *sub = IOReportCreateSubscription(NULL, sub_channels, &sample, 0, NULL);
    if (!sub) {
        printf("  Failed to create subscription\n");
        CFRelease(channels);
        CFRelease(sub_channels);
        return;
    }

    /* Take a sample */
    CFDictionaryRef samples = IOReportCreateSamples(sub, sub_channels, NULL);
    if (!samples) {
        printf("  Failed to create samples\n");
        CFRelease(channels);
        CFRelease(sub_channels);
        return;
    }

    __block int count = 0;
    __block int nonzero = 0;
    IOReportIterate(samples, ^int(CFDictionaryRef ch) {
        NSString *name = (__bridge NSString *)IOReportChannelGetChannelName(ch);
        NSString *subGroup = (__bridge NSString *)IOReportChannelGetSubGroup(ch);
        int64_t val = IOReportSimpleGetIntegerValue(ch, 0);

        if (val != 0 || count < 5) {
            printf("  [%s] %s = %lld\n",
                subGroup ? [subGroup UTF8String] : "",
                [name UTF8String], val);
            if (val != 0) nonzero++;
        }
        count++;
        return 0;
    });

    printf("  --- %d channels, %d non-zero ---\n", count, nonzero);

    CFRelease(samples);
    CFRelease(channels);
    CFRelease(sub_channels);
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== IOReport Live Data Sampling ===\n");

        /* Sample security-relevant groups */
        sample_group("CPU Stats");
        sample_group("SoC Stats");
        sample_group("GPU Stats");
        sample_group("Energy Model");
        sample_group("PMP");
        sample_group("SMC");
        sample_group("ISP");
        sample_group("Mesa");
        sample_group("Battery");
        sample_group("BatteryAuth");
        sample_group("MTP");
        sample_group("Interrupt Statistics (by index)");
        sample_group("DCP");
        sample_group("WLAN Power");
        sample_group("Interface en0");

        printf("\n=== Sampling Complete ===\n");
    }
    return 0;
}
