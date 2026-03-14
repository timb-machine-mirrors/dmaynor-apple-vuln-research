// remoted_deep_probe.m — Probe remoted with correct parameter combinations
// Key insight: commands ARE parsed but fail on missing parameters
// Usage: clang -framework Foundation -o remoted_deep_probe remoted_deep_probe.m && ./remoted_deep_probe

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

static void test_cmd(const char *label, const char *service, xpc_object_t msg) {
    printf("[*] %s\n", label);
    char *desc = xpc_copy_description(msg);
    printf("  MSG: %s\n", desc);
    free(desc);

    xpc_object_t reply = send_msg(service, msg, 3);
    if (reply) {
        char *rdesc = xpc_copy_description(reply);
        printf("  REPLY: %s\n", rdesc);
        free(rdesc);
        xpc_release(reply);
    } else {
        printf("  REPLY: (null/timeout/error)\n");
    }
    printf("\n");
    usleep(100000);
}

int main(int argc, char *argv[]) {
    @autoreleasepool {
        printf("=== remoted Deep Probe ===\n");
        printf("UID: %d\n\n", getuid());

        const char *svc = "com.apple.remoted";

        // Test 1: get_local_device_description with no extra params
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "get_local_device_description");
            test_cmd("get_local_device_description (basic)", svc, msg);
            xpc_release(msg);
        }

        // Test 2: browse with type parameter
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "browse");
            xpc_dictionary_set_string(msg, "type", "usb");
            test_cmd("browse type=usb", svc, msg);
            xpc_release(msg);
        }

        // Test 3: browse with bonjour type
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "browse");
            xpc_dictionary_set_string(msg, "type", "bonjour");
            test_cmd("browse type=bonjour", svc, msg);
            xpc_release(msg);
        }

        // Test 4: list_services with device type
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "list_services");
            xpc_dictionary_set_string(msg, "type", "local");
            test_cmd("list_services type=local", svc, msg);
            xpc_release(msg);
        }

        // Test 5: list_local_services
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "list_local_services");
            test_cmd("list_local_services", svc, msg);
            xpc_release(msg);
        }

        // Test 6: device_get with various type values
        {
            const char *types[] = {"local", "usb", "bonjour", "eos", "vm", "loopback", "ncm", NULL};
            for (int i = 0; types[i]; i++) {
                xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
                xpc_dictionary_set_string(msg, "command", "device_get");
                xpc_dictionary_set_string(msg, "type", types[i]);
                char label[128];
                snprintf(label, sizeof(label), "device_get type=%s", types[i]);
                test_cmd(label, svc, msg);
                xpc_release(msg);
            }
        }

        // Test 7: heartbeat with sequence number
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "heartbeat");
            xpc_dictionary_set_uint64(msg, "SequenceNumber", 1);
            test_cmd("heartbeat seq=1", svc, msg);
            xpc_release(msg);
        }

        // Test 8: connect_loopback
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "connect_loopback");
            test_cmd("connect_loopback", svc, msg);
            xpc_release(msg);
        }

        // Test 9: attach_loopback
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "attach_loopback");
            test_cmd("attach_loopback", svc, msg);
            xpc_release(msg);
        }

        // Test 10: identity
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "identity");
            test_cmd("identity", svc, msg);
            xpc_release(msg);
        }

        // Test 11: Try integer command values 0-20
        printf("--- Testing integer commands ---\n\n");
        for (int i = 0; i <= 20; i++) {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_int64(msg, "command", i);
            char label[64];
            snprintf(label, sizeof(label), "command=%d", i);
            test_cmd(label, svc, msg);
            xpc_release(msg);
        }

        // Test 12: Try command as uint64
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_uint64(msg, "command", 0);
            test_cmd("command=0 (uint64)", svc, msg);
            xpc_release(msg);
        }

        // Test 13: Try with "request" key instead
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "request", "get_local_device_description");
            test_cmd("request=get_local_device_description", svc, msg);
            xpc_release(msg);
        }

        // Test 14: Try with "type" key only
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "type", "get_local_device_description");
            test_cmd("type=get_local_device_description", svc, msg);
            xpc_release(msg);
        }

        // Test 15: Try with UUID
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "get_unique_device");
            xpc_dictionary_set_string(msg, "UUID", "00000000-0000-0000-0000-000000000000");
            test_cmd("get_unique_device UUID=0000", svc, msg);
            xpc_release(msg);
        }

        // Test 16: Try device_check_service with service name
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "device_check_service");
            xpc_dictionary_set_string(msg, "name", "com.apple.eos.DeviceQuery");
            test_cmd("device_check_service name=eos.DeviceQuery", svc, msg);
            xpc_release(msg);
        }

        // Test 17: Try connect with service name
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "connect");
            xpc_dictionary_set_string(msg, "service", "com.apple.eos.DeviceQuery");
            test_cmd("connect service=eos.DeviceQuery", svc, msg);
            xpc_release(msg);
        }

        // Test 18: device_authenticate with empty cert data
        {
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "device_authenticate");
            uint8_t empty[1] = {0};
            xpc_dictionary_set_data(msg, "cert_data", empty, 1);
            test_cmd("device_authenticate cert_data=empty", svc, msg);
            xpc_release(msg);
        }

        // Test 19: Virtualization endpoint with different formats
        printf("--- Testing virtualization endpoint ---\n\n");
        {
            const char *vsvc = "com.apple.remoted.virtualization";
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "connect");
            xpc_dictionary_set_uint64(msg, "port", 1);
            test_cmd("virt: connect port=1", vsvc, msg);
            xpc_release(msg);
        }
        {
            const char *vsvc = "com.apple.remoted.virtualization";
            xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
            xpc_dictionary_set_string(msg, "command", "browse");
            test_cmd("virt: browse", vsvc, msg);
            xpc_release(msg);
        }

        printf("\n=== Deep Probe complete ===\n");
    }
    return 0;
}
