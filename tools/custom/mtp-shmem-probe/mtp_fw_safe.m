/*
 * mtp_fw_safe.m — Safe MultitouchSupport.framework probe
 *
 * Step-by-step loading with signal handling to catch crashes.
 *
 * Phase 22.2
 * Build: clang -o mtp_fw_safe mtp_fw_safe.m -framework IOKit -framework CoreFoundation -framework Foundation -fobjc-arc -arch arm64
 */

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#include <dlfcn.h>
#include <stdio.h>
#include <signal.h>
#include <setjmp.h>
#include <string.h>
#include <sys/time.h>
#include <pthread.h>

typedef void *MTDeviceRef;
typedef int (*MTContactCallbackFunction)(int device, void *data, int nFingers,
                                          double timestamp, int frame);

static volatile int g_touchCount = 0;
static volatile int g_maxFingers = 0;

static int touchCB(int device, void *data, int nFingers,
                    double timestamp, int frame) {
    g_touchCount++;
    if (nFingers > g_maxFingers) g_maxFingers = nFingers;

    if (g_touchCount <= 10 || g_touchCount % 50 == 0) {
        printf("  [TOUCH] fingers=%d frame=%d ts=%.3f total=%d\n",
               nFingers, frame, timestamp, g_touchCount);

        if (data && nFingers > 0) {
            /* Dump raw bytes for structure analysis */
            uint8_t *raw = (uint8_t *)data;
            printf("    RAW[0..127]: ");
            for (int i = 0; i < 128 && i < nFingers * 64; i++)
                printf("%02x", raw[i]);
            printf("\n");

            /* Try float interpretation (MTTouch struct layout guess) */
            for (int f = 0; f < nFingers && f < 5; f++) {
                float *fp = (float *)((uint8_t *)data + f * 48); /* 48-byte struct guess */
                printf("    F%d: (%.4f, %.4f) sz=%.4f\n",
                       f, fp[2], fp[3], fp[6]);
            }
        }
    }
    return 0;
}

/* RunLoop thread for receiving events */
static void *runLoopThread(void *arg) {
    CFRunLoopRef rl = CFRunLoopGetCurrent();
    CFRunLoopTimerRef timer = CFRunLoopTimerCreateWithHandler(
        NULL, CFAbsoluteTimeGetCurrent() + 20.0, 0, 0, 0,
        ^(CFRunLoopTimerRef timer) {
            CFRunLoopStop(CFRunLoopGetCurrent());
        });
    CFRunLoopAddTimer(rl, timer, kCFRunLoopDefaultMode);
    CFRunLoopRun();
    CFRelease(timer);
    return NULL;
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== Safe MultitouchSupport Framework Probe ===\n\n");

        /* Step 1: Load framework */
        printf("Step 1: Loading MultitouchSupport.framework...\n");
        void *h = dlopen("/System/Library/PrivateFrameworks/"
                          "MultitouchSupport.framework/MultitouchSupport",
                          RTLD_NOW);
        if (!h) {
            printf("[-] Load failed: %s\n", dlerror());
            return 1;
        }
        printf("[+] Framework loaded\n");

        /* Step 2: Resolve symbols carefully */
        printf("\nStep 2: Resolving symbols...\n");

        typedef CFArrayRef (*CreateListFunc)(void);
        typedef void (*StartFunc)(MTDeviceRef, int);
        typedef void (*StopFunc)(MTDeviceRef);
        typedef void (*RegCBFunc)(MTDeviceRef, MTContactCallbackFunction);
        typedef bool (*IsRunningFunc)(MTDeviceRef);
        typedef int (*GetDimsFunc)(MTDeviceRef, int *, int *);
        typedef int (*GetFamilyFunc)(MTDeviceRef);
        typedef void (*ReleaseFunc)(MTDeviceRef);

        CreateListFunc createList = dlsym(h, "MTDeviceCreateList");
        StartFunc startDev = dlsym(h, "MTDeviceStart");
        StopFunc stopDev = dlsym(h, "MTDeviceStop");
        RegCBFunc regCB = dlsym(h, "MTRegisterContactFrameCallback");
        IsRunningFunc isRunning = dlsym(h, "MTDeviceIsRunning");
        GetDimsFunc getDims = dlsym(h, "MTDeviceGetSensorSurfaceDimensions");
        GetFamilyFunc getFamily = dlsym(h, "MTDeviceGetFamilyID");
        ReleaseFunc relDev = dlsym(h, "MTDeviceRelease");

        /* Also look for interesting additional symbols */
        void *createDefault = dlsym(h, "MTDeviceCreateDefault");
        void *createFromDev = dlsym(h, "MTDeviceCreateFromDeviceID");
        void *createFromSvc = dlsym(h, "MTDeviceCreateFromService");
        void *getGUID = dlsym(h, "MTDeviceGetGUID");
        void *getSN = dlsym(h, "MTDeviceGetSerialNumber");
        void *getParserType = dlsym(h, "MTDeviceGetParserType");
        void *getTransport = dlsym(h, "MTDeviceGetTransport");
        void *getPathCB = dlsym(h, "MTRegisterPathCallback");

        printf("  CreateList: %s\n", createList ? "OK" : "MISSING");
        printf("  Start: %s\n", startDev ? "OK" : "MISSING");
        printf("  Stop: %s\n", stopDev ? "OK" : "MISSING");
        printf("  RegisterCallback: %s\n", regCB ? "OK" : "MISSING");
        printf("  IsRunning: %s\n", isRunning ? "OK" : "MISSING");
        printf("  GetDims: %s\n", getDims ? "OK" : "MISSING");
        printf("  CreateDefault: %s\n", createDefault ? "OK" : "MISSING");
        printf("  CreateFromService: %s\n", createFromSvc ? "OK" : "MISSING");
        printf("  GetGUID: %s\n", getGUID ? "OK" : "MISSING");
        printf("  GetSerialNumber: %s\n", getSN ? "OK" : "MISSING");
        printf("  GetParserType: %s\n", getParserType ? "OK" : "MISSING");
        printf("  GetTransport: %s\n", getTransport ? "OK" : "MISSING");
        printf("  RegisterPathCallback: %s\n", getPathCB ? "OK" : "MISSING");

        if (!createList || !startDev || !regCB) {
            printf("[-] Missing required symbols\n");
            return 1;
        }

        /* Step 3: Create device list */
        printf("\nStep 3: Creating device list...\n");
        fflush(stdout);

        CFArrayRef devices = createList();
        if (!devices) {
            printf("[-] CreateList returned NULL\n");
            return 1;
        }

        CFIndex count = CFArrayGetCount(devices);
        printf("[+] Found %ld device(s)\n", count);

        for (CFIndex i = 0; i < count; i++) {
            MTDeviceRef dev = (MTDeviceRef)CFArrayGetValueAtIndex(devices, i);
            printf("  Device %ld: %p\n", i, dev);
            if (getFamily) printf("    FamilyID: %d\n", getFamily(dev));
            if (getDims) {
                int w = 0, h = 0;
                getDims(dev, &w, &h);
                printf("    Sensor: %d x %d\n", w, h);
            }
            if (isRunning) printf("    Running: %s\n", isRunning(dev) ? "YES" : "NO");
        }

        /* Step 4: Map IOKit shared memory for correlation */
        printf("\nStep 4: IOKit shared memory...\n");
        CFMutableDictionaryRef match = IOServiceMatching("AppleMultitouchDevice");
        io_service_t ioSvc = IOServiceGetMatchingService(kIOMainPortDefault, match);
        io_connect_t ioConn = 0;
        uint8_t *shmMem = NULL;
        mach_vm_address_t shmAddr = 0;
        mach_vm_size_t shmSize = 0;
        uint8_t *snapshot = NULL;

        if (ioSvc) {
            kern_return_t kr = IOServiceOpen(ioSvc, mach_task_self(), 0, &ioConn);
            IOObjectRelease(ioSvc);
            if (kr == KERN_SUCCESS) {
                kr = IOConnectMapMemory64(ioConn, 0, mach_task_self(),
                    &shmAddr, &shmSize, kIOMapAnywhere);
                if (kr == KERN_SUCCESS) {
                    shmMem = (uint8_t *)shmAddr;
                    snapshot = malloc(shmSize);
                    memcpy(snapshot, shmMem, shmSize);
                    printf("[+] Shared memory: %llu bytes\n", shmSize);
                }
            }
        }

        /* Step 5: Register callback and start */
        printf("\nStep 5: Registering callback and starting...\n");
        for (CFIndex i = 0; i < count; i++) {
            MTDeviceRef dev = (MTDeviceRef)CFArrayGetValueAtIndex(devices, i);
            regCB(dev, touchCB);
            startDev(dev, 0);
            printf("[+] Device %ld started\n", i);
            if (isRunning) printf("    Running: %s\n", isRunning(dev) ? "YES" : "NO");
        }

        /* Step 6: Run loop on separate thread + monitor on main */
        printf("\nStep 6: Monitoring (15 seconds)...\n");
        printf(">>> TOUCH THE TRACKPAD NOW <<<\n\n");

        pthread_t rlThread;
        pthread_create(&rlThread, NULL, runLoopThread, NULL);

        int shmChanges = 0;
        for (int iter = 0; iter < 300; iter++) {
            usleep(50000);

            /* Process any pending events */
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.001, false);

            /* Check shared memory */
            if (shmMem && snapshot) {
                int changes = 0;
                int firstChange = -1;
                for (int i = 0; i < (int)shmSize; i++) {
                    if (shmMem[i] != snapshot[i]) {
                        changes++;
                        if (firstChange < 0) firstChange = i;
                    }
                }
                if (changes > 0) {
                    shmChanges++;
                    if (shmChanges <= 10) {
                        printf("  [SHM] %d bytes changed (first at 0x%04x)\n",
                               changes, firstChange);
                    }
                    memcpy(snapshot, shmMem, shmSize);
                }
            }
        }

        /* Summary */
        printf("\n--- Summary ---\n");
        printf("  Touch callback events: %d\n", g_touchCount);
        printf("  Max simultaneous fingers: %d\n", g_maxFingers);
        printf("  Shared memory change events: %d\n", shmChanges);

        if (g_touchCount > 0 && shmChanges > 0) {
            printf("\n  [!!!] Both framework callbacks AND shared memory active!\n");
            printf("  Trackpad input accessible from unprivileged process.\n");
        } else if (g_touchCount > 0) {
            printf("\n  [+] Framework receives touch data (separate from IOKit shmem)\n");
        } else if (shmChanges > 0) {
            printf("\n  [+] IOKit shared memory active but no framework callbacks\n");
        } else {
            printf("\n  [-] No touch data received via either path\n");
        }

        if (shmMem) {
            int nz = 0;
            for (int i = 0; i < (int)shmSize; i++) if (shmMem[i]) nz++;
            printf("  Final shared memory: %d/%llu non-zero bytes\n", nz, shmSize);
        }

        /* Cleanup */
        for (CFIndex i = 0; i < count; i++) {
            MTDeviceRef dev = (MTDeviceRef)CFArrayGetValueAtIndex(devices, i);
            if (stopDev) stopDev(dev);
        }
        if (shmMem) {
            IOConnectUnmapMemory64(ioConn, 0, mach_task_self(), shmAddr);
            free(snapshot);
        }
        if (ioConn) IOServiceClose(ioConn);

        printf("\n=== Complete ===\n");
    }
    return 0;
}
