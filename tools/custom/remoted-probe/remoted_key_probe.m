// remoted_key_probe.m — Try different XPC key names and message formats
// The daemon consistently says "missing command" even with "command" key set.
// Try alternative key names and message structures.

#import <Foundation/Foundation.h>
#include <xpc/xpc.h>
#include <stdio.h>

static xpc_object_t send_msg(const char *service, xpc_object_t msg, int timeout_sec) {
    xpc_connection_t conn = xpc_connection_create_mach_service(service, NULL, 0);
    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {});
    xpc_connection_resume(conn);
    __block xpc_object_t reply = NULL;
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
        ^(xpc_object_t response) {
            if (response && xpc_get_type(response) != XPC_TYPE_ERROR) {
                reply = response;
                xpc_retain(response);
            }
            dispatch_semaphore_signal(sem);
        });
    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, timeout_sec * NSEC_PER_SEC));
    xpc_connection_cancel(conn);
    return reply;
}

static void test(const char *label, xpc_object_t msg) {
    printf("[*] %s\n", label);
    xpc_object_t reply = send_msg("com.apple.remoted", msg, 3);
    if (reply) {
        char *d = xpc_copy_description(reply);
        // Only show if different from standard ERROR
        const char *result = NULL;
        if (xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
            result = xpc_dictionary_get_string(reply, "result");
        }
        if (result && strcmp(result, "ERROR") == 0) {
            printf("  → ERROR (standard)\n");
        } else {
            printf("  → %s\n", d);
        }
        free(d);
        xpc_release(reply);
    } else {
        printf("  → (null/timeout/error)\n");
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== remoted Key/Format Probe ===\n\n");

        // Try different key names for the command
        const char *keys[] = {
            "command", "cmd", "op", "operation", "action", "method",
            "type", "msg_type", "request", "req", "func", "function",
            "Command", "Type", "MessageType", "message_type",
            "request_type", "rpc", NULL
        };

        for (int i = 0; keys[i]; i++) {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, keys[i], "get_local_device_description");
            char label[128];
            snprintf(label, sizeof(label), "key='%s' val='get_local_device_description'", keys[i]);
            test(label, msg);
            xpc_release(msg);
        }

        // Try with type=integer for the command
        printf("\n--- Integer type values ---\n");
        for (int i = 0; i < 10; i++) {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_int64(msg, "type", i);
            char label[64];
            snprintf(label, sizeof(label), "type=%d (int64)", i);
            test(label, msg);
            xpc_release(msg);
        }

        // Try with NSXPC-style message format
        printf("\n--- NSXPC-style formats ---\n");
        {
            // Try with "f" (function) key like NSXPC uses
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "f", "get_local_device_description");
            xpc_dictionary_set_uint64(msg, "sequence", 1);
            test("f='get_local_device_description'", msg);
            xpc_release(msg);
        }

        // Try with nested message
        printf("\n--- Nested message formats ---\n");
        {
            xpc_object_t inner = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(inner, "command", "get_local_device_description");
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_value(msg, "message", inner);
            test("nested: {message: {command: '...'}}", msg);
            xpc_release(inner);
            xpc_release(msg);
        }
        {
            xpc_object_t inner = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(inner, "command", "get_local_device_description");
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_value(msg, "request", inner);
            test("nested: {request: {command: '...'}}", msg);
            xpc_release(inner);
            xpc_release(msg);
        }

        // Try with the known loopback commands (since loopback doesn't require a device)
        printf("\n--- Loopback commands with type key ---\n");
        const char *loopback_cmds[] = {
            "attach_loopback", "connect_loopback", "detach_loopback",
            "reset_loopback", "resume_loopback", "suspend_loopback",
            "enable_bonjour_loopback", NULL
        };
        for (int i = 0; loopback_cmds[i]; i++) {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", loopback_cmds[i]);
            xpc_dictionary_set_string(msg, "type", "loopback");
            char label[128];
            snprintf(label, sizeof(label), "command='%s' type='loopback'", loopback_cmds[i]);
            test(label, msg);
            xpc_release(msg);
        }

        // Try sending to com.apple.remoted with device-like message
        printf("\n--- Device endpoint simulation ---\n");
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "device_get");
            xpc_dictionary_set_int64(msg, "type", 0);
            xpc_dictionary_set_int64(msg, "device_type", 0);
            test("device_get type=0 device_type=0", msg);
            xpc_release(msg);
        }

        // Try NSXPC proxy style
        printf("\n--- NSXPCConnection proxy-style ---\n");
        {
            // NSXPC encodes method invocations with specific keys
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_uint64(msg, "f", 0); // function index
            xpc_dictionary_set_uint64(msg, "sequence", 1);
            xpc_dictionary_set_uint64(msg, "proxynum", 0);
            test("NSXPC-style f=0 seq=1 proxy=0", msg);
            xpc_release(msg);
        }
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_uint64(msg, "f", 1);
            xpc_dictionary_set_uint64(msg, "sequence", 1);
            xpc_dictionary_set_uint64(msg, "proxynum", 0);
            test("NSXPC-style f=1 seq=1 proxy=0", msg);
            xpc_release(msg);
        }

        printf("\n=== Key probe complete ===\n");
    }
    return 0;
}
