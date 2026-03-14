/*
 * mtp_activate.m — MTP Shared Memory Activation Probe
 *
 * Attempts to activate the 65KB AppleMultitouchDevice shared memory region
 * by registering notification ports and calling sel 0/3 with various args.
 * Then monitors for live touch data flowing into the shared region.
 *
 * Phase 22.2 — MTP Shared Memory Activation
 * Build: clang -o mtp_activate mtp_activate.m -framework IOKit -framework CoreFoundation -framework Foundation -fobjc-arc
 */

#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <mach/mach.h>
#import <pthread.h>
#import <sys/time.h>
#import <string.h>

static uint64_t now_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000ULL + tv.tv_usec;
}

static const char *kr_name(kern_return_t kr) {
    switch (kr) {
        case 0: return "SUCCESS";
        case 0xe00002c1: return "BadArg";
        case 0xe00002c2: return "Error";
        case 0xe00002c7: return "NotAttached";
        case 0xe00002bc: return "NotPriv";
        case 0xe00002c9: return "NotReady";
        case 0xe00002d6: return "Busy";
        default: {
            static char buf[32];
            snprintf(buf, sizeof(buf), "0x%08x", kr);
            return buf;
        }
    }
}

/* Notification port listener thread */
typedef struct {
    mach_port_t port;
    volatile int running;
    int events;
} NotifCtx;

static void *notif_thread(void *arg) {
    NotifCtx *ctx = (NotifCtx *)arg;
    while (ctx->running) {
        mach_msg_header_t msg;
        memset(&msg, 0, sizeof(msg));
        msg.msgh_local_port = ctx->port;
        msg.msgh_size = sizeof(msg);

        kern_return_t kr = mach_msg(&msg, MACH_RCV_MSG | MACH_RCV_TIMEOUT,
                                     0, sizeof(msg), ctx->port, 100, MACH_PORT_NULL);
        if (kr == KERN_SUCCESS) {
            ctx->events++;
            printf("  [NOTIF] Received notification! id=%u size=%u\n",
                   msg.msgh_id, msg.msgh_size);
        }
    }
    return NULL;
}

/* Try to activate via AppleHIDTransportDeviceFIFO (second MTP path) */
static io_connect_t openHIDTransport(void) {
    CFMutableDictionaryRef match = IOServiceMatching("AppleHIDTransportDeviceFIFO");
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
    if (!svc) return 0;

    io_connect_t conn;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
    IOObjectRelease(svc);
    return kr == KERN_SUCCESS ? conn : 0;
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== MTP Shared Memory Activation Probe ===\n");
        printf("Phase 22.2 — Touch Trackpad During Monitoring\n\n");

        /* Open primary MTP UserClient */
        CFMutableDictionaryRef match = IOServiceMatching("AppleMultitouchDevice");
        io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, match);
        if (!svc) { printf("[-] AppleMultitouchDevice not found\n"); return 1; }

        io_connect_t conn;
        kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &conn);
        IOObjectRelease(svc);
        if (kr != KERN_SUCCESS) { printf("[-] Open failed: %s\n", kr_name(kr)); return 1; }
        printf("[+] Opened AppleMultitouchDevice (conn=0x%x)\n", conn);

        /* Also try HID transport */
        io_connect_t hidConn = openHIDTransport();
        if (hidConn) printf("[+] Opened AppleHIDTransportDeviceFIFO (conn=0x%x)\n", hidConn);
        else printf("[-] AppleHIDTransportDeviceFIFO: not available\n");

        /* Step 1: Set up notification port FIRST */
        printf("\n--- Step 1: Notification Port Setup ---\n");
        mach_port_t notifPort;
        mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &notifPort);

        for (uint32_t type = 0; type < 4; type++) {
            kr = IOConnectSetNotificationPort(conn, type, notifPort, 0);
            printf("  SetNotificationPort(type=%u): %s\n", type, kr_name(kr));
        }

        /* Start notification listener thread */
        NotifCtx notifCtx = { .port = notifPort, .running = 1, .events = 0 };
        pthread_t notifTid;
        pthread_create(&notifTid, NULL, notif_thread, &notifCtx);

        /* Step 2: Map shared memory */
        printf("\n--- Step 2: Map Shared Memory ---\n");
        mach_vm_address_t shmAddr = 0;
        mach_vm_size_t shmSize = 0;
        kr = IOConnectMapMemory64(conn, 0, mach_task_self(),
            &shmAddr, &shmSize, kIOMapAnywhere);
        if (kr != KERN_SUCCESS) {
            printf("[-] Map failed: %s\n", kr_name(kr));
            return 1;
        }
        printf("[+] Mapped %llu bytes at 0x%llx\n", shmSize, shmAddr);
        uint8_t *mem = (uint8_t *)shmAddr;

        /* Initial header dump */
        printf("  Header: ");
        for (int i = 0; i < 32; i++) printf("%02x", mem[i]);
        printf("\n");

        /* Step 3: Try to activate via sel 0 with various args */
        printf("\n--- Step 3: Activation Attempts ---\n");

        /* Sel 0 — callback registration? */
        printf("  Sel 0 probing:\n");
        for (uint64_t v = 0; v <= 10; v++) {
            uint64_t sout[8] = {0};
            uint32_t sout_cnt = 8;
            kr = IOConnectCallScalarMethod(conn, 0, &v, 1, sout, &sout_cnt);
            if (kr == 0) {
                printf("    v=%llu → SUCCESS sout_cnt=%u", v, sout_cnt);
                if (sout_cnt > 0) {
                    printf(" scalars:");
                    for (uint32_t i = 0; i < sout_cnt; i++)
                        printf(" 0x%llx", sout[i]);
                }
                printf("\n");
            }
        }

        /* Sel 0 with struct input — might be a callback registration struct */
        printf("  Sel 0 with struct input:\n");
        {
            /* Try a small struct — could be a registration/configuration */
            uint8_t buf[64] = {0};
            uint64_t sout[8] = {0};
            uint32_t sout_cnt = 8;

            /* Test with notification token in struct */
            *(uint32_t *)buf = 1;       /* enable flag? */
            *(uint32_t *)(buf+4) = 0;   /* callback type? */
            kr = IOConnectCallMethod(conn, 0, NULL, 0, buf, 8,
                sout, &sout_cnt, NULL, NULL);
            printf("    struct(8B,enable=1): %s sout=%u\n", kr_name(kr), sout_cnt);

            /* Try with mach port in scalar */
            uint64_t args[2] = { notifPort, 1 };
            sout_cnt = 8;
            kr = IOConnectCallScalarMethod(conn, 0, args, 2, sout, &sout_cnt);
            printf("    scalar(port,1): %s sout=%u\n", kr_name(kr), sout_cnt);
        }

        /* Sel 3 — might also activate */
        printf("  Sel 3 probing:\n");
        for (uint64_t v = 0; v <= 5; v++) {
            uint64_t sout[8] = {0};
            uint32_t sout_cnt = 8;
            kr = IOConnectCallScalarMethod(conn, 3, &v, 1, sout, &sout_cnt);
            if (kr == 0) {
                printf("    v=%llu → SUCCESS sout_cnt=%u", v, sout_cnt);
                if (sout_cnt > 0) {
                    for (uint32_t i = 0; i < sout_cnt; i++)
                        printf(" [%u]=0x%llx", i, sout[i]);
                }
                printf("\n");
            }
        }

        /* Sel 1 — might be enable/disable */
        printf("  Sel 1 probing:\n");
        for (uint64_t v = 0; v <= 3; v++) {
            kr = IOConnectCallScalarMethod(conn, 1, &v, 1, NULL, NULL);
            printf("    v=%llu → %s\n", v, kr_name(kr));
        }

        /* Sel 2 — might be start/stop */
        printf("  Sel 2 probing:\n");
        for (uint64_t v = 0; v <= 3; v++) {
            kr = IOConnectCallScalarMethod(conn, 2, &v, 1, NULL, NULL);
            printf("    v=%llu → %s\n", v, kr_name(kr));
        }

        /* Sel 4-7 */
        printf("  Sel 4-7 probing:\n");
        for (int sel = 4; sel <= 7; sel++) {
            uint64_t v = 0;
            kr = IOConnectCallScalarMethod(conn, sel, &v, 1, NULL, NULL);
            printf("    sel=%d v=0 → %s\n", sel, kr_name(kr));
        }

        /* Sel 10-11 (beyond documented range) */
        printf("  Sel 10-11 probing:\n");
        for (int sel = 10; sel <= 11; sel++) {
            uint64_t v = 0;
            kr = IOConnectCallScalarMethod(conn, sel, &v, 1, NULL, NULL);
            printf("    sel=%d v=0 → %s\n", sel, kr_name(kr));
        }

        /* Step 4: Take snapshot and monitor for changes */
        printf("\n--- Step 4: Monitor Shared Memory (15 seconds) ---\n");
        printf(">>> TOUCH THE TRACKPAD NOW <<<\n\n");

        uint8_t *snapshot = malloc(shmSize);
        memcpy(snapshot, mem, shmSize);

        int totalChanges = 0;
        int iterations = 300; /* 50ms * 300 = 15 seconds */

        for (int iter = 0; iter < iterations; iter++) {
            usleep(50000); /* 50ms */

            int changes = 0;
            int firstChange = -1;
            for (int i = 0; i < (int)shmSize; i++) {
                if (mem[i] != snapshot[i]) {
                    changes++;
                    if (firstChange < 0) firstChange = i;
                }
            }

            if (changes > 0) {
                totalChanges++;
                printf("  [%5.2fs] %d bytes changed (first at 0x%04x)\n",
                       iter * 0.05, changes, firstChange);

                /* Show changed data */
                int shown = 0;
                for (int i = 0; i < (int)shmSize && shown < 16; i++) {
                    if (mem[i] != snapshot[i]) {
                        if (i % 4 == 0 && i + 3 < (int)shmSize) {
                            uint32_t newVal = *(uint32_t *)(mem + i);
                            float fVal = *(float *)(mem + i);
                            int16_t sVal = *(int16_t *)(mem + i);
                            printf("    [0x%04x] %02x→%02x (u32=%u i16=%d f=%.4f)\n",
                                   i, snapshot[i], mem[i], newVal, sVal, fVal);
                        } else {
                            printf("    [0x%04x] %02x→%02x\n", i, snapshot[i], mem[i]);
                        }
                        shown++;
                    }
                }

                memcpy(snapshot, mem, shmSize);
            }
        }

        /* Step 5: Summary */
        printf("\n--- Summary ---\n");
        printf("  Total change events: %d / %d intervals (%.0f%%)\n",
               totalChanges, iterations, totalChanges * 100.0 / iterations);
        printf("  Notification events: %d\n", notifCtx.events);

        /* Final non-zero analysis */
        int nzCount = 0;
        for (int i = 0; i < (int)shmSize; i++) {
            if (mem[i] != 0) nzCount++;
        }
        printf("  Non-zero bytes: %d / %llu (%.1f%%)\n",
               nzCount, shmSize, nzCount * 100.0 / shmSize);

        /* Check header state */
        printf("  Final header: ");
        for (int i = 0; i < 32; i++) printf("%02x", mem[i]);
        printf("\n");

        /* Verdict */
        if (totalChanges > 0) {
            printf("\n  [!!!] SHARED MEMORY IS ACTIVE — touch data may be flowing\n");
        } else {
            printf("\n  [-] Shared memory remained static\n");
            printf("  Activation requires a specific sel 0 callback struct or\n");
            printf("  the UserClient may need to be opened with a different type.\n");
        }

        /* Cleanup */
        notifCtx.running = 0;
        pthread_join(notifTid, NULL);
        free(snapshot);
        IOConnectUnmapMemory64(conn, 0, mach_task_self(), shmAddr);
        IOServiceClose(conn);
        if (hidConn) IOServiceClose(hidConn);
        printf("\n=== Complete ===\n");
    }
    return 0;
}
