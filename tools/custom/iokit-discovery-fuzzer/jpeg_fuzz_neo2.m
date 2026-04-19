/*
 * jpeg_fuzz_neo2.m — Targeted AppleJPEGDriver fuzzer for Neo #2 (sacrificial)
 * Reproduces V-047 kernel panic. No blocklist. WILL kernel panic.
 *
 * Build: clang -framework Foundation -framework IOKit -O2 -fobjc-arc -o jpeg_fuzz_neo2 jpeg_fuzz_neo2.m
 */
#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#include <stdlib.h>
#include <time.h>

int main() {
    printf("=== V-047 AppleJPEGDriver Targeted Fuzzer (Neo #2) ===\n");
    printf("PID: %d, UID: %d\n", getpid(), getuid());

    io_service_t svc = IOServiceGetMatchingService(
        kIOMasterPortDefault, IOServiceMatching("AppleJPEGDriver"));
    if (!svc) { printf("AppleJPEGDriver not found\n"); return 1; }

    io_connect_t conn;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);
    if (kr != KERN_SUCCESS) { printf("Open failed: 0x%x\n", kr); return 1; }
    printf("[+] AppleJPEGDriver opened (conn=0x%x)\n", conn);

    size_t sizes[] = {4, 8, 16, 32, 64, 128, 256, 512, 1024, 4096};
    int nsizes = sizeof(sizes)/sizeof(sizes[0]);

    printf("[*] Fuzzing selectors 0-20 with random struct data...\n");
    int iter = 0;
    while (1) {
        for (int sel = 0; sel <= 20; sel++) {
            for (int si = 0; si < nsizes; si++) {
                size_t sz = sizes[si];
                char *buf = malloc(sz);
                arc4random_buf(buf, sz);
                char outbuf[4096] = {0};
                size_t outsz = sizeof(outbuf);
                kr = IOConnectCallStructMethod(conn, sel, buf, sz, outbuf, &outsz);
                free(buf);
            }
        }
        iter++;
        printf("[*] Completed iteration %d (still alive)\n", iter);
    }
    return 0;
}
