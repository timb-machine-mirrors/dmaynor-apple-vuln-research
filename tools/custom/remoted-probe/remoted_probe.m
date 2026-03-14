// remoted_probe.m — Probe remoted XPC interface from unprivileged process
// Target: com.apple.remoted (unsandboxed root daemon, structured XPC replies)
// Usage: clang -framework Foundation -o remoted_probe remoted_probe.m && ./remoted_probe

#import <Foundation/Foundation.h>
#include <xpc/xpc.h>
#include <stdio.h>
#include <stdlib.h>

// XPC connection helper
static xpc_connection_t connect_to_service(const char *service_name) {
    xpc_connection_t conn = xpc_connection_create_mach_service(
        service_name, NULL, 0);

    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {
        if (event == XPC_ERROR_CONNECTION_INTERRUPTED) {
            printf("  [!] Connection interrupted\n");
        } else if (event == XPC_ERROR_CONNECTION_INVALID) {
            printf("  [!] Connection invalid\n");
        }
    });

    xpc_connection_resume(conn);
    return conn;
}

// Send XPC message and wait for reply with timeout
static xpc_object_t send_with_timeout(xpc_connection_t conn, xpc_object_t msg, int timeout_sec) {
    __block xpc_object_t reply = NULL;
    __block dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
        ^(xpc_object_t response) {
            if (response) {
                reply = response;
                // prevent release
                xpc_retain(response);
            }
            dispatch_semaphore_signal(sem);
        });

    dispatch_time_t deadline = dispatch_time(DISPATCH_TIME_NOW, timeout_sec * NSEC_PER_SEC);
    long result = dispatch_semaphore_wait(sem, deadline);

    if (result != 0) {
        return NULL; // timeout
    }
    return reply;
}

// Pretty print XPC object
static void print_xpc(const char *label, xpc_object_t obj) {
    if (!obj) {
        printf("  %s: (null/timeout)\n", label);
        return;
    }
    char *desc = xpc_copy_description(obj);
    printf("  %s: %s\n", label, desc);
    free(desc);
}

// Test a single command on a service endpoint
static void test_command(const char *service, const char *command, xpc_object_t extra_keys) {
    xpc_connection_t conn = connect_to_service(service);

    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_string(msg, "command", command);

    // Add any extra keys
    if (extra_keys) {
        xpc_dictionary_apply(extra_keys, ^bool(const char *key, xpc_object_t value) {
            xpc_dictionary_set_value(msg, key, value);
            return true;
        });
    }

    printf("[*] %s -> command='%s'\n", service, command);

    xpc_object_t reply = send_with_timeout(conn, msg, 3);

    if (!reply) {
        printf("  TIMEOUT (3s)\n");
    } else if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
        if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
            printf("  CONNECTION_INTERRUPTED\n");
        } else if (reply == XPC_ERROR_CONNECTION_INVALID) {
            printf("  CONNECTION_INVALID\n");
        } else {
            print_xpc("ERROR", reply);
        }
    } else if (xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
        // Check for result key
        const char *result = xpc_dictionary_get_string(reply, "result");
        if (result) {
            printf("  result='%s'\n", result);
        }

        // Check for error key
        const char *error = xpc_dictionary_get_string(reply, "error");
        if (error) {
            printf("  error='%s'\n", error);
        }

        // Print full reply
        print_xpc("REPLY", reply);
    } else {
        print_xpc("REPLY", reply);
    }

    xpc_release(msg);
    if (reply) xpc_release(reply);
    xpc_connection_cancel(conn);
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== remoted XPC Probe ===\n");
        printf("UID: %d, PID: %d\n\n", getuid(), getpid());

        // Service endpoints to test
        const char *services[] = {
            "com.apple.remoted",
            "com.apple.remoted.control",
            "com.apple.remoted.coredevice",
            "com.apple.remoted.compute-platform",
            "com.apple.remoted.virtualization",
            NULL
        };

        // Commands to probe (from RE analysis)
        const char *device_commands[] = {
            // Info queries (likely lower privilege)
            "get_local_device_description",
            "get_local_device_identity",
            "get_connectable",
            "get_heartbeat_stats",
            "get_latest_connect_error",
            "list_services",
            "list_local_services",
            "browse",
            "browse_cancel",
            "heartbeat",
            "identity",
            // Device operations (likely privileged)
            "device_get",
            "device_list_services",
            "device_list_local_services",
            "device_get_service",
            "device_check_service",
            "device_reset",
            "device_set_alias",
            "device_authenticate",
            "device_timesync",
            "get_unique_device",
            "disconnect_device",
            // Connection operations
            "connect",
            "connect_loopback",
            "connect_network_peer",
            "attach_loopback",
            "detach_loopback",
            "reset_loopback",
            "listen",
            "listen_cancel",
            // Identity operations
            "create_local_device_identity",
            "delete_local_device_identity",
            // Timesync
            "timesync",
            // Control
            "service_handler",
            // Compute
            "is_tls_required_cmd",
            NULL
        };

        // Test base com.apple.remoted with all commands
        printf("=== Testing com.apple.remoted ===\n\n");
        for (int i = 0; device_commands[i]; i++) {
            test_command("com.apple.remoted", device_commands[i], NULL);
            printf("\n");
            usleep(100000); // 100ms between requests
        }

        // Test other endpoints with a few key commands
        printf("\n=== Testing other endpoints ===\n\n");
        for (int s = 1; services[s]; s++) {
            const char *cmds[] = {
                "get_local_device_description",
                "list_services",
                "browse",
                "heartbeat",
                "is_tls_required_cmd",
                NULL
            };
            for (int c = 0; cmds[c]; c++) {
                test_command(services[s], cmds[c], NULL);
                printf("\n");
                usleep(100000);
            }
        }

        // Test with empty message (no command key)
        printf("\n=== Testing without command key ===\n\n");
        for (int s = 0; services[s]; s++) {
            xpc_connection_t conn = connect_to_service(services[s]);
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            printf("[*] %s -> (empty dict)\n", services[s]);
            xpc_object_t reply = send_with_timeout(conn, msg, 3);
            if (!reply) printf("  TIMEOUT\n");
            else {
                print_xpc("REPLY", reply);
                xpc_release(reply);
            }
            xpc_release(msg);
            xpc_connection_cancel(conn);
            printf("\n");
            usleep(100000);
        }

        // Test with MessageType key (wire protocol style)
        printf("\n=== Testing MessageType key ===\n\n");
        const char *msg_types[] = {"Handshake", "Heartbeat", "Goodbye", "Reset", "CONNECT", NULL};
        for (int i = 0; msg_types[i]; i++) {
            xpc_connection_t conn = connect_to_service("com.apple.remoted");
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "MessageType", msg_types[i]);
            printf("[*] com.apple.remoted -> MessageType='%s'\n", msg_types[i]);
            xpc_object_t reply = send_with_timeout(conn, msg, 3);
            if (!reply) printf("  TIMEOUT\n");
            else {
                print_xpc("REPLY", reply);
                xpc_release(reply);
            }
            xpc_release(msg);
            xpc_connection_cancel(conn);
            printf("\n");
            usleep(100000);
        }

        printf("\n=== Probe complete ===\n");
    }
    return 0;
}
