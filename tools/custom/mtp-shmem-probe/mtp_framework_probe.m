/*
 * mtp_framework_probe.m — MultitouchSupport.framework Probe
 *
 * Uses Apple's private MultitouchSupport framework to register for touch
 * events and see if this populates the IOKit shared memory region.
 *
 * Phase 22.2 — MTP Shared Memory Activation
 * Build: clang -o mtp_framework_probe mtp_framework_probe.m -framework IOKit -framework CoreFoundation -framework Foundation -fobjc-arc -F /System/Library/PrivateFrameworks -framework MultitouchSupport
 */

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>

/* MultitouchSupport.framework types (private) */
typedef void *MTDeviceRef;
typedef void *MTTouch;

/* Touch callback signature */
typedef int (*MTContactCallbackFunction)(int device, void *data, int nFingers,
                                          double timestamp, int frame);

/* Private API function pointers */
typedef CFArrayRef (*MTDeviceCreateListFunc)(void);
typedef void (*MTDeviceStartFunc)(MTDeviceRef, int);
typedef void (*MTDeviceStopFunc)(MTDeviceRef);
typedef void (*MTRegisterContactFrameCallbackFunc)(MTDeviceRef, MTContactCallbackFunction);
typedef void (*MTRegisterContactFrameCallbackWithRefconFunc)(MTDeviceRef,
    MTContactCallbackFunction, void *);
typedef bool (*MTDeviceIsRunningFunc)(MTDeviceRef);
typedef int (*MTDeviceGetSensorSurfaceDimensionsFunc)(MTDeviceRef, int *, int *);
typedef int (*MTDeviceGetFamilyIDFunc)(MTDeviceRef);
typedef int (*MTDeviceGetDeviceIDFunc)(MTDeviceRef);
typedef int (*MTDeviceGetDriverTypeFunc)(MTDeviceRef);

static uint64_t now_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000ULL + tv.tv_usec;
}

/* Global state for monitoring */
static volatile int g_touchCount = 0;
static volatile int g_maxFingers = 0;
static uint64_t g_lastTouchTime = 0;

/* Touch callback */
static int touchCallback(int device, void *data, int nFingers,
                          double timestamp, int frame) {
    g_touchCount++;
    if (nFingers > g_maxFingers) g_maxFingers = nFingers;
    g_lastTouchTime = now_us();

    if (g_touchCount <= 5 || g_touchCount % 100 == 0) {
        printf("  [TOUCH] device=%d fingers=%d frame=%d ts=%.3f count=%d\n",
               device, nFingers, frame, timestamp, g_touchCount);

        /* If data is non-null, try to read touch data */
        if (data && nFingers > 0) {
            /* MTTouch struct is roughly 64-128 bytes per finger */
            uint8_t *raw = (uint8_t *)data;
            printf("    Raw data (first 64 bytes): ");
            for (int i = 0; i < 64; i++) printf("%02x", raw[i]);
            printf("\n");

            /* Try to interpret as float coordinates */
            float *fp = (float *)data;
            for (int f = 0; f < nFingers && f < 3; f++) {
                int base = f * 16; /* guess 64 bytes per finger = 16 floats */
                printf("    Finger %d: pos=(%.3f, %.3f) vel=(%.3f, %.3f) "
                       "size=%.3f angle=%.3f\n",
                       f, fp[base+2], fp[base+3],
                       fp[base+4], fp[base+5],
                       fp[base+6], fp[base+7]);
            }
        }
    }

    return 0;
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MultitouchSupport Framework Probe ===\n");
        printf("Phase 22.2 — Private Framework Touch Event Registration\n\n");

        /* Load MultitouchSupport framework */
        void *mtHandle = dlopen("/System/Library/PrivateFrameworks/"
                                 "MultitouchSupport.framework/MultitouchSupport",
                                 RTLD_NOW);
        if (!mtHandle) {
            printf("[-] Cannot load MultitouchSupport: %s\n", dlerror());
            return 1;
        }
        printf("[+] MultitouchSupport.framework loaded\n");

        /* Resolve symbols */
        MTDeviceCreateListFunc createList = dlsym(mtHandle, "MTDeviceCreateList");
        MTDeviceStartFunc startDevice = dlsym(mtHandle, "MTDeviceStart");
        MTDeviceStopFunc stopDevice = dlsym(mtHandle, "MTDeviceStop");
        MTRegisterContactFrameCallbackFunc registerCB =
            dlsym(mtHandle, "MTRegisterContactFrameCallback");
        MTDeviceIsRunningFunc isRunning = dlsym(mtHandle, "MTDeviceIsRunning");
        MTDeviceGetSensorSurfaceDimensionsFunc getDims =
            dlsym(mtHandle, "MTDeviceGetSensorSurfaceDimensions");
        MTDeviceGetFamilyIDFunc getFamilyID = dlsym(mtHandle, "MTDeviceGetFamilyID");
        MTDeviceGetDeviceIDFunc getDeviceID = dlsym(mtHandle, "MTDeviceGetDeviceID");
        MTDeviceGetDriverTypeFunc getDriverType = dlsym(mtHandle, "MTDeviceGetDriverType");

        printf("  MTDeviceCreateList: %p\n", (void *)createList);
        printf("  MTDeviceStart: %p\n", (void *)startDevice);
        printf("  MTDeviceStop: %p\n", (void *)stopDevice);
        printf("  MTRegisterContactFrameCallback: %p\n", (void *)registerCB);
        printf("  MTDeviceIsRunning: %p\n", (void *)isRunning);
        printf("  MTDeviceGetSensorSurfaceDimensions: %p\n", (void *)getDims);

        if (!createList || !startDevice || !registerCB) {
            printf("[-] Required symbols not found\n");
            return 1;
        }

        /* Enumerate multitouch devices */
        CFArrayRef devices = createList();
        if (!devices) {
            printf("[-] MTDeviceCreateList returned NULL\n");
            return 1;
        }

        CFIndex count = CFArrayGetCount(devices);
        printf("\n[+] Found %ld multitouch device(s)\n", count);

        for (CFIndex i = 0; i < count; i++) {
            MTDeviceRef dev = (MTDeviceRef)CFArrayGetValueAtIndex(devices, i);
            printf("\n  Device %ld: %p\n", i, dev);

            if (getFamilyID) printf("    FamilyID: %d\n", getFamilyID(dev));
            if (getDeviceID) printf("    DeviceID: %d\n", getDeviceID(dev));
            if (getDriverType) printf("    DriverType: %d\n", getDriverType(dev));

            if (getDims) {
                int w = 0, h = 0;
                getDims(dev, &w, &h);
                printf("    Surface: %d x %d\n", w, h);
            }

            if (isRunning) printf("    Running: %s\n", isRunning(dev) ? "YES" : "NO");
        }

        /* Also open the IOKit UserClient to monitor shared memory */
        printf("\n--- IOKit Shared Memory Setup ---\n");
        CFMutableDictionaryRef match = IOServiceMatching("AppleMultitouchDevice");
        io_service_t ioSvc = IOServiceGetMatchingService(kIOMainPortDefault, match);
        io_connect_t ioConn = 0;
        mach_vm_address_t shmAddr = 0;
        mach_vm_size_t shmSize = 0;
        uint8_t *shmMem = NULL;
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
                    printf("[+] IOKit shared memory mapped: %llu bytes\n", shmSize);
                }
            }
        }

        /* Register callback and start device */
        printf("\n--- Register Touch Callback & Start ---\n");
        for (CFIndex i = 0; i < count; i++) {
            MTDeviceRef dev = (MTDeviceRef)CFArrayGetValueAtIndex(devices, i);
            registerCB(dev, touchCallback);
            startDevice(dev, 0);
            printf("[+] Device %ld: callback registered, started\n", i);
            if (isRunning) printf("    Running: %s\n", isRunning(dev) ? "YES" : "NO");
        }

        /* Monitor loop */
        printf("\n--- Monitoring (15 seconds) ---\n");
        printf(">>> TOUCH THE TRACKPAD NOW <<<\n\n");

        int shmChanges = 0;
        for (int iter = 0; iter < 300; iter++) { /* 50ms * 300 = 15s */
            usleep(50000);

            /* Check shared memory for changes */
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
                    printf("  [SHM %5.2fs] %d bytes changed (first at 0x%04x) "
                           "touches=%d\n",
                           iter * 0.05, changes, firstChange, g_touchCount);

                    /* Show first few changes */
                    int shown = 0;
                    for (int i = 0; i < (int)shmSize && shown < 8; i++) {
                        if (shmMem[i] != snapshot[i]) {
                            printf("    [0x%04x] %02x→%02x\n",
                                   i, snapshot[i], shmMem[i]);
                            shown++;
                        }
                    }

                    memcpy(snapshot, shmMem, shmSize);
                }
            }
        }

        /* Summary */
        printf("\n--- Summary ---\n");
        printf("  Touch events received: %d\n", g_touchCount);
        printf("  Max fingers detected: %d\n", g_maxFingers);
        printf("  Shared memory change events: %d\n", shmChanges);

        if (g_touchCount > 0) {
            printf("\n  [+] MultitouchSupport framework received touch data!\n");
            if (shmChanges > 0) {
                printf("  [!!!] IOKit shared memory IS ACTIVE with touches!\n");
            } else {
                printf("  [-] IOKit shared memory NOT correlated with touches\n");
                printf("  Framework uses separate IPC path (not shared memory)\n");
            }
        } else {
            printf("\n  [-] No touch events received\n");
            printf("  Framework may require specific entitlements or\n");
            printf("  a run loop on the main thread.\n");
        }

        /* Non-zero scan */
        if (shmMem) {
            int nz = 0;
            for (int i = 0; i < (int)shmSize; i++)
                if (shmMem[i] != 0) nz++;
            printf("  Final non-zero bytes: %d / %llu\n", nz, shmSize);
        }

        /* Cleanup */
        for (CFIndex i = 0; i < count; i++) {
            MTDeviceRef dev = (MTDeviceRef)CFArrayGetValueAtIndex(devices, i);
            if (stopDevice) stopDevice(dev);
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
