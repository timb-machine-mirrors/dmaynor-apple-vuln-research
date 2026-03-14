/*
 * ioreport_targeted.m — Targeted IOReport sampling of security-relevant groups
 *
 * Build: clang -o ioreport_targeted ioreport_targeted.m -framework IOKit -framework CoreFoundation -framework Foundation -fobjc-arc -lIOReport
 */

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>

extern CFDictionaryRef IOReportCopyChannelsInGroup(CFStringRef, CFStringRef, uint64_t, uint64_t, uint64_t);
extern void *IOReportCreateSubscription(void *, CFMutableDictionaryRef, CFMutableDictionaryRef *, uint64_t, void *);
extern CFDictionaryRef IOReportCreateSamples(void *, CFMutableDictionaryRef, void *);
extern int IOReportIterate(CFDictionaryRef, int (^)(CFDictionaryRef));
extern CFStringRef IOReportChannelGetChannelName(CFDictionaryRef);
extern CFStringRef IOReportChannelGetSubGroup(CFDictionaryRef);
extern int64_t IOReportSimpleGetIntegerValue(CFDictionaryRef, int);
extern uint64_t IOReportChannelGetChannelID(CFDictionaryRef);

static void sample_group(const char *name, int max_print) {
    printf("\n=== %s ===\n", name);
    CFStringRef g = CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8);
    CFDictionaryRef ch = IOReportCopyChannelsInGroup(g, NULL, 0, 0, 0);
    CFRelease(g);
    if (!ch) { printf("  Not found\n"); return; }

    CFMutableDictionaryRef mch = CFDictionaryCreateMutableCopy(NULL, 0, ch);
    CFMutableDictionaryRef sample = NULL;
    void *sub = IOReportCreateSubscription(NULL, mch, &sample, 0, NULL);
    if (!sub) { printf("  Sub failed\n"); CFRelease(ch); CFRelease(mch); return; }

    CFDictionaryRef samples = IOReportCreateSamples(sub, mch, NULL);
    if (!samples) { printf("  Sample failed\n"); CFRelease(ch); CFRelease(mch); return; }

    __block int count = 0, nz = 0, printed = 0;
    IOReportIterate(samples, ^int(CFDictionaryRef c) {
        int64_t val = IOReportSimpleGetIntegerValue(c, 0);
        if (val != 0 && val != -9223372036854775808LL) nz++;
        if (printed < max_print && val != 0 && val != -9223372036854775808LL) {
            NSString *n = (__bridge NSString *)IOReportChannelGetChannelName(c);
            NSString *sg = (__bridge NSString *)IOReportChannelGetSubGroup(c);
            printf("  [%s] %s = %lld\n", sg ? [sg UTF8String] : "", [n UTF8String], val);
            printed++;
        }
        count++;
        return 0;
    });
    printf("  --- %d total, %d non-zero ---\n", count, nz);

    CFRelease(samples); CFRelease(ch); CFRelease(mch);
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== IOReport Targeted Security Sampling ===\n");

        const char *groups[] = {
            "GPU Stats", "Energy Model", "SMC", "ISP", "Mesa",
            "Battery", "BatteryAuth", "MTP", "DCP", "WLAN Power",
            "Interface en0", "Interrupt Statistics (by index)",
            "Trackpad Power Stats", "NVMe",
            NULL
        };

        for (int i = 0; groups[i]; i++)
            sample_group(groups[i], 10);

        printf("\n=== Complete ===\n");
    }
    return 0;
}
