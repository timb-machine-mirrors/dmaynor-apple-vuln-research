/*
 * jpeg_fuzz_logging.m — V-047 crash minimizer
 * Logs each selector + input size + first 32 bytes of input to disk
 * BEFORE sending to the driver. After panic reboot, the last line
 * in ~/jpeg-fuzz-attempts.log is the crash trigger.
 *
 * Build: clang -framework Foundation -framework IOKit -O2 -fobjc-arc -o jpeg_fuzz_logging jpeg_fuzz_logging.m
 */
#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#include <stdlib.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>

int main() {
    printf("=== V-047 Logging Fuzzer ===\n");
    printf("Log: ~/jpeg-fuzz-attempts.log\n");
    printf("After panic, last line = crash trigger\n\n");

    io_service_t svc = IOServiceGetMatchingService(
        kIOMasterPortDefault, IOServiceMatching("AppleJPEGDriver"));
    if (!svc) { printf("AppleJPEGDriver not found\n"); return 1; }

    io_connect_t conn;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);
    if (kr != KERN_SUCCESS) { printf("Open failed: 0x%x\n", kr); return 1; }
    printf("[+] AppleJPEGDriver opened\n");

    const char *logpath = "/Users/dmaynor/jpeg-fuzz-attempts.log";
    int logfd = open(logpath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (logfd < 0) { perror("open log"); return 1; }

    size_t sizes[] = {4, 8, 16, 32, 64, 128, 256, 512, 1024, 4096};
    int nsizes = sizeof(sizes) / sizeof(sizes[0]);
    int attempt = 0;

    while (1) {
        for (int sel = 0; sel <= 20; sel++) {
            for (int si = 0; si < nsizes; si++) {
                size_t sz = sizes[si];
                char *buf = malloc(sz);
                arc4random_buf(buf, sz);

                /* Log BEFORE sending: attempt, sel, size, first 32 bytes hex */
                char line[256];
                int len = snprintf(line, sizeof(line),
                    "attempt=%d sel=%d sz=%zu hex=", attempt, sel, sz);
                int hexbytes = sz < 32 ? (int)sz : 32;
                for (int i = 0; i < hexbytes; i++) {
                    len += snprintf(line + len, sizeof(line) - len,
                        "%02x", (unsigned char)buf[i]);
                }
                len += snprintf(line + len, sizeof(line) - len, "\n");

                write(logfd, line, len);
                fcntl(logfd, F_FULLFSYNC);  /* hardware flush — APFS barrier */

                char outbuf[4096] = {0};
                size_t outsz = sizeof(outbuf);
                kr = IOConnectCallStructMethod(conn, sel, buf, sz, outbuf, &outsz);
                free(buf);
                attempt++;
            }
        }
        printf("[*] Iteration complete (%d attempts, still alive)\n", attempt);
    }
    return 0;
}
