/*
 * multitouch-feedback-loop.m — Multitouch Command/Response Feedback Loop
 *
 * Sends issueDriverRequest commands (1-19) while monitoring the 2MB
 * shared memory buffer for changes. Detects firmware responses,
 * crashes, or unexpected behavior.
 */
#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <mach/mach.h>
#ifndef kIOMainPortCompat
#define kIOMainPortCompat kIOMasterPortDefault
#endif

static uint8_t *mapSharedMemory(io_connect_t conn, uint32_t type, mach_vm_size_t *size) {
    mach_vm_address_t addr = 0;
    *size = 0;
    IOConnectMapMemory64(conn, type, mach_task_self(), &addr, size, kIOMapAnywhere);
    return (uint8_t *)(uintptr_t)addr;
}

static int compareBuffers(const uint8_t *a, const uint8_t *b, size_t len, size_t *firstDiff) {
    int diffs = 0;
    *firstDiff = 0;
    for (size_t i = 0; i < len; i++) {
        if (a[i] != b[i]) {
            if (diffs == 0) *firstDiff = i;
            diffs++;
        }
    }
    return diffs;
}

int main() {
    @autoreleasepool {
        fprintf(stderr, "=== Multitouch Feedback Loop ===\n\n");
        
        io_service_t svc = IOServiceGetMatchingService(kIOMainPortCompat,
            IOServiceMatching("AppleMultitouchDevice"));
        io_connect_t conn = 0;
        IOServiceOpen(svc, mach_task_self(), 0, &conn);
        IOObjectRelease(svc);
        
        // Map both shared memory regions
        mach_vm_size_t size0 = 0, size16 = 0;
        uint8_t *mem0 = mapSharedMemory(conn, 0, &size0);
        uint8_t *mem16 = mapSharedMemory(conn, 16, &size16);
        
        fprintf(stderr, "Shared memory: type0=%llu bytes, type16=%llu bytes\n", size0, size16);
        if (!mem0 || !mem16) { fprintf(stderr, "Map failed\n"); return 1; }
        
        // Enable frame sending
        uint64_t enable[] = {1};
        IOConnectCallScalarMethod(conn, 0, enable, 1, NULL, NULL);
        fprintf(stderr, "setSendsFrames(1): enabled\n\n");
        
        // Snapshot baseline
        uint8_t *snap0 = malloc(size0);
        uint8_t *snap16 = malloc(size16);
        memcpy(snap0, mem0, size0);
        memcpy(snap16, mem16, size16);
        
        FILE *log = fopen("/Users/dmaynor/code/apple-vuln-research/artifacts/multitouch-feedback.log", "w");
        
        // Send each command (1-19) and monitor for changes
        int validCmds[] = {1, 3, 4, 7, 8, 10, 11, 15, 16, 17, 18, 19};
        int nCmds = 12;
        
        for (int ci = 0; ci < nCmds; ci++) {
            int cmd = validCmds[ci];
            
            // Take pre-command snapshot
            memcpy(snap0, mem0, size0);
            memcpy(snap16, mem16, size16);
            
            // Send command
            uint64_t in[] = {cmd};
            kern_return_t kr = IOConnectCallScalarMethod(conn, 3, in, 1, NULL, NULL);
            
            // Small delay for firmware to respond
            usleep(50000); // 50ms
            
            // Check for changes in both memory regions
            size_t diff0_off = 0, diff16_off = 0;
            int diffs0 = compareBuffers(snap0, mem0, size0, &diff0_off);
            int diffs16 = compareBuffers(snap16, mem16, size16, &diff16_off);
            
            fprintf(stderr, "cmd %2d: kr=0x%x mem0_diffs=%d mem16_diffs=%d",
                    cmd, kr, diffs0, diffs16);
            if (log) fprintf(log, "cmd=%d kr=0x%x diffs0=%d diffs16=%d\n", cmd, kr, diffs0, diffs16);
            
            if (diffs0 > 0) {
                fprintf(stderr, " [MEM0 +0x%zx: %d bytes changed]", diff0_off, diffs0);
                if (log) {
                    fprintf(log, "  mem0 changes at +0x%zx:\n", diff0_off);
                    for (size_t i = diff0_off; i < diff0_off + 64 && i < size0; i++) {
                        if (mem0[i] != snap0[i])
                            fprintf(log, "    +0x%zx: %02x → %02x\n", i, snap0[i], mem0[i]);
                    }
                }
            }
            if (diffs16 > 0) {
                fprintf(stderr, " [MEM16 +0x%zx: %d bytes changed]", diff16_off, diffs16);
                if (log) {
                    fprintf(log, "  mem16 changes at +0x%zx:\n", diff16_off);
                    for (size_t i = diff16_off; i < diff16_off + 64 && i < size16; i++) {
                        if (mem16[i] != snap16[i])
                            fprintf(log, "    +0x%zx: %02x → %02x\n", i, snap16[i], mem16[i]);
                    }
                }
            }
            fprintf(stderr, "\n");
            
            // Check for kernel pointers appearing in memory
            for (size_t i = 0; i + 7 < size0; i += 8) {
                uint64_t v = *(uint64_t *)(mem0 + i);
                if ((v & 0xFFFF000000000000ULL) == 0xFFFFFE0000000000ULL) {
                    fprintf(stderr, "  [!!!KPTR in mem0] +0x%zx: 0x%016llx\n", i, v);
                    if (log) fprintf(log, "  KPTR mem0 +0x%zx: 0x%016llx\n", i, v);
                }
            }
        }
        
        // Now do a rapid-fire stress test
        fprintf(stderr, "\n=== Rapid-fire stress test (1000 commands) ===\n");
        memcpy(snap0, mem0, size0);
        memcpy(snap16, mem16, size16);
        
        for (int i = 0; i < 1000; i++) {
            int cmd = validCmds[i % nCmds];
            uint64_t in[] = {cmd};
            IOConnectCallScalarMethod(conn, 3, in, 1, NULL, NULL);
        }
        
        usleep(100000); // 100ms settle
        
        size_t d0off, d16off;
        int d0 = compareBuffers(snap0, mem0, size0, &d0off);
        int d16 = compareBuffers(snap16, mem16, size16, &d16off);
        fprintf(stderr, "After 1000 commands: mem0_diffs=%d mem16_diffs=%d\n", d0, d16);
        
        if (log) {
            fprintf(log, "\nStress test: 1000 commands, diffs0=%d diffs16=%d\n", d0, d16);
            fclose(log);
        }
        
        free(snap0); free(snap16);
        IOServiceClose(conn);
        fprintf(stderr, "\n=== Done ===\n");
        return 0;
    }
}
