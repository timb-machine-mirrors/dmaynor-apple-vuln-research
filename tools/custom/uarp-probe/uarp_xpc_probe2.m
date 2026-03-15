// uarp_xpc_probe2.m - Probe UARP XPC endpoints with async timeouts
#import <Foundation/Foundation.h>
#include <xpc/xpc.h>

static const char *uarp_services[] = {
    "com.apple.accessoryupdater.uarp",
    "com.apple.accessoryupdater.observer",
    "com.apple.accessoryupdater.uarp.standaloneCommandListener",
    "com.apple.accessoryupdater.launchauhelper",
    "com.apple.uarpassetmanager.uarp",
    "com.apple.uarpassetmanager.settings",
    "com.apple.uarppersonalization",
    "com.apple.uarp.endpoint.control",
    "com.apple.uarp.endpoint.transport",
    "com.apple.uarp.asset.personalization.complete",
    "com.apple.MobileAccessoryUpdater",
    "com.apple.MobileAccessoryUpdater.defaultClient",
    "com.apple.accessories.hid",
    "com.apple.accessories.transport-server",
    "com.apple.accessories.externalaccessory-server",
    "com.apple.accessories.connection-info-server",
    "com.apple.uarppersonalization.btleserver",
    "com.apple.TrustedAccessory.XPC",
    NULL
};

void probe_service(const char *svc) {
    printf("[%s]\n", svc);

    xpc_connection_t conn = xpc_connection_create_mach_service(svc, NULL, 0);
    if (!conn) {
        printf("  Result: FAILED to create connection\n\n");
        return;
    }

    __block BOOL got_event = NO;
    __block const char *event_type = NULL;

    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {
        got_event = YES;
        if (event == XPC_ERROR_CONNECTION_INVALID) event_type = "CONNECTION_INVALID";
        else if (event == XPC_ERROR_CONNECTION_INTERRUPTED) event_type = "CONNECTION_INTERRUPTED";
        else event_type = "OTHER_EVENT";
    });

    xpc_connection_resume(conn);

    // Send async with dispatch semaphore for timeout
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    __block xpc_object_t captured_reply = NULL;

    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_string(msg, "operation", "ping");
    xpc_dictionary_set_uint64(msg, "version", 1);

    xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
        ^(xpc_object_t reply) {
            captured_reply = reply;
            dispatch_semaphore_signal(sem);
        });

    long result = dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3LL * NSEC_PER_SEC));

    if (result != 0) {
        printf("  Result: TIMEOUT (3s) - service exists but no reply\n");
        if (got_event) printf("  Event: %s\n", event_type ? event_type : "unknown");
    } else if (captured_reply) {
        xpc_type_t type = xpc_get_type(captured_reply);
        if (type == XPC_TYPE_ERROR) {
            if (captured_reply == XPC_ERROR_CONNECTION_INVALID)
                printf("  Result: REJECTED (connection invalid)\n");
            else if (captured_reply == XPC_ERROR_CONNECTION_INTERRUPTED)
                printf("  Result: INTERRUPTED (service crashed/rejected)\n");
            else
                printf("  Result: ERROR\n");
        } else if (type == XPC_TYPE_DICTIONARY) {
            printf("  Result: ACCEPTED - got dictionary reply!\n");
            char *desc = xpc_copy_description(captured_reply);
            printf("  Reply: %.500s\n", desc);
            free(desc);
        } else {
            char *desc = xpc_copy_description(captured_reply);
            printf("  Result: got %s: %.500s\n", xpc_type_get_name(type), desc);
            free(desc);
        }
    }

    xpc_connection_cancel(conn);
    printf("\n");
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("=== UARP XPC Endpoint Probe v2 ===\n");
        printf("Running as uid=%d euid=%d\n\n", getuid(), geteuid());

        for (int i = 0; uarp_services[i] != NULL; i++) {
            probe_service(uarp_services[i]);
        }

        return 0;
    }
}
