// remoted_full_probe.m — Full probe with correct key "cmd" (not "command")
// CRITICAL FINDING: cmd key works, returns device properties from unprivileged

#import <Foundation/Foundation.h>
#include <xpc/xpc.h>
#include <stdio.h>
#include <string.h>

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

static void test(const char *label, const char *service, xpc_object_t msg) {
    printf("\n===== %s =====\n", label);
    xpc_object_t reply = send_msg(service, msg, 5);
    if (reply) {
        const char *result = NULL;
        if (xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
            result = xpc_dictionary_get_string(reply, "result");
        }
        if (result && strcmp(result, "ERROR") == 0) {
            printf("→ ERROR (standard)\n");
        } else if (result && strcmp(result, "OK") == 0) {
            printf("→ SUCCESS (result=OK)\n");
            char *d = xpc_copy_description(reply);
            printf("%s\n", d);
            free(d);
        } else {
            char *d = xpc_copy_description(reply);
            printf("→ %s\n", d);
            free(d);
        }
        xpc_release(reply);
    } else {
        printf("→ (null/timeout/error)\n");
    }
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== remoted Full Probe (using 'cmd' key) ===\n");
        printf("UID: %d\n", getuid());

        const char *svc = "com.apple.remoted";

        // All known commands with correct "cmd" key
        struct { const char *cmd; const char *extra_key; const char *extra_val; } tests[] = {
            // Info queries
            {"get_local_device_description", NULL, NULL},
            {"get_local_device_identity", NULL, NULL},
            {"get_connectable", NULL, NULL},
            {"get_heartbeat_stats", NULL, NULL},
            {"get_latest_connect_error", NULL, NULL},
            {"identity", NULL, NULL},

            // Service listing
            {"list_services", NULL, NULL},
            {"list_local_services", NULL, NULL},
            {"device_list_services", NULL, NULL},
            {"device_list_local_services", NULL, NULL},

            // Device operations
            {"device_get", "type", "local"},
            {"device_get", "type", "usb"},
            {"device_get", "type", "bonjour"},
            {"device_get", "type", "eos"},
            {"device_get", "type", "vm"},
            {"device_get", "type", "loopback"},
            {"device_get", "type", "ncm"},
            {"device_get", "device_type", "0"},  // int style
            {"device_check_service", "name", "com.apple.eos.DeviceQuery"},
            {"device_get_service", "name", "com.apple.eos.DeviceQuery"},
            {"device_reset", NULL, NULL},
            {"device_set_alias", "device_alias", "test123"},
            {"device_authenticate", NULL, NULL},
            {"device_timesync", NULL, NULL},
            {"get_unique_device", "UUID", "00000000-0000-0000-0000-000000000000"},

            // Connection ops
            {"browse", NULL, NULL},
            {"browse", "type", "usb"},
            {"browse", "type", "bonjour"},
            {"browse_cancel", NULL, NULL},
            {"connect", NULL, NULL},
            {"connect", "service", "com.apple.eos.DeviceQuery"},
            {"connect_loopback", NULL, NULL},
            {"connect_network_peer", NULL, NULL},
            {"disconnect_device", NULL, NULL},

            // Loopback
            {"attach_loopback", NULL, NULL},
            {"detach_loopback", NULL, NULL},
            {"reset_loopback", NULL, NULL},
            {"resume_loopback", NULL, NULL},
            {"suspend_loopback", NULL, NULL},
            {"enable_bonjour_loopback", NULL, NULL},

            // Identity
            {"create_local_device_identity", NULL, NULL},
            {"delete_local_device_identity", NULL, NULL},

            // Other
            {"listen", NULL, NULL},
            {"listen_cancel", NULL, NULL},
            {"heartbeat", NULL, NULL},
            {"timesync", NULL, NULL},
            {"service_handler", NULL, NULL},
            {"is_tls_required_cmd", NULL, NULL},

            {NULL, NULL, NULL}
        };

        for (int i = 0; tests[i].cmd; i++) {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "cmd", tests[i].cmd);

            char label[256];
            if (tests[i].extra_key) {
                // Try as string first
                xpc_dictionary_set_string(msg, tests[i].extra_key, tests[i].extra_val);
                snprintf(label, sizeof(label), "cmd='%s' %s='%s'",
                         tests[i].cmd, tests[i].extra_key, tests[i].extra_val);
            } else {
                snprintf(label, sizeof(label), "cmd='%s'", tests[i].cmd);
            }

            test(label, svc, msg);
            xpc_release(msg);
            usleep(100000);
        }

        // Also try on the control endpoint
        printf("\n\n======== CONTROL ENDPOINT ========\n");
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "cmd", "get_local_device_description");
            test("control: get_local_device_description", "com.apple.remoted.control", msg);
            xpc_release(msg);
        }

        // Try virtualization endpoint
        printf("\n\n======== VIRTUALIZATION ENDPOINT ========\n");
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "cmd", "get_local_device_description");
            test("virt: get_local_device_description", "com.apple.remoted.virtualization", msg);
            xpc_release(msg);
        }
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "cmd", "browse");
            test("virt: browse", "com.apple.remoted.virtualization", msg);
            xpc_release(msg);
        }

        printf("\n=== Full probe complete ===\n");
    }
    return 0;
}
