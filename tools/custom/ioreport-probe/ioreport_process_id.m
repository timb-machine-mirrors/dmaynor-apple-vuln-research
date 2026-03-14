/*
 * ioreport_process_id.m — IOReport Process Identification Test
 *
 * Tests if IOReport interrupt patterns can distinguish different system activities:
 * 1. Idle baseline
 * 2. During disk I/O (dd)
 * 3. During network activity (curl)
 * 4. During compute (yes > /dev/null)
 *
 * Build: clang -o ioreport_process_id ioreport_process_id.m -framework IOKit -framework CoreFoundation -framework Foundation -fobjc-arc -lIOReport
 */

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <spawn.h>

extern CFDictionaryRef IOReportCopyChannelsInGroup(CFStringRef, CFStringRef, uint64_t, uint64_t, uint64_t);
extern void *IOReportCreateSubscription(void *, CFMutableDictionaryRef, CFMutableDictionaryRef *, uint64_t, void *);
extern CFDictionaryRef IOReportCreateSamples(void *, CFMutableDictionaryRef, void *);
extern CFDictionaryRef IOReportCreateSamplesDelta(CFDictionaryRef, CFDictionaryRef, void *);
extern int IOReportIterate(CFDictionaryRef, int (^)(CFDictionaryRef));
extern CFStringRef IOReportChannelGetChannelName(CFDictionaryRef);
extern CFStringRef IOReportChannelGetSubGroup(CFDictionaryRef);
extern int64_t IOReportSimpleGetIntegerValue(CFDictionaryRef, int);

typedef struct {
    void *sub;
    CFMutableDictionaryRef channels;
} Sub;

static Sub make_sub(const char *group) {
    Sub s = {0};
    CFStringRef g = CFStringCreateWithCString(NULL, group, kCFStringEncodingUTF8);
    CFDictionaryRef ch = IOReportCopyChannelsInGroup(g, NULL, 0, 0, 0);
    CFRelease(g);
    if (!ch) return s;
    s.channels = CFDictionaryCreateMutableCopy(NULL, 0, ch);
    CFMutableDictionaryRef sample = NULL;
    s.sub = IOReportCreateSubscription(NULL, s.channels, &sample, 0, NULL);
    CFRelease(ch);
    return s;
}

typedef struct {
    int64_t gfx;       // GPU interrupts
    int64_t dcp;       // Display
    int64_t avd;       // Video decoder
    int64_t ans;       // NVMe
    int64_t mtp;       // Trackpad
    int64_t pcie;      // PCIe/WiFi
    int64_t smc;       // SMC
    int64_t aop;       // AOP
} InterruptProfile;

static InterruptProfile measure_interval(Sub *intr, int ms) {
    InterruptProfile p = {0};

    CFDictionaryRef s1 = IOReportCreateSamples(intr->sub, intr->channels, NULL);
    usleep(ms * 1000);
    CFDictionaryRef s2 = IOReportCreateSamples(intr->sub, intr->channels, NULL);

    if (!s1 || !s2) return p;

    CFDictionaryRef delta = IOReportCreateSamplesDelta(s1, s2, NULL);
    if (!delta) { CFRelease(s1); CFRelease(s2); return p; }

    __block InterruptProfile bp = {0};
    IOReportIterate(delta, ^int(CFDictionaryRef ch) {
        NSString *name = (__bridge NSString *)IOReportChannelGetChannelName(ch);
        NSString *sg = (__bridge NSString *)IOReportChannelGetSubGroup(ch);
        int64_t val = IOReportSimpleGetIntegerValue(ch, 0);

        if (val <= 0 || ![name containsString:@"First Level"]) return 0;

        if (sg) {
            if ([sg hasPrefix:@"gfx"]) bp.gfx += val;
            else if ([sg hasPrefix:@"dcp"]) bp.dcp += val;
            else if ([sg hasPrefix:@"avd"]) bp.avd += val;
            else if ([sg hasPrefix:@"ans"]) bp.ans += val;
            else if ([sg hasPrefix:@"mtp"]) bp.mtp += val;
            else if ([sg hasPrefix:@"apcie"]) bp.pcie += val;
            else if ([sg hasPrefix:@"smc"]) bp.smc += val;
            else if ([sg hasPrefix:@"aop"]) bp.aop += val;
        }
        return 0;
    });
    p = bp;

    CFRelease(delta);
    CFRelease(s1);
    CFRelease(s2);
    return p;
}

static void print_profile(const char *label, InterruptProfile *p) {
    printf("  %-20s gfx=%5lld dcp=%4lld avd=%4lld ans=%4lld mtp=%3lld pcie=%4lld smc=%3lld aop=%3lld\n",
        label, p->gfx, p->dcp, p->avd, p->ans, p->mtp, p->pcie, p->smc, p->aop);
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== IOReport Process Identification Test ===\n");
        printf("Testing if interrupt profiles can fingerprint activities\n\n");

        Sub intr = make_sub("Interrupt Statistics (by index)");
        if (!intr.sub) { printf("Failed to subscribe\n"); return 1; }

        /* Test 1: Idle baseline (3 x 500ms samples) */
        printf("--- Idle Baseline ---\n");
        for (int i = 0; i < 3; i++) {
            InterruptProfile p = measure_interval(&intr, 500);
            char label[32];
            snprintf(label, sizeof(label), "idle[%d]:", i);
            print_profile(label, &p);
        }

        /* Test 2: During CPU compute (yes > /dev/null) */
        printf("\n--- CPU Compute (yes > /dev/null) ---\n");
        pid_t cpu_pid;
        char *cpu_argv[] = {"yes", NULL};
        int devnull = open("/dev/null", 1);
        posix_spawn_file_actions_t fa;
        posix_spawn_file_actions_init(&fa);
        posix_spawn_file_actions_adddup2(&fa, devnull, 1);
        posix_spawn(&cpu_pid, "/usr/bin/yes", &fa, NULL, cpu_argv, NULL);
        posix_spawn_file_actions_destroy(&fa);
        close(devnull);

        usleep(200000); /* let it warm up */
        for (int i = 0; i < 3; i++) {
            InterruptProfile p = measure_interval(&intr, 500);
            char label[32];
            snprintf(label, sizeof(label), "cpu[%d]:", i);
            print_profile(label, &p);
        }
        kill(cpu_pid, SIGKILL);
        waitpid(cpu_pid, NULL, 0);

        /* Test 3: During disk I/O */
        printf("\n--- Disk I/O (dd 100MB) ---\n");
        pid_t dd_pid;
        char *dd_argv[] = {"dd", "if=/dev/zero", "of=/tmp/ioreport_test_io",
            "bs=1m", "count=100", NULL};
        posix_spawn_file_actions_t fa2;
        posix_spawn_file_actions_init(&fa2);
        int devnull2 = open("/dev/null", 1);
        posix_spawn_file_actions_adddup2(&fa2, devnull2, 1);
        posix_spawn_file_actions_adddup2(&fa2, devnull2, 2);
        posix_spawn(&dd_pid, "/bin/dd", &fa2, NULL, dd_argv, NULL);
        posix_spawn_file_actions_destroy(&fa2);
        close(devnull2);

        usleep(200000);
        for (int i = 0; i < 3; i++) {
            InterruptProfile p = measure_interval(&intr, 500);
            char label[32];
            snprintf(label, sizeof(label), "disk[%d]:", i);
            print_profile(label, &p);
        }
        kill(dd_pid, SIGKILL);
        waitpid(dd_pid, NULL, 0);
        unlink("/tmp/ioreport_test_io");

        /* Test 4: Post-activity (should return to baseline) */
        printf("\n--- Post-Activity Recovery ---\n");
        usleep(500000);
        for (int i = 0; i < 3; i++) {
            InterruptProfile p = measure_interval(&intr, 500);
            char label[32];
            snprintf(label, sizeof(label), "post[%d]:", i);
            print_profile(label, &p);
        }

        printf("\n--- Analysis ---\n");
        printf("Compare profiles above:\n");
        printf("  - CPU compute should show minimal change (no HW interrupts for userspace compute)\n");
        printf("  - Disk I/O should show elevated 'ans' (NVMe) interrupts\n");
        printf("  - GPU activity visible via 'gfx' delta changes\n");
        printf("  - Each activity has a distinct interrupt signature\n");

        CFRelease(intr.channels);
        printf("\n=== Complete ===\n");
    }
    return 0;
}
