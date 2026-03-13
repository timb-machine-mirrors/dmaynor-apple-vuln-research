// remoted_deep_probe.m — Deep probe of com.apple.remoted XPC service
// Authorized security research on MacBook Neo (A18 Pro)
// Phase 12.2: remoted is unsandboxed root with keystore/VSOCK/device-admin entitlements
// and returned a proper XPC reply to our generic message

#import <Foundation/Foundation.h>
#include <xpc/xpc.h>
#include <stdio.h>
#include <sys/time.h>
#include <dlfcn.h>

static double now_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

static xpc_object_t send_xpc(const char *service, xpc_object_t msg, double timeout_s) {
    xpc_connection_t conn = xpc_connection_create_mach_service(service, NULL, 0);
    if (!conn) return NULL;

    __block xpc_object_t error_event = NULL;
    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {
        if (xpc_get_type(event) == XPC_TYPE_ERROR) error_event = event;
    });
    xpc_connection_resume(conn);

    __block xpc_object_t reply = NULL;
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
        ^(xpc_object_t response) {
            reply = response;
            dispatch_semaphore_signal(sem);
        });

    dispatch_semaphore_wait(sem,
        dispatch_time(DISPATCH_TIME_NOW, (int64_t)(timeout_s * NSEC_PER_SEC)));

    xpc_connection_cancel(conn);
    return reply;
}

static void print_reply(const char *label, xpc_object_t reply) {
    if (!reply) {
        printf("  %-40s → (no reply/timeout)\n", label);
        return;
    }
    if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
        if (reply == XPC_ERROR_CONNECTION_INVALID)
            printf("  %-40s → REJECTED (connection invalid)\n", label);
        else if (reply == XPC_ERROR_CONNECTION_INTERRUPTED)
            printf("  %-40s → INTERRUPTED\n", label);
        else
            printf("  %-40s → ERROR\n", label);
        return;
    }
    const char *desc = xpc_copy_description(reply);
    // Truncate long descriptions
    char buf[512];
    strncpy(buf, desc, sizeof(buf)-1);
    buf[sizeof(buf)-1] = '\0';
    printf("  %-40s → %s\n", label, buf);
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== remoted Deep XPC Probe ===\n");
        printf("Phase 12.2 — PID: %d, UID: %d\n\n", getpid(), getuid());

        const char *svc = "com.apple.remoted";

        // ============================================================
        // TEST 1: Message format discovery
        // ============================================================
        printf("=== TEST 1: Message Format Discovery ===\n");
        {
            // Empty message
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            print_reply("empty dict", send_xpc(svc, msg, 3));

            // Common XPC keys
            struct { const char *key; const char *val; } tests[] = {
                {"command", "list"},
                {"command", "status"},
                {"command", "info"},
                {"command", "ping"},
                {"command", "version"},
                {"command", "help"},
                {"command", "discover"},
                {"command", "enumerate"},
                {"type", "query"},
                {"op", "list"},
                {"action", "list"},
                {"request", "info"},
                {"method", "list"},
            };

            for (int i = 0; i < sizeof(tests)/sizeof(tests[0]); i++) {
                msg = xpc_dictionary_create(NULL, NULL, 0);
                xpc_dictionary_set_string(msg, tests[i].key, tests[i].val);
                char label[80];
                snprintf(label, sizeof(label), "%s=%s", tests[i].key, tests[i].val);
                print_reply(label, send_xpc(svc, msg, 3));
            }
        }

        // ============================================================
        // TEST 2: Integer-based command dispatch
        // ============================================================
        printf("\n=== TEST 2: Integer Command Keys ===\n");
        {
            for (int cmd = 0; cmd <= 20; cmd++) {
                xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
                xpc_dictionary_set_int64(msg, "command", cmd);
                char label[40];
                snprintf(label, sizeof(label), "command=%d", cmd);
                print_reply(label, send_xpc(svc, msg, 2));
            }
        }

        // ============================================================
        // TEST 3: coredevice endpoint
        // ============================================================
        printf("\n=== TEST 3: remoted.coredevice Endpoint ===\n");
        {
            const char *cdsvc = "com.apple.remoted.coredevice";

            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            print_reply("empty", send_xpc(cdsvc, msg, 3));

            msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "list");
            print_reply("command=list", send_xpc(cdsvc, msg, 3));

            msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "discover");
            print_reply("command=discover", send_xpc(cdsvc, msg, 3));

            // Try common CoreDevice operations
            struct { const char *key; const char *val; } cd_tests[] = {
                {"operation", "listDevices"},
                {"operation", "getInfo"},
                {"type", "device.list"},
                {"request", "listDevices"},
                {"CoreDeviceAction", "list"},
            };
            for (int i = 0; i < sizeof(cd_tests)/sizeof(cd_tests[0]); i++) {
                msg = xpc_dictionary_create(NULL, NULL, 0);
                xpc_dictionary_set_string(msg, cd_tests[i].key, cd_tests[i].val);
                char label[80];
                snprintf(label, sizeof(label), "%s=%s", cd_tests[i].key, cd_tests[i].val);
                print_reply(label, send_xpc(cdsvc, msg, 2));
            }
        }

        // ============================================================
        // TEST 4: WirelessRadioManager (timeout service — may be accepting)
        // ============================================================
        printf("\n=== TEST 4: WirelessRadioManager Probe ===\n");
        {
            const char *wrmsvc = "com.apple.WirelessRadioManager";

            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            print_reply("empty", send_xpc(wrmsvc, msg, 3));

            msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "getRadioState");
            print_reply("command=getRadioState", send_xpc(wrmsvc, msg, 3));

            msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "request", "status");
            print_reply("request=status", send_xpc(wrmsvc, msg, 3));

            // Integer commands
            for (int cmd = 0; cmd <= 5; cmd++) {
                msg = xpc_dictionary_create(NULL, NULL, 0);
                xpc_dictionary_set_int64(msg, "command", cmd);
                char label[40];
                snprintf(label, sizeof(label), "int command=%d", cmd);
                print_reply(label, send_xpc(wrmsvc, msg, 2));
            }
        }

        // ============================================================
        // TEST 5: liquiddetectiond (timeout service)
        // ============================================================
        printf("\n=== TEST 5: liquiddetectiond Probe ===\n");
        {
            const char *ldsvc = "com.apple.ldcm.ldcm-server";

            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            print_reply("empty", send_xpc(ldsvc, msg, 3));

            msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "status");
            print_reply("command=status", send_xpc(ldsvc, msg, 3));

            msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_int64(msg, "command", 0);
            print_reply("int command=0", send_xpc(ldsvc, msg, 2));
        }

        // ============================================================
        // TEST 6: storagekitd (APFS unlock, FileVault)
        // ============================================================
        printf("\n=== TEST 6: storagekitd Probe ===\n");
        {
            const char *sksvc = "com.apple.storagekitd.dm";

            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            print_reply("empty", send_xpc(sksvc, msg, 3));

            msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "list");
            print_reply("command=list", send_xpc(sksvc, msg, 3));

            msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "info");
            print_reply("command=info", send_xpc(sksvc, msg, 3));

            // Try storagekitd alternate service
            const char *sksvc2 = "com.apple.storagekitd";
            msg = xpc_dictionary_create(NULL, NULL, 0);
            print_reply("storagekitd (main) empty", send_xpc(sksvc2, msg, 3));
        }

        // ============================================================
        // TEST 7: coreauthd — authentication hints
        // ============================================================
        printf("\n=== TEST 7: coreauthd Probe ===\n");
        {
            const char *casvc = "com.apple.LocalAuthentication.AuthenticationHintsProvider";

            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            print_reply("empty", send_xpc(casvc, msg, 3));

            msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "getHints");
            print_reply("command=getHints", send_xpc(casvc, msg, 3));

            // Try main daemon endpoint
            const char *cdsvc = "com.apple.CoreAuthentication.daemon";
            msg = xpc_dictionary_create(NULL, NULL, 0);
            print_reply("CoreAuth.daemon empty", send_xpc(cdsvc, msg, 3));

            msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "list");
            print_reply("CoreAuth.daemon command=list", send_xpc(cdsvc, msg, 3));
        }

        // ============================================================
        // TEST 8: configd via SCDynamicStore (public API, no dlopen needed)
        // ============================================================
        printf("\n=== TEST 8: configd (SystemConfiguration) ===\n");
        {
            printf("  (configd queried via SCDynamicStore — well-known public API, skipping)\n");
            printf("  Network info accessible via public API — not a novel finding.\n");
        }

        printf("\n=== Deep probe complete ===\n");
    }
    return 0;
}
