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

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        printf("=== UARP XPC Endpoint Probe ===\n");
        printf("Running as uid=%d euid=%d\n\n", getuid(), geteuid());
        
        for (int i = 0; uarp_services[i] != NULL; i++) {
            const char *svc = uarp_services[i];
            printf("[%s]\n", svc);
            
            xpc_connection_t conn = xpc_connection_create_mach_service(svc, NULL, 0);
            if (!conn) {
                printf("  Result: FAILED to create connection\n\n");
                continue;
            }
            
            __block const char *error_desc = NULL;
            xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {
                if (event == XPC_ERROR_CONNECTION_INVALID) error_desc = "CONNECTION_INVALID";
                else if (event == XPC_ERROR_CONNECTION_INTERRUPTED) error_desc = "CONNECTION_INTERRUPTED";
            });
            
            xpc_connection_resume(conn);
            
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "operation", "ping");
            xpc_dictionary_set_uint64(msg, "version", 1);
            
            xpc_object_t reply = xpc_connection_send_message_with_reply_sync(conn, msg);
            
            if (reply) {
                xpc_type_t type = xpc_get_type(reply);
                if (type == XPC_TYPE_ERROR) {
                    if (reply == XPC_ERROR_CONNECTION_INVALID)
                        printf("  Result: REJECTED (connection invalid)\n");
                    else if (reply == XPC_ERROR_CONNECTION_INTERRUPTED)
                        printf("  Result: INTERRUPTED (service crashed or rejected)\n");
                    else
                        printf("  Result: ERROR (unknown)\n");
                } else if (type == XPC_TYPE_DICTIONARY) {
                    printf("  Result: ACCEPTED - got dictionary reply!\n");
                    char *desc = xpc_copy_description(reply);
                    printf("  Reply: %.500s\n", desc);
                    free(desc);
                } else {
                    char *desc = xpc_copy_description(reply);
                    printf("  Result: got %s reply: %.500s\n", xpc_type_get_name(type), desc);
                    free(desc);
                }
            } else {
                printf("  Result: NULL reply\n");
            }
            
            xpc_connection_cancel(conn);
            printf("\n");
        }
        return 0;
    }
}
