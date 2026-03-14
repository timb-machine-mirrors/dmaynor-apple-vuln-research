// ane_byte_timing.m — Rigorous timing test: can we distinguish first byte via timing?
// Tests: 0x00 (NULL), 0x7B ('{'), 0x41 ('A'), 0x23 ('#'), 0xFF
// 10 samples each, with warm-up

#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#import <objc/message.h>
#include <dlfcn.h>
#include <stdio.h>
#include <sys/time.h>

static double now_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000000.0 + tv.tv_usec;
}

static id g_modelClass = nil;
static id g_client = nil;

static BOOL init_ane(void) {
    dlopen("/System/Library/PrivateFrameworks/AppleNeuralEngine.framework/AppleNeuralEngine", RTLD_LAZY);
    g_modelClass = NSClassFromString(@"_ANEModel");
    Class clientClass = NSClassFromString(@"_ANEClient");
    if (!g_modelClass || !clientClass) return NO;

    SEL connSel = NSSelectorFromString(@"sharedConnection");
    NSMethodSignature *sig = [clientClass methodSignatureForSelector:connSel];
    NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
    [inv setTarget:clientClass];
    [inv setSelector:connSel];
    [inv invoke];
    id __unsafe_unretained result = nil;
    [inv getReturnValue:&result];
    g_client = result;
    return g_client != nil;
}

static double compile_path(NSString *path) {
    NSURL *url = [NSURL fileURLWithPath:path];
    NSString *key = @"test";
    SEL modelSel = NSSelectorFromString(@"modelAtURL:key:");
    NSMethodSignature *sig = [g_modelClass methodSignatureForSelector:modelSel];
    NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
    [inv setTarget:g_modelClass];
    [inv setSelector:modelSel];
    [inv setArgument:&url atIndex:2];
    [inv setArgument:&key atIndex:3];
    [inv invoke];
    id __unsafe_unretained model = nil;
    [inv getReturnValue:&model];
    if (!model) return -1;

    SEL compileSel = NSSelectorFromString(@"compileModel:options:qos:error:");
    sig = [g_client methodSignatureForSelector:compileSel];
    inv = [NSInvocation invocationWithMethodSignature:sig];
    [inv setTarget:g_client];
    [inv setSelector:compileSel];
    [inv setArgument:&model atIndex:2];
    NSDictionary *opts = @{};
    [inv setArgument:&opts atIndex:3];
    unsigned int qos = 0;
    [inv setArgument:&qos atIndex:4];
    NSError *err = nil;
    [inv setArgument:&err atIndex:5];

    double t0 = now_us();
    [inv invoke];
    double t1 = now_us();
    return t1 - t0;
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== ANE Byte Timing Rigorous Test ===\n");
        printf("UID: %d\n\n", getuid());

        if (!init_ane()) { printf("[!] Init failed\n"); return 1; }

        NSString *tmpDir = [NSTemporaryDirectory() stringByAppendingPathComponent:@"ane_byte_timing"];
        [[NSFileManager defaultManager] createDirectoryAtPath:tmpDir
                                  withIntermediateDirectories:YES attributes:nil error:nil];

        // Test bytes
        uint8_t test_bytes[] = {0x00, 0x7B, 0x41, 0x23, 0xFF, 0x0A, 0x20};
        const char *labels[] = {"NULL", "'{'", "'A'", "'#'", "0xFF", "LF", "SPACE"};
        int n_bytes = sizeof(test_bytes);
        int n_samples = 20;

        // Create model directories for each byte
        NSMutableArray *dirs = [NSMutableArray array];
        for (int i = 0; i < n_bytes; i++) {
            NSString *dir = [tmpDir stringByAppendingFormat:@"/byte_%02x", test_bytes[i]];
            [[NSFileManager defaultManager] createDirectoryAtPath:dir
                                      withIntermediateDirectories:YES attributes:nil error:nil];
            NSString *netFile = [dir stringByAppendingPathComponent:@"model.espresso.net"];
            [[NSData dataWithBytes:&test_bytes[i] length:1] writeToFile:netFile atomically:YES];
            [dirs addObject:dir];
        }

        // Warm up
        printf("Warming up...\n");
        for (int i = 0; i < n_bytes; i++) {
            compile_path(dirs[i]);
        }

        // Run tests in interleaved order to minimize systematic bias
        double times[7][20];
        printf("Running %d samples per byte (interleaved)...\n", n_samples);

        for (int s = 0; s < n_samples; s++) {
            for (int i = 0; i < n_bytes; i++) {
                times[i][s] = compile_path(dirs[i]);
                usleep(10000); // 10ms between calls
            }
        }

        // Analyze
        printf("\nResults:\n");
        printf("%8s  %8s %8s %8s %8s\n", "Byte", "Median", "Mean", "StdDev", "Min");

        for (int i = 0; i < n_bytes; i++) {
            // Sort for median
            double sorted[20];
            memcpy(sorted, times[i], n_samples * sizeof(double));
            for (int a = 0; a < n_samples-1; a++)
                for (int b = a+1; b < n_samples; b++)
                    if (sorted[a] > sorted[b]) { double t = sorted[a]; sorted[a] = sorted[b]; sorted[b] = t; }

            double median = sorted[n_samples/2];
            double sum = 0, min_v = 1e9;
            for (int s = 0; s < n_samples; s++) {
                sum += times[i][s];
                if (times[i][s] < min_v) min_v = times[i][s];
            }
            double mean = sum / n_samples;
            double var = 0;
            for (int s = 0; s < n_samples; s++) var += (times[i][s] - mean) * (times[i][s] - mean);
            double stddev = sqrt(var / n_samples);

            printf("%8s  %8.0f %8.0f %8.0f %8.0f us (CoV=%.0f%%)\n",
                   labels[i], median, mean, stddev, min_v, stddev/mean*100);
        }

        // Statistical test: are any bytes consistently separable?
        printf("\n=== Pairwise Comparison (mean difference / pooled stddev) ===\n");
        for (int i = 0; i < n_bytes; i++) {
            double sum_i = 0;
            for (int s = 0; s < n_samples; s++) sum_i += times[i][s];
            double mean_i = sum_i / n_samples;
            double var_i = 0;
            for (int s = 0; s < n_samples; s++) var_i += (times[i][s] - mean_i) * (times[i][s] - mean_i);

            for (int j = i+1; j < n_bytes; j++) {
                double sum_j = 0;
                for (int s = 0; s < n_samples; s++) sum_j += times[j][s];
                double mean_j = sum_j / n_samples;
                double var_j = 0;
                for (int s = 0; s < n_samples; s++) var_j += (times[j][s] - mean_j) * (times[j][s] - mean_j);

                double pooled_sd = sqrt((var_i + var_j) / (2 * n_samples));
                double effect = fabs(mean_i - mean_j) / (pooled_sd > 0 ? pooled_sd : 1);
                printf("  %s vs %s: effect=%.2f (%.0f vs %.0f us)\n",
                       labels[i], labels[j], effect, mean_i, mean_j);
            }
        }

        [[NSFileManager defaultManager] removeItemAtPath:tmpDir error:nil];
        printf("\n=== Done ===\n");
    }
    return 0;
}
