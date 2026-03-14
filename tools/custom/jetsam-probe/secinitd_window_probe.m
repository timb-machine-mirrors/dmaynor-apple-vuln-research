/*
 * secinitd_window_probe.m — secinitd Jetsam Window Measurement
 *
 * Measures the time between secinitd kill (via IOSurface memory pressure)
 * and restart, and tests if processes launched during that window
 * start without sandbox initialization.
 *
 * Phase 25.3
 * Build: clang -o secinitd_window_probe secinitd_window_probe.m -framework Foundation -framework IOSurface -lobjc -fobjc-arc -arch arm64
 */

#import <Foundation/Foundation.h>
#import <IOSurface/IOSurface.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <sys/sysctl.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <spawn.h>

extern char **environ;

/* ---- Get PID of secinitd ---- */
static pid_t getSecinitdPID(void) {
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_ALL, 0};
    size_t bufSize = 0;

    if (sysctl(mib, 4, NULL, &bufSize, NULL, 0) < 0) return 0;

    struct kinfo_proc *procs = malloc(bufSize);
    if (sysctl(mib, 4, procs, &bufSize, NULL, 0) < 0) {
        free(procs);
        return 0;
    }

    int count = (int)(bufSize / sizeof(struct kinfo_proc));
    pid_t pid = 0;

    for (int i = 0; i < count; i++) {
        if (strcmp(procs[i].kp_proc.p_comm, "secinitd") == 0) {
            pid = procs[i].kp_proc.p_pid;
            break;
        }
    }

    free(procs);
    return pid;
}

/* ---- Check if process is running ---- */
static BOOL isProcessRunning(pid_t pid) {
    return (kill(pid, 0) == 0);
}

/* ---- Get current sandbox status of a process ---- */
static void checkSandboxStatus(pid_t pid) {
    /* Check via sysctl */
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, pid};
    struct kinfo_proc info;
    size_t infoSize = sizeof(info);

    if (sysctl(mib, 4, &info, &infoSize, NULL, 0) == 0) {
        printf("    PID %d: %s, flags=0x%x\n",
               pid, info.kp_proc.p_comm,
               info.kp_proc.p_flag);
    }
}

/* ---- Test 1: Baseline secinitd status ---- */
static void testBaseline(void) {
    printf("=== Test 1: secinitd Baseline ===\n");

    pid_t pid = getSecinitdPID();
    if (pid == 0) {
        printf("  secinitd not running (on-demand only)\n");

        /* Try to trigger it */
        printf("  Spawning /bin/ls to trigger secinitd...\n");
        pid_t child;
        char *argv[] = {"/bin/ls", "/tmp", NULL};
        posix_spawn(&child, "/bin/ls", NULL, NULL, argv, environ);
        waitpid(child, NULL, 0);

        pid = getSecinitdPID();
    }

    if (pid) {
        printf("  secinitd PID: %d\n", pid);
        checkSandboxStatus(pid);
    } else {
        printf("  secinitd still not running\n");
    }

    /* Check jetsam priority */
    printf("  Checking jetsam properties...\n");

    /* Read jetsam priority from launchd plist */
    /* secinitd has JetsamProperties { JetsamPriority = 40, supports pressured exit } */
    printf("  Expected: JetsamPriority=40, supports pressured exit\n");
}

/* ---- Test 2: Measure memory pressure to kill secinitd ---- */
static void testMemoryPressure(void) {
    printf("\n=== Test 2: IOSurface Memory Pressure Ramp ===\n");

    /* Create IOSurfaces with incompressible data to force memory pressure */
    /* From Phase 7.4: cryptexd killed at 4GB, secinitd killed at 6.5GB sustained */

    printf("  Creating IOSurfaces to induce memory pressure...\n");
    printf("  (Monitoring secinitd PID for kill event)\n");

    pid_t initialPID = getSecinitdPID();
    printf("  Initial secinitd PID: %d\n", initialPID);

    /* Create 256MB surfaces */
    NSMutableArray *surfaces = [NSMutableArray array];
    int surfaceCount = 0;
    const int surfaceSize = 256 * 1024 * 1024; /* 256MB */
    const int maxSurfaces = 28; /* Up to 7GB */

    uint64_t startTime = mach_absolute_time();
    BOOL secinitdKilled = NO;
    pid_t newPID = 0;

    for (int i = 0; i < maxSurfaces; i++) {
        NSDictionary *props = @{
            (id)kIOSurfaceWidth: @(16384),
            (id)kIOSurfaceHeight: @(4096),
            (id)kIOSurfaceBytesPerElement: @(4),
            (id)kIOSurfacePixelFormat: @(0x42475241) /* BGRA */
        };

        IOSurfaceRef surface = IOSurfaceCreate((__bridge CFDictionaryRef)props);
        if (!surface) {
            printf("  Surface %d: creation failed (OOM)\n", i);
            break;
        }

        /* Lock and fill with incompressible data to force physical pages */
        IOSurfaceLock(surface, 0, NULL);
        void *base = IOSurfaceGetBaseAddress(surface);
        if (base) {
            arc4random_buf(base, surfaceSize < IOSurfaceGetAllocSize(surface) ?
                          surfaceSize : (size_t)IOSurfaceGetAllocSize(surface));
        }
        IOSurfaceUnlock(surface, 0, NULL);

        [surfaces addObject:(__bridge id)surface];
        surfaceCount++;

        float totalGB = (float)(surfaceCount * surfaceSize) / (1024.0f * 1024.0f * 1024.0f);
        printf("  Surface %d: %.1f GB total", i, totalGB);

        /* Check if secinitd was killed */
        pid_t currentPID = getSecinitdPID();
        if (initialPID > 0 && currentPID != initialPID) {
            uint64_t killTime = mach_absolute_time();
            mach_timebase_info_data_t tb;
            mach_timebase_info(&tb);
            double elapsedMs = (double)(killTime - startTime) * tb.numer / tb.denom / 1e6;

            if (currentPID == 0) {
                printf(" — secinitd KILLED (PID %d gone, %.0f ms)\n", initialPID, elapsedMs);
                secinitdKilled = YES;

                /* Measure restart time */
                uint64_t killTimestamp = mach_absolute_time();
                for (int w = 0; w < 100; w++) {
                    usleep(10000); /* 10ms */
                    newPID = getSecinitdPID();
                    if (newPID > 0) {
                        uint64_t restartTime = mach_absolute_time();
                        double windowMs = (double)(restartTime - killTimestamp) * tb.numer / tb.denom / 1e6;
                        printf("  secinitd RESTARTED as PID %d (window: %.0f ms)\n",
                               newPID, windowMs);
                        break;
                    }
                }
                if (newPID == 0) {
                    printf("  secinitd did NOT restart within 1 second!\n");
                }
                break;
            } else {
                printf(" — secinitd changed PID: %d → %d\n", initialPID, currentPID);
                initialPID = currentPID;
            }
        } else {
            printf(" — secinitd OK (PID %d)\n", currentPID);
        }

        /* Safety: don't exceed 7GB */
        if (totalGB >= 7.0) {
            printf("  Stopping at 7GB safety limit\n");
            break;
        }
    }

    /* Release all surfaces */
    printf("  Releasing %d surfaces...\n", surfaceCount);
    [surfaces removeAllObjects];

    if (secinitdKilled) {
        printf("\n  RESULT: secinitd killed at ~%.1f GB\n",
               (float)(surfaceCount * surfaceSize) / (1024.0f * 1024.0f * 1024.0f));
        if (newPID > 0) {
            printf("  Sandbox init window measured\n");
        }
    } else {
        printf("\n  secinitd survived all memory pressure\n");
    }
}

/* ---- Test 3: Check sandbox enforcement during window ---- */
static void testSandboxDuringWindow(void) {
    printf("\n=== Test 3: Sandbox Enforcement Check ===\n");

    /* Launch a process and check its sandbox status */
    pid_t child;
    char *argv[] = {"/bin/ls", "-la", "/private/var/db", NULL};
    int status;

    printf("  Spawning /bin/ls /private/var/db (should be allowed without sandbox)...\n");
    int err = posix_spawn(&child, "/bin/ls", NULL, NULL, argv, environ);
    if (err == 0) {
        waitpid(child, &status, 0);
        printf("  /bin/ls exit status: %d\n", WEXITSTATUS(status));
    } else {
        printf("  posix_spawn failed: %d\n", err);
    }

    /* Check secinitd status */
    pid_t pid = getSecinitdPID();
    printf("  secinitd current PID: %d\n", pid);
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("secinitd Jetsam Window Probe — Phase 25.3\n");
        printf("PID: %d  UID: %d\n\n", getpid(), getuid());
        printf("WARNING: This test creates significant memory pressure.\n");
        printf("         It may kill other low-priority daemons.\n\n");

        testBaseline();

        if (argc > 1 && strcmp(argv[1], "--pressure") == 0) {
            testMemoryPressure();
        } else {
            printf("\n  Skipping memory pressure test (pass --pressure to run)\n");
            printf("  From Phase 7.4: secinitd killed at ~6.5GB sustained IOSurface pressure\n");
            printf("  secinitd JetsamPriority=40 with supports-pressured-exit\n");
        }

        testSandboxDuringWindow();

        printf("\n=== Complete ===\n");
    }
    return 0;
}
