// iosurface_xproc.m — Test IOSurface cross-process lookup isolation
// Tests whether IOSurfaceLookup can access surfaces from other processes
// Build: clang -framework IOSurface -framework Foundation -o iosurface_xproc iosurface_xproc.m
// Run: ./iosurface_xproc

#import <Foundation/Foundation.h>
#import <IOSurface/IOSurface.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>

static void hexdump_line(const uint8_t *data, size_t off, size_t len) {
    printf("  %04zx: ", off);
    for (size_t j = off; j < off + 16 && j < len; j++) printf("%02x ", data[j]);
    printf(" |");
    for (size_t j = off; j < off + 16 && j < len; j++)
        printf("%c", (data[j] >= 0x20 && data[j] < 0x7f) ? data[j] : '.');
    printf("|\n");
}

// Test 1: Child creates surface with known pattern, parent tries to read it
static void test_cross_process_lookup(void) {
    printf("\n=== Test 1: Cross-process IOSurface lookup ===\n");

    int pipe_fd[2];
    pipe(pipe_fd);

    pid_t child = fork();
    if (child == 0) {
        // Child: create IOSurface with pattern, send ID to parent
        close(pipe_fd[0]);

        NSDictionary *props = @{
            (id)kIOSurfaceWidth: @256,
            (id)kIOSurfaceHeight: @256,
            (id)kIOSurfaceBytesPerElement: @4,
            (id)kIOSurfacePixelFormat: @(0x42475241),
        };
        IOSurfaceRef surface = IOSurfaceCreate((CFDictionaryRef)props);
        if (!surface) { printf("[CHILD] Create failed\n"); _exit(1); }

        uint32_t sid = IOSurfaceGetID(surface);

        // Write known pattern
        IOSurfaceLock(surface, 0, NULL);
        uint32_t *p = (uint32_t *)IOSurfaceGetBaseAddress(surface);
        size_t count = IOSurfaceGetAllocSize(surface) / 4;
        for (size_t i = 0; i < count; i++) p[i] = 0xCAFEBABE;
        IOSurfaceUnlock(surface, 0, NULL);

        printf("[CHILD PID=%d] Created IOSurface ID=%u, wrote 0xCAFEBABE pattern\n", getpid(), sid);

        // Send ID to parent
        write(pipe_fd[1], &sid, sizeof(sid));
        close(pipe_fd[1]);

        // Keep alive for parent to lookup
        sleep(5);
        CFRelease(surface);
        _exit(0);
    }

    // Parent: try to lookup child's surface
    close(pipe_fd[1]);
    uint32_t child_sid;
    read(pipe_fd[0], &child_sid, sizeof(child_sid));
    close(pipe_fd[0]);

    usleep(100000); // 100ms for child to stabilize

    printf("[PARENT PID=%d] Trying IOSurfaceLookup(child_id=%u)...\n", getpid(), child_sid);
    IOSurfaceRef foreign = IOSurfaceLookup(child_sid);

    if (foreign) {
        printf("[FINDING] IOSurfaceLookup succeeded for child's surface!\n");
        size_t fSize = IOSurfaceGetAllocSize(foreign);
        printf("  Size: %zu bytes, Width: %zu, Height: %zu\n",
               fSize, IOSurfaceGetWidth(foreign), IOSurfaceGetHeight(foreign));

        IOSurfaceLock(foreign, kIOSurfaceLockReadOnly, NULL);
        uint32_t *p = (uint32_t *)IOSurfaceGetBaseAddress(foreign);
        if (p) {
            size_t cafebabe = 0;
            for (size_t i = 0; i < fSize / 4 && i < 65536; i++) {
                if (p[i] == 0xCAFEBABE) cafebabe++;
            }
            printf("  0xCAFEBABE count: %zu (expected %zu)\n", cafebabe, fSize / 4);
            if (cafebabe > 0) {
                printf("  [CRITICAL] Can READ child's IOSurface data cross-process!\n");
                hexdump_line((uint8_t *)p, 0, 16);
            }
        }
        IOSurfaceUnlock(foreign, kIOSurfaceLockReadOnly, NULL);

        // Can we WRITE?
        IOSurfaceLock(foreign, 0, NULL);
        uint32_t *pw = (uint32_t *)IOSurfaceGetBaseAddress(foreign);
        if (pw) {
            pw[0] = 0xDEADDEAD;
            printf("  [TEST] Wrote 0xDEADDEAD to foreign surface offset 0\n");
        }
        IOSurfaceUnlock(foreign, 0, NULL);

        CFRelease(foreign);
    } else {
        printf("[RESULT] IOSurfaceLookup FAILED — child's surface NOT accessible\n");
    }

    kill(child, SIGTERM);
    waitpid(child, NULL, 0);
}

// Test 2: Create surface, pass Mach port via IOSurfaceCreateMachPort, lookup via port
static void test_mach_port_sharing(void) {
    printf("\n=== Test 2: IOSurface Mach port sharing ===\n");

    NSDictionary *props = @{
        (id)kIOSurfaceWidth: @128,
        (id)kIOSurfaceHeight: @128,
        (id)kIOSurfaceBytesPerElement: @4,
        (id)kIOSurfacePixelFormat: @(0x42475241),
    };
    IOSurfaceRef surface = IOSurfaceCreate((CFDictionaryRef)props);
    if (!surface) { printf("[SKIP] Create failed\n"); return; }

    uint32_t sid = IOSurfaceGetID(surface);

    // Write pattern
    IOSurfaceLock(surface, 0, NULL);
    memset(IOSurfaceGetBaseAddress(surface), 0x42, IOSurfaceGetAllocSize(surface));
    IOSurfaceUnlock(surface, 0, NULL);

    // Create Mach port for the surface
    mach_port_t port = IOSurfaceCreateMachPort(surface);
    printf("Surface ID=%u, Mach port=%u\n", sid, port);

    if (port != MACH_PORT_NULL) {
        // In same process, recreate from port
        IOSurfaceRef recreated = IOSurfaceLookupFromMachPort(port);
        if (recreated) {
            IOSurfaceLock(recreated, kIOSurfaceLockReadOnly, NULL);
            uint8_t *p = (uint8_t *)IOSurfaceGetBaseAddress(recreated);
            size_t nonzero = 0;
            size_t sz = IOSurfaceGetAllocSize(recreated);
            for (size_t i = 0; i < sz && i < 1024; i++) if (p[i] == 0x42) nonzero++;
            printf("  Recreated from port: %zu bytes, pattern match: %zu/1024\n", sz, nonzero);
            IOSurfaceUnlock(recreated, kIOSurfaceLockReadOnly, NULL);
            CFRelease(recreated);
        }
        mach_port_deallocate(mach_task_self(), port);
    }

    CFRelease(surface);
}

// Test 3: Scan high IOSurface IDs (system surfaces from WindowServer etc.)
static void test_system_surface_scan(void) {
    printf("\n=== Test 3: System IOSurface scan (IDs 1-2000) ===\n");

    int found = 0;
    for (uint32_t i = 1; i <= 2000; i++) {
        IOSurfaceRef s = IOSurfaceLookup(i);
        if (s) {
            found++;
            size_t sz = IOSurfaceGetAllocSize(s);
            uint32_t w = (uint32_t)IOSurfaceGetWidth(s);
            uint32_t h = (uint32_t)IOSurfaceGetHeight(s);
            OSType fmt = IOSurfaceGetPixelFormat(s);
            uint32_t seed = IOSurfaceGetSeed(s);

            printf("[FOUND] ID=%4u: %ux%u fmt=0x%08x alloc=%zu seed=%u",
                   i, w, h, fmt, sz, seed);

            // Try to read
            IOSurfaceLock(s, kIOSurfaceLockReadOnly, NULL);
            void *addr = IOSurfaceGetBaseAddress(s);
            if (addr && sz > 0) {
                uint8_t *p = (uint8_t *)addr;
                size_t nonzero = 0;
                for (size_t j = 0; j < sz && j < 4096; j++) if (p[j]) nonzero++;
                printf(" data=%zu/%zu", nonzero, sz < 4096 ? sz : (size_t)4096);
                if (nonzero > 100 && found <= 3) {
                    printf("\n");
                    hexdump_line(p, 0, sz);
                    hexdump_line(p, 16, sz);
                    hexdump_line(p, 32, sz);
                }
            }
            IOSurfaceUnlock(s, kIOSurfaceLockReadOnly, NULL);
            printf("\n");

            CFRelease(s);
        }
    }
    printf("\n[RESULT] Found %d IOSurfaces in range 1-2000\n", found);
}

// Test 4: Surface created then creator dies — check for stale data
static void test_orphan_surface(void) {
    printf("\n=== Test 4: Orphaned IOSurface (creator exits) ===\n");

    int pipe_fd[2];
    pipe(pipe_fd);

    pid_t child = fork();
    if (child == 0) {
        close(pipe_fd[0]);
        NSDictionary *props = @{
            (id)kIOSurfaceWidth: @512,
            (id)kIOSurfaceHeight: @512,
            (id)kIOSurfaceBytesPerElement: @4,
            (id)kIOSurfacePixelFormat: @(0x42475241),
        };
        IOSurfaceRef surface = IOSurfaceCreate((CFDictionaryRef)props);
        uint32_t sid = IOSurfaceGetID(surface);

        // Write secret pattern
        IOSurfaceLock(surface, 0, NULL);
        uint8_t *p = (uint8_t *)IOSurfaceGetBaseAddress(surface);
        // Write "SECRET_DATA_FROM_CHILD_PROCESS" repeated
        const char *secret = "SECRET_DATA_FROM_CHILD_PID_XXXX";
        size_t slen = strlen(secret);
        for (size_t i = 0; i < IOSurfaceGetAllocSize(surface); i++) {
            p[i] = secret[i % slen];
        }
        IOSurfaceUnlock(surface, 0, NULL);

        write(pipe_fd[1], &sid, sizeof(sid));
        close(pipe_fd[1]);

        // Exit immediately — orphan the surface
        // DON'T CFRelease — let the OS clean up
        _exit(0);
    }

    close(pipe_fd[1]);
    uint32_t orphan_sid;
    read(pipe_fd[0], &orphan_sid, sizeof(orphan_sid));
    close(pipe_fd[0]);

    waitpid(child, NULL, 0); // Wait for child to die
    usleep(500000); // 500ms for kernel cleanup

    printf("[PARENT] Child exited. Trying IOSurfaceLookup(%u)...\n", orphan_sid);
    IOSurfaceRef orphan = IOSurfaceLookup(orphan_sid);
    if (orphan) {
        printf("[FINDING] Orphaned surface still accessible after creator exit!\n");
        size_t sz = IOSurfaceGetAllocSize(orphan);

        IOSurfaceLock(orphan, kIOSurfaceLockReadOnly, NULL);
        uint8_t *p = (uint8_t *)IOSurfaceGetBaseAddress(orphan);
        if (p) {
            // Check for SECRET pattern
            int has_secret = 0;
            for (size_t i = 0; i + 6 <= sz && i < 4096; i++) {
                if (memcmp(p + i, "SECRET", 6) == 0) { has_secret = 1; break; }
            }
            if (has_secret) {
                printf("[CRITICAL] Orphaned surface contains child's SECRET data!\n");
                hexdump_line(p, 0, sz);
                hexdump_line(p, 16, sz);
                hexdump_line(p, 32, sz);
            } else {
                size_t nonzero = 0;
                for (size_t i = 0; i < sz && i < 4096; i++) if (p[i]) nonzero++;
                printf("  Surface has %zu non-zero bytes in first 4K (secret pattern: %s)\n",
                       nonzero, has_secret ? "YES" : "no");
            }
        }
        IOSurfaceUnlock(orphan, kIOSurfaceLockReadOnly, NULL);
        CFRelease(orphan);
    } else {
        printf("[RESULT] Orphaned surface NOT accessible — properly cleaned up\n");
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("IOSurface Cross-Process Probe — Phase 14.1\n");
        printf("PID: %d, UID: %d\n\n", getpid(), getuid());

        test_cross_process_lookup();
        test_mach_port_sharing();
        test_system_surface_scan();
        test_orphan_surface();

        printf("\n=== IOSurface Cross-Process Probe complete ===\n");
    }
    return 0;
}
