// remoted_churn.m — Measure identity churn rate and test ERROR commands
#import <stdio.h>
#import <stdlib.h>
#import <string.h>
#import <sys/time.h>
#import <xpc/xpc.h>

static uint64_t time_us(void) {
    struct timeval tv; gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

static xpc_object_t send_cmd(xpc_connection_t conn, const char *cmd, xpc_object_t extra) {
    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_string(msg, "cmd", cmd);
    if (extra) {
        // Merge extra dict into msg
        xpc_dictionary_apply(extra, ^bool(const char *key, xpc_object_t value) {
            xpc_dictionary_set_value(msg, key, value);
            return true;
        });
    }
    
    __block xpc_object_t reply = NULL;
    __block dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    
    xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
        ^(xpc_object_t r) {
            reply = r;
            dispatch_semaphore_signal(sem);
        });
    
    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 2000000000)); // 2s timeout
    return reply;
}

int main(void) {
    printf("=== remoted Identity Churn & Extended Probing ===\n\n");
    
    xpc_connection_t conn = xpc_connection_create_mach_service("com.apple.remoted", NULL, 0);
    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {});
    xpc_connection_resume(conn);
    
    // 1. Measure identity churn rate
    printf("--- Identity Churn Rate Test ---\n");
    {
        int cycles = 10;
        uint64_t t0 = time_us();
        
        for (int i = 0; i < cycles; i++) {
            xpc_object_t r1 = send_cmd(conn, "delete_local_device_identity", NULL);
            if (r1) {
                const char *res = xpc_dictionary_get_string(r1, "result");
                if (i == 0) printf("  delete: %s\n", res ?: "no result");
            }
            
            xpc_object_t r2 = send_cmd(conn, "create_local_device_identity", NULL);
            if (r2) {
                const char *res = xpc_dictionary_get_string(r2, "result");
                if (i == 0) printf("  create: %s\n", res ?: "no result");
            }
        }
        
        uint64_t elapsed = time_us() - t0;
        printf("  %d delete+create cycles in %llu us = %.0f cycles/sec\n\n",
               cycles, elapsed, (double)cycles * 1000000.0 / elapsed);
    }
    
    // 2. Check if identity actually changes between create calls
    printf("--- Identity Fingerprint Change Test ---\n");
    {
        // Get identity before
        xpc_object_t id1 = send_cmd(conn, "get_local_device_identity", NULL);
        const void *cert1 = NULL; size_t cert1_len = 0;
        if (id1) cert1 = xpc_dictionary_get_data(id1, "identity_cert", &cert1_len);
        
        // Delete and create
        send_cmd(conn, "delete_local_device_identity", NULL);
        send_cmd(conn, "create_local_device_identity", NULL);
        
        // Get identity after
        xpc_object_t id2 = send_cmd(conn, "get_local_device_identity", NULL);
        const void *cert2 = NULL; size_t cert2_len = 0;
        if (id2) cert2 = xpc_dictionary_get_data(id2, "identity_cert", &cert2_len);
        
        if (cert1 && cert2) {
            int same = (cert1_len == cert2_len && memcmp(cert1, cert2, cert1_len) == 0);
            printf("  cert1: %zu bytes, cert2: %zu bytes, %s\n",
                   cert1_len, cert2_len, same ? "SAME" : "DIFFERENT");
            if (!same) printf("  ** Identity CHANGED — existing pairings broken **\n");
        } else {
            printf("  Could not get both identities\n");
        }
    }
    
    // 3. Probe ERROR commands with additional parameters
    printf("\n--- ERROR Command Extended Probing ---\n");
    printf("  (adding device_id, uuid, and type parameters)\n\n");
    
    // Get UDID from device description
    xpc_object_t desc = send_cmd(conn, "get_local_device_description", NULL);
    const char *udid = NULL;
    if (desc) {
        xpc_object_t props = xpc_dictionary_get_dictionary(desc, "properties");
        if (props) udid = xpc_dictionary_get_string(props, "UniqueDeviceID");
    }
    printf("  UDID: %s\n\n", udid ?: "(not found)");
    
    const char *error_cmds[] = {
        "device_get", "device_reset", "device_list",
        "connect", "disconnect", "pair", "unpair",
        "heartbeat", "timesync", "tunnel",
        "start_service", "stop_service", "list_services",
        "get_value", "set_value", "remove_value",
        "lockdown", "activation_state",
        "register_client", "unregister_client",
        NULL
    };
    
    for (int i = 0; error_cmds[i]; i++) {
        // Try with no extra params
        xpc_object_t r1 = send_cmd(conn, error_cmds[i], NULL);
        const char *res1 = r1 ? xpc_dictionary_get_string(r1, "result") : "TIMEOUT";
        
        // Try with device_id=UDID
        xpc_object_t extra = xpc_dictionary_create(NULL, NULL, 0);
        if (udid) xpc_dictionary_set_string(extra, "device_id", udid);
        xpc_dictionary_set_string(extra, "type", "usb");
        xpc_object_t r2 = send_cmd(conn, error_cmds[i], extra);
        const char *res2 = r2 ? xpc_dictionary_get_string(r2, "result") : "TIMEOUT";
        
        printf("  %-25s bare=%s", error_cmds[i], res1 ?: "???");
        if (res2 && (!res1 || strcmp(res1, res2) != 0)) {
            printf("  +device_id=%s", res2 ?: "???");
        }
        
        // Check for additional reply keys
        if (r2) {
            size_t count = xpc_dictionary_get_count(r2);
            if (count > 1) {
                printf("  [%zu keys:", count);
                xpc_dictionary_apply(r2, ^bool(const char *key, xpc_object_t value) {
                    if (strcmp(key, "result") != 0 && strcmp(key, "cmd") != 0) {
                        printf(" %s=%s", key, xpc_type_get_name(xpc_get_type(value)));
                    }
                    return true;
                });
                printf("]");
            }
        }
        printf("\n");
    }
    
    // 4. Restore identity (clean up)
    printf("\n--- Restoring identity ---\n");
    send_cmd(conn, "create_local_device_identity", NULL);
    printf("  Identity restored.\n");
    
    xpc_connection_cancel(conn);
    return 0;
}
