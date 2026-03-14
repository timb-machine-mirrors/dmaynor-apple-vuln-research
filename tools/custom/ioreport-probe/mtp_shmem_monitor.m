/*
 * mtp_shmem_monitor.m — Monitor AppleMultitouchDevice shared memory
 *
 * Maps the 65KB shared memory region and monitors for changes that
 * correlate with trackpad touches. If the shared memory contains
 * touch event data, this is a TCC-free input monitoring side-channel.
 *
 * Build: clang -o mtp_shmem_monitor mtp_shmem_monitor.m -framework IOKit -framework CoreFoundation -framework Foundation -fobjc-arc
 */

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <sys/time.h>
#import <string.h>

static uint64_t now_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000ULL + tv.tv_usec;
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== AppleMultitouchDevice Shared Memory Monitor ===\n\n");

        CFMutableDictionaryRef match = IOServiceMatching("AppleMultitouchDevice");
        io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
        if (!svc) { printf("Service not found\n"); return 1; }

        io_connect_t conn;
        kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
        if (kr != KERN_SUCCESS) { printf("Open failed: 0x%x\n", kr); return 1; }

        /* Map shared memory */
        mach_vm_address_t addr = 0;
        mach_vm_size_t size = 0;
        kr = IOConnectMapMemory64(conn, 0, mach_task_self(),
            &addr, &size, kIOMapAnywhere);
        if (kr != KERN_SUCCESS) { printf("Map failed: 0x%x\n", kr); return 1; }

        printf("Mapped %llu bytes at 0x%llx\n", size, addr);
        uint8_t *mem = (uint8_t *)addr;

        /* Analyze header structure */
        printf("\n--- Header Analysis ---\n");
        uint32_t *u32 = (uint32_t *)mem;
        printf("  [0x00] u32: 0x%08x (%u)\n", u32[0], u32[0]);
        printf("  [0x04] u32: 0x%08x (%u)\n", u32[1], u32[1]);
        printf("  [0x08] u32: 0x%08x (%u)\n", u32[2], u32[2]);
        printf("  [0x0C] u32: 0x%08x (%u)\n", u32[3], u32[3]);
        printf("  [0x10] u32: 0x%08x (%u)\n", u32[4], u32[4]);

        /* Scan for non-zero regions */
        printf("\n--- Non-Zero Region Scan ---\n");
        int firstNZ = -1, lastNZ = -1, nzCount = 0;
        for (int i = 0; i < (int)size; i++) {
            if (mem[i] != 0) {
                if (firstNZ < 0) firstNZ = i;
                lastNZ = i;
                nzCount++;
            }
        }
        printf("  Non-zero bytes: %d / %d\n", nzCount, (int)size);
        printf("  First non-zero at: 0x%x\n", firstNZ);
        printf("  Last non-zero at: 0x%x\n", lastNZ);

        if (nzCount > 0 && nzCount < 200) {
            printf("  Non-zero data:\n    ");
            for (int i = firstNZ; i <= lastNZ && i < (int)size; i++) {
                if (mem[i]) printf("[0x%04x]=%02x ", i, mem[i]);
            }
            printf("\n");
        }

        /* Take snapshot */
        uint8_t *snapshot = malloc(size);
        memcpy(snapshot, mem, size);

        /* Monitor for changes */
        printf("\n--- Monitoring for Changes (%d seconds) ---\n",
            argc > 1 ? atoi(argv[1]) : 10);
        printf("Touch the trackpad to test...\n\n");

        int duration = argc > 1 ? atoi(argv[1]) : 10;
        int iterations = duration * 20; /* 50ms intervals */

        for (int iter = 0; iter < iterations; iter++) {
            usleep(50000); /* 50ms */

            /* Compare with previous snapshot */
            int changes = 0;
            int changeOffset = -1;
            for (int i = 0; i < (int)size; i++) {
                if (mem[i] != snapshot[i]) {
                    changes++;
                    if (changeOffset < 0) changeOffset = i;
                }
            }

            if (changes > 0) {
                printf("  [%5.2fs] %d bytes changed (first at 0x%04x)\n",
                    iter * 0.05, changes, changeOffset);

                /* Show first 8 changed offsets */
                int shown = 0;
                for (int i = 0; i < (int)size && shown < 8; i++) {
                    if (mem[i] != snapshot[i]) {
                        printf("    [0x%04x] %02x → %02x", i, snapshot[i], mem[i]);

                        /* Check if this looks like coordinate data */
                        if (i % 4 == 0 && i + 3 < (int)size) {
                            uint32_t oldVal = *(uint32_t *)(snapshot + i);
                            uint32_t newVal = *(uint32_t *)(mem + i);
                            float *fp = (float *)(mem + i);
                            printf(" (u32: %u→%u, float: %.2f)", oldVal, newVal, *fp);
                        }
                        printf("\n");
                        shown++;
                    }
                }

                /* Update snapshot */
                memcpy(snapshot, mem, size);
            }
        }

        /* Final state */
        printf("\n--- Final Non-Zero Scan ---\n");
        nzCount = 0;
        firstNZ = -1;
        lastNZ = -1;
        for (int i = 0; i < (int)size; i++) {
            if (mem[i] != 0) {
                if (firstNZ < 0) firstNZ = i;
                lastNZ = i;
                nzCount++;
            }
        }
        printf("  Non-zero bytes: %d / %d\n", nzCount, (int)size);

        free(snapshot);
        IOConnectUnmapMemory64(conn, 0, mach_task_self(), addr);
        IOServiceClose(conn);
        IOObjectRelease(svc);
        printf("\n=== Complete ===\n");
    }
    return 0;
}
