/*
 * mtp_from_service.m — Create MTDevice from IOKit service
 *
 * MTDeviceCreateList crashes (SIGBUS) so try MTDeviceCreateFromService
 * with our already-open IOKit service, or MTDeviceCreateDefault.
 *
 * Phase 22.2
 * Build: clang -o mtp_from_service mtp_from_service.m -framework IOKit -framework CoreFoundation -framework Foundation -fobjc-arc -arch arm64
 */

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <sys/time.h>
#include <pthread.h>

typedef void *MTDeviceRef;
typedef int (*MTContactCB)(int device, void *data, int nFingers,
                            double timestamp, int frame);

static volatile int g_touchCount = 0;
static volatile int g_maxFingers = 0;

static int touchCallback(int device, void *data, int nFingers,
                          double timestamp, int frame) {
    g_touchCount++;
    if (nFingers > g_maxFingers) g_maxFingers = nFingers;

    if (g_touchCount <= 20 || g_touchCount % 100 == 0) {
        printf("  [TOUCH] fingers=%d frame=%d ts=%.3f count=%d\n",
               nFingers, frame, timestamp, g_touchCount);

        if (data && nFingers > 0) {
            uint8_t *raw = (uint8_t *)data;
            for (int f = 0; f < nFingers && f < 3; f++) {
                /* Dump per-finger data for structure analysis */
                printf("    F%d raw: ", f);
                for (int i = 0; i < 64; i++)
                    printf("%02x", raw[f * 64 + i]);
                printf("\n");

                /* Try common touch struct layouts */
                float *fp = (float *)(raw + f * 64);
                printf("    F%d floats: ", f);
                for (int i = 0; i < 16; i++)
                    printf("%.3f ", fp[i]);
                printf("\n");
            }
        }
    }
    return 0;
}

static void crashHandler(int sig) {
    const char *msg = "\n[CRASH] Signal received, exiting gracefully\n";
    write(2, msg, strlen(msg));
    _exit(sig + 128);
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        signal(SIGBUS, crashHandler);
        signal(SIGSEGV, crashHandler);

        printf("=== MTP From-Service Probe ===\n\n");

        void *h = dlopen("/System/Library/PrivateFrameworks/"
                          "MultitouchSupport.framework/MultitouchSupport",
                          RTLD_NOW);
        if (!h) { printf("[-] Load failed: %s\n", dlerror()); return 1; }

        /* Resolve all symbols */
        typedef MTDeviceRef (*CreateFromSvcFunc)(io_service_t);
        typedef MTDeviceRef (*CreateDefaultFunc)(void);
        typedef MTDeviceRef (*CreateFromDevIDFunc)(uint64_t);
        typedef void (*StartFunc)(MTDeviceRef, int);
        typedef void (*StopFunc)(MTDeviceRef);
        typedef void (*RegCBFunc)(MTDeviceRef, MTContactCB);
        typedef bool (*IsRunningFunc)(MTDeviceRef);
        typedef int (*GetFamilyFunc)(MTDeviceRef);
        typedef int (*GetDevIDFunc)(MTDeviceRef);
        typedef int (*GetDimsFunc)(MTDeviceRef, int *, int *);
        typedef uint64_t (*GetGUIDFunc)(MTDeviceRef);

        CreateFromSvcFunc createFromSvc = dlsym(h, "MTDeviceCreateFromService");
        CreateDefaultFunc createDefault = dlsym(h, "MTDeviceCreateDefault");
        CreateFromDevIDFunc createFromDevID = dlsym(h, "MTDeviceCreateFromDeviceID");
        StartFunc startDev = dlsym(h, "MTDeviceStart");
        StopFunc stopDev = dlsym(h, "MTDeviceStop");
        RegCBFunc regCB = dlsym(h, "MTRegisterContactFrameCallback");
        IsRunningFunc isRunning = dlsym(h, "MTDeviceIsRunning");
        GetFamilyFunc getFamily = dlsym(h, "MTDeviceGetFamilyID");
        GetDevIDFunc getDevID = dlsym(h, "MTDeviceGetDeviceID");
        GetDimsFunc getDims = dlsym(h, "MTDeviceGetSensorSurfaceDimensions");
        GetGUIDFunc getGUID = dlsym(h, "MTDeviceGetGUID");

        printf("  CreateFromService: %s\n", createFromSvc ? "OK" : "MISSING");
        printf("  CreateDefault: %s\n", createDefault ? "OK" : "MISSING");
        printf("  CreateFromDeviceID: %s\n", createFromDevID ? "OK" : "MISSING");

        /* Get the IOKit service */
        CFMutableDictionaryRef match = IOServiceMatching("AppleMultitouchDevice");
        io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
        if (!svc) { printf("[-] No AppleMultitouchDevice\n"); return 1; }
        printf("\n[+] IOKit service: 0x%x\n", svc);

        /* Get IORegistry properties for device identification */
        CFMutableDictionaryRef props = NULL;
        IORegistryEntryCreateCFProperties(svc, &props, kCFAllocatorDefault, 0);
        if (props) {
            NSDictionary *d = (__bridge_transfer NSDictionary *)props;
            printf("  MT ID: %@\n", d[@"Multitouch ID"]);
            printf("  Family: %@\n", d[@"Multitouch Family ID"]);
            printf("  Serial: %@\n", d[@"Multitouch Serial Number"]);
        }

        /* Try Method 1: CreateFromService */
        printf("\n--- Method 1: MTDeviceCreateFromService ---\n");
        fflush(stdout);
        MTDeviceRef dev = NULL;
        if (createFromSvc) {
            dev = createFromSvc(svc);
            printf("  Result: %p\n", dev);
        }

        /* Try Method 2: CreateDefault */
        if (!dev && createDefault) {
            printf("\n--- Method 2: MTDeviceCreateDefault ---\n");
            fflush(stdout);
            dev = createDefault();
            printf("  Result: %p\n", dev);
        }

        /* Try Method 3: CreateFromDeviceID */
        if (!dev && createFromDevID) {
            printf("\n--- Method 3: MTDeviceCreateFromDeviceID ---\n");
            fflush(stdout);
            for (uint64_t id = 0; id <= 5; id++) {
                dev = createFromDevID(id);
                printf("  ID=%llu → %p\n", id, dev);
                if (dev) break;
            }
        }

        if (!dev) {
            printf("\n[-] Could not create MTDevice via any method\n");
            printf("  MTDeviceCreateList crashed with SIGBUS\n");
            printf("  This framework may require a connection to a daemon\n");
            printf("  that isn't available in our process context.\n");

            /* Check if there's a multitouch daemon */
            printf("\n--- Checking for MT daemons ---\n");
            NSTask *task = [[NSTask alloc] init];
            task.executableURL = [NSURL fileURLWithPath:@"/usr/bin/pgrep"];
            task.arguments = @[@"-fl", @"[Mm]ultitouch|[Mm]tp|trackpad|[Hh]id"];
            NSPipe *pipe = [NSPipe pipe];
            task.standardOutput = pipe;
            task.standardError = [NSPipe pipe];
            @try {
                [task launch];
                [task waitUntilExit];
                NSData *data = [[pipe fileHandleForReading] readDataToEndOfFile];
                NSString *output = [[NSString alloc] initWithData:data
                    encoding:NSUTF8StringEncoding];
                printf("  %s\n", output.length > 0 ?
                       [output UTF8String] : "(no matching processes)");
            } @catch (NSException *e) {}

            /* Also check launchd for trackpad/multitouch services */
            NSTask *task2 = [[NSTask alloc] init];
            task2.executableURL = [NSURL fileURLWithPath:@"/bin/launchctl"];
            task2.arguments = @[@"list"];
            NSPipe *pipe2 = [NSPipe pipe];
            task2.standardOutput = pipe2;
            task2.standardError = [NSPipe pipe];
            @try {
                [task2 launch];
                [task2 waitUntilExit];
                NSData *data = [[pipe2 fileHandleForReading] readDataToEndOfFile];
                NSString *output = [[NSString alloc] initWithData:data
                    encoding:NSUTF8StringEncoding];
                for (NSString *line in [output componentsSeparatedByString:@"\n"]) {
                    NSString *l = [line lowercaseString];
                    if ([l containsString:@"multitouch"] || [l containsString:@"trackpad"] ||
                        [l containsString:@"hid"] || [l containsString:@"mtp"]) {
                        printf("  %s\n", [line UTF8String]);
                    }
                }
            } @catch (NSException *e) {}

            IOObjectRelease(svc);
            return 1;
        }

        printf("\n[+] MTDevice created: %p\n", dev);
        if (getFamily) printf("  FamilyID: %d\n", getFamily(dev));
        if (getDevID) printf("  DeviceID: %d\n", getDevID(dev));
        if (getDims) {
            int w = 0, h = 0;
            getDims(dev, &w, &h);
            printf("  Surface: %d x %d\n", w, h);
        }
        if (getGUID) printf("  GUID: 0x%llx\n", getGUID(dev));
        if (isRunning) printf("  Running: %s\n", isRunning(dev) ? "YES" : "NO");

        /* Register and start */
        printf("\nRegistering callback and starting...\n");
        regCB(dev, touchCallback);
        startDev(dev, 0);
        if (isRunning) printf("  Running: %s\n", isRunning(dev) ? "YES" : "NO");

        /* Map IOKit shmem for correlation */
        io_connect_t conn;
        kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
        IOObjectRelease(svc);
        uint8_t *shmMem = NULL;
        mach_vm_address_t shmAddr = 0;
        mach_vm_size_t shmSize = 0;
        uint8_t *snapshot = NULL;
        if (kr == KERN_SUCCESS) {
            kr = IOConnectMapMemory64(conn, 0, mach_task_self(),
                &shmAddr, &shmSize, kIOMapAnywhere);
            if (kr == KERN_SUCCESS) {
                shmMem = (uint8_t *)shmAddr;
                snapshot = malloc(shmSize);
                memcpy(snapshot, shmMem, shmSize);
            }
        }

        /* Monitor */
        printf("\n>>> TOUCH THE TRACKPAD (15 seconds) <<<\n\n");
        int shmChanges = 0;
        for (int i = 0; i < 300; i++) {
            usleep(50000);
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.001, false);

            if (shmMem && snapshot) {
                int changes = 0;
                for (int j = 0; j < (int)shmSize; j++) {
                    if (shmMem[j] != snapshot[j]) changes++;
                }
                if (changes > 0) {
                    shmChanges++;
                    if (shmChanges <= 5)
                        printf("  [SHM] %d bytes changed\n", changes);
                    memcpy(snapshot, shmMem, shmSize);
                }
            }
        }

        printf("\n--- Result ---\n");
        printf("  Touches: %d (max %d fingers)\n", g_touchCount, g_maxFingers);
        printf("  SHM changes: %d\n", shmChanges);

        /* Cleanup */
        if (stopDev) stopDev(dev);
        if (shmMem) { IOConnectUnmapMemory64(conn, 0, mach_task_self(), shmAddr); free(snapshot); }
        if (conn) IOServiceClose(conn);
    }
    return 0;
}
