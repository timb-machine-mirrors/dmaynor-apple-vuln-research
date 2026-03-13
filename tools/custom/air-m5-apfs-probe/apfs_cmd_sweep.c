/*
 * apfs_cmd_sweep.c — Sweep APFS selector 10 command byte and check output
 * Error 0xc001 is custom APFS, 0xe00002c0 = ExclusiveAccess
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <IOKit/IOKitLib.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>
#include <sys/time.h>

static io_connect_t open_apfs(int type) {
    CFMutableDictionaryRef match = IOServiceMatching("AppleAPFSContainer");
    if (!match) return 0;
    io_iterator_t iter;
    IOServiceGetMatchingServices(kIOMainPortDefault, match, &iter);
    io_service_t svc = IOIteratorNext(iter);
    IOObjectRelease(iter);
    if (!svc) return 0;
    io_connect_t conn = 0;
    IOServiceOpen(svc, mach_task_self(), type, &conn);
    IOObjectRelease(svc);
    return conn;
}

static const char* apfs_err(kern_return_t kr) {
    switch (kr) {
        case 0: return "SUCCESS";
        case 0xc001: return "APFS_C001";
        case 0xe00002bc: return "BadArg";
        case 0xe00002c0: return "ExclusiveAccess";
        case 0xe00002c1: return "NotPrivileged";
        case 0xe00002c2: return "Unsupported";
        case 0xe00002be: return "NotPermitted";
        case 0xe00002cd: return "NotReady";
        default: return "Unknown";
    }
}

int main(void) {
    printf("=== APFS Selector 10 Command Byte Sweep ===\n\n");

    io_connect_t conn = open_apfs(0);
    if (!conn) { printf("FAILED to open\n"); return 1; }

    // Sweep first byte 0x00-0xFF
    printf("=== Sweep command byte (first byte of struct-16) ===\n");
    int by_error[256] = {0};
    kern_return_t errors[256];

    for (int cmd = 0; cmd < 256; cmd++) {
        uint8_t buf[16] = {0};
        buf[0] = cmd;
        char outbuf[4096];
        memset(outbuf, 0xAA, sizeof(outbuf)); // canary
        size_t outsize = sizeof(outbuf);

        kern_return_t kr = IOConnectCallStructMethod(conn, 10, buf, 16, outbuf, &outsize);
        errors[cmd] = kr;

        // Check if output changed from canary
        int changed = 0;
        for (size_t j = 0; j < outsize; j++) {
            if ((unsigned char)outbuf[j] != 0xAA) { changed = 1; break; }
        }

        if (kr != errors[0] || changed) {
            printf("  cmd 0x%02x: 0x%08x %-20s outsize=%zu changed=%s\n",
                   cmd, kr, apfs_err(kr), outsize, changed ? "YES" : "no");
        }
    }

    // Print summary of error distribution
    printf("\n=== Error distribution ===\n");
    for (int cmd = 0; cmd < 256; cmd++) {
        kern_return_t kr = errors[cmd];
        by_error[kr & 0xFF]++;
    }

    // Group by error
    printf("  APFS_C001 (0xc001):      ");
    int c001 = 0; for (int i = 0; i < 256; i++) if (errors[i] == 0xc001) c001++;
    printf("%d commands\n", c001);

    printf("  ExclusiveAccess (0xc0):   ");
    int exc = 0; for (int i = 0; i < 256; i++) if (errors[i] == 0xe00002c0) exc++;
    printf("%d commands\n", exc);

    printf("  Unsupported (0xc2):       ");
    int unsup = 0; for (int i = 0; i < 256; i++) if (errors[i] == 0xe00002c2) unsup++;
    printf("%d commands\n", unsup);

    printf("  Other:                    ");
    int other = 0; for (int i = 0; i < 256; i++) if (errors[i] != 0xc001 && errors[i] != 0xe00002c0 && errors[i] != 0xe00002c2) other++;
    printf("%d commands\n", other);

    // Sweep second byte for cmd=0 (APFS_C001)
    printf("\n=== Sweep second byte for cmd=0x00 ===\n");
    for (int b1 = 0; b1 < 256; b1++) {
        uint8_t buf[16] = {0x00, (uint8_t)b1};
        char outbuf[4096];
        memset(outbuf, 0, sizeof(outbuf));
        size_t outsize = sizeof(outbuf);

        kern_return_t kr = IOConnectCallStructMethod(conn, 10, buf, 16, outbuf, &outsize);
        if (kr != 0xc001) {
            printf("  byte1=0x%02x: 0x%08x %-20s\n", b1, kr, apfs_err(kr));
        }
    }

    // Try larger structs for cmd=0
    printf("\n=== Struct size variation for cmd=0x00 ===\n");
    for (size_t sz = 4; sz <= 4096; sz *= 2) {
        uint8_t *buf = calloc(1, sz);
        char outbuf[8192];
        memset(outbuf, 0xBB, sizeof(outbuf));
        size_t outsize = sizeof(outbuf);

        kern_return_t kr = IOConnectCallStructMethod(conn, 10, buf, sz, outbuf, &outsize);

        // Check output for data
        int nonzero = 0;
        for (size_t j = 0; j < outsize && j < 8192; j++)
            if ((unsigned char)outbuf[j] != 0xBB) nonzero++;

        printf("  size %4zu: 0x%08x %-15s outsize=%zu changed_bytes=%d\n",
               sz, kr, apfs_err(kr), outsize, nonzero);
        free(buf);
    }

    // Test ExclusiveAccess commands with different struct formats
    printf("\n=== ExclusiveAccess commands (0x0A) — format exploration ===\n");
    uint8_t exc_cmds[] = {0x0A, 0x10, 0x20, 0x30, 0x40, 0x50};
    for (int e = 0; e < sizeof(exc_cmds); e++) {
        for (size_t sz = 4; sz <= 256; sz *= 2) {
            uint8_t *buf = calloc(1, sz);
            buf[0] = exc_cmds[e];
            char outbuf[4096] = {0};
            size_t outsize = sizeof(outbuf);

            kern_return_t kr = IOConnectCallStructMethod(conn, 10, buf, sz, outbuf, &outsize);
            if (kr != 0xe00002c0) {
                printf("  cmd=0x%02x size=%zu: 0x%08x %-15s\n", exc_cmds[e], sz, kr, apfs_err(kr));
            }
            free(buf);
        }
    }

    // Test other selectors with struct-16 more carefully (check for output data)
    printf("\n=== All selectors: struct-16 with output check ===\n");
    for (uint32_t sel = 0; sel < 64; sel++) {
        uint8_t inbuf[16] = {0};
        char outbuf[8192];
        memset(outbuf, 0xCC, sizeof(outbuf));
        size_t outsize = sizeof(outbuf);

        kern_return_t kr = IOConnectCallStructMethod(conn, sel, inbuf, 16, outbuf, &outsize);
        if (kr != 0xe00002c2) {
            int changed = 0;
            for (size_t j = 0; j < outsize && j < 8192; j++)
                if ((unsigned char)outbuf[j] != 0xCC) changed++;

            printf("  sel %2d: 0x%08x %-15s outsize=%zu changed=%d\n",
                   sel, kr, apfs_err(kr), outsize, changed);
        }
    }

    // Volume operations — try opening AppleAPFSVolume UserClient
    printf("\n=== AppleAPFSVolume UserClient access ===\n");
    CFMutableDictionaryRef vmatch = IOServiceMatching("AppleAPFSVolume");
    if (vmatch) {
        io_iterator_t viter;
        IOServiceGetMatchingServices(kIOMainPortDefault, vmatch, &viter);
        io_service_t vol;
        int count = 0;
        while ((vol = IOIteratorNext(viter)) && count < 5) {
            io_name_t name;
            IORegistryEntryGetName(vol, name);
            printf("  %s:", name);

            for (int t = 0; t < 5; t++) {
                io_connect_t vc = 0;
                kern_return_t vkr = IOServiceOpen(vol, mach_task_self(), t, &vc);
                if (vkr == 0) {
                    printf(" type%d=OK", t);

                    // Quick selector sweep
                    int working = 0;
                    for (uint32_t s = 0; s < 16; s++) {
                        uint64_t out[4] = {0};
                        uint32_t oc = 4;
                        kern_return_t skr = IOConnectCallScalarMethod(vc, s, NULL, 0, out, &oc);
                        if (skr != 0xe00002c2) working++;
                    }
                    printf("(%d sels)", working);
                    IOServiceClose(vc);
                } else {
                    printf(" type%d=0x%x", t, vkr);
                }
            }
            printf("\n");
            IOObjectRelease(vol);
            count++;
        }
        IOObjectRelease(viter);
    }

    IOServiceClose(conn);
    printf("\n=== DONE ===\n");
    return 0;
}
