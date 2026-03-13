/*
 * securityd_op_sweep.c — Sweep securityd operation IDs
 *
 * securityd.xpc dispatches based on "operation" key.
 * Ops 0-3 need "query", ops 4-8 succeed empty, op 7 returns status,
 * ops 9-10 leak entitlement names and PID. Sweep 0-100 to map all.
 *
 * Authorized security research tool.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dispatch/dispatch.h>
#include <xpc/xpc.h>

static void probe_op(const char *service, uint64_t op) {
    xpc_connection_t conn = xpc_connection_create_mach_service(service, NULL, 0);
    if (!conn) { printf("  [op %3llu] NO CONNECTION\n", op); return; }

    xpc_connection_set_event_handler(conn, ^(xpc_object_t event) {});
    xpc_connection_resume(conn);

    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_uint64(msg, "operation", op);

    __block int got = 0;
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);

    xpc_connection_send_message_with_reply(conn, msg, dispatch_get_global_queue(0, 0),
        ^(xpc_object_t reply) {
            got = 1;
            if (reply == XPC_ERROR_CONNECTION_INVALID) {
                printf("  [op %3llu] CONN_INVALID\n", op);
            } else if (reply == XPC_ERROR_CONNECTION_INTERRUPTED) {
                printf("  [op %3llu] CRASHED ***\n", op);
            } else if (xpc_get_type(reply) == XPC_TYPE_ERROR) {
                printf("  [op %3llu] XPC_ERROR\n", op);
            } else if (xpc_get_type(reply) == XPC_TYPE_DICTIONARY) {
                /* Count keys and summarize */
                __block int nkeys = 0;
                __block char *summary = calloc(1024, 1);
                __block int spos = 0;

                xpc_dictionary_apply(reply, ^bool(const char *key, xpc_object_t value) {
                    nkeys++;
                    xpc_type_t vt = xpc_get_type(value);
                    if (vt == XPC_TYPE_INT64) {
                        spos += snprintf(summary + spos, sizeof(summary) - spos,
                            "%s=%lld ", key, xpc_int64_get_value(value));
                    } else if (vt == XPC_TYPE_UINT64) {
                        spos += snprintf(summary + spos, sizeof(summary) - spos,
                            "%s=%llu ", key, xpc_uint64_get_value(value));
                    } else if (vt == XPC_TYPE_BOOL) {
                        spos += snprintf(summary + spos, sizeof(summary) - spos,
                            "%s=%s ", key, xpc_bool_get_value(value) ? "true" : "false");
                    } else if (vt == XPC_TYPE_STRING) {
                        const char *s = xpc_string_get_string_ptr(value);
                        spos += snprintf(summary + spos, sizeof(summary) - spos,
                            "%s=\"%.80s\" ", key, s);
                    } else if (vt == XPC_TYPE_DATA) {
                        size_t len = xpc_data_get_length(value);
                        /* Check for readable text in data */
                        const uint8_t *bytes = xpc_data_get_bytes_ptr(value);
                        char text[128] = {0};
                        int tpos = 0;
                        for (size_t i = 0; i < len && tpos < 100; i++) {
                            if (bytes[i] >= 0x20 && bytes[i] < 0x7f)
                                text[tpos++] = bytes[i];
                        }
                        text[tpos] = 0;
                        spos += snprintf(summary + spos, sizeof(summary) - spos,
                            "%s=<data:%zu \"%.80s\"> ", key, len, text);
                    } else if (vt == XPC_TYPE_DICTIONARY) {
                        /* Nested dict — extract error info */
                        __block char *nested = calloc(256, 1);
                        __block int npos = 0;
                        xpc_dictionary_apply(value, ^bool(const char *k2, xpc_object_t v2) {
                            xpc_type_t vt2 = xpc_get_type(v2);
                            if (vt2 == XPC_TYPE_INT64) {
                                npos += snprintf(nested + npos, sizeof(nested) - npos,
                                    "%s=%lld ", k2, xpc_int64_get_value(v2));
                            } else if (vt2 == XPC_TYPE_STRING) {
                                npos += snprintf(nested + npos, sizeof(nested) - npos,
                                    "%s=\"%.40s\" ", k2, xpc_string_get_string_ptr(v2));
                            } else if (vt2 == XPC_TYPE_DATA) {
                                size_t l = xpc_data_get_length(v2);
                                const uint8_t *b = xpc_data_get_bytes_ptr(v2);
                                char t[64] = {0}; int tp = 0;
                                for (size_t i = 0; i < l && tp < 60; i++)
                                    if (b[i] >= 0x20 && b[i] < 0x7f) t[tp++] = b[i];
                                npos += snprintf(nested + npos, sizeof(nested) - npos,
                                    "%s=<data:%zu \"%.50s\"> ", k2, l, t);
                            }
                            return true;
                        });
                        spos += snprintf(summary + spos, sizeof(summary) - spos,
                            "%s={%s} ", key, nested);
                    } else if (vt == XPC_TYPE_ARRAY) {
                        spos += snprintf(summary + spos, sizeof(summary) - spos,
                            "%s=[%zu items] ", key, xpc_array_get_count(value));
                    } else {
                        spos += snprintf(summary + spos, sizeof(summary) - spos,
                            "%s=<?> ", key);
                    }
                    return true;
                });

                if (nkeys == 0) {
                    printf("  [op %3llu] EMPTY_SUCCESS\n", op);
                } else {
                    printf("  [op %3llu] REPLY(%d keys): %s\n", op, nkeys, summary);
                }
            } else {
                printf("  [op %3llu] NON-DICT REPLY\n", op);
            }
            dispatch_semaphore_signal(sem);
        });

    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
    if (!got) printf("  [op %3llu] TIMEOUT\n", op);

    xpc_release(msg);
    xpc_connection_cancel(conn);
}

int main(void) {
    printf("=== securityd Operation ID Sweep ===\n");
    printf("Platform: MacBook Air M5 (T8142)\n\n");

    const char *service = "com.apple.securityd.xpc";
    printf("--- %s (ops 0-50) ---\n", service);
    for (uint64_t op = 0; op <= 50; op++) {
        probe_op(service, op);
    }

    return 0;
}
